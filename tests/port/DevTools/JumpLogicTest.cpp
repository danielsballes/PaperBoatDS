#include "port/DevTools/JumpLogic.h"

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

using namespace Paperboat::Jump;

namespace {

// A small made-up catalog in the shape of the game's tables.
Catalog MakeCatalog() {
    Catalog catalog;
    catalog.areas = {
        { "kmr", { { "kmr_00", 3 }, { "kmr_20", 2 } } },
        { "kkj", { { "kkj_13", 4 } } },
        { "tst", { { "tst_01", 0 } } },
    };
    catalog.battleAreas = {
        { "kmr_1", { "Goomba", "Goomba x2" }, { "kmr_02", "kmr_03" } },
        { "kpa2", { "Hallway Bowser", "Intro Bowser" }, { "kkj_13" } },
    };
    return catalog;
}

Target MapTarget(int32_t area, int32_t map, int32_t entry) {
    Target target;
    target.kind = Kind::Map;
    target.area = area;
    target.map = map;
    target.entry = entry;
    return target;
}

Target BattleTarget(int32_t battleArea, int32_t formation, int32_t stage) {
    Target target;
    target.kind = Kind::Battle;
    target.battleArea = battleArea;
    target.formation = formation;
    target.stage = stage;
    return target;
}

GameState World(int32_t encounterState = kEncounterNeutral) {
    return { GameMode::kWorld, encounterState, 0 };
}

} // namespace

// --- CheckTarget ------------------------------------------------------------

TEST(JumpCheckTarget, AcceptsEveryEntranceOfAMap) {
    const Catalog catalog = MakeCatalog();
    EXPECT_EQ(CheckTarget(MapTarget(0, 0, 0), catalog), TargetError::None);
    EXPECT_EQ(CheckTarget(MapTarget(0, 0, 2), catalog), TargetError::None);
    EXPECT_EQ(CheckTarget(MapTarget(1, 0, 3), catalog), TargetError::None);
}

TEST(JumpCheckTarget, RejectsAreasMapsAndEntrancesOutOfRange) {
    const Catalog catalog = MakeCatalog();
    EXPECT_EQ(CheckTarget(MapTarget(-1, 0, 0), catalog), TargetError::BadArea);
    EXPECT_EQ(CheckTarget(MapTarget(3, 0, 0), catalog), TargetError::BadArea);
    EXPECT_EQ(CheckTarget(MapTarget(0, -1, 0), catalog), TargetError::BadMap);
    EXPECT_EQ(CheckTarget(MapTarget(0, 2, 0), catalog), TargetError::BadMap);
    EXPECT_EQ(CheckTarget(MapTarget(0, 0, -1), catalog), TargetError::BadEntry);
    EXPECT_EQ(CheckTarget(MapTarget(0, 0, 3), catalog), TargetError::BadEntry);
}

TEST(JumpCheckTarget, RejectsAMapWithoutEntrances) {
    const Catalog catalog = MakeCatalog();
    EXPECT_EQ(CheckTarget(MapTarget(2, 0, 0), catalog), TargetError::BadEntry);
}

TEST(JumpCheckTarget, StoryProgressMustFitASignedByte) {
    const Catalog catalog = MakeCatalog();
    Target target = MapTarget(1, 0, 0);
    target.storyProgress = kMinStoryProgress;
    EXPECT_EQ(CheckTarget(target, catalog), TargetError::None);
    target.storyProgress = kMaxStoryProgress;
    EXPECT_EQ(CheckTarget(target, catalog), TargetError::None);
    target.storyProgress = kMinStoryProgress - 1;
    EXPECT_EQ(CheckTarget(target, catalog), TargetError::BadStoryProgress);
    target.storyProgress = kMaxStoryProgress + 1;
    EXPECT_EQ(CheckTarget(target, catalog), TargetError::BadStoryProgress);
}

TEST(JumpCheckTarget, AcceptsBattlesWithTheirOwnStageOrAListedOne) {
    const Catalog catalog = MakeCatalog();
    EXPECT_EQ(CheckTarget(BattleTarget(1, 1, -1), catalog), TargetError::None);
    EXPECT_EQ(CheckTarget(BattleTarget(0, 0, 1), catalog), TargetError::None);
}

