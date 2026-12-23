#include <cmath>
#include "../Actions/TaskBase.hpp"
#include "GoTo.hpp"
#include "../Actions/Mudokons/Recruit.hpp"
#include "../BeatWay.hpp"
#include "../ZWindow.hpp"
#include "../Bot.hpp"
#include "../Domain.hpp"
#include "../ThrowArc.hpp"
#include "../FartFlight.hpp"
#include "../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../Actions/TaskHelpers.hpp"

namespace BotAe {

GoToTask::GoToTask(std::string name, std::function<bool(s32 node)> isGoal)
    : mName(std::move(name))
    , mIsGoal(std::move(isGoal))
{
}

std::function<bool(s32 node)> GoToTask::CellGoal(const NavGraph& nav, s32 target, const std::vector<s32>* regions, s32 from)
{
    // (a cell by a screen's edge is one he can't stop in coming from inside the screen: the stop slides him over onto
    // the other screen, and back he walks. The cell beside it, on that screen, is as good. Scrabania's path 1: a fall
    // planned onto 3312,796 landed at 3362, and the walk back to 3312 went to and fro over the edge for good.)
    s32 beside = -1;
    s32 across = -1;
    if (target >= 0 && nav.AtScreenEdge(target))
    {
        const NavNode& t = nav.Nodes()[target];
        for (s32 k = t.mFirstEdge; k < t.mFirstEdge + t.mEdgeCount; k++)
        {
            const NavEdge& w = nav.Edges()[k];
            const NavNode& to = nav.Nodes()[w.mTo];
            // (and in the same region of the plan: Scrabania's path 2, the cell past 2288,700 is in the invisible switch
            // of 31, and the plan wanted him out of it, over and over)
            const bool sameRegion = !regions || (w.mTo < static_cast<s32>(regions->size()) && target < static_cast<s32>(regions->size()) && (*regions)[w.mTo] == (*regions)[target]);
            if (w.mKind == EdgeKind::eWalk && to.mLine == t.mLine && std::abs(to.mX - t.mX) <= NavGraph::GridStep(t.mHalf) && sameRegion)
            {
                beside = w.mTo;
            }
            // (or the cell over the edge on the next screen, where the stop slides him: in the same region, as good. Zulag 3's
            // path 7, the cell of 1264,1274 past the Sligs' floor, gone to from 1289 in a region of its own: he came out at
            // 615 and walked back for it, over and over)
            if (w.mKind == EdgeKind::eWalk && std::abs(to.mX - t.mX) > 3 * NavGraph::GridStep(t.mHalf) && sameRegion && regions)
            {
                across = w.mTo;
            }
        }
    }
    // (AO: with no cell across in its region, the cell over the edge all the same, whatever its region or what the way there
    // waits on: the stop at the edge slides him there of its own, and from there the plan is made again. Stopped at a cell by
    // the edge he can't stop in from either side, he went to and fro over it. The Rupture Farms return's path 11: the run to
    // 2288,316, the edge to camera 1, chained from the wall's cells by 2338, came out at 1639 and walked back, then stood at
    // 2338 waiting to stop going to and fro, 1300 frames, and gave the path up; twice, with the walk over the edge taken as
    // one with a condition the second time.)
    if (target >= 0 && across < 0 && !nav.Input().mIsAe && nav.AtScreenEdge(target))
    {
        const NavNode& t = nav.Nodes()[target];
        for (s32 k = t.mFirstEdge; k < t.mFirstEdge + t.mEdgeCount; k++)
        {
            const NavEdge& w = nav.Edges()[k];
            if (w.mKind == EdgeKind::eWalk && std::abs(nav.Nodes()[w.mTo].mX - t.mX) > 3 * NavGraph::GridStep(t.mHalf))
            {
                across = w.mTo;
            }
        }
    }
    // (AO: and a cell beside the one by a screen's edge, in the same region: the cell over that edge is as good too. What
    // comes down there from a running jump on the beast, or slides there from a run, goes over the edge onto the next
    // screen, and walked back from there, he went back over it and off the floor he came from. Paramonia's path 5, the
    // jump planned onto 3337 came down at 3311 and out at 2663.)
    if (target >= 0 && across < 0 && regions && !nav.Input().mIsAe && !nav.AtScreenEdge(target))
    {
        const NavNode& t = nav.Nodes()[target];
        for (s32 k = t.mFirstEdge; k < t.mFirstEdge + t.mEdgeCount && across < 0; k++)
        {
            const NavEdge& w = nav.Edges()[k];
            const NavNode& by = nav.Nodes()[w.mTo];
            if (w.mKind != EdgeKind::eWalk || by.mLine != t.mLine || std::abs(by.mX - t.mX) > NavGraph::GridStep(t.mHalf) || !nav.AtScreenEdge(w.mTo))
            {
                continue;
            }
            for (s32 q = by.mFirstEdge; q < by.mFirstEdge + by.mEdgeCount; q++)
            {
                const NavEdge& over = nav.Edges()[q];
                if (over.mKind == EdgeKind::eWalk && std::abs(nav.Nodes()[over.mTo].mX - by.mX) > 3 * NavGraph::GridStep(t.mHalf) && over.mTo < static_cast<s32>(regions->size()) &&
                    target < static_cast<s32>(regions->size()) && (*regions)[over.mTo] == (*regions)[target])
                {
                    across = over.mTo;
                    // (the cell itself is still as good: he may stop short of the edge)
                    beside = target;
                }
            }
        }
    }
    // (AO: and where the cell over the edge is itself by that screen's edge, the cells beside it on its screen too: he comes
    // out a cell or two in from it and can't stop in it from there, the stop sliding him back over. Zulag 3's Door #2, path
    // 5: the walk to 615,694 went on over to 1264, came out at 1289, walked on to 1314 and back to 1264, out at 615 again,
    // 12,000 frames to and fro.)
    // (only where the cell over the edge is of the target's region, or no regions are known: one of another region is the
    // side he comes from, over the edge onto the target's screen, and the cells by it on that screen are where he stands
    // before he crosses. paramonia_temple path 7, the walk 3312 -> 2663 onto the Sligs' floor: 3312 was the cell over the
    // edge from 2663, and 3362 beside it, where he stood after the hop down, was taken for the goal, 8 times a frame.)
    std::vector<s32> overBy;
    const bool overOurs = !regions || (across >= 0 && across < static_cast<s32>(regions->size()) && target < static_cast<s32>(regions->size()) && (*regions)[across] == (*regions)[target]);
    // (or, of another region, where he sets off from another screen than its: it is then the side he goes over to, not the
    // one he comes from. Zulag 3's Door #2, path 5: 615 is region 10 and 1264 over its edge region 11, and he comes from 590.)
    const bool goesOver = from >= 0 && across >= 0 && nav.CameraOf(nav.Nodes()[from].mX, nav.Nodes()[from].mY - 5) != nav.CameraOf(nav.Nodes()[across].mX, nav.Nodes()[across].mY - 5);
    if (across >= 0 && !nav.Input().mIsAe && nav.AtScreenEdge(across) && (overOurs || goesOver))
    {
        const NavNode& a = nav.Nodes()[across];
        const s32 cam = nav.CameraOf(a.mX, a.mY - 5);
        // (on foot or on the beast as the cell over the edge is: a ridden cell is the twin of the cell on foot, of the same
        // line and place. Paramonia's path 8, the dismount at 2638,324 with 3312 over the edge from 2663: he rode to 3362,
        // the ridden twin of a cell beside 3312, and that was taken for the goal, 8 times a frame, still on the beast.)
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            if (static_cast<s32>(n) != across && c.mRide == a.mRide && c.mLine == a.mLine && c.mHalf == a.mHalf && std::abs(c.mX - a.mX) <= 2 * NavGraph::GridStep(a.mHalf) &&
                nav.CameraOf(c.mX, c.mY - 5) == cam && !nav.AtScreenEdge(static_cast<s32>(n)))
            {
                overBy.push_back(static_cast<s32>(n));
            }
        }
    }
    // (AO: set off on the screen of the cell over the edge, to a target on the other: that cell is where he stands before the crossing, not
    // an end of it, and the target's own cell is stood in at the end. Taken for the goal, at the target after the crossing the way to it
    // was as near as the way back, and he went back, over and over. The Scrabanian Temple's path 1: 1264 -> 615 with the walk on to
    // 590 as near as the walk back to 1264, "turned back 6 times".)
    if (from >= 0 && across >= 0 && !nav.Input().mIsAe && nav.CameraOf(nav.Nodes()[from].mX, nav.Nodes()[from].mY - 5) == nav.CameraOf(nav.Nodes()[across].mX, nav.Nodes()[across].mY - 5) &&
        nav.CameraOf(nav.Nodes()[across].mX, nav.Nodes()[across].mY - 5) != nav.CameraOf(nav.Nodes()[target].mX, nav.Nodes()[target].mY - 5))
    {
        return [target, beside](s32 node)
        { return target >= 0 && (node == target || node == beside); };
    }
    // (and then not the cell itself, which the way there would end at, and there he is told to stop where he can't)
    return [target, beside, across, overBy](s32 node)
    { return ((node == target && across < 0) || node == beside || node == across || std::find(overBy.begin(), overBy.end(), node) != overBy.end()) && target >= 0; };
}

