#include "Action.hpp"
#include "Plan.hpp"
#include <algorithm>
#include "Actions/Exit.hpp"
#include "Actions/Go.hpp"
#include "Actions/PullLever.hpp"
#include "Actions/Lead.hpp"
#include "Actions/Rescue.hpp"
#include "Actions/WaitItOut.hpp"
#include "Actions/Shoot.hpp"
#include "Actions/TakeOver.hpp"
#include "Actions/TakeThrowable.hpp"
#include "Actions/Throw.hpp"

namespace BotCore {

static const std::size_t kPartsOfAPlace = 2; // search: a place that spans more parts is offered for the first two

// The parts of the map the place's cells lie in (at most two: a place that spans more is reached by crossing)
static std::vector<s32> PartsOfPlace(const View& view, const std::vector<Cell>& cells)
{
    std::vector<s32> parts;
    for (const Cell cell : cells)
    {
        const s32 part = view.TheZones().Part(cell);
        if (part >= 0 && std::find(parts.begin(), parts.end(), part) == parts.end() && parts.size() < kPartsOfAPlace)
        {
            parts.push_back(part);
        }
    }
    return parts;
}

static bool HasKey(const std::vector<Bot::Goap::Fact>& facts, u32 key)
{
    return std::any_of(facts.begin(), facts.end(), [key](const Bot::Goap::Fact& f) { return f.mKey == key; });
}

// The action coming from another part of the map (from < 0: from none, a cell something was lost at): it puts him in the place's part and loses
// every fact whose zone is another there, unless the action itself changes it
static void CrossFrom(Bot::Goap::Action& cross, const View& view, s32 from, s32 to)
{
    const Zones& zones = view.TheZones();
    for (std::size_t j = 0; j < zones.All().size(); j++)
    {
        const u32 key = zones.All()[j].mKey;
        if (!zones.Differs(j, from, to))
        {
            continue;
        }
        // (a fact the action needs and the move loses is needed before it and lost after: the move is still offered, from every other part)
        if (!HasKey(cross.mEffects, key))
        {
            cross.mEffects.push_back({key, 0});
        }
    }
    for (s32 part = 0; part < zones.Parts(); part++)
    {
        if (from < 0)
        {
            cross.mPre.push_back({Zones::InPart(part).mKey, 0});
        }
        cross.mEffects.push_back({Zones::InPart(part).mKey, part == to ? 1 : 0});
    }
    if (from >= 0)
    {
        cross.mPre.push_back(Zones::InPart(from));
    }
}

// The action as the search has it where facts were seen lost: for what moves Abe, one offer for each part of the map the place has cells in (he is in
// it: nothing is lost) and one for each part he can come from (it loses what the zones differ in)
static void AddByZones(std::vector<Bot::Goap::Action>& out, const Bot::Goap::Action& plain, const View& view, const Action& action)
{
    Place place;
    if (view.TheZones().Empty() || action.WhoDoes().mKind != Who::Kind::eAbe || !action.Destination(place))
    {
        out.push_back(plain);
        return;
    }
    const std::vector<s32> parts = PartsOfPlace(view, view.CellsOf(place));
    if (parts.empty())
    {
        out.push_back(plain);
        return;
    }
    for (const s32 part : parts)
    {
        Bot::Goap::Action same = plain;
        same.mPre.push_back(Zones::InPart(part));
        out.push_back(std::move(same));
    }
    for (s32 from = -1; from < view.TheZones().Parts(); from++)
    {
        Bot::Goap::Action cross = plain;
        if (std::find(parts.begin(), parts.end(), from) == parts.end())
        {
            CrossFrom(cross, view, from, parts[0]);
            out.push_back(std::move(cross));
        }
    }
}

std::vector<Bot::Goap::Action> Offers::ForSearch(const View& view, const std::vector<Never>& nevers) const
{
    std::vector<Bot::Goap::Action> out;
    s32 index = 0;
    for (const auto& action : mActions)
    {
        Bot::Goap::Action a;
        a.mTag = index++;
        a.mName = action->Text();
        a.mPre = action->Needs();
        // What Abe does is done with the pad his: the search puts the Leave in before it when it is a Slig's
        if (action->WhoDoes().mKind == Who::Kind::eAbe)
        {
            a.mPre.push_back(HoldsNobody());
        }
        a.mEffects = action->Changes();
        a.mCost = action->Cost(view.Map());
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
        AddByZones(out, a, view, *action);
    }
    return out;
}

// The table: every kind of action offers itself.
void FindAll(const View& view, Offers& offers)
{
    Lead::Find(view, offers);
    WaitItOut::Find(view, offers);
    Rescue::Find(view, offers);
    PullLever::Find(view, offers);
    Exit::Find(view, offers);
    Go::Find(view, offers);
    TakeOver::Find(view, offers);
    Leave::Find(view, offers);
    Shoot::Find(view, offers);
    TakeThrowable::Find(view, offers);
    Throw::Find(view, offers);
}

} // namespace BotCore
