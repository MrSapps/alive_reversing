#include <cmath>
#include "../../TaskBase.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../ScrabWary.hpp"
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

namespace BotAe {

// The run-up of a hop: to its start, the farthest cell of the ledge that gives it.
std::optional<TaskStep> ScrabWaryTask::WalkToWhereTheRunUpOfAHopBegins(Waiting& waiting)
{
    const s32& cur = waiting.mCur;
    const std::vector<char>& hot = waiting.mHot;
    const Entity*& entity = waiting.mEntity;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;

    // (the run-up of a hop: to its start, the farthest cell of the ledge that gives it)
    if (stint.mRunUp >= 0 && stint.mFirst == 0 && mWentAt == 0 && !entity && !hot[cur] && cur != stint.mRunUp)
    {
        mGo = GoToNode(stint.mRunUp);
        return StartWhatComesNextInTheSameFrame(waiting);
    }
    return std::nullopt;
}

// Turned the way of the jump before the wait: the turn is ten frames, and at the moment itself there is none to
// spare.
std::optional<TaskStep> ScrabWaryTask::TurnTheWayOfTheJumpBeforeTheWait(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const s32& cur = waiting.mCur;
    const Entity*& entity = waiting.mEntity;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;

    // (and turned the way of the jump before the wait: the turn is ten frames, and at the moment itself there is none to spare)
    if (stint.mRunUp >= 0 && stint.mFirst == 0 && mWentAt == 0 && !entity && cur == stint.mRunUp && abe.mFacingLeft != nav.Edges()[static_cast<std::size_t>(stint.mPath[0])].mLeft)
    {
        return TaskStep::Do(Prim::Face(nav.Edges()[static_cast<std::size_t>(stint.mPath[0])].mLeft));
    }
    return std::nullopt;
}

} // namespace BotAe