TEST(JumpCheckTarget, RejectsBattlesOutOfRange) {
    const Catalog catalog = MakeCatalog();
    EXPECT_EQ(CheckTarget(BattleTarget(-1, 0, -1), catalog), TargetError::BadBattleArea);
    EXPECT_EQ(CheckTarget(BattleTarget(2, 0, -1), catalog), TargetError::BadBattleArea);
    EXPECT_EQ(CheckTarget(BattleTarget(0, -1, -1), catalog), TargetError::BadFormation);
    EXPECT_EQ(CheckTarget(BattleTarget(0, 2, -1), catalog), TargetError::BadFormation);
    EXPECT_EQ(CheckTarget(BattleTarget(0, 0, 2), catalog), TargetError::BadStage);
    EXPECT_EQ(CheckTarget(BattleTarget(0, 0, -2), catalog), TargetError::BadStage);
}

TEST(JumpCheckTarget, RejectsFormationsThatDoNotFitTheBattleId) {
    Catalog catalog = MakeCatalog();
    catalog.battleAreas[0].formations.resize(300, "Goomba");
    EXPECT_EQ(CheckTarget(BattleTarget(0, 255, -1), catalog), TargetError::None);
    EXPECT_EQ(CheckTarget(BattleTarget(0, 256, -1), catalog), TargetError::BadFormation);
}

TEST(JumpCheckTarget, EveryErrorHasADescription) {
    EXPECT_STREQ(DescribeTargetError(TargetError::None), "");
    for (TargetError error :
         { TargetError::BadArea, TargetError::BadMap, TargetError::BadEntry, TargetError::BadStoryProgress,
           TargetError::BadBattleArea, TargetError::BadFormation, TargetError::BadStage })
    {
        EXPECT_STRNE(DescribeTargetError(error), "");
    }
}

TEST(JumpPackBattleId, PutsTheAreaInTheHighByte) {
    EXPECT_EQ(PackBattleId(0x23, 0x01), 0x2301);
    EXPECT_EQ(PackBattleId(0, 0), 0);
    EXPECT_EQ(PackBattleId(0x27, 0xFF), 0x27FF);
}

// --- CheckGameState ---------------------------------------------------------

TEST(JumpCheckGameState, AllowsTheIdleOverworld) {
    EXPECT_EQ(CheckGameState(World()), Blocker::None);
}

TEST(JumpCheckGameState, NeedsALoadedFile) {
    for (int32_t mode : { GameMode::kStartup, GameMode::kLogos, GameMode::kTitleScreen, GameMode::kEnterDemoWorld,
                          GameMode::kFileSelect, GameMode::kEndFileSelect, GameMode::kIntro, GameMode::kDemo })
    {
        EXPECT_EQ(CheckGameState({ mode, kEncounterNeutral, 0 }), Blocker::NoFileLoaded) << "mode " << mode;
    }
}

TEST(JumpCheckGameState, RefusesTheDemoReelEvenInTheOverworld) {
    EXPECT_EQ(CheckGameState({ GameMode::kWorld, kEncounterNeutral, 1 }), Blocker::NoFileLoaded);
}

TEST(JumpCheckGameState, NeedsTheOverworld) {
    for (int32_t mode : { GameMode::kEnterWorld, GameMode::kChangeMap, GameMode::kGameOver, GameMode::kBattle,
                          GameMode::kEndBattle, GameMode::kPause, GameMode::kUnpause })
    {
        EXPECT_EQ(CheckGameState({ mode, kEncounterNeutral, 0 }), Blocker::NotInWorld) << "mode " << mode;
    }
}

TEST(JumpCheckGameState, WaitsForEncountersAndConversations) {
    for (int32_t encounterState : { 0, 1, 3, 4, 5 }) {
        EXPECT_EQ(CheckGameState(World(encounterState)), Blocker::Busy) << "encounter state " << encounterState;
    }
}

TEST(JumpCheckGameState, EveryBlockerHasADescription) {
    EXPECT_STREQ(DescribeBlocker(Blocker::None), "");
    for (Blocker blocker : { Blocker::NoFileLoaded, Blocker::NotInWorld, Blocker::Busy }) {
        EXPECT_STRNE(DescribeBlocker(blocker), "");
    }
}

