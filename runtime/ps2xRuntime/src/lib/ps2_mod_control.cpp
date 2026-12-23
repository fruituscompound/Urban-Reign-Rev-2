#include "runtime/ps2_mod_control.h"

void ps2xWakeEeForGsInterrupt() noexcept; // EeScheduler.cpp: wakes the EE from a pacing wait

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <mutex>
#include <unordered_map>

namespace ps2x::modtime
{
    namespace
    {
        std::mutex g_mutex;
        std::unordered_map<const void *, float> g_scales;
        std::atomic<float> g_effective{1.0f};
        std::atomic<uint32_t> g_steps{0u};
        std::atomic<bool> g_held{false};          // the next vblank is being held by the pause
        std::atomic<bool> g_heldRelease{false};   // ... and may go now
        std::atomic<const std::atomic<uint64_t> *> g_counter{nullptr};

        void recomputeLocked() // g_mutex held
        {
            float scale = 1.0f;
            for (const auto &[owner, value] : g_scales)
                scale = std::min(scale, value);
            const float previous = g_effective.exchange(scale, std::memory_order_acq_rel);
            if (previous <= 0.0f && scale > 0.0f)
            {
                g_steps.store(0u, std::memory_order_relaxed); // steps only mean something while paused
                if (g_held.load(std::memory_order_relaxed))
                    g_heldRelease.store(true, std::memory_order_release);
            }
        }
    }

    void setScale(const void *owner, float scale)
    {
        if (!owner)
            return;
        if (!std::isfinite(scale))
            scale = 1.0f;
        scale = std::clamp(scale, 0.0f, 4.0f);
        std::lock_guard<std::mutex> lock(g_mutex);
        if (scale == 1.0f)
            g_scales.erase(owner);
        else
            g_scales[owner] = scale;
        recomputeLocked();
        ps2xWakeEeForGsInterrupt();
    }

    void clearOwner(const void *owner)
    {
        if (!owner)
            return;
        std::lock_guard<std::mutex> lock(g_mutex);
        g_scales.erase(owner);
        recomputeLocked();
        ps2xWakeEeForGsInterrupt();
    }

    float effectiveScale() noexcept
    {
        return g_effective.load(std::memory_order_acquire);
    }

    void requestFrameStep(uint32_t frames)
    {
        if (frames == 0u || effectiveScale() > 0.0f)
            return;
        uint32_t current = g_steps.load(std::memory_order_relaxed);
        while (!g_steps.compare_exchange_weak(current, current + std::min(frames, 1000000u - std::min(current, 1000000u))))
        {
        }
        if (g_held.load(std::memory_order_acquire))
            g_heldRelease.store(true, std::memory_order_release);
        ps2xWakeEeForGsInterrupt();
    }

    uint32_t pendingFrameSteps() noexcept
    {
        return g_steps.load(std::memory_order_relaxed);
    }

    uint64_t frameCounter() noexcept
    {
        const std::atomic<uint64_t> *counter = g_counter.load(std::memory_order_acquire);
        return counter ? counter->load(std::memory_order_acquire) : 0u;
    }

    void setFrameCounterAtomic(const void *counter) noexcept
    {
        g_counter.store(static_cast<const std::atomic<uint64_t> *>(counter), std::memory_order_release);
    }

    int64_t adjustVblankDeadlineNs(int64_t baseNs, int64_t targetNs) noexcept
    {
        const float scale = effectiveScale();
        if (scale == 1.0f)
        {
            g_held.store(false, std::memory_order_relaxed);
            return targetNs;
        }
        if (scale <= 0.0f)
        {
            // Paused: hold the next vblank unless a frame step is pending (then one field at normal speed).
            uint32_t steps = g_steps.load(std::memory_order_acquire);
            while (steps > 0u && !g_steps.compare_exchange_weak(steps, steps - 1u))
            {
            }
            if (steps > 0u)
            {
                g_held.store(false, std::memory_order_relaxed);
                return targetNs;
            }
            g_heldRelease.store(false, std::memory_order_release);
            g_held.store(true, std::memory_order_release);
            return std::numeric_limits<int64_t>::max() / 4;
        }
        g_held.store(false, std::memory_order_relaxed);
        const double period = static_cast<double>(targetNs - baseNs);
        return baseNs + static_cast<int64_t>(period / static_cast<double>(scale));
    }

    bool heldVblankReleased() noexcept
    {
        return g_held.load(std::memory_order_acquire) && g_heldRelease.load(std::memory_order_acquire);
    }

    void noteVblankProcessed() noexcept
    {
        if (!g_held.load(std::memory_order_relaxed))
            return;
        if (!g_heldRelease.load(std::memory_order_acquire))
            return;
        g_held.store(false, std::memory_order_release);
        g_heldRelease.store(false, std::memory_order_release);
        // A released step consumes one pending step (if the pause is still on).
        if (effectiveScale() <= 0.0f)
        {
            uint32_t steps = g_steps.load(std::memory_order_acquire);
            while (steps > 0u && !g_steps.compare_exchange_weak(steps, steps - 1u))
            {
            }
        }
    }

    bool paused() noexcept
    {
        return effectiveScale() <= 0.0f;
    }
}
