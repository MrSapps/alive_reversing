#include <cmath>
#include "../Actions/TaskBase.hpp"
#include "GoTo.hpp"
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

namespace Bot {

bool GoToTask::ZShooterAbout(const NavGraph& nav, const World& world, s32 x, s32 y)
{
    const s32 cam = nav.CameraOf(x, y - 5);
    bool any = false;
    for (const SligAt& slig : world.mSligs)
    {
        // (not one asleep: it shoots nobody. Bonewerkz' path 2: fifteen hundred frames in a cover watching two
        // Sligs sleep.)
        any = any || (slig.mZShoot && !slig.mPossessed && !slig.mAsleep && nav.CameraOf(slig.mX, slig.mY - 5) == cam);
    }
    return any;
}

void GoToTask::ZStance(Bot& bot, const NavGraph& nav, s32 cur, bool up, s32 edge, const char* why)
{
    return;
    const NavEdge& e = nav.Edges()[edge];
    const NavNode& from = nav.Nodes()[e.mFrom];
    const NavNode& to = nav.Nodes()[e.mTo];
    const std::string said = std::string(up ? "up" : "down") + " in the cover at " + std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + " (" + why + ") for " + EdgeKindName(e.mKind) + " " +
                             std::to_string(from.mX) + "," + std::to_string(from.mY) + "->" + std::to_string(to.mX) + "," + std::to_string(to.mY);
    if (said != mZStanceSaid)
    {
        mZStanceSaid = said;
        bot.Log(said);
    }
    if (mZStanceAt != cur)
    {
        mZStanceAt = cur;
        mZStanceFlips = 0;
        mZStanceEdge = -1;
        mZStanceUpEdge = -1;
    }
    else if (mZStanceEdge >= 0 && up != mZStanceUp && edge != mZStanceEdge)
    {
        mZStanceFlips++;
    }
    if (up)
    {
        mZStanceUpEdge = edge;
    }
    mZStanceUp = up;
    mZStanceEdge = edge;
    // (the Barracks' Block 1, path 10: in the cover at 2212,460 stood up for the running jump to 2337,400 and crouched
    // again for the walk left, for good: every rescue timed out)
    if (mZStanceFlips >= 3 && mZStanceUpEdge >= 0 && mZAvoid.insert(mZStanceUpEdge).second)
    {
        const NavEdge& u = nav.Edges()[mZStanceUpEdge];
        bot.Log("up and down in the cover at " + std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + " for two ways: the " + EdgeKindName(u.mKind) + " from " +
                std::to_string(nav.Nodes()[u.mFrom].mX) + "," + std::to_string(nav.Nodes()[u.mFrom].mY) + " left out, the way he crouches for kept");
        mZStanceFlips = 0;
        if (mZCoverCur < 0)
        {
            mZCoverCur = cur;
        }
    }
}

// (AE: where a Greeter on patrol is at each of the next frames if it does not stop, the way it heads then (0 turning), and where
// its beam is from it: it goes 3 a frame and turns at its beat's ends (the Scrab bounds of its floor, some 23 in from
// their middles; about 10 frames to turn), and the beam sweeps 75 either side of it at 2 a frame, waiting 16 at each
// end. False where its beam is not seen. Measured on FeeCo's path 10, bk/runs/gr.)
static bool GreeterForecast(const World& world, const Entity& g, s32 frames, std::vector<s32>& gAt, std::vector<s32>& hAt, std::vector<s32>& relAt)
{
    const BeamAt* beam = nullptr;
    for (const BeamAt& b : world.mBeams)
    {
        if (b.mDrift256 != 0 && b.mHalf == g.mHalf && std::abs((b.mMinX + b.mMaxX) / 2 - g.mLiveX) <= 4)
        {
            beam = &b;
        }
    }
    if (!beam)
    {
        return false;
    }
    s32 leftEnd = -100000;
    s32 rightEnd = 100000;
    for (const std::pair<s32, s32>& b : world.mScrabBoundsLeft)
    {
        if (std::abs(b.second - g.mLiveY) <= 30 && b.first < g.mLiveX)
        {
            leftEnd = std::max(leftEnd, b.first + 23);
        }
    }
    for (const std::pair<s32, s32>& b : world.mScrabBoundsRight)
    {
        if (std::abs(b.second - g.mLiveY) <= 30 && b.first > g.mLiveX)
        {
            rightEnd = std::min(rightEnd, b.first - 23);
        }
    }
    gAt.clear();
    hAt.clear();
    relAt.clear();
    s32 gx = g.mLiveX;
    s32 h = g.mLiveFacingLeft ? -1 : 1;
    s32 turn = g.mState == 1 ? 10 : 0;
    // (and it stops to speak once its timer is past, on patrol: some 10 frames, Greeter::RandomishSpeak; then not again for
    // 160 at least)
    s32 speakIn = g.mSpeakIn;
    s32 speaking = g.mState == 2 ? 10 : 0;
    const s32 owner = (beam->mMinX + beam->mMaxX) / 2;
    s32 rel = (beam->mX1 + beam->mX2) / 2 + 2 - owner;
    s32 rv = beam->mVel256 / 256;
    s32 pause = beam->mPause;
    for (s32 t = 0; t <= frames; t++)
    {
        gAt.push_back(gx);
        // (0 while it turns: what its beam sees then is forgotten at the turn's end, Greeter's eBrain_1_PatrolTurn)
        hAt.push_back(turn > 0 ? 0 : h);
        relAt.push_back(rel - 2);
        speakIn--;
        if (speaking > 0)
        {
            speaking--;
        }
        else if (turn > 0)
        {
            if (--turn == 0)
            {
                h = -h;
            }
        }
        else if (speakIn < 0 && speakIn > -100000)
        {
            speaking = 10;
            speakIn = -100000;
        }
        else
        {
            gx += 3 * h;
            if ((h > 0 && gx >= rightEnd) || (h < 0 && gx <= leftEnd))
            {
                turn = 10;
            }
        }
        if (pause > 0)
        {
            pause--;
        }
        else
        {
            rel += rv;
            if ((rv > 0 && rel >= 75) || (rv < 0 && rel <= -75))
            {
                rv = -rv;
                pause = beam->mEndPause + 1;
            }
        }
    }
    return true;
}

bool GoToTask::ZWatched(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, s32 cur, TaskStep& step)
{
    const AbeState& abe = bot.Abe();
    const NavNode& here = nav.Nodes()[cur];
    if (here.mHalf || path.empty() || bot.GetWorld().mInvisible)
    {
        return false;
    }
    // (AO, on the beast: no crouching in a cover, down gets him off it, nor stopping under their fire. Such a screen is ridden
    // over at a run, Next. Scrabania's path 6: walked into the cover at 3437 riding and down there, off the beast, then
    // calling it from 3387 for 15,000 frames.)
    return false;
    const s32 cam = nav.CameraOf(here.mX, here.mY - 5);
    bool any = ZShooterAbout(nav, bot.GetWorld(), here.mX, here.mY);
    // (with a bone out for Slogs they are not waited for: it is eaten in less time than that. What it was
    // thrown for was timed by them before it was thrown, FeedSlogsTask.)
    // (on the Slogs' own floor, that is: over it he still has the time)
    for (const Entity& e : bot.GetWorld().mEntities)
    {
        if (any && e.mKind == EntityKind::eSlog && !e.mGone && e.mInputs[3] > e.mInputs[2] && here.mX >= e.mInputs[2] && here.mX <= e.mInputs[3] && std::abs(here.mY - e.mInputs[4]) <= 10 && bot.GetWorld().Switch(e.mSwitch) != 0)
        {
            any = false;
        }
    }
    // Landed where the leap was timed to end crouched: down
    if (any && mZCrouchAt == cur && abe.Settled() && abe.mMove == Move::eIdle)
    {
        mZCrouchAt = -1;
        step = TaskStep::Do(Prim::Press(Btn::eDown));
        return true;
    }
    if (mZCrouchAt >= 0 && mZCrouchAt != cur && cur != mZSideAt && abe.Settled() && abe.mOnGround && abe.mMove != Move::eHang)
    {
        mZCrouchAt = -1;
    }
    const NavEdge& first = nav.Edges()[path[0]];
    if (any && mZLeapt && mZSideX != 0 && cur == mZSideAt && here.mX != mZSideX)
    {
        // Landed where the next leap starts: into the cover beside it first
        if (!abe.Settled())
        {
            mSteps--;
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        step = TaskStep::Do(Prim::MoveTo(mZSideX, Gait::eWalk));
        return true;
    }
    if (cur != mZSideAt && here.mZCover)
    {
        mZSideX = 0;
        mZSideAt = -1;
    }
    if (any && (here.mZCover || here.mZLow) && cur != mZCoverCur)
    {
        // (from the open: a step within the cover is the same stay in it)
        // (AE, saving Mudokons: nor a cover a roll or more from the last: another cover, whose ways out are its own. Necrum's
        // path 2, Secret 11: settled for the hop at 1262 (ZLeap's mZSettle), he went on from cover to cover over two screens
        // still settled, and at 1687 the hoist up at 1762 under three Sligs' eyes was taken without looking for the one at
        // 1812, which starts and ends in a cover.)
        if (mZCoverCur < 0)
        {
            mZArrived = static_cast<s32>(abe.mFrame);
            mZAvoid.clear();
            mZSettle = false;
            mZBest = -1;
        }
        mZCoverCur = cur;
    }
    // Hurt and in cover: there until it is over, whatever the way on is
    // (not with a Greeter after him: GreeterGo)
    if (any && !mHurry && !bot.GreeterGoing() && abe.mHealthFp < 0x10000 && abe.Settled() && (here.mZCover || (here.mZLow && abe.mMove == Move::eCrouch)))
    {
        if (mZSaid != 1)
        {
            mZSaid = 1;
            bot.Log("hurt: in cover from the Sligs in the background until that is over");
        }
        mSteps--;
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    else if (!here.mZCover && !here.mZLow)
    {
        mZCoverCur = -1;
    }
    // (AE, saving them, the Barracks: a leap that starts in the open, stood a cell or two short of a cover on this floor:
    // back into it first, so that the walk out and the leap are timed together from there (the walk on, below). Block 1,
    // path 10: led Mudokon#5017 off from 912,340, a cell out of the cover of 900..1014, by the drop to 887,420 with no
    // look at the Slig of 1055 that was shooting, and shot dead. Only leading: on his own the leaps from 2012,380 and
    // 912,340 stepped back for were given up from the cover, where in the open they had been made.)
    const bool leapFirst = first.mKind == EdgeKind::eHop || first.mKind == EdgeKind::eFall || first.mKind == EdgeKind::eHoistDown || first.mKind == EdgeKind::eHoistUp || first.mKind == EdgeKind::eRunJump;
    if (any && !mHurry && (first.mKind == EdgeKind::eHop || first.mKind == EdgeKind::eFall || first.mKind == EdgeKind::eHoistDown || first.mKind == EdgeKind::eHoistUp || first.mKind == EdgeKind::eRunJump || first.mKind == EdgeKind::eLift))
    {
        // (or crouched under a low one: up first, which is 11 frames stood in the open before the leap, timed
        // with it. FeeCo's path 4, off the far edge of the platform at 887,380: up and off as it came, he was
        // shot in the air by the Slig that had just turned.)
        // (low: what hides him crouched where he is, whatever the cell is marked as)
        return (nav.Nodes()[cur].mZCover || (bot.Abe().mMove == Move::eCrouch && (nav.Nodes()[cur].mZLow || nav.ZCovered(here.mX, here.mY, -13, 13, 34)))) && ZLeap(bot, nav, path, cur, 0, step);
    }
    if (!any || mHurry || (first.mKind != EdgeKind::eWalk && first.mKind != EdgeKind::eRoll))
    {
        return false;
    }
    const auto safe = [&](const NavNode& n)
    {
        return n.mZCover || nav.CameraOf(n.mX, n.mY - 5) != cam;
    };
    const auto to = [&](std::size_t i) -> const NavNode&
    {
        return nav.Nodes()[nav.Edges()[path[i]].mTo];
    };
    // The cells ahead on this floor, the same way
    std::size_t run = 0;
    while (run < path.size() && (nav.Edges()[path[run]].mKind == EdgeKind::eWalk || nav.Edges()[path[run]].mKind == EdgeKind::eRoll) && nav.Edges()[path[run]].mLeft == first.mLeft)
    {
        run++;
    }
    std::size_t open = 0;
    while (open < run && safe(to(open)))
    {
        open++;
    }
    if (safe(here))
    {
        mZLeapt = false;
    }
    if (safe(here) && open == run)
    {
        return false;
    }
    // (with no cover where he is nor on the way ahead there is nothing to go between: as ever then. The
    // Mudanchee trial's last room has such a Slig over a floor he only runs along and drops off.)
    bool cover = here.mZCover || here.mZLow;
    for (std::size_t i = 0; i < run; i++)
    {
        cover = cover || to(i).mZCover || to(i).mZLow;
    }
    if (!cover)
    {
        return false;
    }
    if (safe(here) && open > 0)
    {
        if (abe.mMove == Move::eCrouch)
        {
            return false;
        }
        step = TaskStep::Do(Prim::MoveTo(to(open - 1).mX, Gait::eWalk));
        return true;
    }
    // The open ahead, as far as the next cover (or the end of the floor's run)
    std::size_t far = 0;
    while (far + 1 < run && !safe(to(far)) && !to(far).mZLow)
    {
        far++;
    }
    if (!safe(here) && mZLeapt && far < 3 && safe(to(far)) && abe.mMove != Move::eCrouch)
    {
        // Landed a step or two short of the cover the leap was timed for: straight into it, as far as he can
        // walk (under a low one he rolls the rest, below)
        std::size_t walk = 0;
        while (walk <= far && nav.Edges()[path[walk]].mKind == EdgeKind::eWalk)
        {
            walk++;
        }
        if (walk > 0)
        {
            step = TaskStep::Do(Prim::MoveTo(to(walk - 1).mX, Gait::eWalk));
            return true;
        }
    }
    // (under a low cover he is only out of sight crouched)
    const bool hid = safe(here) || (here.mZLow && abe.mMove == Move::eCrouch);
    // A hop, a drop or a hoist at the end of the floor ahead with no cover before it: all of it at once, timed
    // from here. A cell or two from a cover he stands in are walked, more is rolled.
    const bool leapNext = run < path.size() && far + 1 == run && !safe(to(far)) && !to(far).mZLow &&
                          (nav.Edges()[path[run]].mKind == EdgeKind::eHop || nav.Edges()[path[run]].mKind == EdgeKind::eFall || nav.Edges()[path[run]].mKind == EdgeKind::eHoistDown || nav.Edges()[path[run]].mKind == EdgeKind::eHoistUp || nav.Edges()[path[run]].mKind == EdgeKind::eRunJump);
    if (hid && leapNext && here.mZCover && run <= 2 && abe.mMove != Move::eCrouch)
    {
        return ZLeap(bot, nav, path, cur, run, step);
    }
    if (!hid)
    {
        // Out in it: crouched, and on to that cover as they let him
        // (not where down is the way down a hoist: a step on first. The rifle range's fourth screen, 1362,420.)
        bool hoist = false;
        for (const NavEdge& e : nav.Edges())
        {
            hoist = hoist || (e.mFrom == cur && e.mKind == EdgeKind::eHoistDown);
        }
        if (abe.mMove == Move::eIdle && hoist && abe.Settled())
        {
            step = TaskStep::Do(Prim::MoveTo(to(0).mX, Gait::eWalk));
            return true;
        }
        if (abe.mMove == Move::eIdle)
        {
            ZStance(bot, nav, cur, false, path[0], "out in the open");
            step = TaskStep::Do(Prim::Press(Btn::eDown));
            return true;
        }
        if (abe.mMove != Move::eCrouch)
        {
            mSteps--;
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        return ZMove(bot, nav, path, cur, far, step);
    }
    const auto wait = [&](s32 said, const std::string& what)
    {
        if (mZSaid != said)
        {
            mZSaid = said;
            bot.Log(what);
        }
        mSteps--;
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    };
    if (!abe.Settled())
    {
        return wait(mZSaid, "");
    }
    if (abe.mMove == Move::eCrouch && abe.mFacingLeft != first.mLeft)
    {
        ZStance(bot, nav, cur, true, path[0], "to turn");
        step = TaskStep::Do(Prim::Press(Btn::eUp));
        return true;
    }
    if (abe.mMove == Move::eIdle && abe.mFacingLeft != first.mLeft)
    {
        step = TaskStep::Do(Prim::Face(first.mLeft));
        return true;
    }
    // (on a lift, or at the top of a hoist, down is no crouch: walked from there. The rifle range's last screen,
    // off the lift at 612,480: he held on to the lift for good.)
    bool noCrouch = here.mLiftStop >= 0;
    for (const NavEdge& e : nav.Edges())
    {
        noCrouch = noCrouch || (e.mFrom == cur && e.mKind == EdgeKind::eHoistDown);
    }
    if (abe.mMove == Move::eIdle && noCrouch)
    {
        return ZWalk(bot, nav, path, cur, far, step);
    }
    if (abe.mMove == Move::eIdle)
    {
        ZStance(bot, nav, cur, false, path[0], "to wait");
        step = TaskStep::Do(Prim::Press(Btn::eDown));
        return true;
    }
    if (abe.mMove != Move::eCrouch)
    {
        return wait(mZSaid, "");
    }
    if (abe.mHealthFp < 0x10000)
    {
        return wait(1, "hurt: in cover from the Sligs in the background until that is over");
    }
    const SligCycle& cycle = bot.GetSligCycle();
    // (a period and the stretch that has to match it, twice over for one that is slow to come round)
    // (not for ever: Sligs whose beat takes them off the screen are never watched for long enough at a stretch, and
    // after a while he goes by what they are doing as he looks. Bonewerkz' path 1, the two over 3275 to 3624: he
    // sat in the cover at 3437 for seven thousand frames.)
    if (!cycle.Known() && cycle.Watched() < 700 && static_cast<s32>(abe.mFrame) - mZArrived < kZWatchMost)
    {
        return wait(2, "watching the Sligs in the background from cover");
    }
    if (leapNext && cycle.Known())
    {
        return ZLeap(bot, nav, path, cur, run, step);
    }
    return ZMove(bot, nav, path, cur, far, step);
}

// (seenEnds: where they were seen to turn, for ZHoldForTalk alone. In the way's covers too, it sent FeeCo's path 4 at
// 1287,720 another way, 2,000 frames later into the Slogs' floor, and a death there, nec/s22f34.)
bool ZBacksTurnedFor(Bot& bot, const NavGraph& nav, const NavNode& here, s32 need, bool seenEnds)
{
    bool clear = true;
    for (const SligAt& slig : bot.GetWorld().mSligs)
    {
        if (!slig.mZShoot || slig.mPossessed || nav.CameraOf(slig.mX, slig.mY - 5) != nav.CameraOf(here.mX, here.mY - 5))
        {
            continue;
        }
        // (Motion_5_TurnAroundStanding: about to face the other way)
        const bool away = slig.mFacingLeft != (here.mX < slig.mX) && slig.mMotion != 5;
        s32 beatMin = slig.mBeatMin;
        s32 beatMax = slig.mBeatMax;
        // (AE, saving them: where it was seen to turn, when that is short of the beat's end. Secret 22: the Slig of the
        // background floor of 430 turned at 459 with 442 worked out, faced Abe 35 frames early and shot the Mudokon of 562
        // as he walked back from it, s22/var/d19.)
        const auto seen = bot.SligTurnsSeen().end();
        if (seen != bot.SligTurnsSeen().end() && beatMax > beatMin)
        {
            beatMin = seen->second[0] != 0 ? std::max(beatMin, seen->second[0]) : beatMin;
            beatMax = seen->second[1] != 0 ? std::min(beatMax, seen->second[1]) : beatMax;
        }
        const s32 ahead = beatMax > beatMin ? std::max(0, slig.mFacingLeft ? slig.mX - beatMin : beatMax - slig.mX) : 0;
        // (and at that end it stands for its pause at the least, then turns, some 10 frames, before it faces
        // him)
        // (AE, saving them: and then it waits its delay before it shoots, the path's z_shoot_delay (Slig.cpp, field_120_timer).
        // FeeCo's path 4 under Secret 21's well: beats of 52 and pauses of 10..20, never 59 frames away without it.)
        const s32 delay = 0;
        clear = clear && away && ahead * 10 / 16 + (slig.mFacingLeft ? slig.mPauseLeft : slig.mPauseRight) + 10 + delay >= need;
    }
    return clear;
}

bool GoToTask::ZLeap(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, s32 cur, std::size_t lead, TaskStep& step)
{
    const AbeState& abe = bot.Abe();
    const NavNode& here = nav.Nodes()[cur];
    const SligCycle& cycle = bot.GetSligCycle();
    const NavEdge& first = nav.Edges()[path[0]];
    const NavEdge& leap = nav.Edges()[path[lead]];
    const bool rolled = abe.mMove == Move::eCrouch;
    // (AE, saving them, the Brewery: leading, "follow me" again every 250 frames of the wait: a follower that stands idle
    // for 540 frames loses interest (Mudokon's field_17C_stand_idle_timer), and the watch alone is 700. Zulag 11's cured
    // #5000 at 1262,1440, under the Sligs of the background of 1365..1417: "the Mudokon keeps wandering off".)
    // (group 2, still the Brewery's: the followers' share of the Sligs' fire)
    const auto wait = [&](s32 said, const std::string& what)
    {
        if (mZSaid != said)
        {
            mZSaid = said;
            bot.Log(what);
        }
        mSteps--;
        const s32 now = static_cast<s32>(abe.mFrame);
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    };
    // (standing: the cover is one he fits in so, and the leap starts on the frame it is asked for)
    const bool lowStand = lead == 0 && abe.mMove == Move::eCrouch && !here.mZCover;
    // (AE, saving them: not under a low ceiling, where there is no standing up: the leap from there starts from the
    // crouch, NavGraph's roll into a running jump. Necrum's path 2, Secret 11: up was pressed at 1687,1780 for 4,800
    // frames.)
    if (lead == 0 && abe.mMove == Move::eCrouch && !lowStand)
    {
        ZStance(bot, nav, cur, true, path[0], "to leap");
        step = TaskStep::Do(Prim::Press(Btn::eUp));
        return true;
    }
    if (!abe.Settled() || (abe.mMove != Move::eIdle && abe.mMove != Move::eCrouch))
    {
        return wait(mZSaid, "");
    }
    if (!rolled && (lead > 0 || first.mKind == EdgeKind::eHop || first.mKind == EdgeKind::eFall) && abe.mFacingLeft != first.mLeft)
    {
        step = TaskStep::Do(Prim::Face(first.mLeft));
        return true;
    }
    // The way he has to face for the leap, where that is known (a hoist that is only climbed from one side)
    bool faced = false;
    bool faceLeft = false;
    if (leap.mKind == EdgeKind::eHop || leap.mKind == EdgeKind::eFall)
    {
        faced = true;
        faceLeft = leap.mLeft;
    }
    else if (leap.mFeature >= 0 && nav.Input().mFeatures[leap.mFeature].mKind == FeatureKind::eHoist && nav.Input().mFeatures[leap.mFeature].mDir != 2)
    {
        faced = true;
        faceLeft = nav.Input().mFeatures[leap.mFeature].mDir == 0;
    }
    if (lead == 0 && faced && abe.mFacingLeft != faceLeft)
    {
        step = TaskStep::Do(Prim::Face(faceLeft));
        return true;
    }
    if (abe.mHealthFp < 0x10000)
    {
        return wait(1, "hurt: in cover from the Sligs in the background until that is over");
    }
    if (!cycle.Known())
    {
        // (they are put off their beat when they shoot: until it is known again, for as long as that can take)
        if (cycle.Watched() < 700 || static_cast<s32>(abe.mFrame) - mZArrived < 700)
        {
            return wait(2, "watching the Sligs in the background from cover");
        }
        // Not known, and it may never be: they stand at the ends of their beats for a time that is drawn
        // (Slig's pause), and one that has shot is off its beat. What is known is the game's rule (Slig.cpp,
        // Brain_21_Walking and the others): one shoots when it faces him, walking or not. So he goes when each
        // of them has its back to him and, at 1.6 a frame, has the frames he needs before it can face him
        // again: its walk to the end of its beat ahead, its pause there and its turn. (The walkthrough, of FeeCo's paths 9 and 4: "while the Sligs in the background are
        // moving to the right", "all while the Sligs are facing right".)
        // (what he needs: the cells walked to the leap at 9 each, the throw or the getting up before it, and
        // some 30 for a hop, a drop or the first of a hoist, until he is in the next cover)
        // (AE, saving them: a hoist down is in the open the whole of its 34 frames and the step on to it some 12. FeeCo's
        // path 4, the way back from Secret 21: from the cover at 1412,620 down the hoist at 1387, hurt on it.)
        // (AE, saving them, the Brewery: and the ones following him come out after him, a few steps behind, and are shot at
        // with him: theirs too. Zulag 11's first screen, out of the cover at 1262,1440 with 39 frames for himself.)
        bool lag = false;
        for (const Entity& m : NoneOf<Entity>())
        {
            lag = lag || (m.mKind == EntityKind::eMudokon && m.mLive && !m.mGone && m.mFollowing && std::abs(m.mLiveX - abe.mX) <= 150 && std::abs(m.mLiveY - abe.mY) <= 60);
        }
        // (AE, saving them, the Brewery, leading: and where he lands in the open, the cells walked on from there to the next cover,
        // theirs as well. Zulag 9's path 9, the fall from 1262,1440 to 1312,1500 and on in the open to the cover at 1512: a
        // follower was shot there with 39 frames had for the fall alone, nec/f_m11 (and Abe hurt, f_z2b))
        s32 openAfter = 0;
        if (lag)
        {
            // (on the camera he lands on: 1262,1440 is on the one above that of 1500)
            const NavNode& landed = nav.Nodes()[leap.mTo];
            for (std::size_t i = lead; i < path.size(); i++)
            {
                const NavNode& to = nav.Nodes()[nav.Edges()[path[i]].mTo];
                if (to.mZCover || nav.CameraOf(to.mX, to.mY - 5) != nav.CameraOf(landed.mX, landed.mY - 5))
                {
                    break;
                }
                openAfter += i == lead ? 0 : 9;
            }
        }
        // (AE, saving them: and where it lands him in the open, the turn and the walk on to the next cover, in the Sligs' sight as well,
        // not the leap alone: OpenChainAfterLeap. Not where the ones following were reckoned for already, lag.)
        const s32 chain = 0;
        const s32 need = 30 + mZHold + (lowStand ? 11 : 0) + 9 * static_cast<s32>(lead) + (0) + (lag ? 40 : 0) + openAfter + chain;
        const bool clear = ZBacksTurnedFor(bot, nav, here, need);
        if (!clear && mZAwayWaits < 3000)
        {
            mZAwayWaits++;
            return wait(3, "the Sligs in the background keep no beat: off when each walks away with far enough to go");
        }
        bot.Log(std::string(clear ? "each of the Sligs in the background walks away with " : "waited long enough for the Sligs in the background to walk away with ") + std::to_string(need) + " frames to go" + (lag ? " (open after " + std::to_string(openAfter) + ", " + std::to_string(path.size() - lead) + " edges on)" : ""));
        mZAwayWaits = 0;
        if (lowStand)
        {
            ZStance(bot, nav, cur, true, path[0], "to leap from the low cover, the backs turned");
            step = TaskStep::Do(Prim::Press(Btn::eUp));
            return true;
        }
        return false;
    }
    s32 periods = 0;
    for (s32 i = 0; i < cycle.Count(); i++)
    {
        periods = periods * 1000 + cycle.Period(i);
    }
    // (worked out again every so often while it waits: what they will do is only as good as what they did a
    // period ago)
    if (mZFrom != cur || mZPeriods != periods || static_cast<s32>(abe.mFrame) > mZGo || static_cast<s32>(abe.mFrame) - mZPlanned >= 40)
    {
        // Where he is on each frame of it, as measured in the Barracks' rifle range: a roll takes a frame to
        // begin, four a cell and one to end; up from a crouch 9; a turn 13; a step 3 to begin and 9 a cell; a hop
        // 11 on the spot, 12 in the air and 10 to land; a hoist up 40 and one down 34, where he stands
        const s32 cam = nav.CameraOf(here.mX, here.mY - 5);
        std::vector<SligCycle::Cell> track;
        // (what of him has to be in a cover, as measured: 14 either side and 52 high standing, up to 26 either
        // side and 55 high as he walks or is in the air, 24 ahead, 13 behind and 34 high rolling)
        const auto add = [&](const NavNode& a, const NavNode& b, s32 frames, bool roll = false)
        {
            for (s32 f = 1; f <= frames; f++)
            {
                const s32 x = a.mX + (b.mX - a.mX) * f / frames;
                const s32 y = a.mY + (b.mY - a.mY) * f / frames;
                const bool left = b.mX < a.mX;
                const bool still = &a == &b;
                const s32 side = still ? 14 : 26;
                track.push_back({x, nav.CameraOf(x, y - 5) != cam || nav.ZCovered(x, y, roll ? (left ? -24 : -13) : -side, roll ? (left ? 13 : 24) : side, roll ? 34 : still ? 52 : 55)});
            }
        };
        const auto cells = [](const NavNode& a, const NavNode& b)
        {
            return std::max(1, std::abs(a.mX - b.mX) / NavGraph::GridStep(a.mHalf));
        };
        const NavNode* at = &here;
        // (what he does here first, with the leap to come at once after it: a bone thrown for the Slogs below)
        if (mZHold > 0)
        {
            add(here, here, mZHold);
        }
        // (up out of the crouch under a low cover: stood there, which the cover does not hide)
        if (lowStand)
        {
            add(here, here, 11);
        }
        if (lead > 0)
        {
            const NavNode& end = nav.Nodes()[nav.Edges()[path[lead - 1]].mTo];
            if (rolled)
            {
                add(here, here, 1, true);
                add(here, end, 4 * cells(here, end), true);
                add(end, end, 1 + 9);
            }
            else
            {
                add(here, here, 3);
                add(here, end, 9 * cells(here, end));
            }
            at = &end;
        }
        const NavNode& from = *at;
        at = &nav.Nodes()[leap.mTo];
        if (lead > 0 && faced && first.mLeft != faceLeft)
        {
            add(from, from, 3 + 13);
        }
        switch (leap.mKind)
        {
            case EdgeKind::eHop:
                add(from, from, 11);
                add(from, *at, 12);
                add(*at, *at, 10);
                break;
            case EdgeKind::eFall:
                add(from, from, 3);
                add(from, *at, 9 + 14);
                add(*at, *at, 10);
                break;
            case EdgeKind::eHoistUp:
                add(from, from, 12);
                // (hung from the ledge, then up over it: his box is from 7 to 72 under the ledge as he hangs
                // and from 52 over it to it as he stands, measured; a cover that reaches down past the ledge
                // hides him for most of the way up. FeeCo's path 4, up onto the platform at 812,380: taken for
                // stood on it all the 28 frames, there was no time the Sligs gave him for it.)
                for (s32 f = 1; f <= 28; f++)
                {
                    const s32 bottom = 72 - 72 * f / 28;
                    const s32 top = 7 - 59 * f / 28;
                    track.push_back({at->mX, nav.CameraOf(at->mX, at->mY - 5) != cam || nav.ZCovered(at->mX, at->mY + bottom, -14, 14, bottom - top)});
                }
                break;
            case EdgeKind::eRunJump:
                // (a run of 6 a frame, and up from his hands if it ends hung from a ledge)
                add(from, from, 6);
                add(from, *at, std::max(6, std::abs(at->mX - from.mX) / 6));
                add(*at, *at, at->mY < from.mY - 20 ? 30 : 8);
                break;
            case EdgeKind::eLift:
                // (measured in the Barracks' path 5: 7 frames until it moves, then 4 a frame)
                add(from, from, 7);
                add(from, *at, std::max(1, std::abs(at->mY - from.mY) / 4));
                add(*at, *at, 4);
                break;
            default:
                add(from, from, 12);
                add(*at, *at, 22);
                break;
        }
        const NavNode& landed = *at;
        // Where he comes to stand is under a cover that hides him crouched: down at once, 11 frames, and that
        // is the cover the leap was for. ("Climb up to the raised platform, walk forward and crouch, all while
        // the Sligs are facing right.")
        bool lowLand = !landed.mZCover && nav.CameraOf(landed.mX, landed.mY - 5) == cam && nav.ZCovered(landed.mX, landed.mY, -13, 13, 34);
        // (at the top of a hoist down is back down it: a step on along the way first, where that is under
        // the cover too)
        bool edge = false;
        for (const NavEdge& e : nav.Edges())
        {
            edge = edge || (e.mFrom == leap.mTo && e.mKind == EdgeKind::eHoistDown);
        }
        s32 lowAt = leap.mTo;
        if (lowLand && edge)
        {
            const s32 on = lead + 1 < path.size() && nav.Edges()[path[lead + 1]].mKind == EdgeKind::eWalk ? nav.Edges()[path[lead + 1]].mTo : -1;
            lowLand = on >= 0 && nav.ZCovered(nav.Nodes()[on].mX, nav.Nodes()[on].mY, -13, 13, 34);
            if (lowLand)
            {
                add(landed, landed, 3);
                add(landed, nav.Nodes()[on], 9);
                lowAt = on;
            }
        }
        if (lowLand)
        {
            add(nav.Nodes()[lowAt], nav.Nodes()[lowAt], 11);
            track.push_back({nav.Nodes()[lowAt].mX, true});
        }
        mZLowLand = lowLand ? lowAt : -1;
        const s32 lowStepFrom = lowLand && lowAt != leap.mTo ? leap.mTo : -1;
        // On along the floor into the next cover: walked, and where the cover is too low to stand under, rolled
        // into from the last cell he can stand in (the rifle range's fourth screen: the cutout he hops down
        // for is four cells on from where he lands, and the last of them is under it)
        const NavNode* walked = at;
        bool rolls = false;
        for (std::size_t i = lead + 1; !lowLand && i < path.size() && i < lead + 7 && !at->mZCover && nav.CameraOf(at->mX, at->mY - 5) == cam; i++)
        {
            const NavEdge& on = nav.Edges()[path[i]];
            if (on.mKind == EdgeKind::eWalk && !rolls)
            {
                at = &nav.Nodes()[on.mTo];
                walked = at;
            }
            else if (on.mKind == EdgeKind::eRoll)
            {
                rolls = true;
                at = &nav.Nodes()[on.mTo];
            }
            else
            {
                break;
            }
        }
        mZSideX = 0;
        mZSideAt = -1;
        if (lowStepFrom >= 0)
        {
            mZSideX = nav.Nodes()[lowAt].mX;
            mZSideAt = lowStepFrom;
        }
        const bool inOpen = !lowLand && !at->mZCover && nav.CameraOf(at->mX, at->mY - 5) == cam;
        if (inOpen)
        {
            // No cover the way it goes on: one a step or two aside of where the leap lands, if there is one
            at = &landed;
            const s32 cell = NavGraph::GridStep(landed.mHalf);
            for (s32 d = 1; d <= 2 && at == &landed; d++)
            {
                for (s32 way = -1; way <= 1 && at == &landed; way += 2)
                {
                    const s32 side = nav.NodeAt(landed.mX + way * d * cell, landed.mY, landed.mHalf, 4);
                    if (side >= 0 && nav.Nodes()[side].mLine == landed.mLine && nav.Nodes()[side].mZCover)
                    {
                        at = &nav.Nodes()[side];
                    }
                }
            }
            walked = at;
        }
        if (at != &landed)
        {
            // (the cover it was timed for is where he goes when he has landed, whatever the way is then)
            if (walked != &landed)
            {
                add(landed, landed, 3);
                add(landed, *walked, 9 * cells(landed, *walked));
                mZSideX = walked->mX;
                mZSideAt = leap.mTo;
            }
            if (walked != at)
            {
                // (down into a crouch 11, then the roll)
                add(*walked, *walked, 11 + 1);
                add(*walked, *at, 4 * cells(*walked, *at), true);
                add(*at, *at, 1, true);
            }
        }
        else if (inOpen)
        {
            // (it ends in the open: what is shot at him there counts)
            add(*at, *at, 40);
        }
        std::vector<SligCycle::Shooter> shooters;
        for (const SligAt& slig : bot.GetWorld().mSligs)
        {
            // (those Bot watches, in its order)
            if (slig.mZShoot && !slig.mPossessed && nav.CameraOf(slig.mX, slig.mY - 5) == cam)
            {
                shooters.push_back({slig.mZShootDelay, slig.mZShots});
            }
        }
        // (within a while with none of them looking, or else when the fewest do: two at most, as he is at full
        // health)
        // (and with flying mines over the same stretch, only when those let him too)
        const BombCycle& mines = bot.GetBombCycle();
        const std::function<bool(s32)> minesLet = [&](s32 delay)
        {
            return BombsClear(nav, mines, path, lead + 1, rolled, 0, delay);
        };
        const std::function<bool(s32)>* let = mines.Any() ? &minesLet : nullptr;
        SligCycle::Move move = cycle.Through(track, shooters, 600, let);
        // (AE, saving them, the Barracks: with Mudokons he leads on a lift with him, a time with no burst looked for much
        // further on, and the mines kept off them too, a cell to either side of him: a burst he lives through kills the
        // one by him, and a mine that misses him has it. Block 2's lift 33 from 1260 up with #10008/#10009, the Sligs of
        // 1196..1248,1240 and 1391..1417,1159: "1 bursts at best" in 2,400 frames and a Mudokon shot with him six times,
        // e183; 0 bursts in 12,000 frames, and the mine of the 1180 row (1190..1429, lap 86) had one and him at 1216, e184.)
        // (protects Mudokons)
        if (move.mSpotters == 99)
        {
            // (no time the mines leave in that while: looked at again later)
            mZPlanned = static_cast<s32>(abe.mFrame);
            mZFrom = cur;
            mZPeriods = periods;
            mZGo = static_cast<s32>(abe.mFrame) + 600;
            return wait(3, "out of the cover: the flying mines leave no time for it yet");
        }
        if (move.mSpotters > 0 && !mZSettle && !mZAvoid.count(path[lead]))
        {
            // Shot at on this one whenever it is made: another way out of the cover, if there is one
            mZAvoid.insert(path[lead]);
            if (mZBest < 0 || move.mSpotters < mZBestBursts)
            {
                mZBest = path[lead];
                mZBestBursts = move.mSpotters;
            }
            bot.Log(std::string("out of the cover by ") + EdgeKindName(leap.mKind) + " to " + std::to_string(at->mX) + ": " + std::to_string(move.mSpotters) + " bursts at him at best: looking for another way");
            mZFrom = -1;
            mSteps--;
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        // (a burst can take two thirds of his health: no more than one, unless nothing else has come up in a
        // long while)
        // (a burst can take two thirds of his health: with more than one in it, only if that is the best there
        // is in a long while, and never three)
        // (and with one in it, if a while longer gives a time with none: two Sligs of different rounds are
        // both looking away for long enough only now and then. FeeCo's path 4: 208 and 172 frames.)
        if (move.mSpotters > 0)
        {
            const SligCycle::Move later = cycle.Through(track, shooters, 2400, let);
            if (later.mSpotters < move.mSpotters)
            {
                move = later;
            }
            if (move.mSpotters > 2)
            {
                move.mDelay = 2400;
            }
        }
        mZPlanned = static_cast<s32>(abe.mFrame);
        mZFrom = cur;
        mZPeriods = periods;
        mZGo = static_cast<s32>(abe.mFrame) + move.mDelay;
        const std::string what = std::string("out of the cover by ") + EdgeKindName(leap.mKind) + " to " + std::to_string(at->mX) + ": " + (move.mSpotters > 0 ? std::to_string(move.mSpotters) + " bursts at him from the Sligs in the background at best" : "none of the Sligs in the background sees him then") + " in " + std::to_string(move.mDelay) + " frames (periods " + std::to_string(periods) + ", " + std::to_string(track.size()) + " frames of it)";
        if (what.substr(0, 60) != mZWhat || move.mDelay == 0)
        {
            mZWhat = what.substr(0, 60);
            bot.Log(what);
        }
    }
    if (static_cast<s32>(abe.mFrame) < mZGo)
    {
        mSteps--;
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    // (with flying mines over the same stretch: when both let him. Looked at again a frame on.)
    if (bot.GetBombCycle().Any() && mZBombWait < 300 && !BombsClear(nav, bot.GetBombCycle(), path, lead + 1, rolled, 0))
    {
        mZBombWait++;
        mZFrom = -1;
        mSteps--;
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    mZBombWait = 0;
    mZFrom = -1;
    mZSaid = -1;
    mZLeapt = true;
    mZCrouchAt = mZLowLand;
    if (lowStand)
    {
        ZStance(bot, nav, cur, true, path[0], "to leap from the low cover");
        step = TaskStep::Do(Prim::Press(Btn::eUp));
        return true;
    }
    if (lead > 0)
    {
        step = TaskStep::Do(Prim::MoveTo(nav.Nodes()[nav.Edges()[path[lead - 1]].mTo].mX, rolled ? Gait::eRoll : Gait::eWalk));
        return true;
    }
    return false;
}

bool GoToTask::ZWalk(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, s32 cur, std::size_t far, TaskStep& step)
{
    const AbeState& abe = bot.Abe();
    const NavNode& here = nav.Nodes()[cur];
    const SligCycle& cycle = bot.GetSligCycle();
    const NavNode& end = nav.Nodes()[nav.Edges()[path[far]].mTo];
    const auto wait = [&](s32 said, const std::string& what)
    {
        if (mZSaid != said)
        {
            mZSaid = said;
            bot.Log(what);
        }
        mSteps--;
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    };
    if (abe.mHealthFp < 0x10000)
    {
        return wait(1, "hurt: in cover from the Sligs in the background until that is over");
    }
    if (!cycle.Known() && (cycle.Watched() < 700 || static_cast<s32>(abe.mFrame) - mZArrived < 700) && static_cast<s32>(abe.mFrame) - mZArrived < kZWatchMost)
    {
        return wait(2, "watching the Sligs in the background from cover");
    }
    if (mZFrom != cur || static_cast<s32>(abe.mFrame) > mZGo || static_cast<s32>(abe.mFrame) - mZPlanned >= 40)
    {
        // (a step takes 3 frames to begin and 9 a cell; walking his box is up to 26 either side and 55 high)
        const s32 cam = nav.CameraOf(here.mX, here.mY - 5);
        std::vector<SligCycle::Cell> track;
        for (s32 f = 0; f < 3; f++)
        {
            track.push_back({here.mX, nav.ZCovered(here.mX, here.mY, -14, 14, 52)});
        }
        // (AE, saving them: a way on that goes under a low ceiling is a run into a roll, Prim::RunRoll: walked, he stops
        // at the ceiling and stands there, and stood up again after each shot. Necrum's path 2, Secret 11: off the top of
        // the hoist at 1562,1640 along to the cover at 1687, shot dead at 1612. Running some 6 a frame, rolling about the
        // same, crouched under it.)
        const s32 rollBy = ZRollBy(bot, nav, path, far);
        if (rollBy != 0)
        {
            const s32 runFrames = 3 + std::abs(rollBy - here.mX) / 6;
            for (s32 f = 1; f <= runFrames; f++)
            {
                const s32 x = here.mX + (rollBy - here.mX) * f / runFrames;
                track.push_back({x, nav.CameraOf(x, here.mY - 5) != cam || nav.ZCovered(x, here.mY, -26, 26, 55)});
            }
            const s32 rollFrames = 4 + std::abs(end.mX - rollBy) / 6;
            for (s32 f = 1; f <= rollFrames; f++)
            {
                const s32 x = rollBy + (end.mX - rollBy) * f / rollFrames;
                track.push_back({x, nav.CameraOf(x, here.mY - 5) != cam || nav.ZCovered(x, here.mY, -14, 14, 34)});
            }
        }
        const s32 frames = rollBy != 0 ? 0 : 9 * std::max(1, std::abs(end.mX - here.mX) / NavGraph::GridStep(here.mHalf));
        for (s32 f = 1; f <= frames; f++)
        {
            const s32 x = here.mX + (end.mX - here.mX) * f / frames;
            track.push_back({x, nav.CameraOf(x, here.mY - 5) != cam || nav.ZCovered(x, here.mY, -26, 26, 55)});
        }
        std::vector<SligCycle::Shooter> shooters;
        for (const SligAt& slig : bot.GetWorld().mSligs)
        {
            if (slig.mZShoot && !slig.mPossessed && nav.CameraOf(slig.mX, slig.mY - 5) == cam)
            {
                shooters.push_back({slig.mZShootDelay, slig.mZShots});
            }
        }
        SligCycle::Move move = cycle.Through(track, shooters, 600);
        if (move.mSpotters > 0)
        {
            const SligCycle::Move later = cycle.Through(track, shooters, 2400);
            if (later.mSpotters < move.mSpotters)
            {
                move = later;
            }
        }
        mZPlanned = static_cast<s32>(abe.mFrame);
        mZFrom = cur;
        mZGo = static_cast<s32>(abe.mFrame) + move.mDelay;
        const std::string what = "out of the cover walking to " + std::to_string(end.mX) + ": " + (move.mSpotters > 0 ? std::to_string(move.mSpotters) + " bursts at him from the Sligs in the background at best" : "none of the Sligs in the background sees him then") + " in " + std::to_string(move.mDelay) + " frames (" + std::to_string(track.size()) + " frames of it)";
        if (what.substr(0, 60) != mZWhat || move.mDelay == 0)
        {
            mZWhat = what.substr(0, 60);
            bot.Log(what);
        }
    }
    if (static_cast<s32>(abe.mFrame) < mZGo)
    {
        mSteps--;
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    mZFrom = -1;
    mZSaid = -1;
    mZLeapt = true;
    const s32 rollBy = ZRollBy(bot, nav, path, far);
    step = TaskStep::Do(rollBy != 0 ? Prim::RunRoll(rollBy, end.mX) : Prim::MoveTo(end.mX, Gait::eWalk));
    return true;
}

s32 GoToTask::ZRollBy(const Bot& bot, const NavGraph& nav, const std::vector<s32>& path, std::size_t far)
{
    // (AE, saving them: where the way to `far` goes on as a roll, the cell the roll is to begin by, else 0)
    return 0;
    for (std::size_t i = 0; i <= far && i < path.size(); i++)
    {
        const NavEdge& e = nav.Edges()[path[i]];
        if (e.mKind == EdgeKind::eRoll)
        {
            return nav.Nodes()[e.mFrom].mX;
        }
        if (e.mKind != EdgeKind::eWalk)
        {
            return 0;
        }
    }
    return 0;
}

// The next roll of the way through the open to the cell `far` along the path, when it is time for it
bool GoToTask::ZMove(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, s32 cur, std::size_t far, TaskStep& step)
{
    const AbeState& abe = bot.Abe();
    const NavNode& here = nav.Nodes()[cur];
    const SligCycle& cycle = bot.GetSligCycle();
    const bool left = nav.Edges()[path[0]].mLeft;
    const s32 cam = nav.CameraOf(here.mX, here.mY - 5);
    s32 periods = 0;
    for (s32 i = 0; i < cycle.Count(); i++)
    {
        periods = periods * 1000 + cycle.Period(i);
    }
    const s32 farX = nav.Nodes()[nav.Edges()[path[far]].mTo].mX;
    // Worked out once for where he is and what is known of them, and kept until it is time
    if (mZFrom != cur || mZPeriods != periods || mZFar != farX || static_cast<s32>(abe.mFrame) > mZGo)
    {
        std::vector<SligCycle::Cell> cells;
        cells.push_back({here.mX, here.mZCover || nav.CameraOf(here.mX, here.mY - 5) != cam});
        for (std::size_t i = 0; i <= far; i++)
        {
            const NavNode& n = nav.Nodes()[nav.Edges()[path[i]].mTo];
            cells.push_back({n.mX, n.mZCover || nav.CameraOf(n.mX, n.mY - 5) != cam});
        }
        // (measured: rolling, his box is from 24 ahead of him to 13 behind and 34 high; crouched, 13 either side)
        const SligCycle::Move move = cycle.Cross(cells, [&](s32 x, bool rolling)
                                                 { return nav.CameraOf(x, here.mY - 5) != cam || nav.ZCovered(x, here.mY, rolling && left ? -24 : -13, rolling && !left ? 24 : 13, 34); });
        mZFrom = cur;
        mZPeriods = periods;
        mZFar = farX;
        mZGo = static_cast<s32>(abe.mFrame) + move.mDelay;
        mZTo = cells[move.mTo].mX;
        // (out in the open there is nothing to wait for: they see him where he is as well as on the way. The
        // rifle range's fourth screen: crouched a cell short of the cutout until he was shot dead.)
        const bool exposed = !here.mZCover && !here.mZLow;
        // (AE, saving them, the Brewery, leading: out in the open with ones following a few steps behind, they come on after him
        // into what the Sligs see: as each of them walks away with his frames and 40 more for theirs. Zulag 9's path 9, landed
        // at 1412,1500 off the fall from 1287,1440 and on to the cover at 1512 at once, a follower shot, nec/f_m11..f_m14)
        bool trail = false;
        if (trail && !ZBacksTurnedFor(bot, nav, here, 12 + 9 * static_cast<s32>(far + 1) + 40) && mZAwayWaits < 1500)
        {
            if (mZAwayWaits++ == 0)
            {
                bot.Log("out in the open at " + std::to_string(here.mX) + " with ones following: to the cover at " + std::to_string(farX) + " when each of the Sligs in the background walks away");
            }
            mZGo = static_cast<s32>(abe.mFrame) + 1;
            mZFrom = -1;
        }
        else if (exposed)
        {
            mZAwayWaits = trail ? 0 : mZAwayWaits;
            mZGo = static_cast<s32>(abe.mFrame);
        }
        else if (!cycle.Known() && move.mSpotters > 0)
        {
            // No telling what they will do: when none looks as they are now, and after a long wait when no
            // more than one does
            mZWaits++;
            if (move.mSpotters > 1 || mZWaits < 900)
            {
                mZGo = static_cast<s32>(abe.mFrame) + 1;
                mZFrom = -1;
            }
        }
        if (move.mSpotters > 2 && !exposed)
        {
            mZGo = static_cast<s32>(abe.mFrame) + 1;
            mZFrom = -1;
        }
        const std::string what = "to the cover at " + std::to_string(farX) + (mZTo != farX ? " by " + std::to_string(mZTo) : "") + " in " + std::to_string(move.mDelay) + " frames: " + (move.mSpotters > 0 ? std::to_string(move.mSpotters) + " of the Sligs in the background see him at best" : "none of the Sligs in the background looks then") + " (periods " + std::to_string(periods) + ")";
        if (mZWhat != what.substr(0, 28) + std::to_string(mZTo) + std::to_string(move.mSpotters))
        {
            mZWhat = what.substr(0, 28) + std::to_string(mZTo) + std::to_string(move.mSpotters);
            bot.Log(what);
        }
    }
    if (static_cast<s32>(abe.mFrame) < mZGo)
    {
        mSteps--;
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    // A Greeter between him and where this ends: only with its beam beyond it and going on, so that he is by it before
    // the beam has him and it is behind him when it knows. And from there on with no stop for the beam, nor a
    // rest in cover: it comes after him. (Terminal 5's last Greeter: "Wait until his beam is on his left side
    // before doing this, so you'll already be past him when you alert him to your presence." Gone when the
    // Sligs of the background alone allowed, he was through its beam at the Greeter itself, and crouched in the
    // cover at the hoist's foot when it had him.)
    {
        const s32 dir = left ? -1 : 1;
        for (const BeamAt& beam : bot.GetWorld().mBeams)
        {
            if (beam.mDrift256 == 0 || beam.mHalf != here.mHalf || std::abs(beam.mY2 - here.mY) > 60 || nav.CameraOf(beam.mX1, here.mY - 5) != cam)
            {
                continue;
            }
            const s32 body = (beam.mMinX + beam.mMaxX) / 2;
            const s32 at = (beam.mX1 + beam.mX2) / 2;
            if ((body - here.mX) * dir <= 0)
            {
                continue;
            }
            // (where it goes on beyond where this ends: with it well beyond that and going away. "Wait for the
            // Greeter and his beam to be way over on the left, and quickly roll half-way across the screen,
            // stopping behind the crate." Waited for that long first; where it never is, the way is past it.)
            // (only for the move that ends at a hoist he then goes up, which is the way off the Greeter's floor: from
            // cover to cover on its floor the beam's own rule is the one, as it was. With this for those too,
            // Terminal 5's second screen was seven deaths and no way on.)
            bool toHoist = false;
            {
                const s32 end = nav.NodeAt(mZTo, here.mY, here.mHalf, 8);
                for (s32 e = 0; end >= 0 && e < nav.Nodes()[end].mEdgeCount; e++)
                {
                    toHoist = toHoist || nav.Edges()[nav.Nodes()[end].mFirstEdge + e].mKind == EdgeKind::eHoistUp;
                }
            }
            // (AE, saving them: the roll's own forecast below times it instead, unseen: the Sligs of the background shoot him on
            // the hoist from the cover at 487, so he waits there for them, and the Greeter must not be after him meanwhile.
            // Gone when its beam was beyond it, it had him at 543 and zapped him on the hoist.)
            if (!toHoist)
            {
                continue;
            }
            const bool past = (mZTo - body) * dir > 0 && (at - body) * dir > 10 && beam.mVel256 * dir > 0;
            if (!past && mGreeterWaits < 6000)
            {
                mGreeterWaits++;
                mZFrom = -1;
                mSteps--;
                step = TaskStep::Do(Prim::Wait(1));
                return true;
            }
            mGreeterWaits = 0;
            if (past)
            {
                bot.Log("the Greeter's beam is beyond it at " + std::to_string(at) + " and going on, and the Sligs of the background look away: past it to " + std::to_string(mZTo));
                bot.GreeterGo(abe.mFrame + 120);
            }
        }
    }
    mZFrom = -1;
    mZWaits = 0;
    mZSaid = -1;
    step = TaskStep::Do(Prim::MoveTo(mZTo, Gait::eRoll));
    return true;
}

// (AE, saving them: Sligs in the background on his screen that shoot into the foreground (Slig motion 42) see him talk out of a
// cover, and shoot: out of one only with all their backs turned for <need> frames (and the walk out, from a cover), and back
// into it when that is up. Bonewerkz' Secret 22: the Mudokon of 562,360 under the half-scale Slig of 442..595,430, talked to
// from 587 with it facing him: it shot the Mudokon and him, three times. "When the remaining rear Slig goes left, walk to
// the left Mudokon, say Sorry".)
bool ZHoldForTalk(Bot& bot, const Entity& mud, s32 need, bool close, std::unique_ptr<GoToTask>& go, u32& from, u32& until, s32& held, TaskStep& step)
{
    return false;
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const u32 frame = abe.mFrame;
    const s32 at = bot.AbeNode();
    const NavNode& here = nav.Nodes()[at];
    const s32 cam = nav.CameraOf(here.mX, here.mY - 5);
    const s32 x = mud.mLive ? mud.mLiveX : mud.CentreX();
    const s32 y = mud.mLive ? mud.mLiveY : mud.mY2;
    if (nav.CameraOf(x, y - 5) != cam || std::abs(here.mY - y) > 45 || here.mHalf != mud.mHalf)
    {
        return false;
    }
    bool any = false;
    s32 delay = 0;
    for (const SligAt& slig : bot.GetWorld().mSligs)
    {
        if (slig.mZShoot && !slig.mPossessed && nav.CameraOf(slig.mX, slig.mY - 5) == cam)
        {
            any = true;
            delay = std::max(delay, slig.mZShootDelay);
        }
    }
    // (one in a cover is talked to from it: nothing to time)
    const s32 mudNode = nav.NodeAt(x, y, mud.mHalf, 12);
    if (!any || (mudNode >= 0 && nav.Nodes()[mudNode].mZCover))
    {
        return false;
    }
    // Where the line is said: the cell next to it for a sorry (a pat on the back), two cells off for anything else, as
    // RecruitTask goes to. (Secret 22: a window worked out for a line at 612 was spent on the walk to 587 for the sorry, and
    // the Mudokon of 562 shot as he walked back, s22/var/v33k19.)
    const s32 cell = NavGraph::GridStep(here.mHalf);
    const s32 side = here.mX >= x ? 1 : -1;
    s32 talkX = x + side * (close ? 1 : 2) * cell;
    const s32 talkNode = nav.NodeAt(talkX, here.mY, here.mHalf, 8);
    if (talkNode < 0 || nav.Nodes()[talkNode].mLine != here.mLine)
    {
        return false;
    }
    talkX = nav.Nodes()[talkNode].mX;
    // The nearest cover along his floor, walked back into from there when the time is up
    s32 coverX = -1;
    for (s32 k = 0; k <= 5 && coverX < 0; k++)
    {
        for (s32 dir = -1; dir <= 1 && coverX < 0; dir += 2)
        {
            const s32 n = nav.NodeAt(talkX + dir * k * cell, here.mY, here.mHalf, 8);
            if (n >= 0 && nav.Nodes()[n].mLine == here.mLine && nav.Nodes()[n].mZCover)
            {
                coverX = nav.Nodes()[n].mX;
            }
        }
    }
    if (coverX < 0)
    {
        return false;
    }
    const bool there = std::abs(abe.mX - talkX) <= 4;
    // (a line only if it is over by the window's end: one begun as it ran out kept Abe out of the cover 18 frames too
    // long, s22/var/d19)
    if (frame >= from && frame + static_cast<u32>(need) <= until)
    {
        if (there)
        {
            return false;
        }
        // (out to it on his feet, at a walk: the way's crouch in the cover and roll out took 37 frames for two cells, and
        // the stand-up after it ate the window, s22/var/v33k7)
        go.reset();
        if (abe.mMove == Move::eCrouch)
        {
            step = TaskStep::Do(Prim::Press(Btn::eUp));
            return true;
        }
        step = TaskStep::Do(Prim::MoveTo(talkX, Gait::eWalk));
        return true;
    }
    // (some 12 frames a cell, and some to stand up from the crouch of the wait)
    const s32 walkOut = (there ? 0 : std::abs(talkX - abe.mX) / cell * 12 + 6) + (abe.mMove == Move::eCrouch ? 10 : 0);
    const s32 home = std::abs(coverX - talkX) / cell * 12 + 6;
    const s32 out = need + walkOut;
    s32 most = 0;
    while (most < 300 && ZBacksTurnedFor(bot, nav, here, most + 2, true))
    {
        most += 2;
    }
    // (to when it faces him, not to its shot: seen out of the cover as it turns, it shoots after its delay wherever he is
    // then, the cover he has got back into or not (Slig::ToZShoot, Brain_30_ZSpottedEnemy: no cover asked again; Bullet's
    // eZBullet_3 walks up to him and takes whoever is nearest on the way). Secret 22: back at 637 and shot there, the Mudokon
    // of 562 first. And 5 to spare.)
    most = std::max(0, most - delay - 5);
    if (most >= out + home)
    {
        from = frame;
        // (to the last frame that leaves time to get back, all the spare in)
        until = frame + static_cast<u32>(most - home);
        held = 0;
        bot.Log("talk to Mudokon#" + std::to_string(mud.mId) + " from " + std::to_string(talkX) + ": the Sligs in the background have their backs turned for " + std::to_string(most) + " frames, " + std::to_string(out + home) + " taken");
        if (there)
        {
            return false;
        }
        go.reset();
        if (abe.mMove == Move::eCrouch)
        {
            step = TaskStep::Do(Prim::Press(Btn::eUp));
            return true;
        }
        step = TaskStep::Do(Prim::MoveTo(talkX, Gait::eWalk));
        return true;
    }
    held += 2;
    if (!here.mZCover)
    {
        if (held == 2)
        {
            bot.Log("talk to Mudokon#" + std::to_string(mud.mId) + ": back into the cover at " + std::to_string(coverX) + " (" + std::to_string(most) + " frames of their backs left)");
        }
        go.reset();
        if (abe.mMove == Move::eCrouch)
        {
            step = TaskStep::Do(Prim::Press(Btn::eUp));
            return true;
        }
        step = TaskStep::Do(Prim::MoveTo(coverX, Gait::eWalk));
        return true;
    }
    step = TaskStep::Do(Prim::Wait(2));
    return true;
}

} // namespace Bot
