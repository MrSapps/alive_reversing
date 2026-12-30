#include "Action.hpp"
#include "../Planner/Plan.hpp"
#include <algorithm>
#include "Sligs/Ambush.hpp"
#include "Sligs/EmptyKennel.hpp"
#include "Use/Exit.hpp"
#include "Use/Go.hpp"
#include "Use/PullLever.hpp"
#include "Use/DashPull.hpp"
#include "Mudokons/Lead.hpp"
#include "Paramites/KnockDown.hpp"
#include "Mudokons/CallOff.hpp"
#include "Mudokons/LeadOn.hpp"
#include "Use/LeapOver.hpp"
#include "Mudokons/LeadApart.hpp"
#include "Scrabs/Crush.hpp"
#include "Slogs/DrawOver.hpp"
#include "Sligs/DropOn.hpp"
#include "Use/AllOn.hpp"
#include "Use/KeepAway.hpp"
#include "Paramites/BeastErrand.hpp"
#include "Scrabs/PutAway.hpp"
#include "Scrabs/WalkOff.hpp"
#include "Scrabs/SetItOn.hpp"
#include "Slogs/DrawOnPlate.hpp"
#include "Use/StepOn.hpp"
#include "Use/OverThePlate.hpp"
#include "Slogs/FedDash.hpp"
#include "Scrabs/HangAside.hpp"
#include "Mudokons/DropMud.hpp"
#include "Use/GoUnseen.hpp"
#include "Use/Vanish.hpp"
#include "Mudokons/WalkIn.hpp"
#include "Use/RideTo.hpp"
#include "Use/RunOut.hpp"
#include "Use/TeleportOn.hpp"
#include "Sligs/SligTeleport.hpp"
#include "Use/TeleportThere.hpp"
#include "Use/TeleportTo.hpp"
#include "Items/Fly.hpp"
#include "Items/LeaveFart.hpp"
#include "Items/Drink.hpp"
#include "Mudokons/Soothe.hpp"
#include "Mudokons/Heal.hpp"
#include "Glukkons/TakeGlukkon.hpp"
#include "Glukkons/Answer.hpp"
#include "Use/NakedButton.hpp"
#include "Glukkons/CallGlukkon.hpp"
#include "Glukkons/OrderPull.hpp"
#include "Glukkons/OrderAlong.hpp"
#include "Glukkons/OrderLift.hpp"
#include "Glukkons/OrderFire.hpp"
#include "Glukkons/CallHelp.hpp"
#include "Glukkons/StepOnMine.hpp"
#include "Glukkons/SligOverMine.hpp"
#include "Use/RunIn.hpp"
#include "Elum/Sting.hpp"
#include "Items/Defuse.hpp"
#include "Use/RingBlast.hpp"
#include "Use/BeShrykull.hpp"
#include "Mudokons/Bring.hpp"
#include "Mudokons/Gather.hpp"
#include "Mudokons/BringUp.hpp"
#include "Mudokons/SetToWork.hpp"
#include "Mudokons/Work.hpp"
#include "Mudokons/Rescue.hpp"
#include "Mudokons/WaitItOut.hpp"
#include "Scrabs/Lure.hpp"
#include "Slogs/Fry.hpp"
#include "Use/OpenPortal.hpp"
#include "Sligs/Shoot.hpp"
#include "Sligs/ShootBelow.hpp"
#include "Sligs/TakeOver.hpp"
#include "Items/TakeThrowable.hpp"
#include "Items/Throw.hpp"