// --- FormationLabel ---------------------------------------------------------

TEST(JumpFormationLabel, CountsRepeatedActorsInFormationOrder) {
    EXPECT_EQ(FormationLabel({ "Intro Bowser" }), "Intro Bowser");
    EXPECT_EQ(FormationLabel({ "Goomba", "Goomba" }), "Goomba x2");
    EXPECT_EQ(FormationLabel({ "Goomba", "Paragoomba", "Goomba" }), "Goomba x2, Paragoomba");
    EXPECT_EQ(FormationLabel({ "Koopa Troopa", "Goomba", "Goomba", "Goomba" }), "Koopa Troopa, Goomba x3");
}

TEST(JumpFormationLabel, NamesUnknownActorsAndEmptyFormations) {
    EXPECT_EQ(FormationLabel({ "", "Goomba", "" }), "? x2, Goomba");
    EXPECT_EQ(FormationLabel({}), "(empty)");
}

// --- DescribeTarget ---------------------------------------------------------

TEST(JumpDescribeTarget, NamesMapsAndBattles) {
    const Catalog catalog = MakeCatalog();
    Target map = MapTarget(1, 0, 0);
    EXPECT_EQ(DescribeTarget(map, catalog), "kkj_13 entry 0");
    map.storyProgress = -128;
    EXPECT_EQ(DescribeTarget(map, catalog), "kkj_13 entry 0, story -128");
    EXPECT_EQ(DescribeTarget(BattleTarget(1, 1, -1), catalog), "kpa2 #1 Intro Bowser");
    EXPECT_EQ(DescribeTarget(BattleTarget(1, 1, 0), catalog), "kpa2 #1 Intro Bowser, stage kkj_13");
}

TEST(JumpDescribeTarget, InvalidTargetsShowAsAQuestionMark) {
    const Catalog catalog = MakeCatalog();
    EXPECT_EQ(DescribeTarget(MapTarget(9, 0, 0), catalog), "?");
    EXPECT_EQ(DescribeTarget(BattleTarget(0, 7, -1), catalog), "?");
}

// --- FormatTarget / ParseTarget ---------------------------------------------

TEST(JumpFormatTarget, WritesNamesNotIndexes) {
    const Catalog catalog = MakeCatalog();
    Target map = MapTarget(1, 0, 3);
    EXPECT_EQ(FormatTarget(map, catalog), "map kkj_13 3");
    map.storyProgress = -128;
    EXPECT_EQ(FormatTarget(map, catalog), "map kkj_13 3 story -128");
    EXPECT_EQ(FormatTarget(BattleTarget(1, 1, -1), catalog), "battle kpa2 1 -1");
    EXPECT_EQ(FormatTarget(BattleTarget(0, 0, 1), catalog), "battle kmr_1 0 1");
}

TEST(JumpFormatTarget, InvalidTargetsFormatAsEmpty) {
    const Catalog catalog = MakeCatalog();
    EXPECT_EQ(FormatTarget(MapTarget(0, 0, 9), catalog), "");
    EXPECT_EQ(FormatTarget(BattleTarget(5, 0, -1), catalog), "");
}

TEST(JumpParseTarget, RoundTripsWhatFormatWrites) {
    const Catalog catalog = MakeCatalog();
    Target withStory = MapTarget(0, 1, 1);
    withStory.storyProgress = 96;
    for (const Target& target :
         { MapTarget(0, 0, 2), MapTarget(1, 0, 3), withStory, BattleTarget(1, 1, -1), BattleTarget(0, 1, 1) })
    {
        const std::string text = FormatTarget(target, catalog);
        const std::optional<Target> parsed = ParseTarget(text, catalog);
        ASSERT_TRUE(parsed.has_value()) << text;
        EXPECT_EQ(*parsed, target) << text;
    }
}

TEST(JumpParseTarget, FindsTheAreaFromTheMapName) {
    const Catalog catalog = MakeCatalog();
    const std::optional<Target> parsed = ParseTarget("map kmr_20 1", catalog);
    ASSERT_TRUE(parsed.has_value());
    EXPECT_EQ(parsed->area, 0);
    EXPECT_EQ(parsed->map, 1);
    EXPECT_EQ(parsed->entry, 1);
    EXPECT_FALSE(parsed->storyProgress.has_value());
}

