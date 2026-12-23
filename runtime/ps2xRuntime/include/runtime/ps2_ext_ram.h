#pragma once

#include <cstdint>
#include <mutex>
#include <vector>

// Thread-safe free-list allocator for extended PS2 EE RAM (0x02000000 .. PS2_RAM_SIZE).
// Keeps the vanilla 32 MB address space (0x00000000 .. 0x01FFFFFF) untouched while
// giving host hooks and Mod SDK v3 mods aligned, DMA-accessible high EE RAM.
class PS2ExtRamAllocator
{
public:
    PS2ExtRamAllocator(uint32_t baseAddress, uint32_t sizeBytes);

    static PS2ExtRamAllocator &instance();

    // Allocates size bytes aligned to align (power of two, clamped to >= 16).
    // Returns guest EE address (>= baseAddress), or 0 on failure.
    uint32_t alloc(uint32_t size, uint32_t align = 16u);

    // Owner-tagged allocation (Mod SDK v5 hot-reload / unload cleanup).
    uint32_t allocOwned(const void *owner, uint32_t size, uint32_t align = 16u);

    // Frees a previously allocated block and coalesces adjacent free regions.
    // Returns true if guestAddr matched a live allocation.
    bool free(uint32_t guestAddr);

    // Frees all live blocks allocated with the given non-null owner tag.
    // Returns the number of blocks freed.
    size_t freeByOwner(const void *owner);

    void reset();

    uint32_t baseAddress() const { return m_base; }
    uint32_t totalBytes() const { return m_totalSize; }
    uint32_t usedBytes() const;
    uint32_t freeBytes() const;

private:
    struct Block
    {
        uint32_t addr = 0;
        uint32_t size = 0;
        const void *owner = nullptr;
    };

    uint32_t m_base = 0;
    uint32_t m_totalSize = 0;
    mutable std::mutex m_mutex;
    std::vector<Block> m_freeBlocks;
    std::vector<Block> m_usedBlocks;
};
