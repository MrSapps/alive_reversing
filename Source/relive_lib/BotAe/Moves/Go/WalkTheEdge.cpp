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

// The step along the first edge of the way, by its kind: walk, hop, climb, lift, door, portal...
std::optional<TaskStep> GoToTask::WalkTheEdge(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;
    const Way& way = *going.mWay;

    switch (first.mKind)
    {
        case EdgeKind::eMount:
            return MountStep(bot, way);
        case EdgeKind::eDismount:
            return DismountStep(bot, way);
        case EdgeKind::eRoll:
            return RollStep(bot, lastFailed, way);
        case EdgeKind::eRunJump:
            return RunJumpStep(bot, lastFailed, way);
        case EdgeKind::eLift:
            // (ridden: off the beast on the platform, the lift worked on foot, and on it again where it stops)
            if (nav.Nodes()[first.mFrom].mRide)
            {
                return RideLiftStep(bot, way);
            }
            if (ShaftSligHold(bot, nav.Nodes()[first.mFrom].mY, nav.Nodes()[first.mTo].mY))
            {
                mSteps--;
                return TaskStep::Do(Prim::Wait(2));
            }
            // (AO, saving them: leading, not ridden until the ones following are on the platform, for 300 frames at most)
            if (mLeading && !bot.IsAe() && bot.SavesMudokons() && abe.Settled() && LeadLiftWaits(nav, bot.GetWorld(), abe, way.mCur))
            {
                if (mLeadLiftWaits++ >= kLeadLiftWaitMax)
                {
                    return TaskStep::Failed("the ones he leads don't come onto the lift");
                }
                if (mLeadLiftWaits == 1)
                {
                    bot.Log("the ones he leads are not on the lift's platform: waited for before the ride");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(2));
            }
            // (AE, saving them, the Brewery: through where a drill goes across the shaft only as it leaves the time for the
            // ride. Zulag 7: "carefully go back up past the horizontal drill", Drill#11004 over the stop of 987,720.)
            // (as late as 24 frames, or 4 sooner: the grab of the rope is some 8 frames before the platform moves, and the ride
            // stops some 8 frames where it goes onto the next screen. Measured, p6/m/death: from 987,460 down, the platform
            // was held at 560 for 8 frames, and Drill#11004 came back over the shaft as he got to the bottom: dead at 987,720.)
            // (AE, saving them, the Brewery: through where a drill goes across the shaft only as it leaves the time for the
            // ride, him and the one he takes along beside him. Zulag 7: "Watch out for the drill on the way down!", "carefully
            // go back up past the horizontal drill", Drill#11004 over the stop of 987,720. Its screen comes on only as the
            // platform gets to it, and the drill with it, at the same place in its stroke each time: ridden down in one go it
            // came back over the shaft as he got to the bottom, dead at 987,720 every try (p6/m/death). So down, he is held
            // on the rope short of it on its screen first (ShaftHoldStep).)
            if (bot.IsAe() && bot.SavesMudokons() && nav.Input().mZulag7 && abe.Settled())
            {
                const NavFeature* drill = LiftSweep(nav, first);
                const NavNode& from = nav.Nodes()[first.mFrom];
                const NavNode& to = nav.Nodes()[first.mTo];
                if (drill && to.mY > from.mY && bot.GetWorld().mSweeps.empty() && drill->mY1 - 40 > from.mY + 20)
                {
                    mShaftHold = 1;
                    mShaftHoldY = drill->mY1 - 40;
                    mShaftHoldEdge = path[0];
                    mLiftDrillWaits = 0;
                    bot.Log("the lift from " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " goes through a drill's way off this screen: held at " + std::to_string(mShaftHoldY) + " first");
                    TaskStep held;
                    ShaftHoldStep(bot, held);
                    return held;
                }
                bool clear = true;
                for (s32 late = 0; drill && late <= 10 && clear; late += 2)
                {
                    clear = RideClear(bot.GetWorld(), from.mX, from.mY, to.mY, from.mHalf, late + 6);
                }
                if (!clear && mLiftDrillWaits < 3000)
                {
                    if (mLiftDrillWaits++ == 0)
                    {
                        bot.Log("the lift from " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " goes through a drill's way: ridden as it leaves the time");
                    }
                    mSteps--;
                    return TaskStep::Do(Prim::Wait(1));
                }
            }
            mLiftDrillWaits = 0;
            mLastEdge = path[0];
            return TaskStep::Do(Prim::Lift(nav.Nodes()[first.mTo].mY));

        case EdgeKind::eWalk:
            return WalkStep(bot, lastFailed, way);
        case EdgeKind::eFall:
            return FallStep(bot, lastFailed, way);
        case EdgeKind::eHop:
            return HopStep(bot, lastFailed, way);
        case EdgeKind::eHoistUp:
        case EdgeKind::eDoor:
        case EdgeKind::eWell:
            return ClimbStep(bot, lastFailed, way);
        case EdgeKind::eHoistDown:
            return HoistDownStep(bot, lastFailed, way);
        case EdgeKind::ePortal:
            return PortalStep(bot, lastFailed, way);
        case EdgeKind::eTeleport:
            return TeleportStep(bot, lastFailed, way);
    }
    return std::nullopt;
}

} // namespace BotAe
