#include "../BotTestsShared.hpp"
#include "../../Bot/Facts/Throws.hpp"
#include "../../Grid.hpp"
#include "../ThrowsGameData.hpp"

// ---- Bot/Facts/Throws: what a thrown thing does in AO, from the game's own code ----

// The speeds are the game's table, both ways
TEST(BotFactsThrows, TheSpeedsOutOfTheHandAreTheGamesTableForEveryAim)
{
    for (s32 aim = 0; aim < Throws::kAims; aim++)
    {
        EXPECT_EQ(Throws::OutOfTheHand(aim).mX, kThrowVelocities[aim].mX) << aim;
        EXPECT_EQ(Throws::OutOfTheHand(aim).mY, kThrowVelocities[aim].mY) << aim;
    }
    EXPECT_EQ(Throws::Gravity(), kThrowableGravity);
    EXPECT_EQ(Throws::Countdown(), ::Grenade::kExplodeCountdown);
}

// A rock that comes down on a floor slower than 5 does not bounce: it goes on down and is gone
TEST(BotFactsThrows, ARockThatComesDownSlowlyFallsAwayThroughTheFloor)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 760, 300, 0));
    // down, from a floor: one bounce, then too slow
    const Throws::Path down = Throws::Fly(in, Throws::Kind::eRock, 3, 462, 300, false, false, 60);
    EXPECT_EQ(down.mEnd, Throws::End::eFallsAway);
    EXPECT_GE(down.mMet.size(), 1u);
}

// A grenade bursts when its fuse has run down, wherever it is by then, and comes to rest in between
TEST(BotFactsThrows, AGrenadeBurstsWhenItsFuseHasRunDown)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 760, 300, 0));
    const Throws::Path path = Throws::Fly(in, Throws::Kind::eGrenade, 2, 462, 300, false, true, 200, 90);
    EXPECT_EQ(path.mEnd, Throws::End::eBursts);
    // 90 counted (one point for the hand, one for each frame): the frame it came to rest on is not counted
    EXPECT_EQ(path.mPoints.size(), 92u);
    EXPECT_GE(path.mMet.size(), 2u);
    // a shorter fuse bursts sooner, in the air
    const Throws::Path shorter = Throws::Fly(in, Throws::Kind::eGrenade, 2, 462, 300, false, false, 200, 5);
    EXPECT_EQ(shorter.mEnd, Throws::End::eBursts);
    EXPECT_EQ(shorter.mPoints.size(), 6u);
    EXPECT_LT(shorter.mPoints.back().mY, 300);
}

// Meat stays where it comes down, on the game's grid
TEST(BotFactsThrows, MeatLandsOnTheFloorOnTheGrid)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 760, 300, 0));
    const Throws::Path path = Throws::Fly(in, Throws::Kind::eMeat, 2, 462, 300, false, true, 100);
    EXPECT_EQ(path.mEnd, Throws::End::eLands);
    // (the game puts it on the floor to a fraction under it: 299.98)
    EXPECT_GE(path.mPoints.back().mY, 299);
    EXPECT_LE(path.mPoints.back().mY, 300);
    EXPECT_EQ(SnapToXGrid_AO(FP_FromInteger(1), path.mPoints.back().mX), path.mPoints.back().mX);
    // thrown at a wall on its left it comes back off it
    in.mLines.push_back(Line(300, 140, 300, 299, 1));
    const Throws::Path wall = Throws::Fly(in, Throws::Kind::eMeat, 2, 462, 300, false, true, 100);
    EXPECT_EQ(wall.mEnd, Throws::End::eLands);
    EXPECT_GT(wall.mPoints.back().mX, 300);
}

