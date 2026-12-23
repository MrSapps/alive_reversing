#include "TestWorld.hpp"

namespace Bot {

// The chant takes the power with it
static void TheChantUsesThePowerUp(World& game, const AbeInput& input)
{
    if (input.mBits == static_cast<u32>(Btn::eChant))
    {
        game.mShrykull = false;
        game.mRing = false;
    }
}

// A bomb that goes about on his floor, nearer to him with each input
static void TheBombComesCloser(World& game, const AbeInput&)
{
    for (RockAt& bomb : game.mMovingBombs)
    {
        bomb.mX -= 8;
    }
}

// What was played, one input as kind:x:bits:frames:gait, equal ones in a row as "input*n"
static std::string Played(const TestWorld& world)
{
    std::string text;
    const std::vector<AbeInput>& moves = world.Moves();
    for (std::size_t i = 0; i < moves.size();)
    {
        std::size_t run = 1;
        const auto same = [&](const AbeInput& a, const AbeInput& b)
        { return a.mKind == b.mKind && a.mX == b.mX && a.mBits == b.mBits && a.mFrames == b.mFrames && a.mGait == b.mGait && a.mFaceLeft == b.mFaceLeft; };
        while (i + run < moves.size() && same(moves[i], moves[i + run]))
        {
            run++;
        }
        const AbeInput& m = moves[i];
        text += std::to_string(static_cast<int>(m.mKind)) + ":" + std::to_string(m.mX) + ":" + std::to_string(m.mBits) + ":" + std::to_string(m.mFrames) + ":" + std::to_string(static_cast<int>(m.mGait)) +
                (m.mFaceLeft ? "L" : "") + (run > 1 ? "*" + std::to_string(run) : "") + " ";
        i += run;
    }
    return text;
}

struct Scene
{
    s32 mAbeAt = 300;
    bool mRing = false;
    bool mPower = true;
    bool mChantUsesItUp = true;
    s32 mBombAt = -1; // a moving bomb on his floor at that x (-1: none)
    bool mBombComes = false;
};

static void Set(TestWorld& world, const Scene& scene)
{
    world.Floor(0, 800).Abe(scene.mAbeAt);
    (scene.mRing ? world.Game().mRing : world.Game().mShrykull) = scene.mPower;
    if (scene.mBombAt >= 0)
    {
        RockAt bomb;
        bomb.mX = scene.mBombAt;
        bomb.mY = 100;
        world.Game().mMovingBombs.push_back(bomb);
    }
    if (scene.mBombComes)
    {
        world.WhenPlayed(TheBombComesCloser);
    }
    else if (scene.mChantUsesItUp)
    {
        world.WhenPlayed(TheChantUsesThePowerUp);
    }
}

// Plays the action in the scene and gives what it played (recorded from the old task, which played the same)
static std::string PlayedIn(const Scene& scene, bool* ended)
{
    TestWorld world;
    Set(world, scene);
    const std::unique_ptr<Action> action = MakeChant(world.CellNear(300), scene.mRing ? Power::eRing : Power::eShrykull);
    *ended = world.Play(*action);
    return Played(world);
}

// kind:x:bits:frames:gait, a chant is Wait(20, eChant) and a wait Wait(4)
static const char kChant[] = "0:0:262144:20:0 ";
static const char kWalkedToTheCell[] = "1:312:0:0:1 ";

TEST(Chant, ChantsWhereHeStandsAlready)
{
    bool ended = false;
    EXPECT_EQ(PlayedIn({}, &ended), kChant);
    EXPECT_TRUE(ended);
}

TEST(Chant, DISABLED_WalksToTheCellFirst)
{
    bool ended = false;
    Scene scene;
    scene.mAbeAt = 12;
    EXPECT_EQ(PlayedIn(scene, &ended), std::string(kWalkedToTheCell) + kChant);
    EXPECT_TRUE(ended);
}

TEST(Chant, WaitsOutAHundredAndFiftyAsksForHimToTurnBack)
{
    bool ended = true;
    Scene scene;
    scene.mChantUsesItUp = false;
    EXPECT_EQ(PlayedIn(scene, &ended), std::string(kChant) + "0:0:0:4:0*150 ");
    EXPECT_FALSE(ended);
}

TEST(Chant, PlaysNothingWithoutThePower)
{
    bool ended = true;
    Scene scene;
    scene.mPower = false;
    EXPECT_EQ(PlayedIn(scene, &ended), "");
    EXPECT_FALSE(ended);
}

TEST(Chant, DISABLED_WithTheRingWalksAndChantsLikeThePlainChant)
{
    bool ended = false;
    Scene scene;
    scene.mRing = true;
    scene.mAbeAt = 12;
    EXPECT_EQ(PlayedIn(scene, &ended), std::string(kWalkedToTheCell) + kChant);
    EXPECT_TRUE(ended);
}

TEST(Chant, WithTheRingChantsAtOnceAtABombFarEnoughOff)
{
    bool ended = false;
    Scene scene;
    scene.mRing = true;
    scene.mBombAt = 560;
    scene.mBombComes = true;
    EXPECT_EQ(PlayedIn(scene, &ended), std::string(kChant) + "0:0:0:4:0*150 ");
}

TEST(Chant, WithTheRingChantsAtOnceAtABombThatComesNear)
{
    bool ended = false;
    Scene scene;
    scene.mRing = true;
    scene.mBombAt = 420;
    scene.mBombComes = true;
    EXPECT_EQ(PlayedIn(scene, &ended), std::string(kChant) + "0:0:0:4:0*150 ");
}

TEST(Chant, WithTheRingWaitsForABombThatStandsStillOnHisScreen)
{
    bool ended = false;
    Scene scene;
    scene.mRing = true;
    scene.mBombAt = 340;
    EXPECT_EQ(PlayedIn(scene, &ended), "0:0:0:1:0*300 ");
}

} // namespace Bot
