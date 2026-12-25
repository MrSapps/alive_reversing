#pragma once
// Shared by the BotTests*.cpp files: what more than one test builds its scene from.
#include <iostream>
#include <gtest/gtest.h>
#include <cmath>
#include "Bot/BeatWay.hpp"
#include "data_conversion/relive_tlvs.hpp"

using namespace Bot;

// ---- Goap ----

inline Goap::Action Act(const char* name, std::vector<Goap::Fact> pre, std::vector<Goap::Fact> effects, s32 cost = 1)
{
    Goap::Action a;
    a.mName = name;
    a.mPre = std::move(pre);
    a.mEffects = std::move(effects);
    a.mCost = cost;
    return a;
}




// ---- NavGraph ----

inline NavLine Line(s32 x1, s32 y1, s32 x2, s32 y2, s32 type)
{
    NavLine l;
    l.mX1 = x1;
    l.mY1 = y1;
    l.mX2 = x2;
    l.mY2 = y2;
    l.mType = type;
    return l;
}

inline NavFeature Feature(FeatureKind kind, s32 x1, s32 y1, s32 x2, s32 y2)
{
    NavFeature f;
    f.mKind = kind;
    f.mX1 = x1;
    f.mY1 = y1;
    f.mX2 = x2;
    f.mY2 = y2;
    return f;
}



// ---- Regions and the planning domain ----


inline Entity MakeEntity(EntityKind kind, u32 id, s32 x1, s32 y1, s32 x2, s32 y2)
{
    Entity e;
    e.mKind = kind;
    e.mId = id;
    e.mX1 = x1;
    e.mY1 = y1;
    e.mX2 = x2;
    e.mY2 = y2;
    return e;
}







// ---- Pilot ----

// A stand-in for Abe: walks 5 pixels a frame while a direction is held, turns in 3 frames
struct FakeAbe final
{
    AbeState mState;
    s32 mTurning = 0;

    FakeAbe()
    {
        mState.mValid = true;
        mState.mMove = Move::eIdle;
        mState.mOnGround = true;
        mState.mX = 12;
        mState.mY = 100;
    }

    void Step(u32 bits)
    {
        mState.mFrame++;
        if (mTurning > 0)
        {
            if (--mTurning == 0)
            {
                mState.mFacingLeft = !mState.mFacingLeft;
                mState.mMove = Move::eIdle;
                mState.mMotion = 0;
            }
            return;
        }
        const bool left = (bits & Btn::eLeft) != 0;
        const bool right = (bits & Btn::eRight) != 0;
        if (left || right)
        {
            if (left != mState.mFacingLeft)
            {
                mTurning = 3;
                mState.mMove = Move::eTurn;
                mState.mMotion = 2;
                return;
            }
            mState.mMove = Move::eWalk;
            mState.mMotion = 1;
            mState.mX += left ? -5 : 5;
        }
        else if (mState.mMove == Move::eWalk)
        {
            // Stops on the grid, as the game does
            const s32 off = ((mState.mX - 12) % 25 + 25) % 25;
            if (off == 0)
            {
                mState.mMove = Move::eIdle;
                mState.mMotion = 0;
            }
            else
            {
                mState.mX += mState.mFacingLeft ? -5 : 5;
            }
        }
    }
};


// A drill over a floor from x 300 to 500, parked at the left end; it goes out to the right and comes back
inline SweepAt DrillAt(s32 offsetFromRight, s32 phase)
{
    SweepAt sweep;
    sweep.mId = 9;
    sweep.mSign = -1;
    sweep.mTravel = 200 * 256;
    sweep.mOffset = offsetFromRight * 256;
    sweep.mSpeed = 3 * 256;
    sweep.mPhase = phase;
    const s32 x = 500 - offsetFromRight;
    sweep.mX1 = x - 13;
    sweep.mX2 = x + 13;
    sweep.mY1 = 70;
    sweep.mY2 = 90;
    return sweep;
}





// ---- What the Mudanchee vault's path 5 took ----












// A floor 400 wide with Paramites seen on it
inline NavInput ParamiteFloor(bool wall)
{
    NavInput in;
    in.mLines.push_back(Line(0, 100, 400, 100, 0));
    if (wall)
    {
        in.mLines.push_back(Line(125, 40, 125, 100, 1));
    }
    return in;
}














// ---- A Paramite that is played: its way, its floors, its rings ----




// ---- Wells ----



// ---- Foot switches that turn a gate over ----


// ---- AO (Rupture Farms) ----


inline const ThrowSpot::Kind kAllThrows[] = {ThrowSpot::eUp, ThrowSpot::eLob, ThrowSpot::eForward, ThrowSpot::eDown, ThrowSpot::eCrouched};



// ---- AO nav ----



// ---- AO saw ----




// ---- A fart that is flown (Feeco Depot) ----









// ---- Mudanchee Vault 5's express wells on the switch that is always on ----












// ---- A Slig that stands guard (the Slig Barracks' first path) ----


















// ---- Flying mines ----

// A mine as MovingBomb.cpp has it go: round a closed track, from a stand half a pixel a frame faster each frame
// up to its pace, on from one line to the next with what is left of the step
struct TestMine final
{
    std::vector<s32> mXs;
    std::vector<s32> mYs;
    double mPace = 6.734;
    double mSpeed = 0.0;
    double mAlong = 0.0;
    // Its box changes with its animation, which comes round every 8 frames
    bool mPulses = false;
    s32 mTick = 0;

