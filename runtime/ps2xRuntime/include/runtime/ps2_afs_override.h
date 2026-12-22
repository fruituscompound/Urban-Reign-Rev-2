#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

class PS2CdImage;

// Virtual AFS / loose-file override layer for PS2 ISO9660 disc images.
// Intercepts raw disc byte/sector reads to replace files inside AFS archives
// (such as DVD000.AFS and DVD001.AFS) with loose host files, synthesizing
// updated AFS TOC headers, ISO9660 directory file sizes, and virtual LSNs
// past the original ISO end for oversized files. Also patches Urban Reign's
// in-RAM "fncc" size lookup tables so oversized replacements allocate properly.
class PS2AfsOverride
{
public:
    static constexpr uint32_t kSectorSize = 2048u;

    struct MountedOverride
    {
        std::string archiveName; // e.g. "DVD000.AFS"
        uint32_t afsIndex = 0;
        std::string entryName; // AFS directory name (or "#index")
        uint32_t originalOffset = 0;
        uint32_t originalSize = 0;
        uint32_t virtualOffset = 0; // byte offset inside AFS
        uint32_t overrideSize = 0;
        uint64_t virtualDiscOffset = 0; // byte offset inside virtual ISO
        bool inPlace = false;
        std::filesystem::path hostPath;
    };

    struct ArchiveInfo
    {
        std::string name; // upper-case e.g. "DVD000.AFS"
        uint32_t lba = 0;
        uint64_t originalSize = 0;
        uint64_t virtualSize = 0;
        uint32_t entryCount = 0;
        std::unordered_map<uint32_t, uint32_t> overriddenSizes; // afsIndex -> overrideSize
    };

    using RawReadFn = std::function<bool(uint64_t offset, void *destination, size_t size)>;

    // Scans the mounted ISO for AFS archives and mounts any matching loose files
    // from overrideRoots/<ARCHIVE_STEM>/ or overrideRoots/<ARCHIVE_NAME>/.
    // Returns nullptr if no overrides were found.
    static std::shared_ptr<PS2AfsOverride> mount(const PS2CdImage &image,
                                                 const std::vector<std::filesystem::path> &overrideRoots);

    // Reads from the virtual disc image, combining unmodified raw ISO bytes
    // with synthesized headers and loose override files across any boundary.
    bool read(uint64_t discOffset, void *destination, size_t size, const RawReadFn &rawRead) const;

    // Total virtual ISO size in bytes (may exceed raw ISO size when oversized
    // overrides are placed at virtual LSNs past the end of the original disc).
    uint64_t virtualDiscSize() const { return m_virtualDiscSize; }

    // Returns the extended virtual size for an overridden archive, or false if unchanged.
    bool archiveVirtualSize(std::string_view normalizedPs2Path, uint64_t &outSize) const;

    const std::vector<MountedOverride> &mountedOverrides() const { return m_mounted; }
    const std::vector<ArchiveInfo> &archives() const { return m_archives; }

    // Patches Urban Reign's in-RAM "fncc" size tables (0x656928 for DVD000.AFS,
    // 0x65C040 for DVD001.AFS) in-place with the override file sizes.
    // Returns the number of fncc size entries updated.
    size_t patchUrbanFnccTables(uint8_t *rdram, uint32_t ramSize) const;

private:
    struct Region
    {
        uint64_t discStart = 0;
        uint64_t discEnd = 0; // exclusive, sector-aligned for files
        std::vector<uint8_t> memoryBytes; // non-empty => memory-backed region
        std::filesystem::path hostPath;   // non-empty => file-backed region
        uint64_t fileSize = 0;            // valid bytes before zero-padding
    };

    static size_t patchOneFnccTable(uint8_t *rdram,
                                    uint32_t ramSize,
                                    uint32_t tableAddr,
                                    uint32_t expectedEntryCount,
                                    const std::unordered_map<uint32_t, uint32_t> &overriddenSizes);

    uint64_t m_rawDiscSize = 0;
    uint64_t m_virtualDiscSize = 0;
    std::vector<Region> m_regions; // sorted by discStart, non-overlapping
    std::vector<MountedOverride> m_mounted;
    std::vector<ArchiveInfo> m_archives;
    std::unordered_map<std::string, uint64_t> m_archiveVirtualSizes; // normalized key -> size
};
