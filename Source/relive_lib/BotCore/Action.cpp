#include "Action.hpp"
#include "Plan.hpp"
#include <algorithm>
#include "Actions/Exit.hpp"
#include "Actions/Go.hpp"
#include "Actions/PullLever.hpp"
#include "Actions/Lead.hpp"
#include "Actions/CallOff.hpp"
#include "Actions/Crush.hpp"
#include "Actions/DropOn.hpp"
#include "Actions/RunIn.hpp"
#include "Actions/Defuse.hpp"
#include "Actions/RingBlast.hpp"
#include "Actions/BeShrykull.hpp"
#include "Actions/Bring.hpp"
#include "Actions/Gather.hpp"
#include "Actions/Work.hpp"
#include "Actions/Rescue.hpp"
#include "Actions/WaitItOut.hpp"
#include "Actions/Lure.hpp"
#include "Actions/OpenPortal.hpp"
#include "Actions/Shoot.hpp"
#include "Actions/ShootBelow.hpp"
#include "Actions/TakeOver.hpp"
#include "Actions/TakeThrowable.hpp"
#include "Actions/Throw.hpp"

namespace BotCore {

std::vector<Bot::Goap::Action> Offers::ForSearch(const View& view, const std::vector<Never>& nevers) const
{
    std::vector<Bot::Goap::Action> out;
    s32 index = 0;
    for (const auto& action : mActions)
    {
        const auto turned = mTurnedAway.find(action->TurnsAway());
        const s32 times = turned == mTurnedAway.end() ? 0 : turned->second;
        Bot::Goap::Action a;
        a.mTag = index++;
        if (times >= kTurnedAwayMost)
        {
            continue;
        }
        a.mName = action->Text();
        a.mPre = action->Needs();
        // What Abe does is done with the pad his: the search puts the Leave in before it when it is a Slig's
        if (action->WhoDoes().mKind == Who::Kind::eAbe)
        {
            a.mPre.push_back(HoldsNobody());
        }
        a.mEffects = action->Changes();
        a.mCost = (action->Cost(view.Map()) << times) + action->Far(view);
        for (const Never& never : nevers)
        {
            if (never.mAction == a.mName)
            {
                a.mPre.push_back(never.mNearer >= 0 ? In(Who::Abe(), {PlaceKind::eNearer, static_cast<u32>(never.mNearer)}) : Changed(never.mStopperId));
            }
            // an action that changes one of the stoppers changes the set
            for (const Never::Stopper& stopper : never.mStoppers)
            {
                for (const Fact& effect : action->Changes())
                {
                    if (effect.mKey == Changed(NumberOfGuid(stopper.mTlv)).mKey)
                    {
                        a.mEffects.push_back(Changed(never.mStopperId));
                    }
                }
            }
        }
        for (const Fact& left : action->Leaves(view))
        {
            a.mEffects.push_back({left.mKey, 0});
        }
        out.push_back(std::move(a));
    }
    return out;
}

// The table: every kind of action offers itself.
void FindAll(const View& view, Offers& offers)
{
    Lead::Find(view, offers);
    CallOff::Find(view, offers);
    WaitItOut::Find(view, offers);
    Lure::Find(view, offers);
    Crush::Find(view, offers);
    OpenPortal::Find(view, offers);
    Rescue::Find(view, offers);
    PullLever::Find(view, offers);
    DropOn::Find(view, offers);
    RunIn::Find(view, offers);
    Defuse::Find(view, offers);
    RingBlast::Find(view, offers);
    Bring::Find(view, offers);
    Gather::Find(view, offers);
    Work::Find(view, offers);
    Exit::Find(view, offers);
    Go::Find(view, offers);
    TakeOver::Find(view, offers);
    Leave::Find(view, offers);
    Shoot::Find(view, offers);
    ShootBelow::Find(view, offers);
    TakeThrowable::Find(view, offers);
    Throw::Find(view, offers);
    BeShrykull::Find(view, offers);
}

} // namespace BotCore
