#include "Lead.hpp"
#include "../Line.hpp"
#include <algorithm>

namespace BotCore {

Facts Lead::Needs() const
{
    return mHello ? Facts{In(Who::Abe(), {PlaceKind::eHello, mMud}), NobodyListens()} : Facts{Following(mMud)};
}

Facts Lead::Changes() const
{
    return {StandsBy(mMud, mPortal), In(Who::Abe(), {PlaceKind::eChant, mPortal})};
}

// Where he is no more once he stands by the portal: every other place
Facts Lead::Leaves(const View& view) const
{
    Facts left;
    for (const Place& place : view.Places())
    {
        if (place.mKind != PlaceKind::eChant || place.mId != mPortal)
        {
            left.push_back(In(Who::Abe(), place));
        }
    }
    return left;
}

std::vector<Cell> Lead::CellsByWay(const View& view, Place chant)
{
    const Cell from = view.CellOf(Who::Abe());
    std::vector<std::pair<s32, Cell>> cells;
    for (const Cell cell : view.InHisZone(view.CellsOf(chant)))
    {
        const s32 frames = cell == from ? 0 : view.WalkFrames(from, cell);
        if (frames >= 0)
        {
            cells.push_back({frames, cell});
        }
    }
    std::stable_sort(cells.begin(), cells.end());
    std::vector<Cell> out;
    for (const auto& cell : cells)
    {
        out.push_back(cell.second);
    }
    return out;
}

Line Lead::LeadLine(const View& view, u32 mud, u32 portal, Cell to, Bot::Gait gait, bool hello)
{
    Line line;
    if (hello)
    {
        line = {Step::Say(Speak::eHello), Step::Until(Answered(mud)), Step::SayTo(Speak::eFollowMe, mud), Step::Until(Following(mud))};
    }
    const Line way = WayLine(view.Map(), view.WayEdges(view.CellOf(Who::Abe()), to), gait);
    line.insert(line.end(), way.begin(), way.end());
    line.push_back(Step::Until(StandsBy(mud, portal)));
    return line;
}

Lines Lead::Do(const View& view) const
{
    Lines lines;
    for (const Cell cell : CellsByWay(view, {PlaceKind::eChant, mPortal}))
    {
        for (const Bot::Gait gait : {Bot::Gait::eRun, Bot::Gait::eWalk})
        {
            lines.push_back(LeadLine(view, mMud, mPortal, cell, gait, mHello));
        }
    }
    return lines;
}

std::size_t Lead::GaitsPerWay() const
{
    return 2;
}

std::string Lead::WhyNoLine(const View& view) const
{
    return "chant cells with a way: " + std::to_string(CellsByWay(view, {PlaceKind::eChant, mPortal}).size()) + " of " + std::to_string(view.CellsOf({PlaceKind::eChant, mPortal}).size());
}

// The Mudokon is not to be lost on the way
Facts Lead::Keeps(const View&) const
{
    return {Following(mMud)};
}

Facts Lead::Ends(const View&) const
{
    return {StandsBy(mMud, mPortal)};
}

std::string Lead::Text() const
{
    return "Lead Mudokon#" + std::to_string(mMud) + " to portal#" + std::to_string(mPortal) + (mHello ? "" : " (following)");
}

void Lead::Find(const View& view, Offers& offers)
{
    for (const Mudokon& mud : view.Mudokons())
    {
        if (!mud.mAlive || mud.mRescuedNow)
        {
            continue;
        }
        for (const Portal& portal : view.Portals())
        {
            offers.Add<Lead>(mud.mId, portal.mId, true);
            offers.Add<Lead>(mud.mId, portal.mId, false);
        }
    }
}

} // namespace BotCore
