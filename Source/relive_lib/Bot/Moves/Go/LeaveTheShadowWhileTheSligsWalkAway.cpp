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

static bool OutToHoist(const NavGraph& nav, const std::vector<s32>& path)
{
    for (std::size_t i = 1; i < path.size() && i <= 3; i++)
    {
        const NavEdge& e = nav.Edges()[path[i]];
        if (e.mKind == EdgeKind::eHoistUp)
        {
            return true;
        }
        if (e.mKind != EdgeKind::eWalk || nav.Nodes()[e.mTo].mHidden)
        {
            return false;
        }
    }
    return false;
}

// AE: out of a shadow on a Slig's floor to a hoist, a jump or the next shadow: only while they walk away.
std::optional<TaskStep> GoToTask::LeaveTheShadowWhileTheSligsWalkAway(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;
    return std::nullopt;
}

} // namespace Bot
