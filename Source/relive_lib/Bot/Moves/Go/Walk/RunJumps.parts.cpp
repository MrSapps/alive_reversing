#include <cmath>
#include "../../../Actions/TaskBase.hpp"
#include "../../../Actions/Sligs/ClearSlig.hpp"
#include "../../GoTo.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../Actions/TaskHelpers.hpp"

#include "Walking.hpp"

namespace Bot {

// HOW: the run into the next running jump goes on into it, without the stop at the cell the run-up would begin at.
std::optional<TaskStep> GoToTask::RunIntoTheNextRunningJumpWithNoStop(Walking& walk)
{
    const Way& way = *walk.mWay;
    NavGraph& nav = way.mNav;
    std::vector<s32>& path = way.mPath;
    const bool led = way.mLed;
    const std::size_t sweepStop = way.mSweepStop;
    const NavEdge& first = way.mFirst;
    std::size_t& last = walk.mLast;

    // (running jumps with no stop between, which are only there with a flying Slig about: straight into
    // them from the run, without the stop at the cell the run-up would begin at)
    if (last + 1 < path.size() && nav.Edges()[path[last + 1]].mKind == EdgeKind::eRunJump && nav.Edges()[path[last + 1]].mX2 != 0 && nav.Edges()[path[last + 1]].mLeft == first.mLeft && sweepStop > last && !led)
    {
        const NavEdge& chain = nav.Edges()[path[last + 1]];
        mLastEdge = path[last + 1];
        Prim jump = Prim::RunJump(chain.mX, chain.mLeft);
        jump.mX2 = chain.mX2;
        jump.mX3 = chain.mX3;
        return TaskStep::Do(jump);
    }
    return std::nullopt;
}

} // namespace Bot
