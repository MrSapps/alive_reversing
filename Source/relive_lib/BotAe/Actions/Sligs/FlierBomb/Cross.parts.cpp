#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
#include "../SligLock.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Flying.hpp"

namespace BotAe {

// Its box as it is now, moved to there; the most of each way it has been seen to reach.
std::optional<TaskStep> FlierBombTask::NoteTheBoxSeen(Flying& fly)
{
    const World& world = *fly.mWorld;

    // (its box as it is now, moved to there; a margin for the bob and the turn)
    // (the most of each way it has been seen to reach: its box goes with its frames, 44..52 over its point as it
    // bobs, and a frame of it out of the cover is a frame it is seen)
    // (from the start the most it has: its box goes to 31 either side, 36 over and 13 under its point, and a place met as
    // covered with a smaller one was not once the box had grown. Zulag 11: held at 1620,1431, out of the crate by 1 px.)
    mBoxSeen.mBoxLeft = std::max({mBoxSeen.mBoxLeft, world.mFlown.mBoxLeft, FlierFlight::kZBoxSide});
    mBoxSeen.mBoxRight = std::max({mBoxSeen.mBoxRight, world.mFlown.mBoxRight, FlierFlight::kZBoxSide});
    mBoxSeen.mBoxOver = std::max({mBoxSeen.mBoxOver, world.mFlown.mBoxOver, FlierFlight::kZBoxOver});
    mBoxSeen.mBoxUnder = std::max({mBoxSeen.mBoxUnder, world.mFlown.mBoxUnder, FlierFlight::kZBoxUnder});
    const FlownAt& fl = mBoxSeen;
    return std::nullopt;
}

// The screens of the Sligs of the background: those the map has of the other size from the flying Slig, and those
// seen there.
std::optional<TaskStep> FlierBombTask::FindTheScreensOfTheSligsOfTheBackground(Flying& fly)
{
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;

    // (and anywhere on a screen with no Sligs of the background, nor one within 40. Zulag 11: the way up to the
    // lever at 1962,1200 was all "in the open", and no plan was found.)
    // (the screens of the Sligs of the background: those the map has of the other size from the flying Slig,
    // and those seen there. Not every screen with crates: Zulag 11's screen over the shaft to the lever has
    // crates and none of them.)
    std::vector<s32>& crateCams = fly.mCrateCams;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf != flown.mHalf)
        {
            crateCams.push_back(nav.CameraOf(e.CentreX(), e.mY2 - 5));
        }
    }
    for (const SligAt& sl : world.mSligs)
    {
        if (sl.mZShoot && !sl.mPossessed)
        {
            crateCams.push_back(nav.CameraOf(sl.mX, sl.mY - 5));
        }
    }
    return std::nullopt;
}

// Where it flies next; whether it is covered there, and which Sligs of the background face it.
std::optional<TaskStep> FlierBombTask::NoteWhetherItIsCoveredAndWhichSligsFaceIt(Flying& fly)
{
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const s32& tx = fly.mTx;
    const s32& ty = fly.mTy;
    bool& zCovered = fly.mZCovered;
    bool& zWatched = fly.mZWatched;

    const s32 nx = bx + std::max(-20, std::min(20, tx - bx));
    const s32 ny = by + std::max(-20, std::min(20, ty - by));
    zCovered = Covered(fly, bx, by);
    for (const SligAt& sl : world.mSligs)
    {
        zWatched = zWatched || (!sl.mPossessed && !sl.mAsleep && sl.mZShoot && nav.CameraOf(sl.mX, sl.mY - 5) == nav.CameraOf(bx, by));
    }
    return std::nullopt;
}

// A Slig of the background within a screen.
std::optional<TaskStep> FlierBombTask::FindWhetherASligOfTheBackgroundIsNear(Flying& fly)
{
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;

    fly.mNearZ = false;
    bool& nearZ = fly.mNearZ;
    for (const Entity& e : world.mEntities)
    {
        nearZ = nearZ || (e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf != flown.mHalf && std::abs(e.CentreX() - bx) <= nav.Input().mCamW + 100 && std::abs(e.mY2 - by) <= nav.Input().mCamH + 100);
    }
    for (const SligAt& sl : world.mSligs)
    {
        nearZ = nearZ || (sl.mZShoot && !sl.mPossessed && std::abs(sl.mX - bx) <= nav.Input().mCamW + 100 && std::abs(sl.mY - by) <= nav.Input().mCamH + 100);
    }
    return std::nullopt;
}

} // namespace BotAe