std::unique_ptr<GoToTask> GoToTask::To(Bot& bot, s32 x, s32 y, bool half)
{
    const s32 target = bot.Nav().NodeAt(x, y, half, 40);
    return std::make_unique<GoToTask>("GoTo " + std::to_string(x) + "," + std::to_string(y), CellGoal(bot.Nav(), target));
}

// AE's Sligs in the background of a screen (SligCycle says what they do and when they shoot). The way along such a
// screen goes from cover to cover: a Z cover he is wholly inside, or the next screen. Through the open between two
// it is rolled, crouched in the cover first so that the roll starts on the frame it is asked for, and at full
// health only: there may be no moment when none of them looks (the Barracks' first screen has three out of step),
// and then it is the one when the fewest do. Their periods are learnt by watching them from the cover.
const SligAt* GoToTask::Sentry(const World& world, s32 x, s32 y, bool half)
{
    const s32 scale = half ? 2 : 1;
    const SligAt* best = nullptr;
    for (const SligAt& slig : world.mSligs)
    {
        // (on that floor, not one a step lower; Slig.hpp's motions: 2 walks, 4 runs)
        if (!slig.mAsleep && !slig.mPossessed && slig.mSeen && slig.mHalf == half && std::abs(slig.mY - y) * scale <= 12 && std::abs(slig.mX - x) * scale <= 250 && slig.mMotion != 2 && slig.mMotion != 4 &&
            (!best || std::abs(slig.mX - x) < std::abs(best->mX - x)))
        {
            best = &slig;
        }
    }
    return best;
}

bool GoToTask::WiredFollowerPastASleeper(const World& world, bool saves, s32 camFrom, s32 camTo, const NavGraph& nav)
{
    if (!saves || nav.Input().mIsAe == false || camFrom == camTo)
    {
        return false;
    }
    bool wired = false;
    for (const Entity& e : world.mEntities)
    {
        wired = wired || (e.mKind == EntityKind::eMudokon && !e.mGone && e.mLive && e.mFollowing && e.mMood == MudMood::eWired);
    }
    if (!wired)
    {
        return false;
    }
    for (const SligAt& slig : world.mSligs)
    {
        if (slig.mAsleep && !slig.mPossessed && nav.CameraOf(slig.mX, slig.mY - 5) == camTo)
        {
            return true;
        }
    }
    // (and the map's sleepers not seen yet, unless the game has them as awake)
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eSlig || e.mGone || e.mState != 1 || nav.CameraOf(e.CentreX(), e.mY2 - 5) != camTo)
        {
            continue;
        }
        bool awake = false;
        for (const SligAt& live : world.mSligs)
        {
            awake = awake || (live.mId == e.mId && (!live.mAsleep || live.mPossessed));
        }
        if (!awake)
        {
            return true;
        }
    }
    return false;
}

