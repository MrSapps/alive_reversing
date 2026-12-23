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

// A hop that ends hanging from a ledge with a Scrab loose just under it: not while the Scrab is by that ledge.
std::optional<TaskStep> GoToTask::WaitForTheScrabUnderTheLedge(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // A hop that ends hung from a ledge, with a Scrab loose on a floor just under it: not while the Scrab is by
    // that ledge or on its way to it. Hung, his feet are in its reach. (The Scrab vault's path 6, in a run from
    // the Mines: hung at 2912,1140 with the Scrab of the pen under it at 2880 on the floor at 1240 and coming.
    // Begun 60 frames earlier in a run of that path alone, it was 50 short of him and he was up.)
    // (a hop of four cells over a gap is one: it comes down short and he catches the edge. One of three clears
    // it: the Scrab vault's path 1, over the pen at 512,460, where the Scrab is under him whenever he goes.)
    going.mOverGap = first.mKind == EdgeKind::eHop && std::abs(nav.Nodes()[first.mTo].mY - nav.Nodes()[cur].mY) <= 10 &&
                         std::abs(nav.Nodes()[first.mTo].mX - nav.Nodes()[cur].mX) >= 4 * NavGraph::GridStep(nav.Nodes()[cur].mHalf) &&
                         nav.NodeAt((nav.Nodes()[first.mTo].mX + nav.Nodes()[cur].mX) / 2, nav.Nodes()[cur].mY, nav.Nodes()[cur].mHalf, 12) < 0;
    const bool& overGap = going.mOverGap;
    if (overGap && mScrabUnderWaits < 900)
    {
        const NavNode& ledge = nav.Nodes()[first.mTo];
        const s32 scale = ledge.mHalf ? 2 : 1;
        for (const ScrabAt& scrab : bot.GetWorld().mScrabs)
        {
            const s32 off = scrab.mX - ledge.mX;
            const bool coming = (off < 0) == !scrab.mFacesLeft;
            if (!scrab.mPossessed && scrab.mHalf == ledge.mHalf && scrab.mY > ledge.mY + 20 && (scrab.mY - ledge.mY) * scale <= 130 && std::abs(off) * scale < (coming ? 450 : 150))
            {
                if (mScrabUnderWaits++ == 0)
                {
                    bot.Log("a Scrab under the ledge at " + std::to_string(ledge.mX) + "," + std::to_string(ledge.mY) + ": waiting for it to be gone from there");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
        }
    }
    // A Slurg where the next step comes down: hopped over if it is just ahead on this floor and the hop comes
    // down clear of every one of them, else waited for (they crawl half a pixel a frame). Not for ever: after a
    // long wait it is trodden on.
    {
        const World& w = bot.GetWorld();
        const NavNode& from = nav.Nodes()[cur];
        const NavNode& next = nav.Nodes()[first.mTo];
        // (only while there is a Fleech asleep to wake and none awake to get away from)
        // (one awake on another screen, behind a door he has shut, is nothing to run from)
        bool awakeHere = false;
        for (const RockAt& f : w.mFleechesAwake)
        {
            // (nor one in the background while he is in the foreground: it goes for nothing of another size)
            awakeHere = awakeHere || (f.mHalf == from.mHalf && nav.CameraOf(f.mX, f.mY - 5) == nav.CameraOf(from.mX, from.mY - 5));
        }
        // (nor is there any waiting once the switch that wakes one of this screen's is on: it is on its way down)
        for (const Entity& e : w.mEntities)
        {
            awakeHere = awakeHere || (e.mKind == EntityKind::eFleech && e.mSwitch > 1 && w.Switch(e.mSwitch) != 0 && nav.CameraOf(e.CentreX(), e.mY2 - 5) == nav.CameraOf(from.mX, from.mY - 5));
        }
        mFleechAwakeHere = awakeHere;
        // A hop or a drop down onto a floor they crawl along: timed for the gap between two of them, however
        // long that takes to come (the Slurgs of Necrum's path 6 go in file, fifty to seventy-five apart)
        const s32 scaleOf = from.mHalf ? 2 : 1;
        const bool lands = (first.mKind == EdgeKind::eHop || first.mKind == EdgeKind::eFall || first.mKind == EdgeKind::eHoistDown) && (next.mY - from.mY) * scaleOf > 20;
        if (lands && !w.mSlurgs.empty() && !w.mFleechesAsleep.empty() && !awakeHere && !w.mInvisible && mLandWaits < 1500)
        {
            // (down a hoist he turns by himself, hangs and lets go: some 45 frames)
            const s32 frames = first.mKind == EdgeKind::eHop ? 24 : first.mKind == EdgeKind::eHoistDown ? 45 : 34;
            if (!abe.Settled() || (abe.mFacingLeft != first.mLeft && first.mKind != EdgeKind::eHoistDown) || w.SlurgWhereHeLands(next.mX, next.mY, next.mHalf, first.mLeft, frames))
            {
                if (abe.Settled() && abe.mFacingLeft != first.mLeft && first.mKind != EdgeKind::eHoistDown)
                {
                    return TaskStep::Do(Prim::Face(first.mLeft));
                }
                if (mLandWaits++ == 0)
                {
                    bot.Log("Slurgs where he would come down at " + std::to_string(next.mX) + "," + std::to_string(next.mY) + ": waiting for a gap between them");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        else if (!w.mSlurgs.empty() && !w.mFleechesAsleep.empty() && !awakeHere && !w.mInvisible && w.SlurgBy(next.mX, next.mY, next.mHalf) && mSlurgWaits < 80)
        {
            const s32 cell = NavGraph::GridStep(from.mHalf);
            const s32 scale = from.mHalf ? 2 : 1;
            const s32 dir = first.mLeft ? -1 : 1;
            const s32 land = nav.NodeAt(from.mX + dir * 3 * cell, from.mY, from.mHalf, 6);
            bool hop = first.mKind == EdgeKind::eWalk && path.size() >= 3 && nav.Edges()[path[1]].mKind == EdgeKind::eWalk && nav.Edges()[path[2]].mKind == EdgeKind::eWalk && nav.Edges()[path[2]].mTo == land && land >= 0 && !nav.Nodes()[land].mLow && !from.mLow;
            for (const SlurgAt& slurg : w.mSlurgs)
            {
                // (the feet come down nine behind and six ahead of where he lands, 75 on)
                const s32 ahead = (slurg.mX - from.mX) * dir * scale;
                if (slurg.mHalf == from.mHalf && std::abs(slurg.mY - from.mY) * scale <= 14 && ahead > 43 && ahead < 109)
                {
                    hop = false;
                }
            }
            if (hop && abe.Settled())
            {
                if (abe.mFacingLeft != first.mLeft)
                {
                    return TaskStep::Do(Prim::Face(first.mLeft));
                }
                bot.Log("a Slurg in the way at " + std::to_string(next.mX) + ": over it");
                mLastEdge = -1;
                return TaskStep::Do(Prim::Press(Btn::eHop));
            }
            if (mSlurgWaits++ == 0)
            {
                bot.Log("a Slurg in the way at " + std::to_string(next.mX) + "," + std::to_string(next.mY) + ": waiting for it to crawl on");
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(6));
        }
        if (!w.SlurgBy(next.mX, next.mY, next.mHalf))
        {
            mSlurgWaits = 0;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
