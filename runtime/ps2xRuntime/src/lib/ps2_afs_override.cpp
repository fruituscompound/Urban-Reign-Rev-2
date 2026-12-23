#include "runtime/ps2_afs_override.h"
#include "runtime/ps2_cd_image.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <limits>

namespace
{
    uint16_t readLe16(const uint8_t *p)
    {
        return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
    }

    uint32_t readLe32(const uint8_t *p)
    {
        return static_cast<uint32_t>(p[0]) |
               (static_cast<uint32_t>(p[1]) << 8) |
               (static_cast<uint32_t>(p[2]) << 16) |
               (static_cast<uint32_t>(p[3]) << 24);
    }

    void writeLe32(uint8_t *p, uint32_t v)
    {
        p[0] = static_cast<uint8_t>(v & 0xFFu);
        p[1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
        p[2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
        p[3] = static_cast<uint8_t>((v >> 24) & 0xFFu);
    }

    void writeBe32(uint8_t *p, uint32_t v)
    {
        p[0] = static_cast<uint8_t>((v >> 24) & 0xFFu);
        p[1] = static_cast<uint8_t>((v >> 16) & 0xFFu);
        p[2] = static_cast<uint8_t>((v >> 8) & 0xFFu);
        p[3] = static_cast<uint8_t>(v & 0xFFu);
    }

    uint64_t alignUp(uint64_t value, uint64_t alignment)
    {
        return (value + alignment - 1u) & ~(alignment - 1u);
    }

    std::string toLowerAscii(std::string_view s)
    {
        std::string out;
        out.reserve(s.size());
        for (char c : s)
        {
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
        return out;
    }

    std::string normalizeRelPath(std::string_view s)
    {
        std::string out;
        out.reserve(s.size());
        for (char c : s)
        {
            if (c == '\\')
                c = '/';
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
        while (!out.empty() && out.front() == '/')
            out.erase(out.begin());
        return out;
    }

    std::string leafNameLower(std::string_view s)
    {
        const std::string norm = normalizeRelPath(s);
        const size_t slash = norm.find_last_of('/');
        return slash == std::string::npos ? norm : norm.substr(slash + 1u);
    }

    bool parseNumericIndex(std::string_view stem, uint32_t maxCount, uint32_t &outIdx)
    {
        if (stem.empty())
            return false;
        uint64_t val = 0;
        for (char c : stem)
        {
            if (c < '0' || c > '9')
                return false;
            val = val * 10u + static_cast<uint64_t>(c - '0');
            if (val >= maxCount)
                return false;
        }
        outIdx = static_cast<uint32_t>(val);
        return true;
    }

    bool seekHostFile(std::FILE *file, uint64_t offset)
    {
#if defined(_WIN32)
        return _fseeki64(file, static_cast<__int64>(offset), SEEK_SET) == 0;
#else
        return fseeko(file, static_cast<off_t>(offset), SEEK_SET) == 0;
#endif
    }

    std::FILE *openHostReadOnly(const std::filesystem::path &path)
    {
#if defined(_WIN32)
        return ::_wfopen(path.c_str(), L"rb");
#else
        return std::fopen(path.string().c_str(), "rb");
#endif
    }

    bool readHostFileSpan(const std::filesystem::path &path, uint64_t offset, void *dst, size_t size)
    {
        if (size == 0u)
            return true;
        std::FILE *f = openHostReadOnly(path);
        if (!f)
            return false;
        const bool ok = seekHostFile(f, offset) && std::fread(dst, 1u, size, f) == size;
        std::fclose(f);
        return ok;
    }

    // Finds a subdirectory under root whose name matches any candidate (case-insensitive).
    std::vector<std::filesystem::path> findMatchingArchiveDirs(
        const std::vector<std::filesystem::path> &roots,
        const std::string &archiveNameUpper)
    {
        std::string stemUpper = archiveNameUpper;
        const size_t dot = stemUpper.find_last_of('.');
        if (dot != std::string::npos)
            stemUpper.resize(dot);

        const std::string targetFull = toLowerAscii(archiveNameUpper);
        const std::string targetStem = toLowerAscii(stemUpper);

        std::vector<std::filesystem::path> dirs;
        for (const auto &root : roots)
        {
            std::error_code ec;
            if (!std::filesystem::is_directory(root, ec))
                continue;
            for (const auto &entry : std::filesystem::directory_iterator(root, ec))
            {
                if (!entry.is_directory(ec))
                    continue;
                const std::string name = toLowerAscii(entry.path().filename().string());
                if (name == targetStem || name == targetFull)
                {
                    dirs.push_back(entry.path());
                }
            }
        }
        return dirs;
    }

    struct RootIsoFile
    {
        std::string nameUpper;
        uint32_t lba = 0;
        uint32_t size = 0;
        uint64_t dirRecordDiscOffset = 0;
    };

    // Scans the ISO9660 root directory via raw reads to find all .AFS files
    // and their exact directory record disc offsets (so we can patch file sizes if extended).
    std::vector<RootIsoFile> scanRootAfsFiles(const PS2CdImage &image)
    {
        std::vector<RootIsoFile> result;
        std::vector<uint8_t> pvd(PS2AfsOverride::kSectorSize);
        if (!image.readRaw(16ull * PS2AfsOverride::kSectorSize, pvd.data(), pvd.size()))
            return result;
        if (std::memcmp(pvd.data() + 1u, "CD001", 5u) != 0)
            return result;

        const uint32_t rootLba = readLe32(pvd.data() + 156u + 2u);
        const uint32_t rootSize = readLe32(pvd.data() + 156u + 10u);
        if (rootLba == 0u || rootSize == 0u || rootSize > 1024u * 1024u)
            return result;

        std::vector<uint8_t> dir(rootSize);
        const uint64_t rootDiscBase = static_cast<uint64_t>(rootLba) * PS2AfsOverride::kSectorSize;
        if (!image.readRaw(rootDiscBase, dir.data(), dir.size()))
            return result;

        size_t pos = 0;
        while (pos < dir.size())
        {
            const uint8_t recLen = dir[pos];
            if (recLen == 0u)
            {
                pos = static_cast<size_t>(alignUp(pos + 1u, PS2AfsOverride::kSectorSize));
                continue;
            }
            if (pos + recLen > dir.size() || recLen < 34u)
                break;

            const uint8_t flags = dir[pos + 25u];
            const uint8_t nameLen = dir[pos + 32u];
            if ((flags & 0x02u) == 0u && nameLen > 0u && 33u + nameLen <= recLen)
            {
                std::string rawName(reinterpret_cast<const char *>(dir.data() + pos + 33u), nameLen);
                const size_t semi = rawName.find(';');
                if (semi != std::string::npos)
                    rawName.resize(semi);
                std::string upper;
                upper.reserve(rawName.size());
                for (char c : rawName)
                    upper.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));

                if (upper.size() >= 4u && upper.substr(upper.size() - 4u) == ".AFS")
                {
                    RootIsoFile rf;
                    rf.nameUpper = std::move(upper);
                    rf.lba = readLe32(dir.data() + pos + 2u);
                    rf.size = readLe32(dir.data() + pos + 10u);
                    rf.dirRecordDiscOffset = rootDiscBase + pos;
                    result.push_back(std::move(rf));
                }
            }
            pos += recLen;
        }
        return result;
    }
} // namespace

std::shared_ptr<PS2AfsOverride> PS2AfsOverride::mount(
    const PS2CdImage &image,
    const std::vector<std::filesystem::path> &overrideRoots)
{
    return mountWithRuntime(image, overrideRoots, {});
}

std::shared_ptr<PS2AfsOverride> PS2AfsOverride::mountWithRuntime(
    const PS2CdImage &image,
    const std::vector<std::filesystem::path> &overrideRoots,
    const std::vector<RuntimeEntry> &runtimeOverrides)
{
    if (!image.isOpen() || (overrideRoots.empty() && runtimeOverrides.empty()))
        return nullptr;

    const std::vector<RootIsoFile> afsFiles = scanRootAfsFiles(image);
    if (afsFiles.empty())
        return nullptr;

    auto layer = std::make_shared<PS2AfsOverride>();
    layer->m_rawDiscSize = image.sizeBytes();
    layer->m_virtualDiscSize = alignUp(layer->m_rawDiscSize, kSectorSize);

    // Virtual LSN cursor starts at the first 2048-byte sector past the original ISO end.
    uint64_t nextVirtualDiscOffset = layer->m_virtualDiscSize;

    for (const RootIsoFile &rf : afsFiles)
    {
        uint32_t archiveId = UINT32_MAX;
        if (rf.nameUpper == "DVD000.AFS")
            archiveId = 0u;
        else if (rf.nameUpper == "DVD001.AFS")
            archiveId = 1u;

        bool hasRuntimeForArchive = false;
        if (archiveId != UINT32_MAX)
        {
            for (const RuntimeEntry &re : runtimeOverrides)
            {
                if (re.archiveId == archiveId)
                {
                    hasRuntimeForArchive = true;
                    break;
                }
            }
        }

        const std::vector<std::filesystem::path> archiveDirs = findMatchingArchiveDirs(overrideRoots, rf.nameUpper);
        if (archiveDirs.empty() && !hasRuntimeForArchive)
            continue;

        const uint64_t afsDiscBase = static_cast<uint64_t>(rf.lba) * kSectorSize;
        uint8_t magicAndCount[8]{};
        if (!image.readRaw(afsDiscBase, magicAndCount, sizeof(magicAndCount)))
            continue;
        if (std::memcmp(magicAndCount, "AFS\0", 4u) != 0)
            continue;

        const uint32_t entryCount = readLe32(magicAndCount + 4u);
        if (entryCount == 0u || entryCount > 65535u)
            continue;

        // Read full AFS TOC header (8 + (entryCount + 1) * 8 bytes, rounded up to 2048-byte sectors).
        const uint64_t tocRawBytes = 8ull + (static_cast<uint64_t>(entryCount) + 1ull) * 8ull;
        const uint64_t tocSectorBytes = alignUp(tocRawBytes, kSectorSize);
        if (tocSectorBytes > rf.size)
            continue;

        std::vector<uint8_t> tocBuf(static_cast<size_t>(tocSectorBytes), 0u);
        if (!image.readRaw(afsDiscBase, tocBuf.data(), tocBuf.size()))
            continue;

        struct TocEntry
        {
            uint32_t offset = 0;
            uint32_t size = 0;
            std::string name;
        };
        std::vector<TocEntry> toc(entryCount);
        for (uint32_t i = 0; i < entryCount; ++i)
        {
            toc[i].offset = readLe32(tocBuf.data() + 8u + static_cast<size_t>(i) * 8u);
            toc[i].size = readLe32(tocBuf.data() + 8u + static_cast<size_t>(i) * 8u + 4u);
        }

        const uint32_t dirOff = readLe32(tocBuf.data() + 8u + static_cast<size_t>(entryCount) * 8u);
        const uint32_t dirSize = readLe32(tocBuf.data() + 8u + static_cast<size_t>(entryCount) * 8u + 4u);

        // Build lookup maps from AFS filename directory (48 bytes per entry, first 32 bytes = NUL-terminated name).
        std::unordered_map<std::string, uint32_t> byFullPath;
        std::unordered_map<std::string, std::vector<uint32_t>> byLeafName;

        if (dirOff != 0u && dirSize >= static_cast<uint64_t>(entryCount) * 48u &&
            static_cast<uint64_t>(dirOff) + static_cast<uint64_t>(entryCount) * 48u <= rf.size)
        {
            std::vector<uint8_t> dirBuf(static_cast<size_t>(entryCount) * 48u);
            if (image.readRaw(afsDiscBase + dirOff, dirBuf.data(), dirBuf.size()))
            {
                for (uint32_t i = 0; i < entryCount; ++i)
                {
                    const char *namePtr = reinterpret_cast<const char *>(dirBuf.data() + static_cast<size_t>(i) * 48u);
                    size_t len = 0;
                    while (len < 32u && namePtr[len] != '\0')
                        ++len;
                    toc[i].name.assign(namePtr, len);
                    if (len > 0u)
                    {
                        const std::string norm = normalizeRelPath(toc[i].name);
                        byFullPath.emplace(norm, i);
                        const std::string leaf = leafNameLower(norm);
                        byLeafName[leaf].push_back(i);
                    }
                }
            }
        }

        // Compute allocated byte capacity for each entry (distance to next non-zero offset) so we know
        // whether an override fits safely in-place or must be placed at a virtual LSN past ISO end.
        std::vector<uint32_t> sortedOffsets;
        sortedOffsets.reserve(entryCount + 1u);
        for (uint32_t i = 0; i < entryCount; ++i)
        {
            if (toc[i].offset != 0u)
                sortedOffsets.push_back(toc[i].offset);
        }
        if (dirOff != 0u)
            sortedOffsets.push_back(dirOff);
        sortedOffsets.push_back(rf.size);
        std::sort(sortedOffsets.begin(), sortedOffsets.end());
        sortedOffsets.erase(std::unique(sortedOffsets.begin(), sortedOffsets.end()), sortedOffsets.end());

        auto allocatedCapacityFor = [&](uint32_t offset) -> uint32_t
        {
            if (offset == 0u)
                return 0u;
            const auto it = std::upper_bound(sortedOffsets.begin(), sortedOffsets.end(), offset);
            if (it == sortedOffsets.end())
                return 0u;
            return *it - offset;
        };

        // Scan override directories for matching files (first matching root wins per index).
        struct PendingOverride
        {
            uint32_t index = 0;
            std::filesystem::path hostPath;
            uint32_t fileSize = 0;
            bool isRuntime = false;
        };
        std::unordered_map<uint32_t, PendingOverride> matchedByIndex;

        for (const auto &dirPath : archiveDirs)
        {
            std::error_code ec;
            for (const auto &entry : std::filesystem::recursive_directory_iterator(dirPath, ec))
            {
                if (!entry.is_regular_file(ec))
                    continue;

                const std::filesystem::path rel = std::filesystem::relative(entry.path(), dirPath, ec);
                if (ec)
                    continue;

                const uint64_t fsize64 = entry.file_size(ec);
                if (ec || fsize64 > std::numeric_limits<uint32_t>::max())
                    continue;

                const std::string relNorm = normalizeRelPath(rel.generic_string());
                const std::string leaf = leafNameLower(relNorm);
                const std::string stem = toLowerAscii(entry.path().stem().string());

                uint32_t afsIdx = UINT32_MAX;
                if (const auto it = byFullPath.find(relNorm); it != byFullPath.end())
                {
                    afsIdx = it->second;
                }
                else if (const auto itLeaf = byLeafName.find(leaf); itLeaf != byLeafName.end() && itLeaf->second.size() == 1u)
                {
                    afsIdx = itLeaf->second[0];
                }
                else
                {
                    uint32_t parsedIdx = 0;
                    if (parseNumericIndex(stem, entryCount, parsedIdx))
                        afsIdx = parsedIdx;
                }

                if (afsIdx == UINT32_MAX || afsIdx >= entryCount)
                    continue;

                if (matchedByIndex.find(afsIdx) == matchedByIndex.end())
                {
                    matchedByIndex.emplace(afsIdx, PendingOverride{afsIdx, entry.path(), static_cast<uint32_t>(fsize64), false});
                }
            }
        }

        // Apply Mod SDK v5 runtime overrides (take precedence over loose-file overrides).
        if (archiveId != UINT32_MAX)
        {
            for (const RuntimeEntry &re : runtimeOverrides)
            {
                if (re.archiveId != archiveId || re.fileIndex >= entryCount)
                    continue;
                std::error_code ec;
                if (!std::filesystem::is_regular_file(re.hostPath, ec))
                    continue;
                const uint64_t fsize64 = std::filesystem::file_size(re.hostPath, ec);
                if (ec || fsize64 > std::numeric_limits<uint32_t>::max())
                    continue;
                matchedByIndex[re.fileIndex] = PendingOverride{re.fileIndex, re.hostPath, static_cast<uint32_t>(fsize64), true};
            }
        }

        if (matchedByIndex.empty())
            continue;

        // Sort overrides by index for deterministic virtual LSN layout.
        std::vector<PendingOverride> ordered;
        ordered.reserve(matchedByIndex.size());
        for (auto &kv : matchedByIndex)
            ordered.push_back(std::move(kv.second));
        std::sort(ordered.begin(), ordered.end(), [](const PendingOverride &a, const PendingOverride &b) { return a.index < b.index; });

        ArchiveInfo archInfo;
        archInfo.name = rf.nameUpper;
        archInfo.lba = rf.lba;
        archInfo.originalSize = rf.size;
        archInfo.virtualSize = rf.size;
        archInfo.entryCount = entryCount;

        for (const PendingOverride &ov : ordered)
        {
            const uint32_t origOff = toc[ov.index].offset;
            const uint32_t origSize = toc[ov.index].size;
            const uint32_t allocCap = allocatedCapacityFor(origOff);
            const uint64_t paddedSize = std::max<uint64_t>(kSectorSize, alignUp(ov.fileSize, kSectorSize));

            // Check if override fits safely in-place (and origOff is sector-aligned & non-zero).
            const bool canPlaceInPlace = (origOff != 0u) && ((origOff % kSectorSize) == 0u) && (paddedSize <= allocCap);

            uint32_t newAfsOff = 0;
            uint64_t newDiscOff = 0;

            if (canPlaceInPlace)
            {
                newAfsOff = origOff;
                newDiscOff = afsDiscBase + newAfsOff;
            }
            else
            {
                const uint64_t relOff64 = nextVirtualDiscOffset - afsDiscBase;
                if (relOff64 > std::numeric_limits<uint32_t>::max())
                {
                    // Exceeds 32-bit AFS offset limit; skip this override safely.
                    continue;
                }
                newAfsOff = static_cast<uint32_t>(relOff64);
                newDiscOff = nextVirtualDiscOffset;
                nextVirtualDiscOffset += paddedSize;

                const uint64_t newAfsEnd = relOff64 + paddedSize;
                if (newAfsEnd > archInfo.virtualSize)
                    archInfo.virtualSize = newAfsEnd;
            }

            // Patch synthesized AFS TOC entry.
            writeLe32(tocBuf.data() + 8u + static_cast<size_t>(ov.index) * 8u, newAfsOff);
            writeLe32(tocBuf.data() + 8u + static_cast<size_t>(ov.index) * 8u + 4u, ov.fileSize);

            Region fileReg;
            fileReg.discStart = newDiscOff;
            fileReg.discEnd = newDiscOff + paddedSize;
            fileReg.hostPath = ov.hostPath;
            fileReg.fileSize = ov.fileSize;
            layer->m_regions.push_back(std::move(fileReg));

            archInfo.overriddenSizes[ov.index] = ov.fileSize;

            MountedOverride rec;
            rec.archiveName = rf.nameUpper;
            rec.afsIndex = ov.index;
            rec.entryName = toc[ov.index].name.empty() ? ("#" + std::to_string(ov.index)) : toc[ov.index].name;
            rec.originalOffset = origOff;
            rec.originalSize = origSize;
            rec.virtualOffset = newAfsOff;
            rec.overrideSize = ov.fileSize;
            rec.virtualDiscOffset = newDiscOff;
            rec.inPlace = canPlaceInPlace;
            rec.runtime = ov.isRuntime;
            rec.hostPath = ov.hostPath;
            layer->m_mounted.push_back(std::move(rec));
        }

        if (archInfo.overriddenSizes.empty())
            continue;

        // Add synthesized AFS TOC header region.
        Region tocReg;
        tocReg.discStart = afsDiscBase;
        tocReg.discEnd = afsDiscBase + tocBuf.size();
        tocReg.memoryBytes = std::move(tocBuf);
        layer->m_regions.push_back(std::move(tocReg));

        // If the archive grew past its original ISO9660 size, synthesize the 8-byte size field
        // (LE + BE) in the ISO9660 root directory record so Sony's cdvdman/sceCdSearchFile sees it too.
        if (archInfo.virtualSize > archInfo.originalSize &&
            archInfo.virtualSize <= std::numeric_limits<uint32_t>::max())
        {
            const uint32_t newSize32 = static_cast<uint32_t>(archInfo.virtualSize);
            Region isoDirSizeReg;
            isoDirSizeReg.discStart = rf.dirRecordDiscOffset + 10u;
            isoDirSizeReg.discEnd = rf.dirRecordDiscOffset + 18u;
            isoDirSizeReg.memoryBytes.resize(8u);
            writeLe32(isoDirSizeReg.memoryBytes.data(), newSize32);
            writeBe32(isoDirSizeReg.memoryBytes.data() + 4u, newSize32);
            layer->m_regions.push_back(std::move(isoDirSizeReg));

            layer->m_archiveVirtualSizes[PS2CdImage::normalizeKey(rf.nameUpper)] = archInfo.virtualSize;
        }

        layer->m_archives.push_back(std::move(archInfo));
    }

    if (layer->m_mounted.empty())
        return nullptr;

    layer->m_virtualDiscSize = std::max(layer->m_virtualDiscSize, nextVirtualDiscOffset);
    std::sort(layer->m_regions.begin(), layer->m_regions.end(),
              [](const Region &a, const Region &b) { return a.discStart < b.discStart; });

    return layer;
}

bool PS2AfsOverride::read(uint64_t discOffset, void *destination, size_t size, const RawReadFn &rawRead) const
{
    if (size == 0u)
        return true;
    if (!destination)
        return false;
    if (discOffset > m_virtualDiscSize || size > m_virtualDiscSize - discOffset)
        return false;

    uint8_t *dst = static_cast<uint8_t *>(destination);
    uint64_t cursor = discOffset;
    size_t remaining = size;

    // Binary search for the first region whose discEnd > cursor.
    auto it = std::lower_bound(m_regions.begin(), m_regions.end(), cursor,
                               [](const Region &r, uint64_t pos) { return r.discEnd <= pos; });

    while (remaining > 0u)
    {
        if (it != m_regions.end() && it->discStart <= cursor)
        {
            // Inside an overridden region.
            const uint64_t regOff = cursor - it->discStart;
            const size_t chunk = static_cast<size_t>(std::min<uint64_t>(remaining, it->discEnd - cursor));

            if (!it->memoryBytes.empty())
            {
                std::memcpy(dst, it->memoryBytes.data() + regOff, chunk);
            }
            else
            {
                const uint64_t fileAvail = regOff < it->fileSize ? (it->fileSize - regOff) : 0u;
                const size_t fileChunk = static_cast<size_t>(std::min<uint64_t>(chunk, fileAvail));
                if (fileChunk > 0u)
                {
                    if (!readHostFileSpan(it->hostPath, regOff, dst, fileChunk))
                        return false;
                }
                if (fileChunk < chunk)
                {
                    std::memset(dst + fileChunk, 0, chunk - fileChunk);
                }
            }

            dst += chunk;
            cursor += chunk;
            remaining -= chunk;
            if (cursor >= it->discEnd)
                ++it;
        }
        else
        {
            // Gap before next region (or after all regions): read from raw ISO (or zero-pad if past raw ISO).
            const uint64_t gapEnd = (it != m_regions.end()) ? it->discStart : m_virtualDiscSize;
            const size_t chunk = static_cast<size_t>(std::min<uint64_t>(remaining, gapEnd - cursor));

            const uint64_t rawAvail = cursor < m_rawDiscSize ? (m_rawDiscSize - cursor) : 0u;
            const size_t rawChunk = static_cast<size_t>(std::min<uint64_t>(chunk, rawAvail));
            if (rawChunk > 0u)
            {
                if (!rawRead(cursor, dst, rawChunk))
                    return false;
            }
            if (rawChunk < chunk)
            {
                std::memset(dst + rawChunk, 0, chunk - rawChunk);
            }

            dst += chunk;
            cursor += chunk;
            remaining -= chunk;
        }
    }

    return true;
}

bool PS2AfsOverride::archiveVirtualSize(std::string_view normalizedPs2Path, uint64_t &outSize) const
{
    const auto it = m_archiveVirtualSizes.find(std::string(normalizedPs2Path));
    if (it == m_archiveVirtualSizes.end())
        return false;
    outSize = it->second;
    return true;
}

size_t PS2AfsOverride::patchOneFnccTable(uint8_t *rdram,
                                         uint32_t ramSize,
                                         uint32_t tableAddr,
                                         uint32_t expectedEntryCount,
                                         const std::unordered_map<uint32_t, uint32_t> &overriddenSizes)
{
    if (!rdram || tableAddr + 16u > ramSize || overriddenSizes.empty())
        return 0u;

    uint8_t *base = rdram + tableAddr;
    if (std::memcmp(base, "fncc", 4u) != 0)
        return 0u;

    const uint32_t totalSize = readLe32(base + 4u);
    const uint16_t pad = readLe16(base + 8u);
    const uint16_t flags = readLe16(base + 10u);
    const uint16_t nfile = readLe16(base + 12u);
    const uint16_t nentries = readLe16(base + 14u);

    if (pad != 0u || flags != 6u || nfile != expectedEntryCount)
        return 0u;
    if (totalSize < 16u + static_cast<uint32_t>(nentries) * 9u || tableAddr + totalSize > ramSize)
        return 0u;

    size_t patched = 0u;
    uint32_t pos = 16u;
    for (uint32_t i = 0; i < nentries; ++i)
    {
        const uint8_t cnt = base[pos + 2u];
        if (cnt == 1u)
        {
            const uint16_t afsIdx = readLe16(base + pos + 3u);
            const auto it = overriddenSizes.find(afsIdx);
            if (it != overriddenSizes.end())
            {
                writeLe32(base + pos + 5u, it->second);
                ++patched;
            }
        }
        else if (cnt > 1u)
        {
            const uint8_t suffixLen = base[pos + 3u];
            const uint32_t subOff = readLe32(base + pos + 4u);
            const uint32_t stride = static_cast<uint32_t>(suffixLen) + 6u;
            if (subOff >= 16u && subOff + static_cast<uint64_t>(cnt) * stride <= totalSize)
            {
                uint32_t sp = subOff;
                for (uint32_t c = 0; c < cnt; ++c)
                {
                    const uint16_t afsIdx = readLe16(base + sp + suffixLen);
                    const auto it = overriddenSizes.find(afsIdx);
                    if (it != overriddenSizes.end())
                    {
                        writeLe32(base + sp + suffixLen + 2u, it->second);
                        ++patched;
                    }
                    sp += stride;
                }
            }
        }
        pos += 9u;
    }
    return patched;
}

size_t PS2AfsOverride::patchUrbanFnccTables(uint8_t *rdram, uint32_t ramSize) const
{
    // Urban Reign (SLUS-21209) embedded fncc size tables in EE RAM.
    constexpr uint32_t kDvd000FnccAddr = 0x00656928u;
    constexpr uint32_t kDvd001FnccAddr = 0x0065C040u;

    size_t totalPatched = 0u;
    for (const ArchiveInfo &arch : m_archives)
    {
        if (arch.overriddenSizes.empty())
            continue;
        if (arch.name == "DVD000.AFS")
        {
            totalPatched += patchOneFnccTable(rdram, ramSize, kDvd000FnccAddr, arch.entryCount, arch.overriddenSizes);
        }
        else if (arch.name == "DVD001.AFS")
        {
            totalPatched += patchOneFnccTable(rdram, ramSize, kDvd001FnccAddr, arch.entryCount, arch.overriddenSizes);
        }
    }
    return totalPatched;
}

size_t PS2AfsOverride::patchUrbanFnccEntry(uint8_t *rdram,
                                           uint32_t ramSize,
                                           uint32_t archiveId,
                                           uint32_t fileIndex,
                                           uint32_t newSize)
{
    constexpr uint32_t kDvd000FnccAddr = 0x00656928u;
    constexpr uint32_t kDvd001FnccAddr = 0x0065C040u;

    const uint32_t tableAddr = (archiveId == 0u) ? kDvd000FnccAddr : (archiveId == 1u ? kDvd001FnccAddr : 0u);
    if (!rdram || tableAddr == 0u || tableAddr + 16u > ramSize)
        return 0u;

    const uint8_t *base = rdram + tableAddr;
    if (std::memcmp(base, "fncc", 4u) != 0)
        return 0u;
    const uint16_t nfile = readLe16(base + 12u);
    if (fileIndex >= nfile)
        return 0u;

    std::unordered_map<uint32_t, uint32_t> single;
    single.emplace(fileIndex, newSize);
    return patchOneFnccTable(rdram, ramSize, tableAddr, nfile, single);
}

bool PS2AfsOverride::getEntryInfo(const PS2CdImage &image, uint32_t archiveId, uint32_t fileIndex, EntryInfo &out)
{
    out = {};
    if (!image.isOpen() || (archiveId != 0u && archiveId != 1u))
        return false;

    const char *archName = (archiveId == 0u) ? "DVD000.AFS" : "DVD001.AFS";
    PS2CdImage::Entry cdEntry{};
    if (!image.find(archName, cdEntry) || cdEntry.directory)
        return false;

    const uint64_t afsDiscBase = static_cast<uint64_t>(cdEntry.lba) * kSectorSize;
    uint8_t hdr[8]{};
    if (!image.readRaw(afsDiscBase, hdr, sizeof(hdr)) || std::memcmp(hdr, "AFS\0", 4u) != 0)
        return false;

    const uint32_t entryCount = readLe32(hdr + 4u);
    if (fileIndex >= entryCount)
        return false;

    uint8_t tocRec[8]{};
    if (!image.readRaw(afsDiscBase + 8ull + static_cast<uint64_t>(fileIndex) * 8ull, tocRec, sizeof(tocRec)))
        return false;

    out.archiveId = archiveId;
    out.fileIndex = fileIndex;
    out.originalOffset = readLe32(tocRec);
    out.originalSize = readLe32(tocRec + 4u);
    out.currentSize = out.originalSize;
    out.overridden = false;
    out.runtime = false;

    // Optional filename from AFS directory table.
    uint8_t dirRec[8]{};
    if (image.readRaw(afsDiscBase + 8ull + static_cast<uint64_t>(entryCount) * 8ull, dirRec, sizeof(dirRec)))
    {
        const uint32_t dirOff = readLe32(dirRec);
        const uint32_t dirSize = readLe32(dirRec + 4u);
        if (dirOff != 0u && static_cast<uint64_t>(fileIndex + 1u) * 48ull <= dirSize)
        {
            char nameBuf[32]{};
            if (image.readRaw(afsDiscBase + dirOff + static_cast<uint64_t>(fileIndex) * 48ull, nameBuf, sizeof(nameBuf)))
            {
                size_t len = 0u;
                while (len < sizeof(nameBuf) && nameBuf[len] != '\0')
                    ++len;
                out.name.assign(nameBuf, len);
            }
        }
    }

    if (const auto layer = image.afsOverride())
    {
        for (const MountedOverride &mo : layer->mountedOverrides())
        {
            if (mo.archiveName == archName && mo.afsIndex == fileIndex)
            {
                out.currentSize = mo.overrideSize;
                out.overridden = true;
                out.runtime = mo.runtime;
                break;
            }
        }
    }
    return true;
}

int32_t PS2AfsOverride::readEntry(const PS2CdImage &image,
                                  uint32_t archiveId,
                                  uint32_t fileIndex,
                                  uint32_t offset,
                                  void *out,
                                  uint32_t capacity)
{
    if (!image.isOpen() || (archiveId != 0u && archiveId != 1u))
        return -1;
    if (capacity > 0u && !out)
        return -1;

    const char *archName = (archiveId == 0u) ? "DVD000.AFS" : "DVD001.AFS";
    PS2CdImage::Entry cdEntry{};
    if (!image.find(archName, cdEntry) || cdEntry.directory)
        return -1;

    const uint64_t afsDiscBase = static_cast<uint64_t>(cdEntry.lba) * kSectorSize;
    uint8_t hdr[8]{};
    if (!image.read(afsDiscBase, hdr, sizeof(hdr)) || std::memcmp(hdr, "AFS\0", 4u) != 0)
        return -1;

    const uint32_t entryCount = readLe32(hdr + 4u);
    if (fileIndex >= entryCount)
        return -1;

    // Read current (potentially overridden) TOC entry via image.read().
    uint8_t tocRec[8]{};
    if (!image.read(afsDiscBase + 8ull + static_cast<uint64_t>(fileIndex) * 8ull, tocRec, sizeof(tocRec)))
        return -1;

    const uint32_t curOff = readLe32(tocRec);
    const uint32_t curSize = readLe32(tocRec + 4u);
    if (offset >= curSize)
        return 0;

    const uint32_t avail = curSize - offset;
    const uint32_t toRead = std::min(capacity, avail);
    if (toRead == 0u)
        return 0;

    if (!image.read(afsDiscBase + static_cast<uint64_t>(curOff) + offset, out, toRead))
        return -1;

    return static_cast<int32_t>(toRead);
}
