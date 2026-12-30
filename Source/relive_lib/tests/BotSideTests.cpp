#include <gtest/gtest.h>
#include "../Bot/World/Ae/AeSide.hpp"
#include "../Bot/World/GameSide.hpp"
#include "../Bot/World/World.hpp"
#include "../data_conversion/relive_tlvs.hpp"
#include "../GameType.hpp"
#include "../Collisions.hpp"
#include "../CollisionRaycast.hpp"
#include "../../AliveLibAE/Abe.hpp"
#include "../../AliveLibAE/Slig.hpp"
#include "../../AliveLibAO/Abe.hpp"
#include "../../AliveLibAO/Slig.hpp"

// The two sides of the reader: the same number is another motion in the other game, and each side reads it by its own game's enum.
namespace {
class SideOf final
{
public:
    explicit SideOf(GameType game) : mBefore(GetGameType())
    {
        SetGameType(game);
    }
    ~SideOf()
    {
        SetGameType(mBefore);
    }

private:
    GameType mBefore;
};
} // namespace

using Bot::GameSide;
using Bot::Move;
using Bot::Through;

TEST(BotSide, TheSideIsTheOneOfTheGameThatRuns)
{
    {
        const SideOf game(GameType::eAo);
        EXPECT_EQ(GameSide::Now().Rules().mCamW, 1024);
        EXPECT_TRUE(GameSide::Now().Rules().mMapLaps);
        EXPECT_FALSE(GameSide::Now().Rules().mThrownAtALedgeHeHangs);
    }
    const SideOf game(GameType::eAe);
    EXPECT_EQ(GameSide::Now().Rules().mCamW, 375);
    EXPECT_EQ(GameSide::Now().Rules().mCamH, 260);
    EXPECT_FALSE(GameSide::Now().Rules().mMapLaps);
    EXPECT_TRUE(GameSide::Now().Rules().mThrownAtALedgeHeHangs); // (a well's throw ends in the fall that catches a ledge by itself)
    // A lever of three cells (its object in the middle one): pulled from each end, facing it, and not from under it or facing away
    const FP grid = FP_FromInteger(25);
    EXPECT_TRUE(GameSide::Now().PullsALeverFrom(2287, 2275, 2351, grid, false));
    EXPECT_TRUE(GameSide::Now().PullsALeverFrom(2337, 2275, 2351, grid, true));
    EXPECT_FALSE(GameSide::Now().PullsALeverFrom(2287, 2275, 2351, grid, true));
    EXPECT_FALSE(GameSide::Now().PullsALeverFrom(2312, 2275, 2351, grid, false));
}

TEST(BotSide, TheSameNumberIsAnotherMotionOfAbeInTheOtherGame)
{
    // 35 is Oddysee's run and Exoddus' "dunno" (a busy motion); 33 is Exoddus' run and Oddysee's running jump in the air
    const s16 aoRun = static_cast<s16>(AO::eAbeMotions::Motion_35_RunLoop);
    const s16 aeRun = static_cast<s16>(::eAbeMotions::Motion_33_RunLoop_4508E0);
    ASSERT_NE(aoRun, aeRun);
    {
        const SideOf game(GameType::eAo);
        EXPECT_EQ(GameSide::Now().ClassifyMotion(aoRun), Move::eRun);
        EXPECT_EQ(GameSide::Now().ClassifyMotion(aeRun), Move::eAir);
    }
    const SideOf game(GameType::eAe);
    EXPECT_EQ(GameSide::Now().ClassifyMotion(aeRun), Move::eRun);
    EXPECT_EQ(GameSide::Now().ClassifyMotion(aoRun), Move::eBusy);
}

// What the reader does with a Slog asleep is each side's answer, asked by name (Things.cpp asks no game)
TEST(BotSide, SleepingSlogsAreKeptByTheirNoiseInExoddusOnly)
{
    {
        const SideOf game(GameType::eAo);
        EXPECT_FALSE(GameSide::Now().SleepingSlogsAreKeptByTheirNoise());
    }
    const SideOf game(GameType::eAe);
    EXPECT_TRUE(GameSide::Now().SleepingSlogsAreKeptByTheirNoise());
}

