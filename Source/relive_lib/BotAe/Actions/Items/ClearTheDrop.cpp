#include <cmath>
#include "../TaskBase.hpp"
#include "ClearTheDrop.hpp"
#include "../../Moves/GoTo.hpp"
#include "../Mudokons/Recruit.hpp"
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

bool ClearTheDropTask::ParkedClear(s32 mudX, s32 mudY, bool moving, s32 dropX, s32 floorY)
{
    return !moving && std::abs(mudY - floorY) <= 30 && std::abs(mudX - dropX) > 45;
}

TaskStep ClearTheDropTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (bot.IsAe() || !bot.SavesMudokons() || mPark < 0 || mPark >= static_cast<s32>(nav.Nodes().size()))
    {
        return TaskStep::Done();
    }
    const Entity* lever = world.Find(mLever);
    const Entity* drop = nullptr;
    for (const Entity& d : world.mEntities)
    {
        drop = drop ? drop : (lever && d.mKind == EntityKind::eDropper && d.mSwitch == lever->mSwitch ? &d : nullptr);
    }
    if (!drop)
    {
        return TaskStep::Done();
    }
    const NavNode& park = nav.Nodes()[mPark];
    if (mPhase == 0)
    {
        const std::vector<u32> under = Domain::MudokonsUnderTheDrop(world, drop->CentreX(), park.mY, park.mHalf);
        bool followed = false;
        for (const Entity& e : world.mEntities)
        {
            followed = followed || (e.mKind == EntityKind::eMudokon && e.mLive && !e.mGone && e.mFollowing);
        }
        if (under.empty() && !followed)
        {
            return TaskStep::Done();
        }
        mMud = under.empty() ? 0 : under[0];
        bot.Log(mMud != 0 ? "Mudokon#" + std::to_string(mMud) + " is at its work under the thing at " + std::to_string(drop->CentreX()) + ": called off it to " + std::to_string(park.mX) + "," + std::to_string(park.mY) + " first"
                          : "the ones that follow him are left at " + std::to_string(park.mX) + "," + std::to_string(park.mY) + ", not taken into the Slig's sight");
        mPhase = mMud != 0 ? 1 : 2;
        if (mMud != 0)
        {
            mRecruit = std::make_unique<RecruitTask>(mMud);
        }
    }
    if (mPhase == 1)
    {
        const TaskStep step = mRecruit->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return TaskStep::Failed("the Mudokon under the thing was not called off it: " + step.mWhy, step);
        }
        mPhase = 2;
    }
    if (mPhase == 2)
    {
        if (!mGo)
        {
            const s32 at = mPark;
            mGo = std::make_unique<GoToTask>("to the lever with the ones that follow", [at](s32 n)
                                             { return n == at; });
            mGo->SetLeading(true);
        }
        const TaskStep step = mGo->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        mPhase = 3;
    }
    // (there: until each that follows has stopped clear of the thing, then "wait")
    bool all = true;
    bool any = false;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && e.mLive && !e.mGone && e.mFollowing)
        {
            any = true;
            all = all && ParkedClear(e.mLiveX, e.mLiveY, e.mLiveMoving, drop->CentreX(), park.mY);
        }
    }
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mPhase == 3)
    {
        if (any && !all && (mWaits += 4) < 400)
        {
            return TaskStep::Do(Prim::Wait(4));
        }
        if (any && !all)
        {
            return TaskStep::Failed("the ones that follow him did not come clear of the thing");
        }
        mPhase = 4;
        mWaits = 0;
        if (any)
        {
            return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
        }
    }
    // (told: a moment for it to take, and again if one still follows)
    if (any && (mWaits += 10) < 120)
    {
        return mWaits % 40 == 0 ? TaskStep::Do(Prim::Press(bot.SpeakWait(), 6)) : TaskStep::Do(Prim::Wait(10));
    }
    return any ? TaskStep::Failed("the ones that follow him would not wait") : TaskStep::Done();
}

} // namespace BotAe
