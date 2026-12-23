#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Sligs/TrapSlig.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../Actions/TaskHelpers.hpp"


namespace BotAe {

// A thing that falls from the ceiling over and over on the stretch ahead: go just after it has fallen.
std::optional<TaskStep> GoToTask::WaitBetweenFallingThings(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // A thing that comes down from the ceiling over and over, on the stretch he is about to go along (FallingItem:
    // its interval, then down at up to 20 pixels a frame, and it kills what it meets on the way). Gone under when
    // he is past it before it is down to his head: just after it has smashed there is the most of that. Where he
    // is under it already he goes on. (Bonewerkz, path 1: "Hop across the first gap, then the second between
    // falling crates", "After a crate hits, hoist up".)
    // (a hop or a drop that comes down under one: begun when it has just smashed, so that he is down and off
    // again before the next. Bonewerkz' fourth boiler in the run from the Mines: the hop from 1587,859 comes down
    // at 1687,960 under the crate of 1675, and he was crushed there as he landed nineteen times.)
    if ((first.mKind == EdgeKind::eHop || first.mKind == EdgeKind::eFall) && abe.Settled())
    {
        const NavNode& from = nav.Nodes()[cur];
        const NavNode& to = nav.Nodes()[first.mTo];
        const s32 scale = to.mHalf ? 2 : 1;
        bool wait = false;
        for (const RockAt& r : bot.GetWorld().mFallers)
        {
            // (a long way down, under one that is slow to come again: the quick ones over a floor he hops along
            // are Faller's, which has him over where each comes down between two of them. Bonewerkz' path 3,
            // the crates every 18 frames: held to this he was under them twenty times.)
            // (and not from under it already: there he is Faller's, down the ledges the crates of Bonewerkz' path 3
            // come down on, where this had him crushed twenty times)
            if (r.mFallIn < 0 || r.mHalf != to.mHalf || (to.mY - from.mY) * scale < 80 || r.mY >= to.mY - 60 / scale || to.mY - r.mY > 700 || std::abs(to.mX - r.mX) > 40 / scale ||
                std::abs(from.mX - r.mX) <= 40 / scale)
            {
                continue;
            }
            if (r.mEvery >= 60)
            {
                wait = wait || r.mFallIn < std::min(70, std::max(1, r.mEvery - 6));
                continue;
            }
            // (one that comes again sooner than that: begun so that it smashes while he is in the air, 24 frames
            // from the press to the floor as measured there, and he comes down just after it)
            s32 fall = 0;
            for (s32 v = 0, d = 0; d < std::max(0, to.mY - 70 / scale - r.mY); fall++)
            {
                v = std::min(20, v + 2);
                d += v;
            }
            const s32 down = r.mFallIn + fall;
            wait = wait || r.mFallIn <= 0 || down < 10 || down > 22;
        }
        if (wait && mHopFallerWaits < 900)
        {
            if (mHopFallerWaits++ == 0)
            {
                bot.Log("a thing that falls where this comes down, at " + std::to_string(to.mX) + "," + std::to_string(to.mY) + ": begun when it has just smashed");
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        mHopFallerWaits = 0;
    }
    // (AO's falling things as well, since their timing is seen: Monsaic Lines, "Jump the gaps, timing it to avoid falling
    // rocks". Before, only those already on their way down were waited for, and a hop under one was crushed.)
    {
        const FallerCall call = Faller(nav, bot.GetWorld(), path, cur, abe.mBoxX1, abe.mBoxX2, abe.Settled(), mFallerLeft, mFallerWaits);
        mFallerUnder = call.mUnder;
        // (a walk that goes in under one too fast to walk under some cells on stops at the cell before it: the
        // walk to 1649 from 1714 was one move, in under the crates of 1671 with nothing asked at 1688)
        // (settled or not: the walk is begun as soon as he stands, and was begun past it the frame after a throw)
        if (first.mKind == EdgeKind::eWalk)
        {
            const s32 stop = StopBefore(nav, bot.GetWorld(), path);
            if (stop >= 0)
            {
                return TaskStep::Do(Prim::MoveTo(stop, Gait::eWalk));
            }
        }
        // Over one that is back too soon to be walked under: a hop from here, as it smashes
        if (abe.Settled() && abe.mMove == Move::eIdle && std::abs(abe.mX - nav.Nodes()[cur].mX) <= 2 && HopsOver(nav, bot.GetWorld(), path))
        {
            if (abe.mFacingLeft != first.mLeft)
            {
                return TaskStep::Do(Prim::Face(first.mLeft));
            }
            if (!call.mSmashed)
            {
                if (mFallerWaits++ == 0)
                {
                    bot.Log("a thing that falls too often to walk under on the way to " + std::to_string(nav.Nodes()[nav.Edges()[path[2]].mTo].mX) + ": hopped over as it smashes");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log("it has smashed: the hop over it");
            mFallerWaits = 0;
            mFallerLeft = -1;
            // (no edge is being taken: named as the walk's first step, that step was found to lead three cells on
            // and was made to, and the next walk that way had no cell under the crates in it. Measured since,
            // `hp.txt`: begun up to 5 frames after it smashes or 1 to 6 before, the hop is over it unhurt.)
            mLastEdge = -1;
            return TaskStep::Do(Prim::Press(Btn::eHop));
        }
        if (call.mKind == FallerCall::eBeside)
        {
            return TaskStep::Do(Prim::MoveTo(call.mBeside, Gait::eWalk));
        }
        if (call.mKind == FallerCall::eWait)
        {
            if (mFallerWaits++ == 0)
            {
                bot.Log("a thing that falls at " + std::to_string(call.mWhat->mX) + " over the way to " + std::to_string(call.mFar) + " (down in " + std::to_string(call.mLeft) + ", " + std::to_string(call.mNeed) + " wanted, its box " + std::to_string(call.mWhat->mBoxX1) + ".." + std::to_string(call.mWhat->mBoxX2) + ", his " + std::to_string(abe.mBoxX1) + ".." + std::to_string(abe.mBoxX2) + "): waiting for it to have smashed");
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (call.mAllButDown)
        {
            bot.Log("it is all but down (in " + std::to_string(call.mLeft) + ", and he is under it in " + std::to_string(call.mEnters) + "): now");
        }
        else if (call.mSmashed)
        {
            bot.Log("it has smashed: now, with " + std::to_string(call.mLeft) + " frames of the " + std::to_string(call.mNeed) + " wanted");
        }
        mFallerWaits = 0;
        mFallerLeft = -1;
    }
    return std::nullopt;
}

} // namespace BotAe
