#include "global.h"
#include "test/battle.h"
#include "mp.h"
#include "opponent_exp.h"
#include "battle_setup.h"
#include "roamer.h"
#include "wild_encounter.h"

// Hack: opposing Pokémon gain EXP during the battle, and start part of the way to their next level
// (src/opponent_exp.c).
// AI tests, as the other Trainer battle tests are link battles, which give no EXP.

#define OPPONENT_MON (&gParties[B_TRAINER_OPPONENT_A][0])
#define START_EXP(species, level) (gExperienceTables[gSpeciesInfo[species].growthRate][level])

AI_SINGLE_BATTLE_TEST("Opponent EXP: a Trainer's Pokémon gains EXP when it knocks out the player's")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Level(20); HP(1); }
        PLAYER(SPECIES_WOBBUFFET) { Level(20); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(50); Moves(MOVE_SCRATCH); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); EXPECT_MOVE(opponent, MOVE_SCRATCH); SEND_OUT(player, 1); }
    } SCENE {
        MESSAGE("Wobbuffet fainted!");
        NOT MESSAGE("The opposing Wobbuffet grew to Lv. 51!{WAIT_SE}\p");
    } THEN {
        EXPECT_GT(GetMonData(OPPONENT_MON, MON_DATA_EXP), START_EXP(SPECIES_WOBBUFFET, 50));
        EXPECT_EQ(opponent->level, 50);
    }
}

AI_SINGLE_BATTLE_TEST("Opponent EXP: it grows levels on the spot, with its stats, HP and MP")
{
    GIVEN {
        ASSUME(gSpeciesInfo[SPECIES_WOBBUFFET].expYield == 142); // 142 * 30 / 5, scaled by the levels: 1977 EXP.
        PLAYER(SPECIES_WOBBUFFET) { Level(30); HP(1); }
        PLAYER(SPECIES_WOBBUFFET) { Level(30); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(10); Moves(MOVE_SCRATCH); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); EXPECT_MOVE(opponent, MOVE_SCRATCH); SEND_OUT(player, 1); }
    } SCENE {
        MESSAGE("Wobbuffet fainted!");
        MESSAGE("The opposing Wobbuffet grew to Lv. 14!{WAIT_SE}\p");
    } THEN {
        u32 level = GetMonData(OPPONENT_MON, MON_DATA_LEVEL);
        EXPECT_GT(level, 10);
        EXPECT_EQ(level, GetLevelFromMonExp(OPPONENT_MON));
        EXPECT_EQ(opponent->level, level);
        EXPECT_EQ(opponent->attack, GetMonData(OPPONENT_MON, MON_DATA_ATK));
        EXPECT_EQ(opponent->speed, GetMonData(OPPONENT_MON, MON_DATA_SPEED));
        EXPECT_EQ(opponent->maxHP, GetMonData(OPPONENT_MON, MON_DATA_MAX_HP));
        EXPECT_EQ(opponent->hp, opponent->maxHP);
        EXPECT_EQ(opponent->maxMP, GetMonMaxMP(OPPONENT_MON));
    }
}

AI_SINGLE_BATTLE_TEST("Opponent EXP: a level-up keeps the damage it has taken")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Level(30); HP(1); }
        PLAYER(SPECIES_WOBBUFFET) { Level(30); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(10); MaxHP(60); HP(20); Moves(MOVE_SCRATCH); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); EXPECT_MOVE(opponent, MOVE_SCRATCH); SEND_OUT(player, 1); }
    } THEN {
        EXPECT_GT(opponent->level, 10);
        EXPECT_LT(opponent->hp, opponent->maxHP);
        EXPECT_EQ(opponent->hp, GetMonData(OPPONENT_MON, MON_DATA_HP));
    }
}

