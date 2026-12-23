#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../SligLock.hpp"
#include "../../Use/Use.hpp"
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

#include "Going.hpp"

namespace Bot {

// No Slig on his screen: the lever is pulled to make one (or the step fails when there is no lever).
std::optional<TaskStep> SligLockTask::CallASligWithTheLeverOrGiveUp(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const Entity*& slig = going.mSlig;
    const Entity*& lever = going.mLever;
    bool& about = going.mAbout;

    if (!about)
    {
        // (it isn't listed for a moment as it is taken: not given up on at once)
        if (mPhase == 1 && mFrames > 0 && mGone++ < 45)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        if (!lever)
        {
            return TaskStep::Failed("no Slig on this screen to take over");
        }
        // The lever makes a Slig while its switch is off (the spawner puts it back when its Slig dies)
        // (AE, saving them, the Brewery: the switch as the game has it, not as a gate it also opened for good says,
        // World::mGatesGone. Zulag 4's path 19: slam door #2001 of 164 gone once opened, and its Slig dead: taken for
        // on, the lever was never pulled again, "no Slig came" 30 times over.)
        if (!SpawnerSwitchOn(world, slig->mSwitch))
        {
            {
                TaskStep call;
                if (MudCall(bot, *lever, *slig, lastFailed, call))
                {
                    return call;
                }
            }
            if (++mCalls > 6)
            {
                return TaskStep::Failed("six Sligs called and none taken over");
            }
            // (AO, saving them: not with a portal on the lever's screen that the chant would open for a Mudokon by it: its
            // doves scared off first, from a cell within their reach)
            if (!bot.IsAe() && bot.SavesMudokons() && !mScattered)
            {
                if (!mScatter)
                {
                    const Entity* portal = AoChantTakenByPortal(nav, world, lever->CentreX(), lever->mY2, nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5));
                    if (!portal)
                    {
                        mScattered = true;
                    }
                    else
                    {
                        const NavGraph* g = &nav;
                        const s32 x1 = portal->mX1;
                        const s32 py = portal->mY2;
                        const bool half = portal->mHalf;
                        bot.Log("BirdPortal#" + std::to_string(portal->mId) + " on the lever's screen would take the chant for a Mudokon by it: its doves scared off first");
                        mScatter = std::make_unique<GoToTask>("to scare off the portal's doves", [g, x1, py, half](s32 n)
                                                              { return Domain::AoDovesScared(g->Nodes()[n].mX, g->Nodes()[n].mY, x1, py, half); });
                    }
                }
                if (mScatter)
                {
                    const TaskStep step = mScatter->Next(bot, lastFailed);
                    if (step.mKind == TaskStep::Kind::ePrim)
                    {
                        return step;
                    }
                    if (step.mKind == TaskStep::Kind::eFailed)
                    {
                        bot.Log("(the doves not scared off: " + step.mWhy + ")");
                    }
                    mScatter.reset();
                    mScattered = true;
                    return TaskStep::Do(Prim::Wait(4));
                }
            }
            bot.Log("calling a Slig with Lever#" + std::to_string(lever->mId));
            mPull = std::make_unique<UseTask>(lever->mId, 1);
            // (AE, saving them: pulled from the side of a hoist down off its floor within a cell or two, to be down it at
            // once. Suite B, path 15: pulled from 587, the walk on to the hoist at 637 took 20 frames and the Slig dropped
            // in at 487 shot him at 637, 40 times. "Pull the lever from the right side and immediately lower yourself
            // down the ledge.")
            const s32 leverAt = bot.IsAe() && bot.SavesMudokons() ? nav.NodeAt(lever->CentreX(), lever->mY2, lever->mHalf, 30) : -1;
            s32 hoistSide = 0;
            s32 hoistOff = 1 << 30;
            for (s32 k = 0; leverAt >= 0 && k < static_cast<s32>(nav.Edges().size()); k++)
            {
                const NavEdge& e = nav.Edges()[k];
                const NavNode& from = nav.Nodes()[e.mFrom];
                const s32 drop = nav.Nodes()[e.mTo].mY - from.mY;
                const s32 off = from.mX - lever->CentreX();
                if (e.mKind == EdgeKind::eHoistDown && from.mLine == nav.Nodes()[leverAt].mLine && std::abs(off) <= 3 * NavGraph::GridStep(from.mHalf) && drop >= 50 && drop <= 150 &&
                    !nav.Condition(e, nullptr, nullptr) && std::abs(off) < hoistOff)
                {
                    hoistOff = std::abs(off);
                    hoistSide = off < 0 ? -1 : 1;
                }
            }
            if (hoistSide != 0)
            {
                bot.Log(std::string("pulled from its ") + (hoistSide < 0 ? "left" : "right") + ", the side of the hoist down off its floor");
                mPull->FixSide(hoistSide);
            }
            mFrames = 0;
            mGone = 0;
            mWaits = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        mPhase = 1;
        // (AE, saving them, the Brewery: lured from where it never saw him go: back onto its screen at the cell it is shown
        // from, there till it has seen him, and off to where it is taken over from again. Zulag 4's path 19: down behind it
        // at 887,720 as it walked off to 937, he ran to the well unseen and it kept to its beat: "no Slig came".)
        if (mWaits >= 150 && mShowFirst >= 0 && mPerch >= 0 && mShowAgains < 3 && SpawnerSwitchOn(world, slig->mSwitch))
        {
            mShowAgains++;
            bot.Log("no Slig came: back onto its screen at " + std::to_string(nav.Nodes()[mShowFirst].mX) + "," + std::to_string(nav.Nodes()[mShowFirst].mY) + " to be seen, " + std::to_string(mShowAgains) + " of 3");
            mShow = mShowFirst;
            mShowDown = false;
            mAtShow = false;
            mToShow.reset();
            mShowWaits = 0;
            mShowNearWaits = 0;
            mWaits = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (++mWaits > 150)
        {
            return TaskStep::Failed("no Slig came");
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

} // namespace Bot