    double Length() const
    {
        double length = 0.0;
        for (std::size_t i = 0; i + 1 < mXs.size(); i++)
        {
            length += std::hypot(static_cast<double>(mXs[i + 1] - mXs[i]), static_cast<double>(mYs[i + 1] - mYs[i]));
        }
        return length;
    }
    void Step()
    {
        mSpeed = std::min(mPace, mSpeed + 0.5);
        mAlong = std::fmod(mAlong + mSpeed, Length());
        mTick++;
    }
    BombCycle::Seen Seen(u32 id) const
    {
        double left = mAlong;
        double x = static_cast<double>(mXs[0]);
        double y = static_cast<double>(mYs[0]);
        for (std::size_t i = 0; i + 1 < mXs.size(); i++)
        {
            const double dx = static_cast<double>(mXs[i + 1] - mXs[i]);
            const double dy = static_cast<double>(mYs[i + 1] - mYs[i]);
            const double side = std::hypot(dx, dy);
            if (left <= side)
            {
                x = static_cast<double>(mXs[i]) + dx * left / side;
                y = static_cast<double>(mYs[i]) + dy * left / side;
                break;
            }
            left -= side;
        }
        BombCycle::Seen seen;
        seen.mId = id;
        seen.mX = static_cast<s32>(x * 256.0);
        seen.mY = static_cast<s32>(y * 256.0);
        seen.mLeft = mPulses ? -9 - mTick % 8 : -11;
        seen.mTop = mPulses ? -24 - (mTick % 8) / 2 : -26;
        seen.mRight = mPulses ? 14 - (mTick % 8) / 2 : 13;
        seen.mBottom = -4;
        return seen;
    }
};







inline BombCycle Watched(TestMine& mine, u32& frame)
{
    BombCycle cycle;
    BombCycle::Track track;
    track.mXs = mine.mXs;
    track.mYs = mine.mYs;
    cycle.SetTracks(5, {track});
    for (frame = 1; frame <= 300; frame++)
    {
        mine.Step();
        cycle.Observe(frame, 5, {mine.Seen(7)});
    }
    frame--;
    return cycle;
}













// ---- What Bonewerkz taught (the things that fall, the Sligs asleep, the shot's reach, the far flier) ----

// A half-scale floor with a thing that falls over and over nine pixels left of a lever's cell, as the crates of
// Bonewerkz' path 3 are over Lever#15000: its box is 9 wide, his 13
struct CrateFloor final
{
    NavGraph mNav;
    World mWorld;
    s32 mLeverX = 0;
    s32 mStep = 0;

    // ledge: a ledge at 110 over the lever's cell and two cells each side of it, with a hoist up to it there
    explicit CrateFloor(s32 crateY, s32 fallIn, bool ledge = false)
    {
        NavInput in;
        in.mLines.push_back(Line(0, 160, 400, 160, 4));
        if (ledge)
        {
            NavGraph plain;
            plain.Build(in);
            const s32 x = plain.Nodes()[plain.NodeAt(170, 160, true, 8)].mX;
            const s32 step = NavGraph::GridStep(true);
            in.mLines.push_back(Line(x - 2 * step - step / 2, 110, x + 2 * step + step / 2, 110, 4));
            NavFeature hoist = Feature(FeatureKind::eHoist, x - step / 2, 110, x + step / 2, 160);
            hoist.mHalf = true;
            in.mFeatures.push_back(hoist);
        }
        mNav.Build(in);
        mStep = NavGraph::GridStep(true);
        mLeverX = mNav.Nodes()[mNav.NodeAt(170, 160, true, 8)].mX;
        RockAt crate;
        crate.mX = mLeverX - 9;
        crate.mY = crateY;
        crate.mHalf = true;
        crate.mFallIn = fallIn;
        crate.mBoxX1 = crate.mX - 5;
        crate.mBoxX2 = crate.mX + 4;
        mWorld.mFallers.push_back(crate);
    }

    // What it says of the walk from `cells` cells right of the lever's cell to it
    GoToTask::FallerCall Ask(s32 cells, s32& lastLeft, s32 waits, bool settled = true) const
    {
        const s32 x = mLeverX + cells * mStep;
        const s32 from = mNav.NodeAt(x, 160, true, 2);
        std::vector<s32> path;
        EXPECT_TRUE(mNav.FindPath(from, mNav.NodeAt(mLeverX, 160, true, 2), nullptr, path));
        return GoToTask::Faller(mNav, mWorld, path, from, x - 7, x + 6, settled, lastLeft, waits);
    }
};












// AO save_all, the Rupture Farms return's path 16: the second of a pair, taken over once it has shot the first, is walked on
// along its floor onto the next screen to shoot the Slig there (and on its way any other level with it): "Possess the second
// Slig and go left killing all Sligs you encounter". Without, he walked past Slig#1005 himself, some 20 deaths a seed, and gave
// up on Mudokons #1003 and #4005 beyond it.
inline const Goap::Action* PairShootsOn(const Domain& d, const std::string& target)
{
    for (const Goap::Action& act : d.mActions)
    {
        if (act.mName.rfind("Take over Slig#2000 for Slig#2001 to shoot, then that one, from ", 0) == 0 && act.mName.find(" and shoot Slig#" + target) != std::string::npos)
        {
            return &act;
        }
    }
    return nullptr;
}




// ---- Kept grenade flights and the switch zones over him ----




























// ---- aosa h10: the Stock Yards' path 2 after h9 ----










// ---- Zulag 4's Sligs that turn where they stand ----
















// ---- r15a: floors swapped with a Slig that comes after him (the Rupture Farms return's path 15, Slig#11006) ----



