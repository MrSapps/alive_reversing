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


namespace Bot {

// Hanging from a ledge: when to pull up or let go (still one long rule).
std::optional<TaskStep> GoToTask::DecideWhenToPullUpOrLetGo(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();

    if (abe.mMove == Move::eHang)
    {
        // Hanging from a ledge: let go if that's the way down, else climb up
        // (not where the way down a hoist ends hung from the ledge it leads to: thrown there by a well under it)
        bool down = mLastEdge >= 0 && nav.Edges()[mLastEdge].mKind == EdgeKind::eHoistDown && bot.AbeNode() != nav.Edges()[mLastEdge].mTo;
        // (a hop that ends hung from a ledge and let go of onto the floor under it, NavGraph's hop to a floor below;
        // AE only in a run that saves Mudokons)
        down = down || (mLastEdge >= 0 && nav.Edges()[mLastEdge].mKind == EdgeKind::eHop && nav.Edges()[mLastEdge].mHung &&
                        nav.Nodes()[nav.Edges()[mLastEdge].mTo].mY > abe.mY + 30);
        // (AO: or a running jump that caught a ledge on its way down to the floor under it: LetsGoAfterJump)
        down = down || (mLastEdge >= 0 && LetsGoAfterJump(nav, nav.Edges()[mLastEdge], abe.mX, abe.mY));
        if (!down && bot.AbeNode() >= 0)
        {
            std::vector<s32> onDown;
            down = nav.FindPath(bot.AbeNode(), mIsGoal, bot.EdgeCostFn(), onDown) && !onDown.empty() && nav.Edges()[onDown[0]].mKind == EdgeKind::eHoistDown;
        }
        // (here again after a step that failed: crouching at the top of a hoist is climbing down it, so a roll
        // can't start there)
        const s32 top = bot.AbeNode();
        // (hung where the greeting after this crossing starts from: done, the greeting times the climb itself)
        if (!down && top >= 0 && top == mErrandHang)
        {
            bot.Log("hung under " + std::to_string(nav.Nodes()[top].mX) + "," + std::to_string(nav.Nodes()[top].mY) + ": the greeting's from here");
            return TaskStep::Done();
        }
        std::vector<s32> on;
        if (!down && !lastFailed.empty() && ++mHangFails >= 2 && top >= 0 && nav.FindPath(top, mIsGoal, bot.EdgeCostFn(), on) && !on.empty() && nav.Edges()[on[0]].mKind == EdgeKind::eRoll)
        {
            bot.Log("no rolling on from the top of the hoist at " + std::to_string(nav.Nodes()[top].mX) + "," + std::to_string(nav.Nodes()[top].mY));
            bot.BanEdge(on[0]);
            mHangFails = 0;
        }
        // Hung from a far edge for a flying mine to go over (HangGap): up once none is about to be where he comes up
        // in the time that takes, and none whose way isn't known yet could be
        // (AE, saving them: or thrown up to it by a well. The Barracks' path 5, Secret 19's way back out of the well of
        // 3312,2300, hung at 2437,1659 under the flying mine of the 1639 row: "Hoist up once the Flying Mine has gone down
        // past you". Up at once, he came up into it, bk/runs/b5/b5_v123.)
        // (AO: hung from a ledge from which the way goes straight on up by another hoist, with flying mines about: the pull-up, the stand and that
        // hoist are timed as one, ChainClear, from the frame after the press, while he hangs where no mine reaches him. Clear: up, held until he
        // hangs from the upper ledge (Next). Not: hung and asked again each frame. The Scrabanian Temple's path 6, 390,317 up to 390,213.)
        if (!down && top >= 0 && !nav.Nodes()[top].mHalf && bot.GetBombCycle().Any() && mChainWaits < 1500)
        {
            std::vector<s32> onwards;
            if (nav.FindPath(top, mIsGoal, bot.EdgeCostFn(), onwards) && !onwards.empty() && nav.Edges()[onwards[0]].mKind == EdgeKind::eHoistUp && nav.Edges()[onwards[0]].mFrom == top)
            {
                // (from the frame with the widest gap over a lap, not the first clear one: hung he is safe, and waits for it)
                s32 now = ChainGap(nav, bot.GetBombCycle(), top, onwards[0], abe.mFacingLeft, 1);
                s32 best = now;
                for (s32 later = 2; later <= 80; later++)
                {
                    best = std::max(best, ChainGap(nav, bot.GetBombCycle(), top, onwards[0], abe.mFacingLeft, later));
                }
                if (now >= 0 && now >= best)
                {
                    bot.Log("the mines are clear for the pull-up and the climb after it from " + std::to_string(nav.Nodes()[top].mX) + "," + std::to_string(nav.Nodes()[top].mY) + " by " + std::to_string(now) + " px, the widest of a lap: up, held until he hangs above");
                    mChain = 1;
                    mChainTo = nav.Edges()[onwards[0]].mTo;
                    mChainWaits = 0;
                    mSteps--;
                    return TaskStep::Do(Prim::Wait(1, Btn::eUp));
                }
                if (mChainWaits++ == 0)
                {
                    bot.Log("hung from " + std::to_string(nav.Nodes()[top].mX) + "," + std::to_string(nav.Nodes()[top].mY) + " for the flying mines: up when the pull-up and the climb after it fit between their passes");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        if (!down && top >= 0 && (mMineHang))
        {
            const NavNode& ledge = nav.Nodes()[top];
            Body stand;
            stand.mX = ledge.mX;
            stand.mY = ledge.mY;
            stand.mHalf = ledge.mHalf;
            const BombCycle& bombs = bot.GetBombCycle();
            bool hit = bombs.Watching(stand.mHalf, BombBody(stand));
            for (s32 f = 0; f <= 40 && !hit; f++)
            {
                hit = bombs.Hits(stand.mHalf, f, BombBody(stand));
            }
            if (hit && mMineHangWaits < 1500)
            {
                if (mMineHangWaits++ == 0)
                {
                    bot.Log("hung from " + std::to_string(ledge.mX) + "," + std::to_string(ledge.mY) + " for the flying mines to go over: up when they are by");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
            mMineHang = false;
            mMineHangWaits = 0;
        }
        if (!down && top >= 0 && mWindowTarget != 0 && !mWindowOpened)
        {
            const NavNode& ledge = nav.Nodes()[top];
            // (how long each Slig has stood where it is, seen: how far into its pause at the end of its beat)
            std::vector<SligAt> sligs = bot.GetWorld().mSligs;
            const s32 frame = static_cast<s32>(bot.Abe().mFrame);
            for (SligAt& s : sligs)
            {
                std::pair<s32, s32>& was = mWindowStood[s.mId];
                if (was.second == 0 || std::abs(was.first - s.mX) > 2)
                {
                    was = {s.mX, frame};
                }
                s.mStood = frame - was.second;
            }
            if (!BeatWayTask::WindowOpen(nav, sligs, nav.CameraOf(ledge.mX, ledge.mY - 5), mWindowTarget, mWindowLevel, BeatWayTask::kWindowFrames))
            {
                if (mWindowHolds++ == 0)
                {
                    bot.Log("hung from " + std::to_string(ledge.mX) + "," + std::to_string(ledge.mY) + " for the Sligs' beats: up when Slig#" + std::to_string(mWindowTarget) +
                            " is on this screen and the Sligs level with it are off it for the chant");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log("hung from " + std::to_string(ledge.mX) + "," + std::to_string(ledge.mY) + " " + std::to_string(mWindowHolds) + " frames: the window is open, up");
            mWindowOpened = true;
        }
        // AO: hung from a ledge caught across a gap, stayed hung while a Slig is awake on the screen of the floor he comes up
        // onto: hanging, he is not on its level (Slig::VOnSameYLevel), and up he is in its sight the moment it turns. The
        // Stock Yards' path 2, the Slig the landing by the pit woke: "jump to the right to hang from the ledge and wait for
        // the Slig you just woke up to leave the screen. Pull up when he is gone".
        // (not as chased: the Rupture Farms return's path 7, the Slig lever 9004 makes at 415 walks off its screen and he runs
        // ahead of it to the ledge of 1464 to chant at it as it comes; hung at 465 for it, he let it go by and off his screen,
        // "Slig#9008 was never his", and every Mudokon after died to it)
        if (!down && mSligScreenHangs < 1500)
        {
            const SligAt* there = nullptr;
            if (HangsForLedgeSlig(nav, bot.GetWorld(), top, mLastEdge, mChased, &there))
            {
                if (mSligScreenHangs++ == 0)
                {
                    bot.Log("hung from " + std::to_string(nav.Nodes()[top].mX) + "," + std::to_string(nav.Nodes()[top].mY) + " with the Slig at " + std::to_string(there->mX) + " awake on that floor's screen: up when it has left it");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
        }
        // (AO, saving them: the retry's delay spent hung, SligHasHimInLine)
        if (!down && top >= 0 && mHangDelay > 0)
        {
            mHangDelay--;
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        // AO, saving them: hung across a gap by a hop, up only when the pull up and the run on along that floor are both out of every Slig's
        // line, as one move. Up first and waiting at the top for a window, a Slig's beat came back to him: the Stock Yards' path 1, hung at
        // 4536, up and stood 390 frames for the way on, shot by Slig#8007 walking back to 4686.
        if (!down && top >= 0 && bot.SavesMudokons() && mRunHangs < 4000 && HangsForPullUpWindow(nav, bot.GetWorld(), top, mLastEdge, mChased))
        {
            if (mRunHangs++ == 0)
            {
                bot.Log("hung from " + std::to_string(nav.Nodes()[top].mX) + "," + std::to_string(nav.Nodes()[top].mY) + ": up when no Slig of that floor is on its screen for the climb and the way on");
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        // Up only where no Slig sees the top as he comes up, on whatever floor it is: Zulag 1's at 1187 at the end of
        // its beat faces across the gap to 1387 ("Pull up ... once the Slig returns and leaves again")
        // (only where no Slig is on the floor he comes up onto: one that is, the rule below times)
        const SligAt* onTop = nullptr;
        if (top >= 0)
        {
            UpBehind(nav, bot.GetWorld(), top, &onTop);
        }
        const s32 onTopNode = onTop ? nav.NodeAt(onTop->mX, onTop->mY, onTop->mHalf, 30) : -1;
        // (and only after a hop or a roll off a trap door that ends hung across a gap, the edges only Zulag 1 has:
        // other hangs are the rule's below, and taken for these the run from the Mines stuck in the Barracks)
        const bool caughtAcross = mLastEdge >= 0 && nav.Edges()[mLastEdge].mHung && (nav.Edges()[mLastEdge].mKind == EdgeKind::eHop || (nav.Edges()[mLastEdge].mKind == EdgeKind::eFall && (nav.Nodes()[nav.Edges()[mLastEdge].mFrom].mTrapDoor >= 0 || nav.Nodes()[nav.Edges()[mLastEdge].mFrom].mLow))) && std::abs(nav.Nodes()[nav.Edges()[mLastEdge].mFrom].mY - nav.Nodes()[nav.Edges()[mLastEdge].mTo].mY) <= 12;
        const bool noneOnTop = caughtAcross && top >= 0 && (onTop == nullptr || onTopNode < 0 || nav.Nodes()[onTopNode].mLine != nav.Nodes()[top].mLine);
        Prim press = Prim::Press(down ? Btn::eDown : Btn::eUp);
        if (down && mLastEdge >= 0 && nav.Edges()[mLastEdge].mKind == EdgeKind::eHoistDown)
        {
            std::vector<s32> onwards;
            const s32 landed = nav.Edges()[mLastEdge].mTo;
            if (nav.FindPath(landed, mIsGoal, bot.EdgeCostFn(), onwards) && !onwards.empty())
            {
                press.mAfter = LandRunAfter(nav, bot.GetWorld(), std::vector<s32>{mLastEdge, onwards[0]});
            }
        }
        return TaskStep::Do(press);
    }
    return std::nullopt;
}

} // namespace Bot
