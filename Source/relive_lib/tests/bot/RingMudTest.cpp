#include "TestWorld.hpp"

namespace Bot {

static constexpr u32 kFirstWord = Btn::eSpeak2;
static constexpr u32 kSecondWord = Btn::eSpeak3;

// What the ring Mudokon does: a hello makes it listen, its code said back makes it give the ring
static void TheMudokonAnswers(World& game, const AbeInput& input)
{
    World::ListenerAt& listener = game.mListeners[0];
    if (input.mBits == static_cast<u32>(Btn::eSpeak1))
    {
        listener.mWantsHello = false;
        listener.mListens = true;
        listener.mSay = {kFirstWord, kSecondWord};
    }
    else if (input.mBits == kSecondWord)
    {
        listener.mListens = false;
        game.mEntities[0].mInputs[0] = 1;
        game.mRing = true;
    }
}

struct Scene
{
    s32 mAbeAt = 300;
    bool mAnswers = true;
    bool mWantsHello = true;
    bool mGone = false;
};

static void Set(TestWorld& world, const Scene& scene)
{
    Entity mud = MakeEntity(EntityKind::eRingMud, 4001, 340, 76, 400, 104);
    world.Floor(0, 800).Abe(scene.mAbeAt).Add(mud);
    World::ListenerAt listener;
    listener.mX = mud.CentreX();
    listener.mY = mud.mY2;
    listener.mWantsHello = scene.mWantsHello;
    world.Game().mListeners.push_back(listener);
    world.Game().mEntities[0].mGone = scene.mGone;
    if (scene.mAnswers)
    {
        world.WhenPlayed(TheMudokonAnswers);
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

// Plays the action in the scene (recorded from the old task, which played the same)
static std::string PlayedIn(const Scene& scene)
{
    TestWorld world;
    Set(world, scene);
    const std::unique_ptr<Action> action = MakeRingMud(4001, world.CellNear(300));
    world.Play(*action);
    return Played(world);
}

// kind:x:bits:frames:gait: a face to the left, a hello (Wait 3, eSpeak1 = 1024), then the two words of its code
static const char kFaceHelloAndCode[] = "2:0:0:0:0L 0:0:1024:3:0 0:0:2048:3:0 0:0:4096:3:0 ";

TEST(RingMud, FacesItSaysHelloAndThenItsCode)
{
    EXPECT_EQ(PlayedIn({}), kFaceHelloAndCode);
}

TEST(RingMud, DISABLED_WalksToItsCellFirst)
{
    Scene scene;
    scene.mAbeAt = 12;
    EXPECT_EQ(PlayedIn(scene), std::string("1:312:0:0:1 ") + kFaceHelloAndCode);
}

TEST(RingMud, SaysHelloFourTimesToOneThatNeverAnswers)
{
    Scene scene;
    scene.mAnswers = false;
    // (a hello, then 60 waits, three times; then the waits go on)
    EXPECT_EQ(PlayedIn(scene), "2:0:0:0:0L 0:0:1024:3:0 0:0:0:2:0*60 0:0:1024:3:0 0:0:0:2:0*60 0:0:1024:3:0 0:0:0:2:0*60 0:0:1024:3:0 0:0:0:2:0*115 ");
}

TEST(RingMud, JustWaitsForOneThatNeedsNoHello)
{
    Scene scene;
    scene.mWantsHello = false;
    scene.mAnswers = false;
    EXPECT_EQ(PlayedIn(scene), "2:0:0:0:0L 0:0:0:2:0*299 ");
}

TEST(RingMud, FailsAtOnceWithAMudokonThatIsGone)
{
    Scene scene;
    scene.mGone = true;
    EXPECT_EQ(PlayedIn(scene), "");
}

} // namespace Bot