AI_SINGLE_BATTLE_TEST("Opponent EXP: it learns a new move only if it has an empty slot")
{
    bool32 full = FALSE;
    PARAMETRIZE { full = FALSE; }
    PARAMETRIZE { full = TRUE; }
    GIVEN {
        ASSUME(GetSpeciesLevelUpLearnset(SPECIES_MAGIKARP)[0].move == MOVE_SPLASH);
        PLAYER(SPECIES_WOBBUFFET) { Level(100); HP(1); Speed(2); }
        PLAYER(SPECIES_WOBBUFFET) { Level(100); Speed(2); }
        if (full)
            OPPONENT(SPECIES_MAGIKARP) { Level(14); Speed(1); Moves(MOVE_SCRATCH, MOVE_SCRATCH, MOVE_SCRATCH, MOVE_SCRATCH); }
        else
            OPPONENT(SPECIES_MAGIKARP) { Level(14); Speed(1); Moves(MOVE_SCRATCH); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); EXPECT_MOVE(opponent, MOVE_SCRATCH); SEND_OUT(player, 1); }
    } SCENE {
        MESSAGE("Wobbuffet fainted!");
        if (full)
            NOT MESSAGE("The opposing Magikarp learned Tackle!{WAIT_SE}\p");
        else
            MESSAGE("The opposing Magikarp learned Tackle!{WAIT_SE}\p");
    } THEN {
        EXPECT_GT(opponent->level, 15);
        EXPECT_EQ(opponent->moves[1], full ? MOVE_SCRATCH : MOVE_TACKLE);
        EXPECT_EQ(GetMonData(OPPONENT_MON, MON_DATA_MOVE2), full ? MOVE_SCRATCH : MOVE_TACKLE);
    }
}

AI_SINGLE_BATTLE_TEST("Opponent EXP: each of the player's Pokémon gives it once")
{
    u32 oneFaint = 0;
    GIVEN {
        WITH_CONFIG(B_SCALED_EXP, GEN_3);
        WITH_CONFIG(B_UNEVOLVED_EXP_MULTIPLIER, GEN_3);
        WITH_CONFIG(B_TRAINER_EXP_MULTIPLIER, GEN_8);
        PLAYER(SPECIES_WOBBUFFET) { Level(20); HP(1); }
        PLAYER(SPECIES_WOBBUFFET) { Level(20); HP(1); }
        PLAYER(SPECIES_WOBBUFFET) { Level(20); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(60); Moves(MOVE_SCRATCH); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); EXPECT_MOVE(opponent, MOVE_SCRATCH); SEND_OUT(player, 1); }
        TURN { MOVE(player, MOVE_CELEBRATE); EXPECT_MOVE(opponent, MOVE_SCRATCH); SEND_OUT(player, 2); }
        TURN { MOVE(player, MOVE_CELEBRATE); EXPECT_MOVE(opponent, MOVE_SCRATCH); }
    } THEN {
        oneFaint = gSpeciesInfo[SPECIES_WOBBUFFET].expYield * 20 / 7;
        EXPECT_EQ(GetMonData(OPPONENT_MON, MON_DATA_EXP), START_EXP(SPECIES_WOBBUFFET, 60) + 2 * oneFaint);
    }
}

AI_SINGLE_BATTLE_TEST("Opponent EXP: none at Lv. 100, or if it fainted too")
{
    u32 level = 0;
    enum Move move = MOVE_NONE;
    PARAMETRIZE { level = 100; move = MOVE_SCRATCH; }
    PARAMETRIZE { level = 50; move = MOVE_EXPLOSION; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Level(20); HP(1); }
        PLAYER(SPECIES_WOBBUFFET) { Level(20); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(level); Moves(move); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(level); Moves(move); }
    } WHEN {
        if (move == MOVE_EXPLOSION)
            TURN { MOVE(player, MOVE_CELEBRATE); EXPECT_MOVE(opponent, move); SEND_OUT(player, 1); EXPECT_SEND_OUT(opponent, 1); }
        else
            TURN { MOVE(player, MOVE_CELEBRATE); EXPECT_MOVE(opponent, move); SEND_OUT(player, 1); }
    } THEN {
        EXPECT_EQ(GetMonData(OPPONENT_MON, MON_DATA_EXP), START_EXP(SPECIES_WOBBUFFET, level));
        EXPECT_EQ(GetMonData(&gParties[B_TRAINER_OPPONENT_A][1], MON_DATA_EXP), START_EXP(SPECIES_WOBBUFFET, level));
    }
}