bool GoToTask::ChantSeenBy(const NavGraph& nav, const std::vector<SligAt>& sligs, const NavNode& at)
{
    const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
    const s32 scale = at.mHalf ? 2 : 1;
    for (const SligAt& s : sligs)
    {
        if (!s.mAsleep && !s.mPossessed && s.mHalf == at.mHalf && std::abs(s.mY - at.mY) * scale <= 45 && nav.CameraOf(s.mX, s.mY - 5) == cam)
        {
            return true;
        }
    }
    return false;
}

bool GoToTask::SligHasHimInLine(const NavGraph& nav, const World& world, s32 x, s32 y, bool half)
{
    for (const SligAt& s : world.mSligs)
    {
        if (!s.mAsleep && !s.mPossessed && s.mHalf == half && std::abs(s.mY - y) <= 30 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(x, y - 5))
        {
            return true;
        }
    }
    return false;
}

bool GoToTask::ListeningSligOnLevel(const NavGraph& nav, const std::vector<SligAt>& sligs, const NavNode& at)
{
    const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
    for (const SligAt& slig : sligs)
    {
        if (slig.mListening && !slig.mAsleep && !slig.mPossessed && slig.mHalf == at.mHalf && std::abs(slig.mY - at.mY) * (at.mHalf ? 2 : 1) <= 45 && nav.CameraOf(slig.mX, slig.mY - 5) == cam)
        {
            return true;
        }
    }
    return false;
}

bool GoToTask::WalksAwayFrom(const SligAt& slig, s32 x)
{
    // (one that has turned away and walks to its other end: the walk back is 90 frames and more. One that comes, or still turns, is not measured)
    return slig.mBeatMax > slig.mBeatMin && slig.mMotion != 5 && (x > slig.mBeatMax ? slig.mFacingLeft : x < slig.mBeatMin ? !slig.mFacingLeft : false);
}

bool GoToTask::NeverTurns(const SligAt& guard, s32 ledgeX)
{
    return guard.mWaitsForNoise && guard.mMotion == 0 && (ledgeX < guard.mX) == guard.mFacingLeft;
}

GoToTask::HangMove GoToTask::HangMoveFor(bool wait, s32 waits, s32 limit)
{
    if (!wait)
    {
        return HangMove::eUp;
    }
    return waits < limit ? HangMove::eWait : HangMove::eGiveUp;
}

bool GoToTask::WholeForTheHit(s32 healthFp)
{
    return healthFp >= 0x10000;
}

bool GoToTask::HungBySlog(const World& world, s32 x, s32 y, bool half, s32 hung)
{
    // Measured there (`sg.txt`): hung at 1587,1141 the Slog asleep at 1650,1120 woke 5 frames on, was on his
    // platform at 15, off its end at 50 and on the floor under it at 60; back under him at 115 and had him down
    // at 135. The pull up is 24.
    for (const SlogAt& slog : world.mSlogs)
    {
        if (std::abs(slog.mX - x) > 250)
        {
            continue;
        }
        const bool awake = !slog.mAsleep || slog.mWaking;
        // (awake and about level with the ledge: on it, on its way onto it, or not far off it yet)
        if (awake && std::abs(slog.mY - y) <= 30 && hung < 200)
        {
            return true;
        }
        // (asleep within a few cells of it, on a floor about level with it: given the time to wake)
        if (!awake && std::abs(slog.mY - y) <= 45 && std::abs(slog.mX - x) <= 150 && hung < 30)
        {
            return true;
        }
    }
    (void) half;
    return false;
}

bool GoToTask::DrivenOn(const Bot& bot, s32 node)
{
    // At a run from Slogs, and where he stands a drill is on its way to: there is no waiting here for anything. (The
    // Executive Office of Bonewerkz: the platform at 1637,100, whose drill his coming up sets going, with four
    // Slogs under it. Not on a ledge nothing comes along: in the first boiler the wait for a Slog's leap at the
    // ledge's far end is what gives the drill under it the time to have the Slogs.)
    const World& world = bot.GetWorld();
    if (!world.mFleeing || node < 0)
    {
        return false;
    }
    const NavNode& n = bot.Nav().Nodes()[node];
    for (const SweepAt& sweep : world.mSweeps)
    {
        if (sweep.mHalf == n.mHalf && sweep.Hits(0, 250, n.mX - 12, n.mY - (n.mHalf ? 30 : 60), n.mX + 12, n.mY))
        {
            return true;
        }
    }
    return false;
}

bool GoToTask::SpeechShows(const NavGraph& nav, s32 x, s32 y, bool facingLeft)
{
    return !nav.ZCovered(x, y, facingLeft ? -26 : -13, facingLeft ? 13 : 26, 53);
}

s32 GoToTask::LeadWalkFrames(s32 dist)
{
    return 3 + dist * 9 / 25;
}

bool GoToTask::StepStaysInCover(const NavGraph& nav, s32 toX, s32 toY, s32 fromX, s32 fromY)
{
    return toY == fromY && nav.ZCovered(fromX, fromY, -13, 13, 53) && nav.ZCovered(toX, toY, -13, 13, 53);
}

bool GoToTask::LeadRunStop(const NavGraph& nav, s32 x, s32 y, s32 dist)
{
    // The short run carries him 100 px (held 6 frames; held 5 it is the same): a stop of it is a place 100 px on where his whole box is in one cover
    return dist == 100 && nav.ZCovered(x, y, -13, 13, 53);
}

bool GoToTask::LeadHoldKeeps(bool owned, s32 holdSince, bool settled)
{
    return owned && holdSince >= 0 && !settled;
}

