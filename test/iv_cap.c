#include "global.h"
#include "test/test.h"
#include "pokemon.h"

// Hack: IVs go from 0 to MAX_PER_STAT_IVS (30). The 5-bit fields can hold 31, so 31s
// written by upstream code or old data are lowered to 30.

TEST("IV cap: the maximum IV is 30")
{
    EXPECT_EQ(MAX_PER_STAT_IVS, 30);
}

TEST("IV cap: a fixed IV of 31 becomes 30")
{
    struct Pokemon mon;
    CreateMonWithIVs(&mon, SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID, 31);
    for (u32 i = 0; i < NUM_STATS; i++)
        EXPECT_EQ(GetMonData(&mon, MON_DATA_HP_IV + i), 30);
}

TEST("IV cap: writing 31 to an IV stores 30")
{
    struct Pokemon mon;
    u8 iv = 31;
    u32 packed = 31 | (31 << 5) | (31 << 10) | (31 << 15) | (31 << 20) | (31 << 25);
    CreateMon(&mon, SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(&mon, MON_DATA_SPEED_IV, &iv);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_SPEED_IV), 30);
    SetMonData(&mon, MON_DATA_IVS, &packed);
    for (u32 i = 0; i < NUM_STATS; i++)
        EXPECT_EQ(GetMonData(&mon, MON_DATA_HP_IV + i), 30);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_IVS), 30 | (30 << 5) | (30 << 10) | (30 << 15) | (30 << 20) | (30 << 25));
}

TEST("IV cap: random IVs are between 0 and 30 and can be 30")
{
    struct Pokemon mon;
    bool32 saw30 = FALSE;
    for (u32 n = 0; n < 200; n++)
    {
        CreateMonWithIVs(&mon, SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID, USE_RANDOM_IVS);
        for (u32 i = 0; i < NUM_STATS; i++)
        {
            u32 iv = GetMonData(&mon, MON_DATA_HP_IV + i);
            EXPECT_LE(iv, 30);
            if (iv == 30)
                saw30 = TRUE;
        }
    }
    EXPECT(saw30);
}
