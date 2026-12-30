#include "Fly.hpp"
#include "../../World/AirWays.hpp"
#include "../../Moves/OnFoot.hpp"
#include <algorithm>
#include <iterator>
#include <utility>

// Where the level offers a flight: every thing, lever and lock there is a way through the air to, for his fart and for each flying Slig.
namespace BotCore {

static const s32 kFarOff = 1000000; // search: of a machine he has no way to now

// (what stands on its floor is reached from a little over that floor; a lock hears who is in its rectangle)
Fly::Errand Fly::OfALever(const WorldView& view, Job job, const Lever& lever)
{
    Errand errand;
    errand.mJob = job;
    errand.mLever = lever;
    errand.mTarget.mX = lever.mX;
    errand.mTarget.mY = job == Job::ePull && !lever.mStands.empty() ? view.Map().Nodes()[static_cast<std::size_t>(lever.mStands[0].mCell)].mY : lever.mY + kOver;
    return errand;
}

bool Fly::Leads(const AirWays& air, const Errand& errand, Facts& gates)
{
    Facts first;
    bool leads = false;
    for (const Stand& stand : StandsFor(errand.mJob))
    {
        Facts needs;
        if (air.Leads({errand.mTarget.mX + stand.mX, errand.mTarget.mY + stand.mY}, needs) && (!leads || needs.size() < first.size()))
        {
            leads = true;
            first = needs;
        }
    }
    gates = first;
    return leads;
}

// (from where he stands once he has a brew, or by a machine, before he has one by one that gives it: of those a way leads from, the one that is nearest to him)
void Fly::FindFarts(const WorldView& view, PossibleActions& offers)
{
    std::vector<std::pair<s32, u32>> starts;
    const bool has = view.IsTrue(HasBrew());
    starts.insert(starts.end(), has ? 1 : 0, {0, 0});
    for (const Brewer& brewer : view.Air().mBrewers)
    {
        if ((has || brewer.mLeft > 0) && !brewer.mStands.empty())
        {
            const s32 walk = view.CellOf(Who::Abe()) == brewer.mStands[0] ? 0 : view.WalkFrames(view.CellOf(Who::Abe()), brewer.mStands[0]);
            starts.push_back({walk < 0 ? kFarOff : walk, brewer.mId});
        }
    }
    std::sort(starts.begin(), starts.end());
    std::vector<AirWays> airs;
    std::transform(starts.begin(), starts.end(), std::back_inserter(airs), [&view](const auto& start) { return AirWays(view, true, false, BeginsAt(view, Flier(), true, start.second)); });
    for (const AirTarget& target : view.Air().mTargets)
    {
        Errand errand;
        errand.mTarget = target;
        Facts gates;
        // (a machine is of the foreground, and so is who drinks there: a blast hurts its own scale only)
        const auto leads = std::find_if(airs.begin(), airs.end(), [&](const AirWays& air) { return !target.mHalf && Leads(air, errand, gates); });
        if (leads != airs.end())
        {
            errand.mMachine = starts[static_cast<std::size_t>(leads - airs.begin())].second;
            offers.Add<Fly>(errand, Flier(), gates);
        }
    }
}

void Fly::FindFor(const WorldView& view, const Flier& flier, PossibleActions& offers)
{
    const AirWays air(view, false, flier.mHalf, {flier.mX, flier.mY});
    const auto offer = [&](const Errand& errand) {
        Facts gates;
        if (errand.mJob == Job::eLetGo || Leads(air, errand, gates))
        {
            offers.Add<Fly>(errand, flier, gates);
        }
    };
    offer({Job::eLetGo, {}, {}});
    for (const AirTarget& target : view.Air().mTargets)
    {
        if (target.mId != flier.mId && target.mHalf == flier.mHalf)
        {
            offer({Job::eBomb, target, {}});
        }
    }
    OnFoot onFeet(view);
    for (const Lever& lever : view.Levers())
    {
        std::vector<Cell> stands;
        std::transform(lever.mStands.begin(), lever.mStands.end(), std::back_inserter(stands), [](const Lever::Stand& stand) { return stand.mCell; });
        const bool set = view.IsTrue(SwitchIs(lever.mSwitch, lever.mValueAfterPull));
        if (lever.mKind == Lever::Kind::eLock && !set)
        {
            offer(OfALever(view, Job::eSay, lever));
        }
        else if (lever.mKind == Lever::Kind::eLever && !set)
        {
            Errand errand = OfALever(view, Job::ePull, lever);
            errand.mHimself = onFeet.ToAny(view.CellOf(Who::Abe()), stands); // (Barracks, path 1: the lever is two screens up, past Sligs and a wall of current)
            offer(errand);
        }
    }
}

void Fly::Find(const WorldView& view, PossibleActions& offers)
{
    FindFarts(view, offers);
    for (const Flier& flier : view.Air().mFliers)
    {
        FindFor(view, flier, offers);
    }
}

} // namespace BotCore