TEST(BotSide, EachGamesOwnMotionsAreClassedAlike)
{
    {
        const SideOf game(GameType::eAo);
        const GameSide& side = GameSide::Now();
        EXPECT_EQ(side.ClassifyMotion(static_cast<s16>(AO::eAbeMotions::Motion_19_CrouchIdle)), Move::eCrouch);
        EXPECT_EQ(side.ThroughOf(static_cast<s16>(AO::eAbeMotions::Motion_101_LeverUse)), Through::eLever);
        EXPECT_TRUE(side.ChantMotion(static_cast<s16>(AO::eAbeMotions::Motion_150_Chant)));
        EXPECT_TRUE(side.PullsUpMotion(static_cast<s16>(AO::eAbeMotions::Motion_64_LedgeAscend)));
        EXPECT_TRUE(side.LetsDownMotion(static_cast<s16>(AO::eAbeMotions::Motion_65_LedgeDescend)));
    }
    const SideOf game(GameType::eAe);
    const GameSide& side = GameSide::Now();
    EXPECT_EQ(side.ClassifyMotion(static_cast<s16>(::eAbeMotions::Motion_17_CrouchIdle_456BC0)), Move::eCrouch);
    EXPECT_EQ(side.ThroughOf(static_cast<s16>(::eAbeMotions::Motion_99_LeverUse)), Through::eLever);
    EXPECT_EQ(side.ThroughOf(static_cast<s16>(::eAbeMotions::Motion_127_TurnWheelLoop)), Through::eWheel);
    EXPECT_TRUE(side.ChantMotion(static_cast<s16>(::eAbeMotions::Motion_112_Chant)));
    EXPECT_TRUE(side.PullsUpMotion(static_cast<s16>(::eAbeMotions::Motion_65_LedgeAscend_4548E0)));
    EXPECT_TRUE(side.LetsDownMotion(static_cast<s16>(::eAbeMotions::Motion_66_LedgeDescend_454970)));
    // (Oddysee's numbers of the same two are one lower: read as Exoddus' they are another motion)
    EXPECT_FALSE(side.PullsUpMotion(static_cast<s16>(AO::eAbeMotions::Motion_64_LedgeAscend)));
}

TEST(BotSide, ASligsMotionsAreReadByItsOwnGamesEnum)
{
    {
        const SideOf game(GameType::eAo);
        EXPECT_EQ(GameSide::Now().SligSaysOf(static_cast<s16>(AO::eSligMotions::Motion_30_SpeakWhat)), Bot::SligSays::eRefuses);
        EXPECT_EQ(GameSide::Now().SligDoingOf(static_cast<s16>(AO::eSligMotions::Motion_43_ShootZ)), Bot::SligDoing::eShooting);
    }
    const SideOf game(GameType::eAe);
    EXPECT_EQ(GameSide::Now().SligSaysOf(static_cast<s16>(::eSligMotions::Motion_29_SpeakWhat)), Bot::SligSays::eRefuses);
    EXPECT_EQ(GameSide::Now().SligSaysOf(static_cast<s16>(::eSligMotions::Motion_17_GameSpeak)), Bot::SligSays::eSpeaks);
    EXPECT_EQ(GameSide::Now().SligDoingOf(static_cast<s16>(::eSligMotions::Motion_42_ShootZ)), Bot::SligDoing::eShooting);
    EXPECT_EQ(GameSide::Now().SligDoingOf(static_cast<s16>(::eSligMotions::Motion_45_PullLever)), Bot::SligDoing::eLever);
    // (30 is "what?" in Oddysee and a spoken "freeze" in Exoddus)
    EXPECT_EQ(GameSide::Now().SligSaysOf(static_cast<s16>(AO::eSligMotions::Motion_30_SpeakWhat)), Bot::SligSays::eNothing);
}

