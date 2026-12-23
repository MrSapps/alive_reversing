#include <cmath>
#include "../TaskBase.hpp"
#include "Drink.hpp"
#include "../../Moves/GoTo.hpp"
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

namespace BotAe {

DrinkTask::~DrinkTask() = default;

TaskStep DrinkTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const Entity* brew = world.Find(mBrew);
    if (!brew)
    {
        return TaskStep::Failed("no such entity");
    }
    if (world.mBrew)
    {
        return bot.Abe().Settled() ? TaskStep::Done() : TaskStep::Do(Prim::Wait(1));
    }
    const s32 at = Domain::UseNode(bot.Nav(), *brew, nullptr);
    // Out of a shadow beside it onto a floor a Slig walks: the drink takes some 56 frames and the step back into the
    // shadow some 12 more, so only as every Slig of that floor walks away with 60 or more to go to the end of its
    // beat (and its pause there). (Zulag 9's sixth level: "drink a Brew after he starts walking left"; out as it
    // stood at the end of its beat, it turned to him as he drank.)
    const NavGraph& nav = bot.Nav();
    const s32 cur = bot.AbeNode();
    if (cur >= 0 && at >= 0 && cur != at && (nav.Nodes()[cur].mHidden || nav.Nodes()[cur].mHiddenStill) && !nav.Nodes()[at].mHidden && std::abs(nav.Nodes()[cur].mX - nav.Nodes()[at].mX) <= 2 * NavGraph::GridStep(nav.Nodes()[at].mHalf) && mOutWaits < 3000)
    {
        const NavNode& use = nav.Nodes()[at];
        for (const SligAt& slig : world.mSligs)
        {
            if (slig.mAsleep || slig.mPossessed || slig.mHalf != use.mHalf || std::abs(slig.mY - use.mY) > 30 || nav.CameraOf(slig.mX, slig.mY - 5) != nav.CameraOf(use.mX, use.mY - 5))
            {
                continue;
            }
            s32 lo = 0;
            s32 hi = 0;
            const bool known = bot.BeatOf(slig, lo, hi);
            const bool away = slig.mMotion == 2 && slig.mFacingLeft == (slig.mX < use.mX);
            const s32 toGo = !known ? 0 : slig.mFacingLeft ? slig.mX - lo : hi - slig.mX;
            if (!away || toGo < 60)
            {
                if (mOutWaits++ == 0)
                {
                    bot.Log("in the shadow by the Brew machine: out to it as the Slig walks away with time to spare");
                }
                return TaskStep::Do(Prim::Wait(1));
            }
        }
    }
    if (bot.AbeNode() != at)
    {
        TaskStep step;
        if (!mGo)
        {
            mGo = std::make_unique<GoToTask>("to the Brew machine", [at](s32 n)
                                             { return n == at; });
        }
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (!bot.Abe().Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (++mDrinks > 6)
    {
        return TaskStep::Failed("the machine gave no Brew");
    }
    return TaskStep::Do(Prim::Wait(3, Btn::eUp));
}

} // namespace BotAe