AI_SINGLE_BATTLE_TEST("Opponent EXP: a Pokémon that knocks out the player's and switches out gets it, not its replacement")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_U_TURN) == EFFECT_HIT_ESCAPE);
        PLAYER(SPECIES_WOBBUFFET) { Level(20); HP(1); }
        PLAYER(SPECIES_WOBBUFFET) { Level(20); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(50); Moves(MOVE_U_TURN); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(50); Moves(MOVE_U_TURN); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); EXPECT_MOVE(opponent, MOVE_U_TURN); EXPECT_SEND_OUT(opponent, 1); SEND_OUT(player, 1); }
    } THEN {
        EXPECT_GT(GetMonData(OPPONENT_MON, MON_DATA_EXP), START_EXP(SPECIES_WOBBUFFET, 50));
        EXPECT_EQ(GetMonData(&gParties[B_TRAINER_OPPONENT_A][1], MON_DATA_EXP), START_EXP(SPECIES_WOBBUFFET, 50));
    }
}

AI_DOUBLE_BATTLE_TEST("Opponent EXP: both Pokémon on the field gain it in a double battle")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Level(20); Moves(MOVE_MEMENTO, MOVE_CELEBRATE); }
        PLAYER(SPECIES_WOBBUFFET) { Level(20); Moves(MOVE_CELEBRATE); }
        PLAYER(SPECIES_WOBBUFFET) { Level(20); Moves(MOVE_CELEBRATE); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(50); Moves(MOVE_CELEBRATE); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(50); Moves(MOVE_CELEBRATE); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(50); Moves(MOVE_CELEBRATE); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_MEMENTO, target: opponentLeft); MOVE(playerRight, MOVE_CELEBRATE); SEND_OUT(playerLeft, 2); }
    } THEN {
        EXPECT_GT(GetMonData(&gParties[B_TRAINER_OPPONENT_A][0], MON_DATA_EXP), START_EXP(SPECIES_WOBBUFFET, 50));
        EXPECT_GT(GetMonData(&gParties[B_TRAINER_OPPONENT_A][1], MON_DATA_EXP), START_EXP(SPECIES_WOBBUFFET, 50));
        EXPECT_EQ(GetMonData(&gParties[B_TRAINER_OPPONENT_A][2], MON_DATA_EXP), START_EXP(SPECIES_WOBBUFFET, 50));
    }
}

AI_SINGLE_BATTLE_TEST("Opponent EXP: a fainted Pokémon gives it once, and again only after being revived")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Moves(MOVE_CELEBRATE); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); }
    } THEN {
        u32 hp = player->hp;
        EXPECT(!ShouldOpponentsGainExp(B_BATTLER_0));
        player->hp = 0;
        EXPECT(ShouldOpponentsGainExp(B_BATTLER_0));
        EXPECT(!ShouldOpponentsGainExp(B_BATTLER_0));
        player->hp = hp;
        EXPECT(!ShouldOpponentsGainExp(B_BATTLER_0));
        player->hp = 0;
        EXPECT(ShouldOpponentsGainExp(B_BATTLER_0));
        player->hp = hp;
    }
}

// The battle isn't played on after the faint, as the tests can't answer "Use next Pokémon?".
WILD_BATTLE_TEST("Opponent EXP: wild Pokémon gain it too")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Level(30); }
        PLAYER(SPECIES_WOBBUFFET) { Level(30); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(10); }
    } WHEN {
        TURN { }
    } THEN {
        u32 hp = player->hp;
        player->hp = 0;
        EXPECT(ShouldOpponentsGainExp(B_BATTLER_0));
        EXPECT(GiveExpToNextOpponent());
        EXPECT(!GiveExpToNextOpponent());
        EXPECT_GT(GetLevelFromMonExp(OPPONENT_MON), 10);
        player->hp = hp;
    }
}

static void CheckExpProgress(struct Pokemon *mon, u32 level, u32 *least, u32 *most)
{
    enum Species species = GetMonData(mon, MON_DATA_SPECIES);
    u32 exp = GetMonData(mon, MON_DATA_EXP);

    EXPECT_EQ(GetMonData(mon, MON_DATA_LEVEL), level);
    EXPECT_EQ(GetLevelFromMonExp(mon), level);
    exp = (exp - START_EXP(species, level)) * 100 / (START_EXP(species, level + 1) - START_EXP(species, level));
    *least = min(*least, exp);
    *most = max(*most, exp);
}