bool GoToTask::LeadWordDue(s32 now, s32 holdSince, s32 wordAt)
{
    return wordAt < holdSince ? now - holdSince >= 100 : now - wordAt >= 250;
}

s32 GoToTask::LeadRunFrames(s32 dist)
{
    // (measured: run held 6 frames for 4 cells rests on the cell after 22 frames; no run to rest in under 3 cells)
    return dist >= 50 && dist <= 125 ? 16 + dist / 16 : -1;
}

s32 GoToTask::LeadChoose(s32 certain, s32 runFrames, s32 walkFrames)
{
    if (walkFrames >= 0 && certain >= walkFrames + kLeadMargin)
    {
        return 1;
    }
    if (runFrames >= 0 && certain >= runFrames + kLeadMargin)
    {
        return 2;
    }
    return 0;
}

// (Task.hpp) FeeCo's path 4, the hoist down from the cover of 1212,620: 34 frames hanging and falling, then at 1212,720 in the open the
// turn (12 frames) and the walk to the cover of 1262 (50 px at 2.5 a frame, 18..20), shot dead on arriving 76 frames after the
// leave was timed for 50 (fd4_s2t.trace f=280613..280689).
s32 GoToTask::OpenChainAfterLeap(const NavGraph& nav, const std::vector<s32>& path, std::size_t lead)
{
    if (lead >= path.size() || nav.Nodes()[nav.Edges()[path[lead]].mTo].mZCover)
    {
        return 0;
    }
    const NavEdge& leap = nav.Edges()[path[lead]];
    const s32 camera = nav.CameraOf(nav.Nodes()[leap.mTo].mX, nav.Nodes()[leap.mTo].mY - 5);
    s32 frames = 0;
    bool left = leap.mLeft;
    for (std::size_t i = lead + 1; i < path.size(); i++)
    {
        const NavEdge& e = nav.Edges()[path[i]];
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        if (e.mKind != EdgeKind::eWalk || nav.CameraOf(from.mX, from.mY - 5) != camera)
        {
            break;
        }
        if (e.mLeft != left)
        {
            frames += 12;
            left = e.mLeft;
        }
        frames += std::abs(to.mX - from.mX) * 100 / 250;
        if (to.mZCover)
        {
            break;
        }
    }
    return frames;
}

s32 GoToTask::SligComes(const Bot& bot, const NavGraph& nav, const NavNode& at, bool withStand)
{
    const s32 camW = nav.Input().mCamW;
    const s32 lo = (at.mX / camW) * camW;
    const s32 hi = lo + camW - 1;
    const s32 cell = NavGraph::GridStep(at.mHalf);
    s32 least = 9999;
    for (const SligAt& slig : bot.GetWorld().mSligs)
    {
        if (slig.mAsleep || slig.mPossessed || !slig.mSeen || slig.mHalf != at.mHalf || std::abs(slig.mY - at.mY) > 10 || slig.mBeatMin >= slig.mBeatMax)
        {
            continue;
        }
        // (it turns two cells short of its beat's ends)
        const s32 endLo = slig.mBeatMin + 2 * cell;
        const s32 endHi = slig.mBeatMax - 2 * cell;
        if (endHi < lo || endLo > hi || endHi - endLo < 2 * cell)
        {
            continue;
        }
        // (how far it walks until it is on his screen with its face to him)
        const auto onto = [lo, hi](s32 x)
        {
            return x < lo ? lo - x : x > hi ? x - hi : 0;
        };
        const bool toward = slig.mFacingLeft == (slig.mX > at.mX);
        s32 walk = onto(slig.mX);
        // (one that stands with its back to it may turn now, for all that can be told: only one that walks
        // away has the rest of its beat to go first)
        s32 stands = 0;
        if (!toward && slig.mMotion != 0 && slig.mMotion != 5)
        {
            const s32 end = slig.mFacingLeft ? std::min(slig.mX, endLo) : std::max(slig.mX, endHi);
            walk = std::abs(end - slig.mX) + onto(end);
            // (and at that end it stands as long as its beat has it stand there at least, then turns, 9 frames.
            // The Barracks' war room: the Slig of the floor at 1812 to 1912 stands 120 at its left end, and the
            // lever of 234 takes 130 frames from the ledge over it and back into the well.)
            stands = withStand ? (slig.mFacingLeft ? slig.mPauseLeft : slig.mPauseRight) + 9 : 0;
        }
        // (2.75 a frame; running, as it does for a while after a chant, 6.25)
        least = std::min(least, walk * 4 / (slig.mMotion == 4 ? 25 : 11) + (slig.mMotion == 4 ? 0 : stands));
    }
    return least;
}

// AE, saving them: whether he may step out of cover at hereX and walk to the next cover at coverX, which takes him `need` frames, with
// a Slig of his floor that has its back to him: it is not between him and the cover (that one is "ahead", and turns at its beat's end
// with him in front of it), and the frames before it can face him (SligBackFor: its walk to the end of its beat, its pause there and
// its turn) are at least `need`.
bool GoToTask::OutBehindItsBack(const SligAt& slig, s32 hereX, s32 coverX, s32 need, bool heard)
{
    // (a roll, a hop, a jump on its screen: heard, and it is round in 12 frames whatever its timer says)
    if (heard)
    {
        return false;
    }
    if ((slig.mX - hereX) * (coverX - hereX) > 0 && std::abs(slig.mX - hereX) <= std::abs(coverX - hereX) + 25)
    {
        return false;
    }
    return SligBackFor(slig, hereX) >= need;
}

