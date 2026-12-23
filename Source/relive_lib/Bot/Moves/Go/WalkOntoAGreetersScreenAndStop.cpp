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

// (and the reach of its beat on its floor, for the beam's sweep about it: its Scrab bounds' ends, or where it is)
static std::pair<s32, s32> GreeterBeat(const World& world, s32 x, s32 y)
{
    s32 lo = x;
    s32 hi = x;
    s32 leftEnd = -100000;
    s32 rightEnd = 100000;
    for (const std::pair<s32, s32>& b : world.mScrabBoundsLeft)
    {
        if (std::abs(b.second - y) <= 30 && b.first < x)
        {
            leftEnd = std::max(leftEnd, b.first + 23);
        }
    }
    for (const std::pair<s32, s32>& b : world.mScrabBoundsRight)
    {
        if (std::abs(b.second - y) <= 30 && b.first > x)
        {
            rightEnd = std::min(rightEnd, b.first - 23);
        }
    }
    lo = leftEnd > -100000 && x - leftEnd < 600 ? leftEnd : x - 300;
    hi = rightEnd < 100000 && rightEnd - x < 600 ? rightEnd : x + 300;
    return {lo, hi};
}

// AE: along a Greeter's floor to the hoist past it: walk onto its screen and stop, to see it first.
std::optional<TaskStep> GoToTask::WalkOntoAGreetersScreenAndStop(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const bool& atGoal = going.mAtGoal;
    return std::nullopt;
}

} // namespace Bot