// What a thing meets besides the map: asked after each frame, answered with a box, the body bounces off it as the game's
// OnCollision does, and the path from there is not the pure one
TEST(BotFactsThrows, AThingMetOnTheWayBouncesTheBodyOffAndIsNoted)
{
    NavInput in;
    in.mLines.push_back(Line(0, 300, 760, 300, 0));
    const Throws::Path pure = Throws::Fly(in, Throws::Kind::eRock, 2, 462, 300, false, false, 12);
    // a box across the rock's way, from beside it
    const Throws::Question ask = [](s32 frame, const Throws::Point&) -> std::optional<Throws::Meeting>
    {
        if (frame == 3)
        {
            return Throws::Meeting{77, {520, 140, 530, 300}};
        }
        return std::nullopt;
    };
    const Throws::Path met = Throws::Fly(in, Throws::Kind::eRock, 2, 462, 300, false, false, 12, Throws::Countdown(), &ask);
    ASSERT_EQ(met.mHit.size(), 1u);
    ASSERT_GT(met.mPoints.size(), 8u);
    ASSERT_GT(pure.mPoints.size(), 8u);
    EXPECT_EQ(met.mHit[0].mId, 77);
    EXPECT_EQ(met.mHit[0].mFrame, 3);
    // before the meeting the same, after it it goes back
    EXPECT_EQ(met.mPoints[2].mX, pure.mPoints[2].mX);
    EXPECT_LT(met.mPoints[8].mX, pure.mPoints[8].mX);
    // asked of a grenade it bounces off the same way
    const Throws::Path grenade = Throws::Fly(in, Throws::Kind::eGrenade, 2, 462, 300, false, false, 12, 90, &ask);
    ASSERT_EQ(grenade.mHit.size(), 1u);
    EXPECT_EQ(grenade.mHit[0].mId, 77);
}

// Every kind, every aim, both ways, as the real game threw it (tests/ThrowsGameData.hpp: frame by frame x and y of what
// automation's record_frames wrote of each flight), against Throws::Fly over the same lines
TEST(BotFactsThrows, EveryFlightIsTheOneTheGameRecorded)
{
    NavInput in;
    for (const ThrowsGameLine& line : kThrowsGameLines)
    {
        in.mLines.push_back(Line(line.mX1, line.mY1, line.mX2, line.mY2, line.mType));
    }
    for (const ThrowsGameFlight& flight : kThrowsGameFlights)
    {
        const Throws::Kind kind = flight.mKind == 0 ? Throws::Kind::eRock : flight.mKind == 1 ? Throws::Kind::eGrenade : Throws::Kind::eMeat;
        const Throws::Path path = Throws::Fly(in, kind, flight.mAim, 1464, 313, false, flight.mLeft, flight.mCount - 1);
        s32 compared = 0;
        for (std::size_t i = 0; i < path.mPoints.size() && static_cast<s32>(i) < flight.mCount; i++)
        {
            const f64 gameX = flight.mXY[i * 2] / 10000.0;
            const f64 gameY = flight.mXY[i * 2 + 1] / 10000.0;
            if (std::abs(path.mExact[i].mX - gameX) > 0.001 || std::abs(path.mExact[i].mY - gameY) > 0.001)
            {
                ADD_FAILURE() << flight.mName << " frame " << i << ": game " << gameX << "," << gameY << " bot " << path.mExact[i].mX << "," << path.mExact[i].mY;
                break;
            }
            compared++;
        }
        // (a rock that falls on through a floor, a grenade that bursts, meat that lands: the flight is shorter than the game's rows)
        EXPECT_GT(compared, 8) << flight.mName;
    }
}

// A grenade's fuse, as the game ran it: it is counted from the frame the grenade is made (picked up), that frame and the one it
// is thrown on both counted (made on 64, thrown on 76: 13 counted), and its explosion appears on the frame the recording shows
// (154 = 64 + 90, the frame it came to rest on not counted)
TEST(BotFactsThrows, AGrenadeBurstsOnTheFrameTheGameBurstItsFuse)
{
    NavInput in;
    for (const ThrowsGameLine& line : kThrowsGameLines)
    {
        in.mLines.push_back(Line(line.mX1, line.mY1, line.mX2, line.mY2, line.mType));
    }
    s32 checked = 0;
    for (const ThrowsGameFlight& flight : kThrowsGameFlights)
    {
        if (flight.mKind != 1 || flight.mBurst < 0)
        {
            continue;
        }
        const Throws::Path path = Throws::Fly(in, Throws::Kind::eGrenade, flight.mAim, 1464, 313, false, flight.mLeft, 200, Throws::Countdown() - flight.mHeld - 1);
        EXPECT_EQ(path.mEnd, Throws::End::eBursts) << flight.mName;
        EXPECT_EQ(static_cast<s32>(path.mPoints.size()) - 1, flight.mBurst) << flight.mName;
        checked++;
    }
    EXPECT_EQ(checked, 10);
}