// AE, saving them: a Slig of his floor that is off his screen can walk onto it (camX1..camX2) and face the place he is at (x) in fewer
// than `need` frames
bool GoToTask::ComesBackBefore(const SligAt& slig, s32 x, s32 camX1, s32 camX2, s32 need)
{
    if (slig.mBeatMax <= slig.mBeatMin)
    {
        return false;
    }
    // (one walking away from x has to get to its end, stand its pause there and turn (10 frames) before it is back: at least)
    const bool away = x < slig.mBeatMin ? !slig.mFacingLeft : x > slig.mBeatMax ? slig.mFacingLeft : false;
    const s32 turn = away ? std::max(0, slig.mFacingLeft ? slig.mPauseLeft : slig.mPauseRight) + 10 : 0;
    return slig.FramesUntilSees(x, camX1, camX2) + turn < need;
}

s32 GoToTask::FramesSeenFrom(const NavGraph& nav, const std::vector<s32>& path, std::size_t first, bool half, bool oneFloor, std::vector<SeenWindow>* windows)
{
    s32 t = 0;
    s32 floorY = 0;
    for (std::size_t k = first; k < path.size() && k < first + 8; k++)
    {
        const NavEdge& e = nav.Edges()[path[k]];
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        if (k > first && (from.mHidden || from.mHiddenStill))
        {
            break;
        }
        if (k == first)
        {
            floorY = from.mY;
        }
        const s32 dur = e.mKind == EdgeKind::eHoistUp || e.mKind == EdgeKind::eHoistDown ? 35 : e.mKind == EdgeKind::eWalk ? std::abs(to.mX - from.mX) * (half ? 1 : 1) / (half ? 1 : 2) + 5 : 25;
        if (windows)
        {
            windows->push_back({from.mY, t, t + dur});
            windows->push_back({to.mY, std::max(t, t + dur - 10), t + dur});
        }
        t += dur;
        if (e.mKind == EdgeKind::eWell || to.mHidden || to.mHiddenStill || (oneFloor && std::abs(to.mY - floorY) * (half ? 2 : 1) > 20))
        {
            break;
        }
    }
    return t;
}

bool GoToTask::SligBehindWayOn(const SligAt& slig, s32 landX, bool goesLeft)
{
    const s32 way = goesLeft ? -1 : 1;
    return slig.mMotion != 5 && (slig.mX - landX) * way < 0 && slig.mFacingLeft == (slig.mX < landX);
}

bool GoToTask::OpenOwns(Bot& bot, const std::vector<s32>& path, const OpenVerdict& v, const char* what, TaskStep& fail)
{
    const NavEdge& e0 = bot.Nav().Edges()[static_cast<std::size_t>(path[0])];
    const bool marked = bot.NoWindowMarked(e0);
    if (v.mBeamNever && !marked)
    {
        bot.MarkNoWindow(e0);
        fail = TaskStep::Failed(std::string("the beam is never away from a unit of the piece long enough: ") + what + " (open " + std::to_string(v.mFrames) + ")", FailWhy::eOther, FailFlag::kNoWindow);
        return false;
    }
    // (a marked edge, found no window in 4,000 frames, is dear to the planner so that another way is taken if there is one; where the Sligs' own
    // beats say a window can exist (v.mNever false) the step still waits for it as before: only a piece that can never be certain, or whose beam
    // can never be clear (marked once already), is left to the older rule. Mines 5: a window came 3,851 frames after the count; the older rule's blind
    // go before it was shot twice.)
    if (v.mNever)
    {
        if (!mOpenNeverLogged)
        {
            mOpenNeverLogged = true;
            bot.Log(std::string("no certain window can exist for ") + what + " (most " + std::to_string(v.mMost) + ", open " + std::to_string(v.mFrames) + (marked ? ", marked by an earlier wait" : "") + "): by its back");
        }
        return false;
    }
    return true;
}

s32 GoToTask::OpenEdgeFrames(const NavGraph& nav, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    switch (e.mKind)
    {
        case EdgeKind::eWalk:
            return OpenPiece::WalkFrames(to.mX - from.mX);
        case EdgeKind::eHoistDown:
            return OpenPiece::kLetDown;
        case EdgeKind::eHop:
            return to.mY > from.mY + 30 ? OpenPiece::kHopDown : OpenPiece::kStep;
        case EdgeKind::eFall:
            return OpenPiece::kFall;
        case EdgeKind::eHoistUp:
            return OpenPiece::kHoist;
        default:
            return OpenPiece::kStep;
    }
}