TEST(JumpParseTarget, ToleratesExtraSpacesAndAMissingStage) {
    const Catalog catalog = MakeCatalog();
    EXPECT_EQ(ParseTarget("  map   kkj_13  2 ", catalog), MapTarget(1, 0, 2));
    EXPECT_EQ(ParseTarget("battle kpa2 1", catalog), BattleTarget(1, 1, -1));
}

TEST(JumpParseTarget, RejectsAnythingElse) {
    const Catalog catalog = MakeCatalog();
    for (const char* text : { "",
                              "   ",
                              "warp kkj_13 0",
                              "map",
                              "map kkj_13",
                              "map nowhere 0",
                              "map kkj_13 4",
                              "map kkj_13 x",
                              "map kkj_13 0x1",
                              "map kkj_13 0 story",
                              "map kkj_13 0 story 200",
                              "map kkj_13 0 tale 5",
                              "map kkj_13 0 story 5 extra",
                              "battle",
                              "battle kpa2",
                              "battle nowhere 0",
                              "battle kpa2 2",
                              "battle kpa2 1 1",
                              "battle kpa2 1 -1 extra",
                              "battle kpa2 1.5",
                              "map tst_01 0" })
    {
        EXPECT_FALSE(ParseTarget(text, catalog).has_value()) << '"' << text << '"';
    }
}

// --- Channel ----------------------------------------------------------------

TEST(JumpChannel, StartsEmpty) {
    Channel channel;
    EXPECT_FALSE(channel.HasPending());
    EXPECT_FALSE(channel.Take().has_value());
    EXPECT_EQ(channel.LastReport().ticket, 0u);
}

TEST(JumpChannel, HandsOverOneJobWithANonZeroTicket) {
    Channel channel;
    const uint32_t ticket = channel.Post(MapTarget(1, 0, 0));
    EXPECT_NE(ticket, 0u);
    EXPECT_TRUE(channel.HasPending());

    const std::optional<Job> job = channel.Take();
    ASSERT_TRUE(job.has_value());
    EXPECT_EQ(job->ticket, ticket);
    EXPECT_EQ(job->target, MapTarget(1, 0, 0));
    EXPECT_FALSE(channel.HasPending());
    EXPECT_FALSE(channel.Take().has_value());
}

TEST(JumpChannel, ANewerPostReplacesAnUntakenOne) {
    Channel channel;
    const uint32_t first = channel.Post(MapTarget(0, 0, 0));
    const uint32_t second = channel.Post(BattleTarget(1, 1, -1));
    EXPECT_NE(first, second);

    const std::optional<Job> job = channel.Take();
    ASSERT_TRUE(job.has_value());
    EXPECT_EQ(job->ticket, second);
    EXPECT_EQ(job->target, BattleTarget(1, 1, -1));
}

TEST(JumpChannel, KeepsTheLastReport) {
    Channel channel;
    const uint32_t ticket = channel.Post(MapTarget(0, 0, 0));
    ASSERT_TRUE(channel.Take().has_value());
    channel.Finish(ticket, false, "Can't jump now");

    const Report report = channel.LastReport();
    EXPECT_EQ(report.ticket, ticket);
    EXPECT_FALSE(report.started);
    EXPECT_EQ(report.message, "Can't jump now");
}

TEST(JumpChannel, PostsFromAnotherThreadArriveIntact) {
    Channel channel;
    constexpr uint32_t kPosts = 2000;
    std::atomic<bool> done { false };

    std::thread poster([&] {
        for (uint32_t i = 0; i < kPosts; i++) {
            channel.Post(MapTarget(0, 0, static_cast<int32_t>(i % 3)));
        }
        done = true;
    });

    uint32_t lastTicket = 0;
    while (true) {
        const bool finished = done.load();
        if (const std::optional<Job> job = channel.Take()) {
            EXPECT_GT(job->ticket, lastTicket);
            EXPECT_EQ(job->target.entry, static_cast<int32_t>((job->ticket - 1) % 3));
            lastTicket = job->ticket;
        } else if (finished) {
            break;
        }
    }
    poster.join();
    EXPECT_EQ(lastTicket, kPosts);
}
