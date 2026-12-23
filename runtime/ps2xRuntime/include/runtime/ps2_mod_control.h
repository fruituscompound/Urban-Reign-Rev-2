#pragma once

#include <cstdint>

// Mod SDK v5 phase 5B: time control shared by the mod loader (mods call set_time_scale / request_frame_step) and the EE
// scheduler (which paces the emulated vblank in real time). With no mod changing the time, everything here is inert and
// the pacing is exactly the one before.
namespace ps2x::modtime
{
    // owner identifies the mod. scale is clamped to [0, 4]; 1 = normal. The effective scale is the minimum of all mods.
    void setScale(const void *owner, float scale);
    // Forgets the owner's request (unload / mod stopped).
    void clearOwner(const void *owner);
    [[nodiscard]] float effectiveScale() noexcept;
    // While paused (effective scale 0), lets exactly 'frames' vblanks through. Cumulative.
    void requestFrameStep(uint32_t frames);
    [[nodiscard]] uint32_t pendingFrameSteps() noexcept;
    // vblank tick (gs vsyncTick).
    [[nodiscard]] uint64_t frameCounter() noexcept;
    void setFrameCounterAtomic(const void *counter) noexcept;

    // --- EE scheduler side ---
    // Called with the host deadline the scheduler computed for the next VBlankStart (base = the field start it counted
    // from, target = base + period, possibly vsync-locked). Returns the deadline to use: unchanged at scale 1, stretched
    // or shortened otherwise, and held (far future) while paused without a pending step.
    int64_t adjustVblankDeadlineNs(int64_t baseNs, int64_t targetNs) noexcept;
    // True while a vblank is held by the pause and a step (or a scale > 0) arrived: the scheduler then releases it now.
    [[nodiscard]] bool heldVblankReleased() noexcept;
    // The scheduler released / processed the held vblank.
    void noteVblankProcessed() noexcept;
    // Paused state changed: the audio output follows it (paused while the effective scale is 0).
    [[nodiscard]] bool paused() noexcept;
}