// The open piece of a path (see Task.hpp): its frames, the beam against them, and the Slig of that floor that can be on its screen soonest
GoToTask::OpenVerdict GoToTask::OpenPieceGo(const Bot& bot, const std::vector<s32>& path)
{
    OpenVerdict v;
    if (path.empty())
    {
        return v;
    }
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const NavNode& start = nav.Nodes()[nav.Edges()[path[0]].mFrom];
    const s32 scale = start.mHalf ? 2 : 1;
    s32 t = 0;
    s32 floorY = start.mY;
    s32 minX = start.mX;
    s32 maxX = start.mX;
    s32 lastX = start.mX;
    s32 lastY = start.mY;
    bool half = start.mHalf;
    // (what he cannot break off: the last frames of a drop, a hop or a let-down till he stands on the first cell, each cell of a walk, the
    // boarding of a car, the hoist up till he hangs. The beam is asked away from these, not from the walk's frames between where he can
    // stand still: Bot::BeamHolds and BeamRoll stop him there as before.)
    std::vector<World::BeamUnit> units;
    // (and the whole piece as comb8 asked the beam away from it: kept for where a Slig is on the floor, see below)
    std::vector<std::pair<s32, s32>> at;
    const s32 cellPx = NavGraph::GridStep(start.mHalf);
    for (std::size_t k = 0; k < path.size() && k < 8; k++)
    {
        const NavEdge& e = nav.Edges()[path[k]];
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        if (k > 0 && (from.mHidden || from.mHiddenStill || std::abs(from.mY - floorY) * scale > 20))
        {
            break;
        }
        const s32 dur = OpenEdgeFrames(nav, e);
        if (k == 0 && to.mY > from.mY + 30)
        {
            floorY = to.mY;
        }
        // (on the floor of the Sligs from the frame he comes down on it: the last frames of a drop)
        if (std::abs(to.mY - floorY) * scale <= 20)
        {
            const bool drop = e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eFall || to.mY > from.mY + 30;
            if (at.empty() || drop)
            {
                at.push_back({std::max(0, t + dur - 10), to.mX});
            }
            else
            {
                at.push_back({t, from.mX});
            }
            at.push_back({t + dur, to.mX});
            if (units.empty())
            {
                // (the first: only the last frames of it, till he stands on its cell)
                World::BeamUnit u;
                u.mDur = dur;
                u.mAt = {{std::max(0, dur - 10), to.mX}, {dur, to.mX}};
                units.push_back(u);
            }
            else if (e.mKind == EdgeKind::eWalk && cellPx > 0)
            {
                const s32 dx = to.mX - from.mX;
                const s32 cells = std::max<s32>(1, (std::abs(dx) + cellPx - 1) / cellPx);
                for (s32 c = 0; c < cells; c++)
                {
                    World::BeamUnit u;
                    const s32 f0 = dur * c / cells;
                    const s32 f1 = dur * (c + 1) / cells;
                    u.mDur = f1 - f0;
                    u.mAt = {{0, from.mX + dx * c / cells}, {u.mDur, from.mX + dx * (c + 1) / cells}};
                    units.push_back(u);
                }
            }
            else
            {
                World::BeamUnit u;
                u.mDur = dur;
                if (drop)
                {
                    u.mAt = {{std::max(0, dur - 10), to.mX}, {dur, to.mX}};
                }
                else if (e.mKind == EdgeKind::eHoistUp)
                {
                    u.mAt = {{std::max(0, dur - 18), from.mX}, {dur, to.mX}};
                }
                else
                {
                    u.mAt = {{0, from.mX}, {dur, to.mX}};
                }
                units.push_back(u);
            }
        }
        t += dur;
        half = to.mHalf;
        lastX = to.mX;
        lastY = to.mY;
        minX = std::min({minX, from.mX, to.mX});
        maxX = std::max({maxX, from.mX, to.mX});
        if (e.mKind == EdgeKind::eWell || to.mHidden || to.mHiddenStill)
        {
            break;
        }
    }
    // (a mine car at the end of it: boarding is 28 frames more, in the open, and then he is safe)
    for (const Entity& car : world.mEntities)
    {
        const s32 carX1 = car.mLive ? car.mLiveX - 25 : car.mX1;
        const s32 carX2 = car.mLive ? car.mLiveX + 25 : car.mX2;
        const s32 carY = car.mLive ? car.mLiveY : car.mY2;
        if (car.mKind == EntityKind::eMineCar && !car.mGone && lastX >= carX1 - 40 && lastX <= carX2 + 40 && std::abs(carY - lastY) <= 70)
        {
            t += OpenPiece::kBoardCar;
            World::BeamUnit u;
            at.push_back({t, lastX});
            const s32 board = OpenPiece::kBoardCar;
            u.mDur = board;
            u.mAt = {{0, lastX}, {board, lastX}};
            units.push_back(u);
            v.mCar = true;
            break;
        }
    }
    v.mFrames = t;
    const s32 camW = nav.Input().mCamW;
    OpenPiece::Screen screen;
    screen.mLo = minX / camW * camW;
    screen.mHi = maxX / camW * camW + camW;
    screen.mXa = minX;
    screen.mXb = maxX;
    std::vector<OpenPiece::Slig> sligs;
    for (const SligAt& s : world.mSligs)
    {
        if (s.mAsleep || s.mPossessed || s.mHalf != half || std::abs(s.mY - floorY) * scale > 45 || (bot.SavesMudokons() && RecruitTask::SligWalledOff(nav, s, lastX, floorY)))
        {
            continue;
        }
        s32 lo = 0;
        s32 hi = 0;
        bot.BeatOf(s, lo, hi);
        const OpenPiece::Slig z = OpenPiece::From(s, lo, hi);
        sligs.push_back(z);
        v.mMost = std::min(v.mMost, OpenPiece::MostCertain(z, screen));
    }
    v.mCertain = OpenPiece::FramesCertain(sligs, screen);
    // The beam: with no Slig on the floor only what he cannot break off is asked clear (BeamStands over the units; Bot::BeamHolds and BeamRoll
    // stop him in the walk between). Where a Slig is on the floor the whole piece is asked clear as before: a stop in the open for the beam
    // there was measured (Mines 5, 64 states) to be seen by the Slig and to set the detector's alarm off: the stands are not counted in.
    std::vector<s32> stands;
    const bool beamOk = world.BeamStands(floorY, half, units, OpenPiece::kBeamStandMost, stands);
    v.mBeamNever = !beamOk && sligs.empty();
    if (sligs.empty())
    {
        v.mBeam = beamOk && (stands.empty() || stands[0] == 0);
    }
    else
    {
        v.mBeam = world.BeamClearAlong(floorY, half, at);
    }
    v.mNever = v.mBeamNever || (!sligs.empty() && v.mMost < v.mFrames + OpenPiece::kMargin);
    v.mGo = v.mCertain >= v.mFrames + OpenPiece::kMargin && v.mBeam;
    return v;
}

