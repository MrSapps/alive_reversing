#include <cmath>
#include "../TaskBase.hpp"
#include "SwitchZone.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"

namespace Bot {

SwitchZoneTask::~SwitchZoneTask() = default;

s32 SwitchZoneTask::SetsSlogsOn(const World& world, s32 switchId, s32 abeX, s32 abeY)
{
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSlog && !e.mGone && e.mInputs[5] == switchId && switchId > 1 && std::abs(e.mY2 - abeY) <= 60)
        {
            return abeX >= e.CentreX() ? 1 : -1;
        }
    }
    return 0;
}

TaskStep SwitchZoneTask::Next(Bot& bot, const std::string& lastFailed)
{
    if (bot.GetWorld().Switch(mSwitch, true) != 0 && mRunThrough == 0)
    {
        return TaskStep::Done();
    }
    // A zone that sets Slogs on him: through it at a run and on, away from them, with no stop in it. Stood in it
    // until the plan had nothing more, he was caught 38 on. (Bonewerkz' Executive Office: "stepping through the red
    // sensor drops the slamdoor behind you and lets out the Slogs. Run right".)
    if (mRunThrough == 2)
    {
        mRunThrough = 0;
        const s32 from = bot.AbeNode();
        std::vector<s32> way;
        const s32 dir = SetsSlogsOn(bot.GetWorld(), mSwitch, bot.Abe().mX, bot.Abe().mY);
        if (dir != 0 && from >= 0 && bot.Nav().FindPath(from, mNode, bot.EdgeCostFn(), way))
        {
            bool straight = true;
            for (s32 edge : way)
            {
                straight = straight && bot.Nav().Edges()[edge].mKind == EdgeKind::eWalk && bot.Nav().Edges()[edge].mLeft == (dir < 0);
            }
            if (straight)
            {
                mRunThrough = dir;
                bot.Log("the zone of switch " + std::to_string(mSwitch) + " sets Slogs on him: through it at a run");
            }
        }
    }
    if (mRunThrough != 0)
    {
        if (bot.GetWorld().Switch(mSwitch, true) != 0 && ++mRanOn >= 30)
        {
            return TaskStep::Done();
        }
        if (++mWaits > 300)
        {
            return TaskStep::Failed("the zone did not set its switch");
        }
        return TaskStep::Do(Prim::Wait(1, (mRunThrough < 0 ? Btn::eLeft : Btn::eRight) | Btn::eRun));
    }
    if (!mBegun)
    {
        mBegun = true;
        mGo = GoToNode(mNode);
    }
    TaskStep step;
    if (!RunGo(mGo, bot, lastFailed, step))
    {
        return step;
    }
    if (step.mKind == TaskStep::Kind::eFailed)
    {
        return step;
    }
    if (++mWaits > 40)
    {
        return TaskStep::Failed("the zone did not set its switch");
    }
    return TaskStep::Do(Prim::Wait(3));
}

} // namespace Bot
