#include <cmath>
#include "../../../Actions/TaskBase.hpp"
#include "../../../Actions/Sligs/ClearSlig.hpp"
#include "../../GoTo.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../Actions/TaskHelpers.hpp"

#include "OneThreat.hpp"

namespace Bot {

// WHERE (AE): a sortie, and this one has walked off his screen: nothing of it to mind until it is back.
std::optional<OneThreatVerdict> GoToTask::SkipASligOnASortieThatIsOffHisScreen(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    Bot& bot = *walk.mBot;
    const NavNode& here = *walk.mHere;
    bool& dash = walk.mDash;
    const SligAt& slig = *threat.mSlig;

    // A sortie, and this one has walked off his screen: nothing of it to mind until it is back
    if (bot.IsAe() && bot.Dashing() && slig.mSeen && ClearSligTask::SligAbout(nav, slig, here.mX, here.mY, here.mHalf) == 3)
    {
        dash = true;
        return OneThreatVerdict::eSkipThisSlig;
    }
    return std::nullopt;
}

// HOW (AO): a sleeping one hears steps on any floor of its screen; one awake sees along its own floor.
std::optional<OneThreatVerdict> GoToTask::SneakPastASleepingSligOnAnotherFloorOfItsScreen(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    const Way& way = *walk.mWay;
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    bool& overhead = walk.mOverhead;
    bool& zRun = walk.mZRun;
    bool& zHold = walk.mZHold;
    s32& trailX = walk.mTrailX;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    const SligAt& slig = *threat.mSlig;

    // A sleeping one hears steps on any floor of its screen; one that is awake sees along its own
    // AO: one awake in the background of his screen shoots into the foreground at what it faces, its
    // delay after it first faces it (Slig.cpp: VIsFacingMe, no invisible zone, no Z cover). Noise has
    // nothing to do with it and bullet walls don't stop it. Its three shots are aimed behind where
    // he runs (Bullet.cpp: his x less two frames of his speed, and 32, 16 and 0 towards the Slig),
    // so they hit one who runs towards it or stands, and miss one who runs away from it. The way
    // by: behind its back while it walks ahead of him, and past it at a run when it stands at the
    // end of its beat, so that it is behind him when it shoots. He doesn't start towards one that
    // faces him. Rupture Farms' path 18, first screen.
    if (!bot.IsAe() && !slig.mPossessed && !slig.mAsleep && slig.mHalf != here.mHalf && nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(here.mX, here.mY - 5))
    {
        // (one that shoots into the foreground is ZCrossing's alone: not waited for here, which stood him in the open in the middle of a leg)
        if (slig.mZShoot && !abe.mRiding)
        {
            return OneThreatVerdict::eSkipThisSlig;
        }
        const s32 way = first.mLeft ? -1 : 1;
        const bool facesHim = slig.mMotion == 5 || slig.mFacingLeft == (here.mX < slig.mX);
        const bool ahead = (slig.mX - here.mX) * way > 0;
        if (!ahead || (!facesHim && slig.mMotion == 0 && std::abs(slig.mX - here.mX) <= 3 * cell))
        {
            zRun = true;
        }
        else
        {
            overhead = true;
            zHold = facesHim;
            trailX = slig.mX - way * 40;
        }
        return OneThreatVerdict::eSkipThisSlig;
    }
    return std::nullopt;
}

// WHERE: a Slig possessed, or awake and on another floor or too far above or below, is not minded.
std::optional<OneThreatVerdict> GoToTask::SkipASligNotOnHisFloor(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    const NavNode& here = *walk.mHere;
    const SligAt& slig = *threat.mSlig;

    if (slig.mPossessed || (!slig.mAsleep && (slig.mHalf != here.mHalf || std::abs(slig.mY - here.mY) > 45)))
    {
        return OneThreatVerdict::eSkipThisSlig;
    }
    return std::nullopt;
}

// The screen of the Slig; how far it reaches; which cells are close to it and which open to it.
std::optional<OneThreatVerdict> GoToTask::NoteTheSligsReachAndWhereItSeesHim(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    Bot& bot = *walk.mBot;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    const SligAt& slig = *threat.mSlig;

    threat.mSligCam = nav.CameraOf(slig.mX, slig.mY - 5);
    const s32& sligCam = threat.mSligCam;
    // One that is awake and walking is on Abe's screen before long: a screen and a half of its floor
    // either way is as good as seen
    threat.mReach = slig.mAsleep || !slig.mSeen ? 0 : 600;
    const s32& reach = threat.mReach;
    threat.mClose = [&](s32 x)
    {
        if (slig.mAsleep && slig.mWake > 0)
        {
            // (what wakes it is a noise this near; two cells more for where a step ends)
            return nav.CameraOf(x, here.mY - 5) == sligCam && std::abs(x - slig.mX) <= slig.mWake + 2 * cell;
        }
        return nav.CameraOf(x, here.mY - 5) == sligCam || std::abs(x - slig.mX) < reach;
    };
    const std::function<bool(s32)>& close = threat.mClose;
    // (AO: and a cell he is hidden in stood still is cover to stop in, from which the next stretch is timed again: the
    // Stock Yards' path 3, from the shadow at 1614 to the one of 1489 as the Slig walks off left, there while it goes
    // by him to its right end and back, to the one of 1339 as it walks off left again, and off its screen as it walks
    // away right. Its beat leaves no time for any two of those at once.)
    threat.mOpen = [&](const NavNode& n)
    {
        return !n.mHidden && (bot.IsAe() || slig.mAsleep || !AoStillCover(nav, n)) && close(n.mX);
    };
    return std::nullopt;
}

// Whether he is near it now, and from which of the cells ahead.
std::optional<OneThreatVerdict> GoToTask::NoteWhetherHeIsNearAndWhichCellsAreInItsReach(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    std::size_t& last = walk.mLast;
    const NavNode& here = *walk.mHere;
    const std::function<bool(s32)>& close = threat.mClose;

    bool near = close(here.mX);
    for (std::size_t i = 0; i <= last; i++)
    {
        near = near || close(nav.Nodes()[nav.Edges()[path[i]].mTo].mX);
    }
    if (!near)
    {
        return OneThreatVerdict::eSkipThisSlig;
    }
    return std::nullopt;
}

// Not past it from its front to behind its back; nor past it from behind as it walks on, into its sight.
std::optional<OneThreatVerdict> GoToTask::NoteWhetherHeWouldBePastItFromFrontToBack(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    std::size_t& last = walk.mLast;
    const NavNode& here = *walk.mHere;
    const SligAt& slig = *threat.mSlig;
    const s32& sligCam = threat.mSligCam;

    // (not past it from its front to behind its back: the wait before it shoots is for what it comes on
    // as it walks. A footstep behind it alerts it, and alerted it turns and shoots at once. The Mines'
    // path 1 at 3187,1400: run past, shot 13 frames after it began to turn, a cell short of the shadow.)
    threat.mPastIt = false;
    bool& pastIt = threat.mPastIt;
    if (!slig.mAsleep && slig.mFacingLeft == (here.mX < slig.mX))
    {
        for (std::size_t i = 0; i <= last; i++)
        {
            const s32 x = nav.Nodes()[nav.Edges()[path[i]].mTo].mX;
            pastIt = pastIt || ((x < slig.mX) != (here.mX < slig.mX) && !nav.Nodes()[nav.Edges()[path[i]].mTo].mHidden);
        }
    }
    // (nor past it from behind as it walks on, into its sight on its screen: it turns at its beat's end, or at his
    // footsteps, with him in front of it. Scrabania's path 6: on after the Slig walking to the lever at 1389, by its
    // beat's end at 1395, and past it to the lever.)
    if (!nav.Input().mIsAe && !slig.mAsleep && slig.mFacingLeft == (here.mX > slig.mX))
    {
        for (std::size_t i = 0; i <= last; i++)
        {
            const NavNode& n = nav.Nodes()[nav.Edges()[path[i]].mTo];
            pastIt = pastIt || ((n.mX < slig.mX) != (here.mX < slig.mX) && !n.mHidden && nav.CameraOf(n.mX, n.mY - 5) == sligCam);
        }
    }
    return std::nullopt;
}

// Nor to a stop by it: the wait is cut short by one that he comes at from within three cells.
std::optional<OneThreatVerdict> GoToTask::NoteWhetherTheStopIsNearIt(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    std::size_t& last = walk.mLast;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    const SligAt& slig = *threat.mSlig;

    // (nor to a stop by it: the wait is cut short by one that he comes at from within three cells, Brain_SpottedEnemy's
    // VIsObj_GettingNear_On_X and VIsObjNearby, in both games. AO's Stock Yards' path 1: run for the hoist at 1389
    // that the Slig stood by, shot 14 frames after it saw him. A run on by it is the run it was measured for.)
    const s32 endX = nav.Nodes()[nav.Edges()[path[last]].mTo].mX;
    threat.mNearsIt = std::abs(endX - slig.mX) <= 4 * cell && std::abs(endX - slig.mX) < std::abs(here.mX - slig.mX);
    return std::nullopt;
}

// WHEN: nor where he is in front of it, out in the open, for longer than it waits.
std::optional<OneThreatVerdict> GoToTask::NoteWhereHeIsInFrontOfItInTheOpen(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    std::size_t& last = walk.mLast;
    const SligAt& slig = *threat.mSlig;
    const s32& sligCam = threat.mSligCam;
    bool& nearsIt = threat.mNearsIt;

    // (nor where he is in front of it, out in the open, for longer than it waits: from the first such cell to the
    // leg's end at what a run comes to with its stop, 4.5 a frame, and what he does there after. The same path: run
    // past the two from behind to that hoist, shot as he went up it, 53 frames after he was by them.)
    // (up to where he is off its screen or in a shadow: only a stop in its sight has the 25 more)
    const auto inSight = [&](std::size_t i)
    {
        const NavNode& n = nav.Nodes()[nav.Edges()[path[i]].mTo];
        return !n.mHidden && nav.CameraOf(n.mX, n.mY - 5) == sligCam;
    };
    for (std::size_t i = 0; i <= last && !nearsIt; i++)
    {
        const NavNode& n = nav.Nodes()[nav.Edges()[path[i]].mTo];
        if (inSight(i) && (n.mX < slig.mX) == slig.mFacingLeft)
        {
            std::size_t k = i;
            while (k < last && inSight(k + 1))
            {
                k++;
            }
            nearsIt = std::abs(nav.Nodes()[nav.Edges()[path[k]].mTo].mX - n.mX) * 10 / 45 + (k == last ? 25 : 0) >= slig.mSightDelay;
            break;
        }
    }
    return std::nullopt;
}

// The walk's flags: past it, near it.
std::optional<OneThreatVerdict> GoToTask::NoteWhatIsPastAndNearForTheLog(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    bool& pastItAny = walk.mPastItAny;
    bool& nearsItAny = walk.mNearsItAny;
    bool& pastIt = threat.mPastIt;
    bool& nearsIt = threat.mNearsIt;

    pastItAny = pastItAny || pastIt;
    nearsItAny = nearsItAny || nearsIt;
    return std::nullopt;
}

// HOW: the Slig's sight delay is outrun: sneak.
std::optional<OneThreatVerdict> GoToTask::SneakWhenItWillOutrunTheDelay(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    bool& sneak = walk.mSneak;
    bool& outrun = walk.mOutrun;
    const SligAt& slig = *threat.mSlig;
    bool& pastIt = threat.mPastIt;
    bool& nearsIt = threat.mNearsIt;

    if (!slig.mAsleep && slig.mSightDelay >= World::kOutrunDelay && !pastIt && !nearsIt)
    {
        // One that waits before it shoots at what it sees is run from: measured, he is off its screen
        // and up the next hoist before it has caught up, and it shoots at nothing on the way
        outrun = true;
        return OneThreatVerdict::eSkipThisSlig;
    }
    sneak = true;
    return std::nullopt;
}

// WHERE: a Slig asleep: as far as it does not wake.
std::optional<OneThreatVerdict> GoToTask::StopShortOfASleepingSligInTheOpen(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    std::size_t& last = walk.mLast;
    const NavNode& here = *walk.mHere;
    const SligAt& slig = *threat.mSlig;
    const std::function<bool(s32)>& close = threat.mClose;

    if (slig.mAsleep)
    {
        // Stop before its screen, so whatever has to be put right first (a laughing Mudokon in tow) can be
        std::size_t firstIn = 0;
        while (firstIn <= last && !close(nav.Nodes()[nav.Edges()[path[firstIn]].mTo].mX))
        {
            firstIn++;
        }
        // (a few cells before it, to have room for that)
        if (firstIn > 3 && firstIn <= last && !close(here.mX))
        {
            last = firstIn - 4;
        }
        return OneThreatVerdict::eSkipThisSlig;
    }
    return std::nullopt;
}

// The cells ahead up to the first he could see Abe in.
std::optional<OneThreatVerdict> GoToTask::FindTheFirstCellHeCouldBeSeenIn(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    std::size_t& last = walk.mLast;
    const std::function<bool(const NavNode&)>& open = threat.mOpen;

    // The cells ahead up to the first he could see Abe in
    std::size_t firstOpen = 0;
    while (firstOpen <= last && !open(nav.Nodes()[nav.Edges()[path[firstOpen]].mTo]))
    {
        firstOpen++;
    }
    if (firstOpen > last)
    {
        return OneThreatVerdict::eSkipThisSlig;
    }
    if (firstOpen > 0)
    {
        last = firstOpen - 1;
        return OneThreatVerdict::eSkipThisSlig;
    }
    return std::nullopt;
}

// Out in the open next: only behind his back, as far as the next cover.
std::optional<OneThreatVerdict> GoToTask::FindTheLastOpenCellBehindItsBack(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    std::size_t& last = walk.mLast;
    const std::function<bool(const NavNode&)>& open = threat.mOpen;

    // Out in the open next: only behind his back, as far as the next cover
    threat.mLastOpen = 0;
    std::size_t& lastOpen = threat.mLastOpen;
    while (lastOpen + 1 <= last && open(nav.Nodes()[nav.Edges()[path[lastOpen + 1]].mTo]))
    {
        lastOpen++;
    }
    return std::nullopt;
}

// Whether every open cell is behind its back for as long as he is there.
std::optional<OneThreatVerdict> GoToTask::FindIfHeIsBehindItsBackAllTheOpenWay(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const s32& cell = walk.mCell;
    const SligAt& slig = *threat.mSlig;
    std::size_t& lastOpen = threat.mLastOpen;

    threat.mBehind = true;
    bool& behind = threat.mBehind;
    for (std::size_t i = 0; i <= lastOpen; i++)
    {
        const s32 x = nav.Nodes()[nav.Edges()[path[i]].mTo].mX;
        behind = behind && (slig.mFacingLeft ? x > slig.mX + cell / 2 : x < slig.mX - cell / 2);
    }
    return std::nullopt;
}

// WHEN (AO): behind its back is behind it as it walks away from him, and with the time for it.
std::optional<OneThreatVerdict> GoToTask::TimeTheOpenWayByTheSligsWalk(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    Bot& bot = *walk.mBot;
    const SligAt& slig = *threat.mSlig;

    // AO: behind its back is behind it as it walks away from him, and with the time for it. It turns
    // at the end of its beat, two cells short of the bound, after its wait there: what it has left to
    // walk at 2.7 a frame and that wait have to cover his way to the next cover at a sneak's 2.5.
    // He is the slower, so he stays behind it. Path 18's fourth screen: begun as it stood at its
    // beat's end, it turned with him between the two invisible zones.
    // (AE: tried the same with its beat's ends, Feeco's path 9, and it was worse, 7 deaths for 3. What
    // it has there instead: one that stands or turns has not got its back to him, it is about to
    // have its front. One that stood at its beat's end turned as he came out of the shadow at 737
    // for the one at 637, two cells in the open.)
    // (unless it has only just come to stand with its back to all of his way, and stands for long:
    // BeatPause is the least it stands at an end of its beat. The Barracks' path 7: the one by the
    // boom machine walks two cells and stands 120 frames and more each way, never anything else.)
    threat.mStood = nullptr;
    Stood*& stood = threat.mStood;
    if (slig.mMotion == 0)
    {
        const u32 now = bot.Abe().mFrame;
        for (Stood& s : mStood)
        {
            if (s.mX == slig.mX && s.mLeft == slig.mFacingLeft)
            {
                stood = &s;
            }
        }
        if (!stood)
        {
            mStood.push_back({slig.mX, slig.mFacingLeft, now, now});
            stood = &mStood.back();
        }
        if (now - stood->mLast > 12)
        {
            stood->mSince = now;
        }
        stood->mLast = now;
    }
    return std::nullopt;
}

// WHEN (AE): a Slig standing or turning.
std::optional<OneThreatVerdict> GoToTask::TimeTheOpenWayByItsStandingStill(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    Bot& bot = *walk.mBot;
    const s32& cell = walk.mCell;
    const SligAt& slig = *threat.mSlig;
    std::size_t& lastOpen = threat.mLastOpen;
    bool& behind = threat.mBehind;
    Stood*& stood = threat.mStood;

    if (bot.IsAe() && (slig.mMotion == 0 || slig.mMotion == 5))
    {
        const s32 need = (static_cast<s32>(lastOpen) + 2) * cell * 10 / 25 + 12;
        const bool long_ = behind && stood && stood->mSince != stood->mLast && slig.mBeatPause - static_cast<s32>(stood->mLast - stood->mSince) >= need + 12;
        behind = long_;
    }
    return std::nullopt;
}

// WHEN (AE): two more ways of being out of its sight for as long as the way to the next cover takes, by its beat.
std::optional<OneThreatVerdict> GoToTask::TimeTheOpenWayByItsBeatInAE(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    const Way& way = *walk.mWay;
    const AbeState& abe = way.mAbe;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    std::size_t& last = walk.mLast;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    const SligAt& slig = *threat.mSlig;
    std::size_t& lastOpen = threat.mLastOpen;
    bool& behind = threat.mBehind;

    // And two more ways of being out of its sight for as long as the way to the next cover takes (at a
    // sneak's 2.5 a frame), where its beat is known: it walks ahead of him the way he goes, at 2.77,
    // with enough of its beat left (the cells in front of it are behind it by the time he is in
    // them); or it is on another screen than his whole way and will not be on one of them before he
    // is across (AE: it sees what is on its own screen). Feeco's path 9 with its two Sligs out of
    // step: never both with their backs to him, but one leads him while the other is a screen off.
    if (bot.IsAe() && !behind && slig.mBeatMax > slig.mBeatMin)
    {
        // (one that can shoot him is ZCrossing's, whole: its legs are timed, not waited for or trailed here. This keeps the other-size case.)
        if (slig.mZShoot && !abe.mRiding)
        {
            return OneThreatVerdict::eSkipThisSlig;
        }
        const s32 way = first.mLeft ? -1 : 1;
        const s32 need = (static_cast<s32>(lastOpen) + 2) * cell * 10 / 25 + 12;
        const bool walking = slig.mMotion != 0 && slig.mMotion != 5;
        const s32 left = slig.mFacingLeft ? slig.mX - slig.mBeatMin : slig.mBeatMax - slig.mX;
        if (walking && slig.mFacingLeft == first.mLeft && (slig.mX - here.mX) * way > cell / 2 && std::max(0, left) * 100 / 277 + slig.mBeatPause >= need)
        {
            behind = true;
        }
        const s32 camW = nav.Input().mCamW;
        const s32 farX = nav.Nodes()[nav.Edges()[path[std::min(last, lastOpen + 1)]].mTo].mX;
        const s32 lo = std::min(here.mX, farX) / camW;
        const s32 hi = std::max(here.mX, farX) / camW;
        const s32 at = slig.mX / camW;
        if (at < lo || at > hi)
        {
            // (coming: as far as the edge of the nearest of his screens. Going: its beat's end, its
            // wait there and the way back first.)
            const s32 edge = at > hi ? (hi + 1) * camW : lo * camW;
            const bool coming = slig.mFacingLeft == (at > hi);
            const s32 frames = coming ? std::abs(slig.mX - edge) * 100 / 277
                                      : (std::max(0, left) * 2 + std::abs(slig.mX - edge)) * 100 / 277 + slig.mBeatPause;
            if (frames >= need)
            {
                behind = true;
            }
        }
    }
    return std::nullopt;
}

// WHEN (AO): the same by its beat.
std::optional<OneThreatVerdict> GoToTask::TimeTheOpenWayByItsBeatInAO(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const NavEdge& first = way.mFirst;
    Bot& bot = *walk.mBot;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    const SligAt& slig = *threat.mSlig;
    std::size_t& lastOpen = threat.mLastOpen;
    bool& behind = threat.mBehind;

    if (!bot.IsAe() && slig.mBeatMax > slig.mBeatMin)
    {
        const s32 way = first.mLeft ? -1 : 1;
        // (as far as it walks: over a screen's edge AO's floors go on 624 nearer than their x, NavGraph::AlongX)
        const s32 alongX = nav.AlongX(slig.mX, slig.mHalf);
        const s32 left = slig.mFacingLeft ? alongX - (nav.AlongX(slig.mBeatMin, slig.mHalf) + 2 * cell) : (nav.AlongX(slig.mBeatMax, slig.mHalf) - 2 * cell) - alongX;
        const s32 need = (static_cast<s32>(lastOpen) + 2) * cell * 10 / 25 + 12;
        // (ahead of him and going his way, or behind him and going the other)
        const bool away = slig.mFacingLeft == first.mLeft ? (slig.mX - here.mX) * way > cell / 2 : (here.mX - slig.mX) * way > cell / 2;
        // (and when it stops, it has a cell more to walk to a stand, stands that end's own pause and takes
        // kSligTurnFaces to come round. Measured in the Stock Yards' path 1: with its beat's left bound at 1350 it
        // stopped walking at 1400 and stood at 1364 or 1389.)
        const s32 pause = slig.mFacingLeft ? slig.mPauseLeft : slig.mPauseRight;
        // (one that waits before it shoots longer than the last of it takes, the two cells and the margin into
        // cover, has only to come round after he is at the last open cell: there he doesn't come at it, so it
        // waits, Brain_SpottedEnemy)
        const s32 last2 = 2 * cell * 10 / 25 + 12;
        // (and what he stands there for, where the way ends out in the open: Scrabania's path 6, the lever at 1389
        // by the Slig's beat's end)
        const s32 stand = lastOpen + 1 >= path.size() ? mStand : 0;
        const s32 needNow = (slig.mSightDelay >= last2 ? need - last2 + cell * 10 / 25 + 4 : need) + stand;
        behind = away && (std::max(0, left) + cell) * 10 / 27 + pause + World::kSligTurnFaces >= needNow;
    }
    return std::nullopt;
}

// WHEN: in cover, one not about yet can't be watched; waited for while it is seen, up to 4000 frames (AE) or 1500
// (AO).
std::optional<OneThreatVerdict> GoToTask::WaitInCoverWhileItWatches(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    Bot& bot = *walk.mBot;
    const NavNode& here = *walk.mHere;
    const SligAt& slig = *threat.mSlig;
    const std::function<bool(const NavNode&)>& open = threat.mOpen;
    bool& behind = threat.mBehind;

    threat.mSafeHere = !open(here);
    const bool& safeHere = threat.mSafeHere;
    // (one not about yet can't be watched: nothing to wait for)
    // (AE's are waited out for longer: two out of step come right only once in a while)
    if (!behind && safeHere && slig.mSeen && mHiding < (bot.IsAe() ? 4000 : 1500))
    {
        mHiding += 6;
        mSteps--;
        threat.mStep = TaskStep::Do(Prim::Wait(6));
        return OneThreatVerdict::eReturnedAStep;
    }
    return std::nullopt;
}

// WHERE: caught in the open with it coming: back into a shadow on the side away from it, if one is near.
std::optional<OneThreatVerdict> GoToTask::RetreatIntoAShadowWhenCaughtInTheOpen(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    const NavNode& here = *walk.mHere;
    const s32& cell = walk.mCell;
    const SligAt& slig = *threat.mSlig;
    bool& behind = threat.mBehind;
    const bool& safeHere = threat.mSafeHere;

    // Caught in the open with it coming: back into a shadow on the side away from it, if one is near
    if (!behind && !safeHere && slig.mSeen && mRetreats < 6)
    {
        const s32 away = slig.mX < here.mX ? 1 : -1;
        // (the second cell of it, so whoever follows a cell behind is in it too)
        bool edge = false;
        // (under something low on the way there it is rolled, all of it: no standing up between)
        bool low = false;
        for (s32 k = 1; k <= 8; k++)
        {
            const s32 n = nav.NodeAt(here.mX + away * k * cell, here.mY, here.mHalf, 10);
            if (n < 0 || nav.Nodes()[n].mLine != here.mLine)
            {
                break;
            }
            low = low || nav.Nodes()[n].mLow;
            if (nav.Nodes()[n].mHidden && (edge || nav.Nodes()[n].mLow))
            {
                mRetreats++;
                mSteps--;
                threat.mStep = TaskStep::Do(Prim::MoveTo(nav.Nodes()[n].mX, low ? Gait::eRoll : Gait::eWalk));
                return OneThreatVerdict::eReturnedAStep;
            }
            edge = nav.Nodes()[n].mHidden;
        }
    }
    return std::nullopt;
}

// WHERE: no further than the cell after the open stretch.
std::optional<OneThreatVerdict> GoToTask::CutTheWalkShortAtTheOpenWay(OneThreat& threat)
{
    Walking& walk = *threat.mWalk;
    std::size_t& last = walk.mLast;
    std::size_t& lastOpen = threat.mLastOpen;

    last = std::min(last, lastOpen + 1);
    return std::nullopt;
}

} // namespace Bot
