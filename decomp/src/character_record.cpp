// ao_character.cpp / ao_lock.cpp area: character records.
//
// Original (SLUS_212.09), sub_0027C8D0, 32 bytes, 29 callers (character select, fight setup sub_0027C950,
// fight motion loader sub_002A13D8 ...):
//   27c8d0  sll   $v0, $a0, 2        ; id * 4
//   27c8d4  addu  $v0, $v0, $a0      ; id * 5
//   27c8d8  sll   $v0, $v0, 5        ; id * 0xA0
//   27c8dc  lui   $at, 0x62
//   27c8e0  addiu $at, $at, -0x22B0  ; 0x61DD50
//   27c8e4  jr    $ra
//   27c8e8  addu  $v0, $at, $v0      ; (delay slot) v0 = 0x61DD50 + id * 0xA0
//
// Original sub_0027C8B8, 16 bytes (notes: stats getter, record+0x6C + 2*k):
//   27c8b8  sll   $a1, $a1, 1
//   27c8bc  addu  $a1, $a1, $a0
//   27c8c0  jr    $ra
//   27c8c4  lhu   $v0, 0x6C($a1)     ; (delay slot) v0 = u16 [record + 0x6C + 2*k]
#include "decomp/decomp_overrides.h"

#include <vector>

namespace
{
    constexpr uint32_t kCharacterRecords = 0x0061DD50u; // CharacterRecord[id], 0xA0 bytes each
    constexpr uint32_t kCharacterRecordSize = 0xA0u;

    // Clean C++ form of the data the game works with.
    struct CharacterRecord
    {
        uint16_t style;          // +0x00
        uint16_t altStyle;       // +0x02
        uint8_t rest[0xA0 - 4];
    };
    static_assert(sizeof(CharacterRecord) == 0xA0);

    uint32_t getCharacterRecord(uint32_t characterId)
    {
        return kCharacterRecords + characterId * kCharacterRecordSize;
    }

    // sub_0027C8D0: CharacterRecord *GetCharacterRecord(int id)
    void decomp_GetCharacterRecord(uint8_t *, R5900Context *ctx, PS2Runtime *)
    {
        decomp::ret(ctx, getCharacterRecord(decomp::arg(ctx, 0)));
        decomp::returnToCaller(ctx);
    }

    // sub_0027C8B8: u16 GetCharacterStat(CharacterRecord *record, int statIndex)
    void decomp_GetCharacterStat(uint8_t *rdram, R5900Context *ctx, PS2Runtime *)
    {
        const uint32_t record = decomp::arg(ctx, 0);
        const uint32_t index = decomp::arg(ctx, 1);
        decomp::ret(ctx, decomp::guestRead16(rdram, record + 0x6Cu + index * 2u));
        decomp::returnToCaller(ctx);
    }
}

namespace decomp
{
    struct Override
    {
        uint32_t address;
        const char *name;
        GuestFn fn;
        const char *envSwitch;
        GuestFn vanilla = nullptr;
        bool checkMemory = false;
    };

    void characterRecordOverrides(std::vector<Override> &out)
    {
        out.push_back({0x0027C8D0u, "GetCharacterRecord", &decomp_GetCharacterRecord, "URBAN_DECOMP_GET_CHAR_RECORD"});
        out.push_back({0x0027C8B8u, "GetCharacterStat", &decomp_GetCharacterStat, "URBAN_DECOMP_GET_CHAR_STAT"});
    }
}
