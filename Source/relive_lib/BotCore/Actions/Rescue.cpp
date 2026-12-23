#include "Rescue.hpp"
#include "Lead.hpp"
#include "../Line.hpp"
#include <algorithm>

namespace BotCore {

// He stands where the Mudokon answers a hello and says it there: the line leads it to the portal and chants (no Lead before it, when the birds are heard
// from the hello cells); one that follows already and stands by the portal is chanted out from the chant cells (Lead, which leads it there, changes that)
Facts Rescue::Needs() const
{
    Facts needs = mHello ? Facts{In(Who::Abe(), {PlaceKind::eHello, mMud}), NobodyListens()} : Facts{Following(mMud), In(Who::Abe(), {PlaceKind::eChant, mPortal})};
    needs.push_back(BirdsAt(mPortal));
    needs.push_back(StandsBy(mMud, mPortal));
    return needs;
}

Facts Rescue::Changes() const
{
    return {Rescued(mMud), In(Who::Abe(), {PlaceKind::eChant, mPortal})};
}

// A line for each chant cell of the portal, the nearest by the map's way first: the lead (Lead's own steps), then the chant until the portal has taken it
Lines Rescue::Do(const View& view) const
{
    Lines lines;
    for (const Cell cell : Lead::CellsByWay(view, mPortal))
    {
        for (const Bot::Gait gait : {Bot::Gait::eRun, Bot::Gait::eWalk})
        {
            Line line = Lead::LeadLine(view, mMud, mPortal, cell, gait, mHello);
            line.push_back(Step::HoldUntil(Bot::Btn::eChant, Rescued(mMud)));
            lines.push_back(line);
        }
    }
    return lines;
}

std::string Rescue::WhyNoLine(const View& view) const
{
    std::string out = "chant cells:";
    for (const Cell cell : view.CellsOf({PlaceKind::eChant, mPortal}))
    {
        const Bot::NavNode& n = view.Map().Nodes()[static_cast<std::size_t>(cell)];
        out += " " + std::to_string(cell) + "@" + std::to_string(n.mX) + "," + std::to_string(n.mY) + " frames " + std::to_string(view.WalkFrames(view.CellOf(Who::Abe()), cell));
    }
    return out;
}

std::size_t Rescue::GaitsPerWay() const
{
    return 2;
}

// He is not to lose it on the way: the ask fails a try in which it stops following
Facts Rescue::Keeps(const View&) const
{
    return {Following(mMud), BirdsAt(mPortal)};
}

Facts Rescue::Ends(const View&) const
{
    return {Rescued(mMud)};
}

std::string Rescue::Text() const
{
    return "Rescue Mudokon#" + std::to_string(mMud) + " via portal#" + std::to_string(mPortal) + (mHello ? "" : " (following)");
}

void Rescue::Find(const View& view, Offers& offers)
{
    for (const Mudokon& mud : view.Mudokons())
    {
        if (!mud.mAlive || mud.mRescuedNow)
        {
            continue;
        }
        for (const Portal& portal : view.Portals())
        {
            offers.Add<Rescue>(mud.mId, portal.mId, true);
            offers.Add<Rescue>(mud.mId, portal.mId, false);
        }
    }
}

} // namespace BotCore