TEST("Opponent EXP: wild Pokémon appear anywhere between their level and the next")
{
    u32 least = 100, most = 0;

    ASSUME(B_WILD_EXP_PROGRESS_MAX == 99);
    for (u32 i = 0; i < 100; i++)
    {
        CreateWildMon(SPECIES_ZIGZAGOON, 2 + i % 60);
        CheckExpProgress(OPPONENT_MON, 2 + i % 60, &least, &most);
    }
    EXPECT_LT(least, 20);
    EXPECT_GT(most, 80);
}

TEST("Opponent EXP: Trainers' Pokémon start anywhere between their level and the next")
{
    static const struct TrainerMon party[] = 
    {
        {.species = SPECIES_WOBBUFFET, .lvl = 20, .gender = TRAINER_MON_RANDOM_GENDER},
        {.species = SPECIES_ZIGZAGOON, .lvl = 99, .gender = TRAINER_MON_RANDOM_GENDER},
        {.species = SPECIES_ZIGZAGOON, .lvl = 100, .gender = TRAINER_MON_RANDOM_GENDER},
    };
    static const struct Trainer trainer = {.trainerName = _("Test"), .party = TRAINER_PARTY(party)};
    u32 least = 100, most = 0;

    ASSUME(B_TRAINER_EXP_PROGRESS_MAX == 99);
    for (u32 i = 0; i < 50; i++)
    {
        CreateNPCTrainerPartyFromTrainer(gParties[B_TRAINER_OPPONENT_A], &trainer);
        CheckExpProgress(&gParties[B_TRAINER_OPPONENT_A][0], 20, &least, &most);
        CheckExpProgress(&gParties[B_TRAINER_OPPONENT_A][1], 99, &least, &most);
        EXPECT_EQ(GetMonData(&gParties[B_TRAINER_OPPONENT_A][2], MON_DATA_EXP), START_EXP(SPECIES_ZIGZAGOON, 100));
    }
    EXPECT_LT(least, 20);
    EXPECT_GT(most, 80);
}

TEST("Opponent EXP: the most progress can be set, down to none")
{
    struct Pokemon mon;
    u32 exp;

    for (u32 i = 0; i < 50; i++)
    {
        CreateMon(&mon, SPECIES_ZIGZAGOON, 50, Random32(), OTID_STRUCT_PLAYER_ID);
        RandomizeExpProgress(&mon, 0);
        EXPECT_EQ(GetMonData(&mon, MON_DATA_EXP), START_EXP(SPECIES_ZIGZAGOON, 50));
        RandomizeExpProgress(&mon, 25);
        exp = GetMonData(&mon, MON_DATA_EXP) - START_EXP(SPECIES_ZIGZAGOON, 50);
        EXPECT_LE(exp * 4, START_EXP(SPECIES_ZIGZAGOON, 51) - START_EXP(SPECIES_ZIGZAGOON, 50));
    }
}

TEST("Opponent EXP: a roaming Pokémon keeps the level it grew to")
{
    u32 exp = START_EXP(SPECIES_LATIOS, 42);

    ZeroPlayerPartyMons();
    DeactivateAllRoamers();
    EXPECT(TryAddRoamer(SPECIES_LATIOS, 40));
    CreateRoamerMonInstance(0);
    gEncounteredRoamerIndex = 0;
    EXPECT_EQ(GetMonData(OPPONENT_MON, MON_DATA_LEVEL), 40);
    SetMonData(OPPONENT_MON, MON_DATA_EXP, &exp);
    CalculateMonStats(OPPONENT_MON);
    UpdateRoamerHPStatus(OPPONENT_MON);
    CreateRoamerMonInstance(0);
    EXPECT_EQ(GetMonData(OPPONENT_MON, MON_DATA_LEVEL), 42);
    EXPECT_EQ(GetMonData(OPPONENT_MON, MON_DATA_HP), GetMonData(OPPONENT_MON, MON_DATA_MAX_HP));
    DeactivateAllRoamers();
}
