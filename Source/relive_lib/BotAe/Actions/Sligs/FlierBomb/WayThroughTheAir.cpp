#include "Flying.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../FartFlight.hpp"
#include "../../TaskBase.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotAe {

bool FlierBombTask::Covered(Flying& fly, s32 x, s32 y)
{
    const NavGraph& nav = *fly.mNav;
    const FlownAt& fl = mBoxSeen;
    const std::vector<s32>& crateCams = fly.mCrateCams;
    bool crates = false;
    for (const s32 dx : {-40, 0, 40})
    {
        crates = crates || std::find(crateCams.begin(), crateCams.end(), nav.CameraOf(x + dx, y)) != crateCams.end();
    }
    if (!crates)
    {
        return true;
    }
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eZCover && f.mX1 <= x - std::max(fl.mBoxLeft, fl.mBoxRight) - 2 && x + std::max(fl.mBoxLeft, fl.mBoxRight) + 2 <= f.mX2 &&
            f.mY1 <= y - fl.mBoxOver - 4 && y + fl.mBoxUnder + 4 <= f.mY2)
        {
            return true;
        }
    }
    return false;
}

bool FlierBombTask::Faced(Flying& fly, s32 x, s32 y)
{
    const NavGraph& nav = *fly.mNav;
    const World& world = *fly.mWorld;
    for (const SligAt& sl : world.mSligs)
    {
        if (!sl.mPossessed && !sl.mAsleep && sl.mZShoot && nav.CameraOf(sl.mX, sl.mY - 5) == nav.CameraOf(x, y) && sl.mFacingLeft == (x < sl.mX))
        {
            return true;
        }
    }
    return false;
}

// The crossing: one owner of every move on a screen with a Slig of the background (FlierFlight::ZCross). A leg is begun at a
// stop (his whole box in a cover) when the Sligs known give the time, and flown to the next stop whatever they do; a screen
// whose Slig is in the map and not in the world is looked at over its edge first. Nothing else moves him here.
// (how long each keeps its back to it, from what it has been seen to do: a Slig that stands turns
// to and fro on a timer, Zulag 11's at 1417,1399 away for 142..168 frames and back for 13; one that
// walks a beat as its walk and pause. The least seen yet, and none known until one whole time
// away has been seen.)
// (the least of the frames each has its back to it yet; -1 for one that faces it or is not known)
// (which way it has to face: its back to every place flown in the open, all to one side of it; one
// flown past in the open sees it from one side or the other, -1. Zulag 11's walking 1631..1688,
// from the cover over it at 1619..1654 to the one at 1769.)
s32 FlierBombTask::BackFor(Flying& fly, const std::vector<s32>& on, s32 x1, s32 x2, s32 fromX, s32 toX)
{
    const NavGraph& nav = *fly.mNav;
    const World& world = *fly.mWorld;
    s32 least = 100000;
    for (const SligAt& sl : world.mSligs)
    {
        if (sl.mPossessed || sl.mAsleep || !sl.mZShoot || std::find(on.begin(), on.end(), nav.CameraOf(sl.mX, sl.mY - 5)) == on.end())
        {
            continue;
        }
        // (its back to it: facing right with it to the left of it, and the other way about)
        // (not looking at all in its pause at the end of its beat, nor in the turn after it, some
        // 10: past it then, or under it, or whichever way it faces. Zulag 11: flown past the one at
        // 1417 as it stood there facing right, and not shot.)
        const s32 quiet = sl.mZLooks ? 0 : sl.mPauseLeftNow + 10;
        const auto it = mZWatch.find(static_cast<u32>(nav.CameraOf(sl.mX, sl.mY - 5)) * 4096u + static_cast<u32>(sl.mY & 4095));
        // (flown past it in the open: only from behind it, as it faces the way it flies, until it is
        // by it; then off from it at speed its shots go behind it (Bullet, eZBullet_3: aimed twice
        // its speed and 16 a shot back from its point, and its box goes 17 back). Zulag 11: past the
        // one at 1417 facing right, flown on right at 3 a frame, and not got.)
        if (x1 <= sl.mX + 10 && x2 >= sl.mX - 10)
        {
            const bool right = toX > fromX;
            const s32 face = sl.mFacingLeft ? 0 : 1;
            const s32 by = std::abs(sl.mX - fromX) / 3 + 10;
            s32 has = -1;
            if (!sl.mZLooks)
            {
                has = quiet;
            }
            else if (face == (right ? 1 : 0) && it != mZWatch.end() && it->second.mFace == face && it->second.mLeast[face] >= 0)
            {
                has = BackLeft(it->second.mWhole, it->second.mLeast[face], mZClock - it->second.mSince, it->second.mHasEnd[face] || sl.mBeatMax > sl.mBeatMin, sl.mX, sl.mBeatMax > sl.mBeatMin ? (face == 1 ? sl.mBeatMax : sl.mBeatMin) : it->second.mEndX[face]);
            }
            // (or in cover again before the first of its bullets that can touch him: it faces him from the frame he is past it, and
            // its burst is not aimed, FlierFlight::ZBulletBonus. Zulag 11's at 1417: the cover at 1437 is 9 frames on.)
            const s32 after = (right ? toX - sl.mX : sl.mX - toX) / 3 + FlierFlight::kZMargin;
            const bool past = (right ? toX > sl.mX + 40 : toX < sl.mX - 40) || ((right ? toX > sl.mX : toX < sl.mX) && after <= FlierFlight::ZBulletBonus(sl.mZShootDelay, sl.mZShots));
            // (else from the frame it first sees him, the earlier of its turn to him and his crossing it, to the first bullet that can touch)
            const s32 firstSees = has >= 0 ? std::min(has, std::abs(sl.mX - fromX) / 3) : 0;
            least = std::min(least, past && has >= by ? 100000 : firstSees + FlierFlight::ZBulletBonus(sl.mZShootDelay, sl.mZShots));
            continue;
        }
        const s32 back = x2 < sl.mX ? 1 : 0;
        const bool known = it != mZWatch.end() && it->second.mLeast[back] >= 0;
        s32 left = -1;
        if (sl.mZLooks)
        {
            left = known && it->second.mFace == back ? BackLeft(it->second.mWhole, it->second.mLeast[back], mZClock - it->second.mSince, it->second.mHasEnd[back] || sl.mBeatMax > sl.mBeatMin, sl.mX, sl.mBeatMax > sl.mBeatMin ? (back == 1 ? sl.mBeatMax : sl.mBeatMin) : it->second.mEndX[back]) : -1;
        }
        else
        {
            // (facing it in the pause, only what is left of the pause: as that ends it looks before it
            // turns, Brain_33_Paused. Zulag 11: from the crate at 1411..1534 down to the one at
            // 1459..1635, out of both for a few frames as the Slig at 1417 stood facing it, and shot as
            // its pause ran out. Facing it in the turn after the pause, it turns its back; facing away,
            // it turns to it after.)
            const s32 face = sl.mFacingLeft ? 0 : 1;
            left = face != back ? (sl.mPauseLeftNow > 0 ? sl.mPauseLeftNow : known ? quiet + it->second.mLeast[back] : quiet) : quiet;
        }
        // (its first bullet that can touch him, not its first look: a burst is not aimed, FlierFlight::ZBulletBonus)
        least = std::min(least, left >= 0 ? left + FlierFlight::ZBulletBonus(sl.mZShootDelay, sl.mZShots) : left);
    }
    return least;
}

