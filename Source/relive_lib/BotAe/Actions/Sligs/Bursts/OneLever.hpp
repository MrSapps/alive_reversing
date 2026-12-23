#pragma once

#include "../../../Planner/DomainHelpers.hpp"
#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
#include "../../../BeatWay.hpp"
#include "../../../FollowBelow.hpp"
#include "../../../FartFlight.hpp"
#include "../../../ZCrossing.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../../Planner/DomainHelpers.hpp"
#include "GuessCost.hpp"
#include "OneCell.hpp"

namespace BotAe {

// What a part of OfferToPullALeverItCanGetTo says: nothing (the next part looks), or the end of this edge, or of all of them
enum class OneLeverVerdict
{
    eSkipThisLever,   // what is left of this edge is not looked at (a `continue`)
    eStopTheLevers,   // no edge after this one is looked at (a `break`)
};

// One lever being offered: what the parts of OfferToPullALeverItCanGetTo find out about it, in turn.
struct Domain::Builder::OneLever final
{
    OneCell* mCell;   // the cell the Slig is taken over from
    const Entity* mLever;   // the lever

    bool mUnread{};   // nothing known reads the lever's switch (made by TakeTheLeverTheSligCanGetToAndBeginThePullStep)
    s32 mUse{};   // the cell the lever is pulled from (made by TakeTheLeverTheSligCanGetToAndBeginThePullStep)
    DomainStep mPull{};   // the step of the pull (made by TakeTheLeverTheSligCanGetToAndBeginThePullStep)
    std::vector<Goap::Fact> mPullPre{};   // what the pull needs (made by OfferPullingTheLeverWithTheSlogsAsleepThereAndTheSligsLetOutGone)
};

} // namespace BotAe
