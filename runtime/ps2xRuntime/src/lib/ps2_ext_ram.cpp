#include "runtime/ps2_ext_ram.h"
#include "runtime/ps2_memory.h"

#include <algorithm>

namespace
{
    uint32_t sanitizeAlign(uint32_t align)
    {
        if (align < 16u)
            return 16u;
        if ((align & (align - 1u)) != 0u)
        {
            uint32_t p = 16u;
            while (p < align && p < (1u << 20))
                p <<= 1u;
            return p;
        }
        return align;
    }

    uint32_t alignUp32(uint32_t value, uint32_t align)
    {
        return (value + (align - 1u)) & ~(align - 1u);
    }
} // namespace

PS2ExtRamAllocator::PS2ExtRamAllocator(uint32_t baseAddress, uint32_t sizeBytes)
    : m_base(baseAddress), m_totalSize(sizeBytes)
{
    reset();
}

PS2ExtRamAllocator &PS2ExtRamAllocator::instance()
{
    static PS2ExtRamAllocator allocator(PS2_EXT_RAM_BASE, PS2_EXT_RAM_SIZE);
    return allocator;
}

void PS2ExtRamAllocator::reset()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_usedBlocks.clear();
    m_freeBlocks.clear();
    if (m_totalSize > 0u)
    {
        m_freeBlocks.push_back(Block{m_base, m_totalSize});
    }
}

uint32_t PS2ExtRamAllocator::alloc(uint32_t size, uint32_t align)
{
    return allocOwned(nullptr, size, align);
}

uint32_t PS2ExtRamAllocator::allocOwned(const void *owner, uint32_t size, uint32_t align)
{
    if (size == 0u || m_totalSize == 0u)
        return 0u;

    const uint32_t effAlign = sanitizeAlign(align);
    const uint32_t effSize = alignUp32(size, 16u);
    if (effSize < size || effSize > m_totalSize)
        return 0u;

    std::lock_guard<std::mutex> lock(m_mutex);
    for (size_t i = 0; i < m_freeBlocks.size(); ++i)
    {
        const Block blk = m_freeBlocks[i];
        const uint32_t alignedAddr = alignUp32(blk.addr, effAlign);
        if (alignedAddr < blk.addr)
            continue;
        const uint32_t prefix = alignedAddr - blk.addr;
        if (prefix > blk.size || effSize > blk.size - prefix)
            continue;

        const uint32_t suffixStart = alignedAddr + effSize;
        const uint32_t suffixSize = (blk.addr + blk.size) - suffixStart;

        m_freeBlocks.erase(m_freeBlocks.begin() + static_cast<std::ptrdiff_t>(i));
        if (prefix > 0u)
        {
            m_freeBlocks.insert(m_freeBlocks.begin() + static_cast<std::ptrdiff_t>(i), Block{blk.addr, prefix});
            ++i;
        }
        if (suffixSize > 0u)
        {
            m_freeBlocks.insert(m_freeBlocks.begin() + static_cast<std::ptrdiff_t>(i), Block{suffixStart, suffixSize});
        }

        m_usedBlocks.push_back(Block{alignedAddr, effSize, owner});
        return alignedAddr;
    }

    return 0u;
}

bool PS2ExtRamAllocator::free(uint32_t guestAddr)
{
    if (guestAddr == 0u)
        return false;

    std::lock_guard<std::mutex> lock(m_mutex);
    const auto it = std::find_if(m_usedBlocks.begin(), m_usedBlocks.end(),
                                 [guestAddr](const Block &b) { return b.addr == guestAddr; });
    if (it == m_usedBlocks.end())
        return false;

    const Block freed = *it;
    m_usedBlocks.erase(it);

    auto insertPos = std::lower_bound(m_freeBlocks.begin(), m_freeBlocks.end(), freed.addr,
                                      [](const Block &b, uint32_t addr) { return b.addr < addr; });
    insertPos = m_freeBlocks.insert(insertPos, freed);

    if (insertPos + 1 != m_freeBlocks.end() && insertPos->addr + insertPos->size == (insertPos + 1)->addr)
    {
        insertPos->size += (insertPos + 1)->size;
        m_freeBlocks.erase(insertPos + 1);
    }
    if (insertPos != m_freeBlocks.begin() && (insertPos - 1)->addr + (insertPos - 1)->size == insertPos->addr)
    {
        (insertPos - 1)->size += insertPos->size;
        m_freeBlocks.erase(insertPos);
    }

    return true;
}

size_t PS2ExtRamAllocator::freeByOwner(const void *owner)
{
    if (!owner)
        return 0u;

    std::lock_guard<std::mutex> lock(m_mutex);
    size_t freedCount = 0u;
    for (auto it = m_usedBlocks.begin(); it != m_usedBlocks.end();)
    {
        if (it->owner == owner)
        {
            const Block freed{it->addr, it->size, nullptr};
            it = m_usedBlocks.erase(it);
            ++freedCount;

            auto insertPos = std::lower_bound(m_freeBlocks.begin(), m_freeBlocks.end(), freed.addr,
                                              [](const Block &b, uint32_t addr) { return b.addr < addr; });
            insertPos = m_freeBlocks.insert(insertPos, freed);

            if (insertPos + 1 != m_freeBlocks.end() && insertPos->addr + insertPos->size == (insertPos + 1)->addr)
            {
                insertPos->size += (insertPos + 1)->size;
                m_freeBlocks.erase(insertPos + 1);
            }
            if (insertPos != m_freeBlocks.begin() && (insertPos - 1)->addr + (insertPos - 1)->size == insertPos->addr)
            {
                (insertPos - 1)->size += insertPos->size;
                m_freeBlocks.erase(insertPos);
            }
        }
        else
        {
            ++it;
        }
    }
    return freedCount;
}

uint32_t PS2ExtRamAllocator::usedBytes() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    uint32_t sum = 0u;
    for (const Block &b : m_usedBlocks)
        sum += b.size;
    return sum;
}

uint32_t PS2ExtRamAllocator::freeBytes() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    uint32_t sum = 0u;
    for (const Block &b : m_freeBlocks)
        sum += b.size;
    return sum;
}
