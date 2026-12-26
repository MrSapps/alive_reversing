#include <gtest/gtest.h>
#include <vector>
#include "../DrillMotion.hpp"

static DrillMotion::Params Down(s32 distance)
{
    DrillMotion::Params p;
    p.mDirection = DrillMotion::Direction::eDown;
    p.mLeft = 100;
    p.mRight = 124;
    p.mBottom = 300;
    p.mDistance = distance;
    p.mOnSpeed = 4;
    p.mOffSpeed = 0;
    p.mOnMinPause = 10;
    p.mOnMaxPause = 10;
    return p;
}

// Runs a drill for `frames` frames (the pause is always its minimum), returning the frame each stroke started and ended on
struct Strokes final
{
    std::vector<s32> mStarts;
    std::vector<s32> mTurns;
    std::vector<s32> mParks;
};

static Strokes Simulate(DrillMotion& drill, s32 frames, bool switchOn = false)
{
    Strokes run;
    for (s32 frame = 1; frame <= frames; frame++)
    {
        const DrillMotion::Events e = drill.Step(frame, switchOn);
        if (e.mStartedStroke)
        {
            run.mStarts.push_back(frame);
        }
        if (e.mTurned)
        {
            run.mTurns.push_back(frame);
        }
        if (e.mParked)
        {
            run.mParks.push_back(frame);
            drill.SetOffTimer(frame + e.mPauseMin);
        }
    }
    return run;
}

TEST(DrillMotion, AFreeRunningDrillStartsAtItsFarEndAndRepeatsWithAPeriodOfItsStrokesAndPause)
{
    DrillMotion drill(Down(40), false);
    // Starts out at the distance (it is at the bottom of its stroke when the offset is the distance: drawn at the top)
    EXPECT_EQ(drill.OffsetRaw(), 40 << 16);
    EXPECT_EQ(drill.PosYRaw(), (300 << 16) - (40 << 16));
    const Strokes run = Simulate(drill, 300);
    ASSERT_GE(run.mStarts.size(), 3u);
    // 40 units at 4 a frame: 10 frames out, 10 back, a pause of 10 (the start is on the first frame later than the timer: 11 frames after it parked)
    EXPECT_EQ(run.mStarts[0], 1);
    EXPECT_EQ(run.mTurns[0] - run.mStarts[0], 10);
    EXPECT_EQ(run.mParks[0] - run.mTurns[0], 10);
    EXPECT_EQ(run.mStarts[1] - run.mParks[0], 11);
    EXPECT_EQ(run.mStarts[1] - run.mStarts[0], run.mStarts[2] - run.mStarts[1]);
}

TEST(DrillMotion, ADrillOnASwitchWaitsForItAndOnlyMovesWhileItIsInTheRightState)
{
    DrillMotion::Params p = Down(40);
    p.mUseSwitch = true;
    p.mStartOff = true;
    DrillMotion drill(p, false);
    // Starts off: a stroke starts when the switch is ON, none while it is off
    EXPECT_TRUE(Simulate(drill, 200, false).mStarts.empty());
    EXPECT_FALSE(drill.WillStart(false));
    EXPECT_TRUE(drill.WillStart(true));
    DrillMotion on(p, false);
    EXPECT_FALSE(Simulate(on, 200, true).mStarts.empty());
}

TEST(DrillMotion, ADrillThatTogglesItsOwnSwitchSaysSoWhenItParks)
{
    DrillMotion::Params p = Down(8);
    p.mUseSwitch = true;
    p.mToggle = true;
    p.mStartOff = true;
    DrillMotion drill(p, false);
    bool set = false;
    for (s32 frame = 1; frame < 40 && !set; frame++)
    {
        const DrillMotion::Events e = drill.Step(frame, true);
        if (e.mParked)
        {
            set = e.mSetSwitch;
            EXPECT_FALSE(e.mSwitchValue); // it was off at the start: it goes back to off
            drill.SetOffTimer(frame);
        }
    }
    EXPECT_TRUE(set);
}

TEST(DrillMotion, SpeedsAre16Point16AndTheOriginalsHackForTwoTenthsIsKept)
{
    EXPECT_EQ(DrillMotion::SpeedRaw(4), 4 << 16);
    EXPECT_EQ(DrillMotion::SpeedRaw(250), 13107);
}

TEST(DrillMotion, AHorizontalDrillMovesAlongXFromItsEdge)
{
    DrillMotion::Params p;
    p.mDirection = DrillMotion::Direction::eLeft;
    p.mLeft = 0;
    p.mRight = 200;
    p.mBottom = 50;
    p.mDistance = 200;
    p.mOnSpeed = 2;
    DrillMotion drill(p, false);
    // Left: the edge is 12 in from the right, and it is drawn that far back
    EXPECT_EQ(drill.PosXRaw(), (188 << 16) - (200 << 16));
    EXPECT_EQ(drill.PosYRaw(), 50 << 16);
}

// One saved in a stroke at the off speed and made anew goes on as the first does: at that speed, with the off pause after it
TEST(DrillMotion, ARestoredDrillGoesOnInItsStrokeAtTheOffSpeed)
{
    DrillMotion::Params params = Down(40);
    params.mUseSwitch = true;
    params.mOnSpeed = 5;
    params.mOffSpeed = 1;
    params.mOffMinPause = 30;
    params.mOffMaxPause = 30;
    DrillMotion drill(params, true);
    s32 frame = 1;
    for (; frame <= 4; frame++)
    {
        drill.Step(frame, true); // (on is with the switch off)
    }
    ASSERT_TRUE(drill.Moving());
    ASSERT_TRUE(drill.OnOffSpeed());
    DrillMotion again(params, true);
    again.Restore(drill.GetState(), drill.OffTimer(), drill.OffsetRaw());
    again.RestoreStroke(drill.CurrentSpeedRaw(), drill.OnOffSpeed());
    for (; frame <= 200; frame++)
    {
        const DrillMotion::Events was = drill.Step(frame, true);
        const DrillMotion::Events is = again.Step(frame, true);
        ASSERT_EQ(was.mParked, is.mParked) << "frame " << frame;
        ASSERT_EQ(was.mPauseMin, is.mPauseMin) << "frame " << frame;
        if (was.mParked)
        {
            drill.SetOffTimer(frame + was.mPauseMin);
            again.SetOffTimer(frame + is.mPauseMin);
        }
        ASSERT_EQ(drill.OffsetRaw(), again.OffsetRaw()) << "frame " << frame;
    }
}
