#include "Action.hpp"
#include "Plan.hpp"
#include <algorithm>
#include "Actions/Ambush.hpp"
#include "Actions/EmptyKennel.hpp"
#include "Actions/Exit.hpp"
#include "Actions/Go.hpp"
#include "Actions/PullLever.hpp"
#include "Actions/DashPull.hpp"
#include "Actions/Lead.hpp"
#include "Actions/CallOff.hpp"
#include "Actions/LeadOn.hpp"
#include "Actions/Crush.hpp"
#include "Actions/DrawOver.hpp"
#include "Actions/DropOn.hpp"
#include "Exoddus/AllOn.hpp"
#include "Exoddus/BeastErrand.hpp"
#include "Exoddus/PutAway.hpp"
#include "Exoddus/SetItOn.hpp"
#include "Exoddus/DrawOnPlate.hpp"
#include "Exoddus/StepOn.hpp"
#include "Exoddus/FedDash.hpp"
#include "Exoddus/HangAside.hpp"
#include "Exoddus/DropMud.hpp"
#include "Exoddus/GoUnseen.hpp"
#include "Exoddus/Vanish.hpp"
#include "Exoddus/WalkIn.hpp"
#include "Exoddus/RideTo.hpp"
#include "Exoddus/RunOut.hpp"
#include "Exoddus/TeleportTo.hpp"
#include "Exoddus/Fly.hpp"
#include "Exoddus/LeaveFart.hpp"
#include "Exoddus/Drink.hpp"
#include "Exoddus/Soothe.hpp"
#include "Exoddus/Heal.hpp"
#include "Exoddus/TakeGlukkon.hpp"
#include "Exoddus/Answer.hpp"
#include "Exoddus/NakedButton.hpp"
#include "Exoddus/CallGlukkon.hpp"
#include "Exoddus/OrderPull.hpp"
#include "Exoddus/OrderLift.hpp"
#include "Exoddus/OrderFire.hpp"
#include "Exoddus/CallHelp.hpp"
#include "Exoddus/StepOnMine.hpp"
#include "Actions/RunIn.hpp"
#include "Actions/Defuse.hpp"
#include "Actions/RingBlast.hpp"
#include "Actions/BeShrykull.hpp"
#include "Actions/Bring.hpp"
#include "Exoddus/Gather.hpp"
#include "Exoddus/SetToWork.hpp"
#include "Exoddus/Work.hpp"
#include "Actions/Rescue.hpp"
#include "Actions/WaitItOut.hpp"
#include "Actions/Lure.hpp"
#include "Actions/Fry.hpp"
#include "Actions/OpenPortal.hpp"
#include "Actions/Shoot.hpp"
#include "Actions/ShootBelow.hpp"
#include "Actions/TakeOver.hpp"
#include "Actions/TakeThrowable.hpp"
#include "Actions/Throw.hpp"

namespace BotCore {

// The action of that text makes something dead
static bool EndsSomething(const std::vector<std::unique_ptr<Action>>& actions, const std::string& text)
{
    return std::any_of(actions.begin(), actions.end(), [&text](const std::unique_ptr<Action>& other) {
        const Facts changes = other->Changes();
        return other->Text() == text && std::any_of(changes.begin(), changes.end(), [](const Fact& f) { return KindOf(f) == FactKind::eDead && f.mValue != 0; });
    });
}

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
        // (turned away that often and in his way again: once more only for what ends something, the ball that needs it fed first)
        const bool worn = times >= kTurnedAwayInVain;
        const auto endsSomething = [this](const std::string& text) { return EndsSomething(mActions, text); };
        // (the need of what ends something is its own, the set's number and one: what is worn makes that one alone)
        const auto setOf = [&endsSomething](const Never& never) { return endsSomething(never.mAction) ? never.mStopperId + 1 : never.mStopperId; };
        if (worn)
        {
            a.mEffects.erase(std::remove(a.mEffects.begin(), a.mEffects.end(), Changed(action->TurnsAway())), a.mEffects.end());
        }
        a.mCost = (action->Cost(view.Map()) << times);
        for (const Never& never : nevers)
        {
            if (never.mAction == a.mName)
            {
                a.mPre.push_back(never.mNearer >= 0 ? In(action->WhoDoes(), {PlaceKind::eNearer, static_cast<u32>(never.mNearer)}) : Changed(setOf(never)));
            }
            // an action that changes one of the stoppers changes the set
            for (const Never::Stopper& stopper : never.mStoppers)
            {
                for (const Fact& effect : action->Changes())
                {
                    if (effect.mKey == Changed(NumberOfGuid(stopper.mTlv)).mKey && (!worn || endsSomething(never.mAction)))
                    {
                        a.mEffects.push_back(Changed(setOf(never)));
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

// (each of them looks for things that only Exoddus' paths have)
static void FindInExoddus(const View& view, Offers& offers)
{
    Heal::Find(view, offers);
    AllOn::Find(view, offers);
    Vanish::Find(view, offers);
    BeastErrand::Find(view, offers);
    PutAway::Find(view, offers);
    SetItOn::Find(view, offers);
    HangAside::Find(view, offers);
    GoUnseen::Find(view, offers);
    RunOut::Find(view, offers);
    RideTo::Find(view, offers);
    TeleportTo::Find(view, offers);
    Fly::Find(view, offers);
    LeaveFart::Find(view, offers);
    Drink::Find(view, offers);
    Soothe::Find(view, offers);
    TakeGlukkon::Find(view, offers);
    Answer::Find(view, offers);
    NakedButton::Find(view, offers);
    CallGlukkon::Find(view, offers);
    OrderPull::Find(view, offers);
    OrderLift::Find(view, offers);
    OrderFire::Find(view, offers);
    CallHelp::Find(view, offers);
    StepOnMine::Find(view, offers);
    LeaveGlukkon::Find(view, offers);
}

// The table: every kind of action offers itself.
void FindAll(const View& view, Offers& offers)
{
    Lead::Find(view, offers);
    CallOff::Find(view, offers);
    LeadOn::Find(view, offers);
    WaitItOut::Find(view, offers);
    Lure::Find(view, offers);
    Ambush::Find(view, offers);
    Ambush::FindTimed(view, offers);
    Fry::Find(view, offers);
    Crush::Find(view, offers);
    DrawOver::Find(view, offers);
    OpenPortal::Find(view, offers);
    Rescue::Find(view, offers);
    PullLever::Find(view, offers);
    DashPull::Find(view, offers);
    DropOn::Find(view, offers);
    DropMud::Find(view, offers);
    WalkIn::Find(view, offers);
    RunIn::Find(view, offers);
    Defuse::Find(view, offers);
    RingBlast::Find(view, offers);
    Bring::Find(view, offers);
    Gather::Find(view, offers);
    Work::Find(view, offers);
    SetToWork::Find(view, offers);
    FindInExoddus(view, offers);
    Exit::Find(view, offers);
    Go::Find(view, offers);
    TakeOver::Find(view, offers);
    Leave::Find(view, offers);
    Shoot::Find(view, offers);
    ShootBelow::Find(view, offers);
    EmptyKennel::Find(view, offers);
    TakeThrowable::Find(view, offers);
    Throw::Find(view, offers);
    ThrowAway::Find(view, offers);
    FedDash::Find(view, offers);
    DrawOnPlate::Find(view, offers);
    StepOn::Find(view, offers);
    BeShrykull::Find(view, offers);
}

} // namespace BotCore
