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
            if (mLeading && bot.SavesMudokons() && abe.Settled() && LeadLiftWaits(nav, bot.GetWorld(), abe, way.mCur))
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

} // namespace Bot