TEST(BotSide, APortalsRulesAreEachGamesOwn)
{
    {
        const SideOf game(GameType::eAo);
        EXPECT_EQ(GameSide::Now().CellsARunJumpIntoAPortal(), 3);
    }
    const SideOf game(GameType::eAe);
    EXPECT_EQ(GameSide::Now().CellsARunJumpIntoAPortal(), 2);
    EXPECT_EQ(GameSide::Now().CellsAHopIntoAPortal(), 2);
    EXPECT_TRUE(GameSide::Now().MudokonRunsIntoAPortal(FP_FromInteger(367), FP_FromInteger(9)));
    EXPECT_FALSE(GameSide::Now().MudokonRunsIntoAPortal(FP_FromInteger(368), FP_FromInteger(0)));
    EXPECT_FALSE(GameSide::Now().MudokonRunsIntoAPortal(FP_FromInteger(100), FP_FromInteger(10)));
    EXPECT_TRUE(GameSide::Now().ScaresDoves(ReliveTypes::eAbe, FP_FromInteger(74), FP_FromInteger(29), FP_FromInteger(1), FP_FromInteger(1)));
    EXPECT_FALSE(GameSide::Now().ScaresDoves(ReliveTypes::eAbe, FP_FromInteger(75), FP_FromInteger(0), FP_FromInteger(1), FP_FromInteger(1)));
    EXPECT_FALSE(GameSide::Now().ScaresDoves(ReliveTypes::eMudokon, FP_FromInteger(10), FP_FromInteger(0), FP_FromInteger(1), FP_FromInteger(1)));
}

// A trap door that opens clears its line, and who stands there without being carried is on it still: a load looks for the line the next platform would get
TEST(BotSide, TheClearedLineOfAPlatformIsTheFirstFreeOne)
{
    std::vector<PathLine> floors(2);
    Collisions lines(floors);
    PathLine* first = lines.Add_Dynamic_Collision_Line(550, 200, 600, 200, eLineTypes::eDynamicCollision_32);
    PathLine* second = lines.Add_Dynamic_Collision_Line(600, 200, 650, 200, eLineTypes::eDynamicCollision_32);
    EXPECT_NE(lines.Free_Dynamic_Collision_Line(), first);
    EXPECT_NE(lines.Free_Dynamic_Collision_Line(), second);
    first->mRect = {};
    EXPECT_EQ(lines.Free_Dynamic_Collision_Line(), first);
    EXPECT_EQ(lines.Add_Dynamic_Collision_Line(700, 200, 750, 200, eLineTypes::eBackgroundDynamicCollision_36), first);
}

// Three Sligs without trousers have dressed at one locker, where five may: three of its five things stand for one each. When one dies, whichever it was, the one that is planned with first
// is gone, and the two others go on standing for a live one (Barracks, path 7: all three stand on the door he has to leave by)
TEST(BotSide, OfTheSligsOutOfALockerTheFirstNamedIsGoneWhenOneDies)
{
    const auto named = [](s32 live) {
        std::vector<s32> out;
        for (s32 n = 0; n < 5; n++)
        {
            out.push_back(Bot::AeSide::OutOfTheLocker(n, 5, live));
        }
        return out;
    };
    EXPECT_EQ(named(0), (std::vector<s32>{-1, -1, -1, -1, -1}));
    EXPECT_EQ(named(3), (std::vector<s32>{-1, -1, 0, 1, 2}));
    EXPECT_EQ(named(2), (std::vector<s32>{-1, -1, -1, 0, 1}));
}

// A locker and three naked Sligs: three Sligs may come out of it, with ids of their own. The world keeps its things from one frame to the next: it is asked each time, and adds them once
TEST(BotSide, ALockerStandsForAsManySligsAsMayDressThere)
{
    using Bot::Entity;
    using Bot::EntityKind;
    using Bot::World;
    const relive::Path_SligGetPants locker;
    const relive::Path_CrawlingSlig naked[3];
    World world;
    const auto add = [&world](EntityKind kind, u32 id, const relive::Path_TLV& tlv) {
        Entity thing;
        thing.mKind = kind;
        thing.mId = id;
        thing.mCamera = 3;
        world.mEntities.push_back(thing);
        world.mTlvs.push_back(&tlv);
    };
    add(EntityKind::eSlig, 3015, locker);
    add(EntityKind::eNakedSlig, 3016, naked[0]);
    add(EntityKind::eNakedSlig, 3017, naked[1]);
    add(EntityKind::eNakedSlig, 3020, naked[2]);
    for (s32 frame = 0; frame < 3; frame++)
    {
        Bot::AeSide::AddThoseWhoMayDress(world);
        ASSERT_EQ(world.mEntities.size(), 6u);
        ASSERT_EQ(world.mTlvs.size(), 6u);
        EXPECT_EQ(world.mEntities[4].mId, 3021u);
        EXPECT_EQ(world.mEntities[5].mId, 3022u);
        EXPECT_EQ(world.mEntities[5].mKind, EntityKind::eSlig);
    }
}
