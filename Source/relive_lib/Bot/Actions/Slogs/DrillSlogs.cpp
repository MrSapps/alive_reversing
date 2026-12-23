#include <cmath>
#include "../TaskBase.hpp"
#include "DrillSlogs.hpp"
#include "../Use/Use.hpp"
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

DrillSlogsTask::~DrillSlogsTask() = default;

TaskStep DrillSlogsTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const Entity* lever = world.Find(mLever);
    if (!lever)
    {
        return TaskStep::Failed("no such entity");
    }
    // The value its drills go at, and the Slogs still alive under them
    s32 on = 1;
    s32 left = 0;
    for (const Entity& drill : world.mEntities)
    {
        if (drill.mKind == EntityKind::eDrill && drill.mInputs[0] == 1 && drill.mSwitch == lever->mSwitch)
        {
            on = drill.mInputs[1] ? 0 : 1;
            left += world.SlogsAsleepUnder(drill);
        }
    }
    const bool going = (world.Switch(lever->mSwitch) != 0) == (on != 0);
    if (mPhase == 0 && (going || left == 0))
    {
        mPhase = 1;
        mUse.reset();
    }
    if (mPhase == 1)
    {
        if (left > 0 && going)
        {
            if ((mWaited += 2) > 400)
            {
                return TaskStep::Failed("the drills did not get the Slogs");
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        if (left == 0 && mWaited > 0)
        {
            bot.Log("the Slogs under the drills of switch " + std::to_string(lever->mSwitch) + " are dead after " + std::to_string(mWaited) + " frames: the lever again");
        }
        mPhase = 2;
    }
    if (mPhase == 2 && !going)
    {
        return left == 0 ? TaskStep::Done() : TaskStep::Failed("the drills are off and Slogs are left");
    }
    if (!mUse)
    {
        mUse = std::make_unique<UseTask>(mLever, mPhase == 0 ? on : (on ? 0 : 1));
    }
    const TaskStep step = mUse->Next(bot, lastFailed);
    if (step.mKind == TaskStep::Kind::eDone)
    {
        mUse.reset();
        return TaskStep::Do(Prim::Wait(1));
    }
    return step;
}

} // namespace Bot
