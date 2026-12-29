#include "FedDash.hpp"
#include "../Mudokons/Lead.hpp"
#include "../Use/PullLever.hpp"
#include "../../World/Drops.hpp"
#include "../../Moves/Line.hpp"
#include <algorithm>
#include <iterator>
#include <set>

namespace BotCore {

static const s32 kBonesTried = 3;           // search: thrown before he goes: with three Slogs about, one bone is gone before he is back
static const std::size_t kCellsTried = 2;   // search: the nearest cells of the place he runs to
static const s32 kTimesAMeal = 3;           // search: dearer than what needs no bones

Facts FedDash::ExpectedResult() const
{
    switch (mEnd)
    {
        case End::eBack:
            return PullLever(Who::Abe(), mLever).ExpectedResult();
        case End::eThrough:
        {
            // (he is under it, and what was no way with the door shut is another from there: RunIn)
            Facts changes = {Through(mLever.mId)};
            std::transform(mLever.mHangs.begin(), mLever.mHangs.end(), std::back_inserter(changes), [](u32 thing) { return Changed(thing); });
            return changes;
        }
        case End::eThere:
            break;
    }
    return {In(Who::Abe(), mTo)};
}

Facts FedDash::ComesLater() const
{
    return mEnd == End::eBack ? PullLever(Who::Abe(), mLever).ComesLater() : Facts();
}

Facts FedDash::Leaves(const WorldView& view) const
{
    Facts left;
    for (const Place& place : mEnd == End::eThere ? view.PlacesApartFrom(mTo) : std::vector<Place>())
    {
        left.push_back(In(Who::Abe(), place));
    }
    return left;
}

bool FedDash::Destination(Place& place) const
{
    place = mTo;
    return mEnd == End::eThere;
}

s32 FedDash::Cost(const Bot::NavGraph&) const
{
    return kTimesAMeal * kRoughCost - (mEnd == End::eThrough ? 1 : 0); // (through the door at once before back to where he was: it may shut by itself, and the bones are gone)
}

Line FedDash::Feeds(s32 bones, bool left, u32 aim)
{
    Line line = {Step::Face(left)};
    for (s32 i = 0; i < bones; i++)
    {
        line.insert(line.end(), {Step::Hold(Bot::Btn::eThrow, 1), Step::HoldUntil(Bot::Btn::eThrow | aim, Thrown(Throwing::eLetsGo))});
        line.push_back(Step::Until(i + 1 < bones ? Thrown(Throwing::eBusy, false) : Eats(kAnyHunter)));
    }
    return line;
}

// The fewest bones first, the nearest stand first; one more thrown at the lever only where he has it
std::vector<FedDash::Way> FedDash::Ways(const WorldView& view) const
{
    std::vector<Way> ways;
    const Cell here = view.CellOf(Who::Abe());
    if (here < 0)
    {
        return ways;
    }
    std::vector<Cell> cells = Lead::CellsByWay(view, mEnd == End::eThere ? mTo : Place{PlaceKind::eLeverStand, mLever.mId});
    cells.resize(std::min(cells.size(), kCellsTried));
    const bool left = mEater.mX < view.Map().Nodes()[static_cast<std::size_t>(here)].mX;
    const u32 ahead = left ? Bot::Btn::eLeft : Bot::Btn::eRight;
    for (s32 bones = 1; bones <= kBonesTried && view.IsTrue(CarriesSoMany(static_cast<u32>(bones))); bones++)
    {
        for (const u32 aim : {ahead, static_cast<u32>(Bot::Btn::eDown), static_cast<u32>(Bot::Btn::eUp)})
        {
            for (const Cell cell : cells)
            {
                ways.push_back({bones, aim, cell, false});
                if (mEnd != End::eThere && view.IsTrue(CarriesSoMany(static_cast<u32>(bones + 1))))
                {
                    ways.push_back({bones, aim, cell, true});
                }
            }
        }
    }
    return ways;
}

// The edge is the fall through a trap door of that switch
static bool FallsThrough(const WorldView& view, s32 edge, s32 switchId)
{
    const s32 thing = view.Map().Edges()[static_cast<std::size_t>(edge)].mFeature;
    const Bot::NavFeature* door = thing < 0 ? nullptr : &view.Map().Input().mFeatures[static_cast<std::size_t>(thing)];
    return door && door->mKind == Bot::FeatureKind::eTrapDoor && door->mSwitch == switchId && view.Map().Edges()[static_cast<std::size_t>(edge)].mKind == Bot::EdgeKind::eFall;
}

// He pulls it, throws the one more, and is off: back up by the map's way at a run, or on through the door before it shuts
Line FedDash::AtTheLever(const WorldView& view, const Way& way) const
{
    WorldView there = view;
    there.PretendAt(Who::Abe(), way.mBy);
    const Lines pulls = PullLever(Who::Abe(), mLever).InputToPerform(there);
    Line line = pulls.empty() ? Line() : pulls[0];
    if (way.mOneMore)
    {
        const bool left = mEater.mX < view.Map().Nodes()[static_cast<std::size_t>(way.mBy)].mX;
        const Line feeds = Feeds(1, left, left ? Bot::Btn::eLeft : Bot::Btn::eRight);
        line.insert(line.end(), feeds.begin(), feeds.end());
    }
    const Cell to = mEnd == End::eBack ? view.CellOf(Who::Abe()) : Drops::UnderDoor(view.Map(), mLever.mSwitch);
    std::vector<s32> on = to < 0 || to == way.mBy ? std::vector<s32>() : view.WayEdges(way.mBy, to, true);
    if (pulls.empty() || (on.empty() && to != way.mBy))
    {
        return {}; // (there is no way back up, or none on: that is no dash)
    }
    // (up to the door by the map's way, and through it with the key held: where he comes down under it the game says)
    const auto door = mEnd == End::eBack ? on.end() : std::find_if(on.begin(), on.end(), [&](s32 edge) { return FallsThrough(view, edge, mLever.mSwitch); });
    const u32 in = door == on.end() ? 0 : Bot::Btn::eRun | (view.Map().Edges()[static_cast<std::size_t>(*door)].mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight);
    on.erase(door, on.end());
    const Line off = WayLine(view.Map(), on, Bot::Gait::eRun);
    line.insert(line.end(), off.begin(), off.end());
    if (in != 0)
    {
        // (he is on the floor before the door: the run to its edge is the same run, and to stop there costs him the turns it is open)
        const Bot::NavEdge* before = on.empty() ? nullptr : &view.Map().Edges()[static_cast<std::size_t>(on.back())];
        const bool sameRun = before && before->mKind == Bot::EdgeKind::eWalk && before->mLeft == ((in & Bot::Btn::eLeft) != 0) && line.back().mKind == Step::Kind::eMoveTo;
        sameRun ? line.pop_back() : void();
        line.push_back(Step::HoldUntil(in, Through(mLever.mId)));
    }
    return line;
}

Lines FedDash::InputToPerform(const WorldView& view) const
{
    Lines lines;
    const Cell here = view.CellOf(Who::Abe());
    for (const Way& way : Ways(view))
    {
        Line line = Feeds(way.mBones, mEater.mX < view.Map().Nodes()[static_cast<std::size_t>(here)].mX, way.mAim);
        const Line down = way.mBy == here ? Line() : WayLine(view.Map(), view.WayEdges(here, way.mBy, true), Bot::Gait::eRun);
        line.insert(line.end(), down.begin(), down.end());
        const Line pulls = mEnd == End::eThere ? Line() : AtTheLever(view, way);
        line.insert(line.end(), pulls.begin(), pulls.end());
        lines.push_back((mEnd != End::eThere && pulls.empty()) || (down.empty() && way.mBy != here) ? Line() : line);
    }
    return lines;
}

Cell FedDash::EndCell(const WorldView& view, std::size_t variant) const
{
    const std::vector<Way> ways = Ways(view);
    return mEnd == End::eBack ? view.CellOf(Who::Abe()) : mEnd == End::eThere && variant < ways.size() ? ways[variant].mBy : -1; // (where he comes down through a door is the game's)
}

std::string FedDash::Text() const
{
    const std::string by = "Feed Slog#" + std::to_string(mEater.mId) + " and ";
    if (mEnd == End::eThere)
    {
        return by + "run to place " + std::to_string(static_cast<s32>(mTo.mKind)) + "#" + std::to_string(mTo.mId);
    }
    return by + "pull lever#" + std::to_string(mLever.mId) + (mEnd == End::eBack ? " and back" : " and run in");
}

// A gate that its switch keeps shut now stands on their floor between him and them: he is on their floor and not among them
static bool ShutOffFrom(const WorldView& view, Cell here, Cell theirs)
{
    const Bot::NavGraph& map = view.Map();
    const Bot::NavNode& his = map.Nodes()[static_cast<std::size_t>(here)];
    const Bot::NavNode& them = map.Nodes()[static_cast<std::size_t>(theirs)];
    const std::vector<s32> gates = map.BarriersBetween(his.mX, them.mX, them.mY, them.mHalf);
    return std::any_of(gates.begin(), gates.end(), [&](s32 at) {
        const Bot::NavFeature& gate = map.Input().mFeatures[static_cast<std::size_t>(at)];
        return gate.mSolid && gate.mSwitch > 1 && !view.IsTrue(SwitchIs(gate.mSwitch, gate.mStartClosed ? 1 : 0));
    });
}

// The map's way from where he is leads over that stretch of floor to a place beyond it, or to a way out that is on it: he is gone through that before they have eaten
static bool Crosses(const WorldView& view, Place place, s32 stretch, Cell theirs)
{
    const Cell here = view.CellOf(Who::Abe());
    const std::vector<Cell> cells = here < 0 ? std::vector<Cell>() : view.CellsOf(place);
    const std::vector<s32> way = cells.empty() ? std::vector<s32>() : view.WayEdges(here, cells[0], true);
    return !cells.empty() && (view.FloorOf(here) != stretch || ShutOffFrom(view, here, theirs)) && (place.mKind == PlaceKind::eExit || view.FloorOf(cells[0]) != stretch) && std::any_of(way.begin(), way.end(), [&](s32 edge) { return view.FloorOf(view.Map().Edges()[static_cast<std::size_t>(edge)].mTo) == stretch; });
}

static void FindOver(const WorldView& view, const Target& eater, s32 stretch, Cell theirs, PossibleActions& offers)
{
    for (const Place& place : view.Places())
    {
        const bool wanted = place.mKind == PlaceKind::eExit || place.mKind == PlaceKind::eGiver || place.mKind == PlaceKind::eLeverStand;
        if (wanted && Crosses(view, place, stretch, theirs))
        {
            offers.Add<FedDash>(eater, FedDash::End::eThere, Lever(), place);
        }
    }
}

void FedDash::Find(const WorldView& view, PossibleActions& offers)
{
    std::set<s32> floors; // (one Slog of each: whichever of them gets the bone)
    for (const Target& eater : view.Targets())
    {
        const auto its = std::find_if(view.Hunters().begin(), view.Hunters().end(), [&eater](const Hunter& hunter) { return hunter.mId == eater.mId; });
        const s32 stretch = !eater.mAnyEats || its == view.Hunters().end() ? 0 : view.FloorOf(its->mCell);
        if (stretch == 0 || !floors.insert(stretch).second)
        {
            continue;
        }
        for (const Lever& lever : view.Levers())
        {
            const bool isSet = lever.mSwitch > 1 && view.IsTrue(SwitchIs(lever.mSwitch, lever.mValueAfterPull));
            const bool amongThem = std::any_of(lever.mStands.begin(), lever.mStands.end(), [&](const Lever::Stand& stand) { return view.FloorOf(stand.mCell) == stretch; });
            if (lever.mKind == Lever::Kind::eLever && !isSet && amongThem)
            {
                offers.Add<FedDash>(eater, End::eBack, lever, Place());
                if (Drops::UnderDoor(view.Map(), lever.mSwitch) >= 0)
                {
                    offers.Add<FedDash>(eater, End::eThrough, lever, Place());
                }
            }
        }
        FindOver(view, eater, stretch, its->mCell, offers);
    }
}

} // namespace BotCore