bool GoToTask::TimedSligsClear(const World& world, const NavGraph& nav, s32 cur, const std::vector<s32>& path, std::string& why)
{
    const NavNode& start = nav.Nodes()[cur];
    const s32 cam = nav.CameraOf(start.mX, start.mY - 5);
    const s32 scale = start.mHalf ? 2 : 1;
    std::vector<SeenWindow> seen;
    FramesSeenFrom(nav, path, 0, start.mHalf, false, &seen);
    for (const SligAt& s : world.mSligs)
    {
        if (s.mAsleep || s.mPossessed || !s.mSeen || s.mHalf != start.mHalf || !OnATimer(s) || nav.CameraOf(s.mX, s.mY - 5) != cam || std::abs(s.mX - start.mX) > 400)
        {
            continue;
        }
        const bool back = s.mMotion == 0 && s.mFacingLeft == (s.mX < start.mX);
        for (const SeenWindow& w : seen)
        {
            if (std::abs(s.mY - w.mY) * scale > 20)
            {
                continue;
            }
            bool ok = false;
            if (back)
            {
                ok = s.mIdleLeftNow >= w.mTo + 5;
            }
            else if (s.mMotion == 0 && s.mIdleLeftNow > 0)
            {
                const s32 turned = s.mIdleLeftNow + 12;
                const s32 nextBack = std::max(0, s.mFacingLeft ? s.mPauseRight : s.mPauseLeft);
                ok = turned <= w.mFrom && turned + nextBack >= w.mTo + 5;
            }
            if (!ok)
            {
                why = "the Slig at " + std::to_string(s.mX) + "," + std::to_string(s.mY) + (back ? " has its back turned for " : " faces him for ") + std::to_string(s.mIdleLeftNow) + " frames, seen from " + std::to_string(w.mFrom) + " to " + std::to_string(w.mTo);
                return false;
            }
        }
    }
    return true;
}

s32 GoToTask::FloorLegSeen(const std::vector<FloorSlig>& sligs, const FloorLeg& leg, const std::function<s32(s32 x)>& camOf)
{
    // A Slig as it may be: walking (or not there yet, where the map starts it, to walk on that way), stood at an end of its
    // beat with that many frames of its pause left at least, or turning round from that way for that many frames (facing
    // the other way from kSligTurnFlip on).
    // Its x in ninths of a pixel: it walks 25 of them a frame.
    enum : u8
    {
        kWalk,
        kPause,
        kTurn,
        kHold
    };
    struct Maybe final
    {
        s32 mX9 = 0;
        s32 mWay = 1;
        u8 mPhase = kWalk;
        s32 mFrames = 0;
        bool operator<(const Maybe& o) const
        {
            return mX9 != o.mX9 ? mX9 < o.mX9 : mWay != o.mWay ? mWay < o.mWay : mPhase != o.mPhase ? mPhase < o.mPhase : mFrames < o.mFrames;
        }
        bool operator==(const Maybe& o) const
        {
            return mX9 == o.mX9 && mWay == o.mWay && mPhase == o.mPhase && mFrames == o.mFrames;
        }
    };
    std::vector<std::vector<Maybe>> now(sligs.size());
    for (std::size_t i = 0; i < sligs.size(); i++)
    {
        const SligAt& s = sligs[i].mSlig;
        const s32 way = s.mFacingLeft ? -1 : 1;
        const s32 x9 = s.mX * 9;
        if (sligs[i].mUnseen)
        {
            now[i].push_back({x9, way, kHold, 0});
        }
        // (Motion_1_StandToWalk, Motion_2_Walking)
        else if (s.mMotion == 1 || s.mMotion == 2)
        {
            now[i].push_back({x9, way, kWalk, 0});
        }
        // (Motion_5_TurnAroundStanding)
        else if (s.mMotion == 5)
        {
            now[i].push_back({x9, way, kTurn, 0});
        }
        // (Motion_18_WalkToStand: stopping at an end of its beat, its pause begun, some ten frames of it gone by the time it
        // stands)
        else if (s.mMotion == 18)
        {
            now[i].push_back({x9, way, kPause, std::max(0, (way > 0 ? s.mPauseRight : s.mPauseLeft) - 10)});
        }
        else if (s.mPauseLeftNow > 0 || s.mIdleLeftNow > 0)
        {
            now[i].push_back({x9, way, kPause, std::max(s.mPauseLeftNow, s.mIdleLeftNow)});
        }
        // (stood, nothing known of how long: turned already and about to walk on the way it faces, or about to turn)
        else
        {
            now[i].push_back({x9, way, kPause, 0});
            now[i].push_back({x9, way, kWalk, 0});
        }
    }
    const s32 dist = std::abs(leg.mToX - leg.mFromX);
    const s32 dir = leg.mToX >= leg.mFromX ? 1 : -1;
    const s32 speed = std::max(1, leg.mSpeed100);
    const s32 there = leg.mStart + (dist * 100 + speed - 1) / speed;
    const s32 horizon = there + leg.mAfter;
    for (s32 t = 0; t <= horizon; t++)
    {
        const s32 moved = std::min(dist, std::max(0, t - leg.mStart) * speed / 100);
        const s32 abeX = leg.mFromX + dir * moved;
        // (in the shadow he left, as he sets off, and in the one he gets to)
        const bool open = t >= 2 && (t <= there || leg.mAfter > 0);
        const s32 abeCam = camOf(abeX);
        const bool heard = leg.mNoisy && t <= there;
        for (std::size_t i = 0; (open || heard) && i < sligs.size(); i++)
        {
            for (const Maybe& m : now[i])
            {
                const s32 x = m.mX9 / 9;
                if (m.mPhase == kHold || camOf(x) != abeCam)
                {
                    continue;
                }
                if (heard)
                {
                    return t;
                }
                const s32 faces = m.mPhase == kTurn && m.mFrames >= kSligTurnFlip ? -m.mWay : m.mWay;
                if ((faces < 0 && abeX <= x + 5) || (faces > 0 && abeX >= x - 5))
                {
                    return t;
                }
            }
        }
        // The next frame
        for (std::size_t i = 0; i < sligs.size(); i++)
        {
            const FloorSlig& f = sligs[i];
            std::vector<Maybe> next;
            next.reserve(now[i].size() + 4);
            for (const Maybe& m : now[i])
            {
                switch (m.mPhase)
                {
                    case kWalk:
                    {
                        Maybe w = m;
                        w.mX9 += m.mWay * kSligWalk9;
                        const s32 end9 = (m.mWay > 0 ? f.mRightEnd : f.mLeftEnd) * 9;
                        const s32 soon9 = (m.mWay > 0 ? f.mRightSoon : f.mLeftSoon) * 9;
                        const s32 pause = m.mWay > 0 ? f.mSlig.mPauseRight : f.mSlig.mPauseLeft;
                        if ((m.mWay > 0 && w.mX9 >= end9) || (m.mWay < 0 && w.mX9 <= end9))
                        {
                            w.mX9 = end9;
                            w.mPhase = kPause;
                            w.mFrames = pause;
                        }
                        else if ((m.mWay > 0 && w.mX9 >= soon9) || (m.mWay < 0 && w.mX9 <= soon9))
                        {
                            next.push_back({w.mX9, m.mWay, kPause, pause});
                        }
                        next.push_back(w);
                        break;
                    }
                    case kPause:
                    {
                        // (past its least, it may go on for the rest of its longest, as frames below 0; with no longest known,
                        // for ever. Unbounded, the one Slig left of 1205..1420 was always taken to be able to see him on
                        // his way back from 2037, s27 build 20)
                        const s32 longest = m.mWay > 0 ? f.mSlig.mPauseRightMax : f.mSlig.mPauseLeftMax;
                        const s32 least = m.mWay > 0 ? f.mSlig.mPauseRight : f.mSlig.mPauseLeft;
                        const s32 more = longest > 0 && longest >= least ? longest - least : -1;
                        Maybe p = m;
                        p.mFrames = more < 0 ? std::max(0, m.mFrames - 1) : m.mFrames - 1;
                        if (more < 0 || m.mFrames > -more)
                        {
                            next.push_back(p);
                        }
                        if (m.mFrames <= 0)
                        {
                            next.push_back({m.mX9, m.mWay, kTurn, 0});
                        }
                        break;
                    }
                    case kTurn:
                    {
                        if (m.mFrames + 1 < kSligTurnMax)
                        {
                            next.push_back({m.mX9, m.mWay, kTurn, m.mFrames + 1});
                        }
                        if (m.mFrames + 1 >= kSligTurnMin)
                        {
                            next.push_back({m.mX9, -m.mWay, kWalk, 0});
                        }
                        break;
                    }
                    case kHold:
                    {
                        // (it comes on as he gets onto its screen, and walks off the way it faces)
                        next.push_back(camOf(m.mX9 / 9) == abeCam ? Maybe{m.mX9, m.mWay, kWalk, 0} : m);
                        break;
                    }
                }
            }
            std::sort(next.begin(), next.end());
            next.erase(std::unique(next.begin(), next.end()), next.end());
            now[i] = std::move(next);
        }
    }
    return -1;
}

