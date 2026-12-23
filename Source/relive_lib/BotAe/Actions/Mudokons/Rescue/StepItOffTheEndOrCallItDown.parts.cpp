#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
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

#include "Calling.hpp"

namespace BotAe {

// The edge of its floor it is to step off over: the one found already, or the one it comes to as it follows him.
std::optional<TaskStep> RescueTask::FindTheEdgeItIsToStepOffOver(Rescuing& r, Calling& calling)
{
    Stepping& stepping = *calling.mStepping;
    const World& world = *r.mWorld;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;
    const NavGraph& g = *stepping.mG;

    calling.mEdge = mDropEdge;
    s32& edge = calling.mEdge;
    if (edge < 0 && mud->mFollowing)
    {
        const s32 mudNode = g.NodeAt(mud->mLiveX, mud->mLiveY, mud->mHalf, 20);
        edge = Domain::AoScreenDropEdge(g, mudNode, Domain::UseNode(g, *portal, nullptr), &world);
    }
    return std::nullopt;
}

} // namespace BotAe