namespace BotCore {

// The action of that text makes something dead
static bool EndsSomething(const std::vector<std::unique_ptr<Action>>& actions, const std::string& text)
{
    return std::any_of(actions.begin(), actions.end(), [&text](const std::unique_ptr<Action>& other) {
        const Facts changes = other->ExpectedResult();
        return other->Text() == text && std::any_of(changes.begin(), changes.end(), [](const Fact& f) { return KindOf(f) == FactKind::eDead && f.mValue != 0; });
    });
}

std::vector<Bot::Goap::Action> PossibleActions::ForSearch(const WorldView& view, const std::vector<Never>& nevers, bool allOnTheWay) const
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
        a.mPre = action->Preconditions();
        // What Abe does is done with the pad his: the search puts the Leave in before it when it is a Slig's
        a.mPre.insert(a.mPre.end(), action->WhoDoes().mKind == Who::Kind::eAbe ? 1 : 0, HoldsNobody());
        for (const auto& [gate, open] : mGates)
        {
            if (gate.first == a.mName && view.IsTrue(SwitchIs(gate.second, open)))
            {
                a.mPre.push_back(SwitchIs(gate.second, open));
            }
        }
        a.mEffects = action->ExpectedResult();
        // (turned away that often and in his way again: once more only for what ends something, the ball that needs it fed first)
        const bool worn = times >= kTurnedAwayInVain;
        const auto endsSomething = [this](const std::string& text) { return EndsSomething(mActions, text); };
        // (the need of what ends something is its own, the set's number and one: what is worn makes that one alone. So is that of a never the turn of a switch is no help to)
        const auto setOf = [&endsSomething](const Never& never) { return never.mFailedBothWays || endsSomething(never.mAction) ? never.mStopperId + 1 : never.mStopperId; };
        if (worn)
        {
            a.mEffects.erase(std::remove(a.mEffects.begin(), a.mEffects.end(), Changed(action->TurnsAway())), a.mEffects.end());
        }
        a.mCost = (action->Cost(view.Map()) << times);
        for (const Never& never : nevers)
        {
            if (never.mAction == a.mName)
            {
                std::transform(never.mBeyond.begin(), allOnTheWay ? never.mBeyond.end() : never.mBeyond.begin(), std::back_inserter(a.mPre), [](const Guid& mine) { return Changed(NumberOfGuid(mine)); });
                a.mPre.push_back(never.mNearer >= 0 ? In(action->WhoDoes(), {PlaceKind::eNearer, static_cast<u32>(never.mNearer)}) : Changed(setOf(never)));
            }
            // an action that changes one of the stoppers changes the set
            const Facts changes = action->ExpectedResult();
            const bool noHelp = never.mFailedBothWays && std::any_of(changes.begin(), changes.end(), [](const Fact& fact) { return KindOf(fact) == FactKind::eSwitch; });
            const auto isChanged = [&changes](const Never::Stopper& stopper) {
                return std::any_of(changes.begin(), changes.end(), [&stopper](const Fact& fact) { return fact.mKey == Changed(NumberOfGuid(stopper.mTlv)).mKey; });
            };
            const bool opens = std::any_of(never.mOpensTheKill.begin(), never.mOpensTheKill.end(), [&changes](const Fact& need) { return std::find(changes.begin(), changes.end(), need) != changes.end(); });
            if (opens || (!noHelp && std::any_of(never.mStoppers.begin(), never.mStoppers.end(), isChanged) && (!worn || endsSomething(never.mAction))))
            {
                a.mEffects.push_back(Changed(setOf(never)));
            }
        }
        const Facts left = action->Leaves(view);
        std::transform(left.begin(), left.end(), std::back_inserter(a.mEffects), [](const Fact& fact) { return Fact{fact.mKey, 0}; });
        out.push_back(std::move(a));
    }
    return out;
}

// (each of them looks for things that only Exoddus' paths have)
static void FindInExoddus(const WorldView& view, PossibleActions& offers)
{
    Heal::Find(view, offers);
    AllOn::Find(view, offers);
    KeepAway::Find(view, offers);
    Vanish::Find(view, offers);
    BeastErrand::Find(view, offers);
    PutAway::Find(view, offers);
    WalkOff::Find(view, offers);
    SetItOn::Find(view, offers);
    HangAside::Find(view, offers);
    GoUnseen::Find(view, offers);
    RunOut::Find(view, offers);
    OverThePlate::Find(view, offers);
    RideTo::Find(view, offers);
    TeleportTo::Find(view, offers);
    TeleportThere::Find(view, offers);
    SligTeleport::Find(view, offers);
    TeleportOn::Find(view, offers);
    Fly::Find(view, offers);
    LeaveFart::Find(view, offers);
    Drink::Find(view, offers);
    Soothe::Find(view, offers);
    TakeGlukkon::Find(view, offers);
    Answer::Find(view, offers);
    NakedButton::Find(view, offers);
    CallGlukkon::Find(view, offers);
    OrderPull::Find(view, offers);
    OrderAlong::Find(view, offers);
    OrderLift::Find(view, offers);
    OrderFire::Find(view, offers);
    CallHelp::Find(view, offers);
    StepOnMine::Find(view, offers);
    SligOverMine::Find(view, offers);
    LeaveGlukkon::Find(view, offers);
}

// The table: every kind of action offers itself.
void FindAll(const WorldView& view, PossibleActions& offers)
{
    Lead::Find(view, offers);
    CallOff::Find(view, offers);
    LeadOn::Find(view, offers);
    LeadApart::Find(view, offers);
    LeapOver::Find(view, offers);
    KnockDown::Find(view, offers);
    Halt::Find(view, offers);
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
    Sting::Find(view, offers);
    Defuse::Find(view, offers);
    RingBlast::Find(view, offers);
    Bring::Find(view, offers);
    Gather::Find(view, offers);
    BringUp::Find(view, offers);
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

// It turns the switch of the trap door he stands on: where he comes down is no place he was asked to stay in, the way on from there is asked instead
bool Action::TakesHisFloorAway(const WorldView& view) const
{
    const Cell here = view.CellOf(WhoDoes());
    const s32 door = here < 0 || static_cast<std::size_t>(here) >= view.Map().Nodes().size() ? -1 : view.Map().Nodes()[static_cast<std::size_t>(here)].mTrapDoor;
    const Facts changes = ExpectedResult();
    return door >= 0 && std::any_of(changes.begin(), changes.end(), [&](const Fact& change) {
               return KindOf(change) == FactKind::eSwitch && static_cast<s32>(IdOf(change)) == view.Map().Input().mFeatures[static_cast<std::size_t>(door)].mSwitch;
           });
}

} // namespace BotCore