bool GoToTask::ShutAway(const NavGraph& nav, const World& world, const Entity& mud, s32 abeNode, const std::map<s32, s32>* over)
{
    if (abeNode < 0 || !mud.mLive)
    {
        return false;
    }
    const s32 from = nav.NodeAt(mud.mLiveX, mud.mLiveY, mud.mHalf, 20);
    if (from < 0 || from == abeNode)
    {
        return false;
    }
    std::vector<s32> way;
    return !nav.FindPath(from, abeNode, [&nav, &world, over](const NavEdge& e) -> s32
                         {
                             if (e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eFall && e.mKind != EdgeKind::eLift)
                             {
                                 return -1;
                             }
                             s32 sw = 0;
                             s32 value = 0;
                             if (!nav.Condition(e, &sw, &value) || sw <= 1)
                             {
                                 return e.mCost;
                             }
                             const auto it = over ? over->find(sw) : std::map<s32, s32>::const_iterator();
                             const s32 now = over && it != over->end() ? it->second : world.Switch(sw);
                             return now != value ? -1 : e.mCost;
                         },
                         way);
}

bool GoToTask::AoSleeperOnScreen(const NavGraph& nav, const World& world, s32 x, s32 y)
{
    for (const SligAt& slig : world.Threats())
    {
        if (slig.mAsleep && !slig.mPossessed && nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(x, y - 5))
        {
            return true;
        }
    }
    return false;
}

bool GoToTask::SlogAheadOfLandWalk(const std::vector<SlogAt>& slogs, s32 x, s32 y, bool half, bool left)
{
    const s32 scale = half ? 2 : 1;
    for (const SlogAt& slog : slogs)
    {
        if (slog.mAsleep || slog.mHalf != half || std::abs(slog.mY - y) * scale > 30)
        {
            continue;
        }
        const s32 ahead = left ? x - slog.mX : slog.mX - x;
        // (ahead of him, or level with him within a cell)
        if (ahead > -25 && ahead <= 250)
        {
            return true;
        }
    }
    return false;
}

u32 GoToTask::LandWalkBits(const NavEdge* next)
{
    if (!next || next->mKind != EdgeKind::eWalk)
    {
        return 0;
    }
    return next->mLeft ? Btn::eLeft : Btn::eRight;
}

bool GoToTask::WalkInGot(const SweepAt& sweep, s32 hereX, s32 nextX, s32 y, s32 tall)
{
    return sweep.Hits(0, 9, hereX - 6, y - tall, hereX + 6, y) || sweep.Hits(9, 18, nextX - 6, y - tall, nextX + 6, y);
}

s32 GoToTask::FetchStand(const NavGraph& nav, const NavEdge& fall, s32 line, bool half)
{
    const s32 dir = fall.mLeft ? -1 : 1;
    const s32 endX = nav.Nodes()[fall.mFrom].mX;
    s32 stand = -1;
    for (s32 k = 0; k < static_cast<s32>(nav.Nodes().size()); k++)
    {
        const NavNode& n = nav.Nodes()[k];
        if (n.mLine == line && n.mHalf == half && (n.mX - endX) * dir >= 36 && (stand < 0 || (n.mX - nav.Nodes()[stand].mX) * dir < 0))
        {
            stand = k;
        }
    }
    return stand;
}

} // namespace BotAe