// (a Slig of the background in the map and not seen yet on a screen)
bool FlierBombTask::UnseenCamOf(Flying& fly, s32 cam)
{
    const NavGraph& nav = *fly.mNav;
    const World& world = *fly.mWorld;
    const FlownAt& flown = *fly.mFlown;
    // (looked at once: it is known as far as it can be)
    if (std::find(mCrossLooked.begin(), mCrossLooked.end(), cam) != mCrossLooked.end())
    {
        return false;
    }
    for (const SligAt& sl : world.mSligs)
    {
        if (sl.mZShoot && !sl.mPossessed && nav.CameraOf(sl.mX, sl.mY - 5) == cam)
        {
            return false;
        }
    }
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf != flown.mHalf && nav.CameraOf(e.CentreX(), e.mY2 - 5) == cam)
        {
            return true;
        }
    }
    return false;
}

// (along a way through the air: the points it goes by, from where it begins)
FlierBombTask::LegInfo FlierBombTask::LegInfoOf(Flying& fly, const std::vector<std::pair<s32, s32>>& pts)
{
    const NavGraph& nav = *fly.mNav;
    LegInfo li;
    li.mEndX = pts.front().first;
    const s32 startCam = nav.CameraOf(pts.front().first, pts.front().second);
    s32 along = 0;
    for (std::size_t k = 1; k < pts.size(); k++)
    {
        const s32 ax = pts[k - 1].first;
        const s32 ay = pts[k - 1].second;
        const s32 cx = pts[k].first;
        const s32 cy = pts[k].second;
        const s32 len = std::max(std::abs(cx - ax), std::abs(cy - ay));
        for (s32 d = 4; d <= len; d += 4)
        {
            const s32 qx = ax + (cx - ax) * d / len;
            const s32 qy = ay + (cy - ay) * d / len;
            const s32 qCam = nav.CameraOf(qx, qy);
            if (!li.mUnseen && qCam != startCam && UnseenCamOf(fly, qCam))
            {
                li.mUnseen = true;
                li.mEdge = along + d;
                li.mEdgeCam = qCam;
            }
            if (Covered(fly, qx, qy))
            {
                continue;
            }
            li.mOpen += 4;
            if (std::find(li.mOpenCams.begin(), li.mOpenCams.end(), qCam) == li.mOpenCams.end())
            {
                li.mOpenCams.push_back(qCam);
            }
            li.mX1 = std::min(li.mX1, qx);
            li.mX2 = std::max(li.mX2, qx);
            li.mEndX = qx;
            for (const s32 dx : {-40, 0, 40})
            {
                const s32 cam = nav.CameraOf(qx + dx, qy);
                if (std::find(li.mCams.begin(), li.mCams.end(), cam) == li.mCams.end())
                {
                    li.mCams.push_back(cam);
                }
            }
        }
        along += len;
    }
    li.mLength = along;
    li.mEndCam = nav.CameraOf(pts.back().first, pts.back().second);
    li.mStartCam = startCam;
    return li;
}

} // namespace BotAe
