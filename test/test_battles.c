#include "global.h"
#include "test/test.h"
#include "data.h"
#include "event_data.h"
#include "test_battles.h"
#include "constants/test_battles.h"

// Temporary: the Space Center's test battles (remove with them).

TEST("Test battles: the stand-in trainer ID fights the trainer picked")
{
    u32 opponent = 0;
    enum Species species = SPECIES_NONE;
    PARAMETRIZE { opponent = TEST_BATTLE_MUTATION;      species = SPECIES_DEOXYS_NORMAL; }
    PARAMETRIZE { opponent = TEST_BATTLE_DIRECTOR;      species = SPECIES_ILLUMISE; }
    PARAMETRIZE { opponent = TEST_BATTLE_SIDE_MOUNTING; species = SPECIES_REMORAID; }
    PARAMETRIZE { opponent = TEST_BATTLE_REEF_REFUGE;   species = SPECIES_LUVDISC; }
    PARAMETRIZE { opponent = TEST_BATTLE_ZINNIA;        species = SPECIES_WHISMUR; }
    VarSet(VAR_TEST_BATTLE_OPPONENT, opponent);
    EXPECT_EQ(GetTrainerStructFromId(TRAINER_TEST_BATTLE)->party[0].species, species);
}

TEST("Test battles: Zinnia uses her own trainer pic")
{
    VarSet(VAR_TEST_BATTLE_OPPONENT, TEST_BATTLE_ZINNIA);
    EXPECT_EQ(GetTrainerStructFromId(TRAINER_TEST_BATTLE)->trainerPic, TRAINER_PIC_ZINNIA);
}
