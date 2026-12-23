#include "Rescue.hpp"
#include "Lead.hpp"
#include "../Line.hpp"
#include <algorithm>

namespace BotCore {

// He stands where the Mudokon answers a hello and says it there: the line leads it to the portal and chants (no Lead before it, when the birds are heard
// from the hello cells); one that follows already and stands by the portal is chanted out from the chant cells (Lead, which leads it there, changes that)
Facts Rescue::Needs() const
{
    Facts needs = mFrom == From::eHello ? Facts{In(Who::Abe(), {PlaceKind::eHello, mMud}), NobodyListens()} : Facts{In(Who::Abe(), mChant)};
    if (mFrom == From::eFollowing)
    {
        needs.push_back(Following(mMud));
    }
    needs.push_back(BirdsAt(mPortal));
    if (mFrom != From::eStandsThere) // (that one is offered only where it stands by the portal)
    {
        needs.push_back(StandsBy(mMud, mPortal));
    }
    return needs;
}

Facts Rescue::Changes() const
{
    return {Rescued(mMud), In(Who::Abe(), mChant)};
}

// A line for each chant cell of the portal, the nearest by the map's way first: the lead (Lead's own steps), then the chant until the portal has taken it
Lines Rescue::Do(const View& view) const
{
    if (mFrom == From::eStandsThere)
    {
        return {{Step::HoldUntil(Bot::Btn::eChant, Rescued(mMud))}};
    }
    Lines lines;
    for (const Cell cell : Lead::CellsByWay(view, mChant))
    {
        for (const Bot::Gait gait : {Bot::Gait::eRun, Bot::Gait::eWalk})
        {
            Line line = Lead::LeadLine(view, mMud, mPortal, cell, gait, mFrom == From::eHello);
            line.push_back(Step::HoldUntil(Bot::Btn::eChant, Rescued(mMud)));
            lines.push_back(line);
        }
    }
    return lines;
}

std::string Rescue::WhyNoLine(const View& view) const
{
    std::string out = "chant cells:";
    for (const Cell cell : view.CellsOf(mChant))
    {
        const Bot::NavNode& n = view.Map().Nodes()[static_cast<std::size_t>(cell)];
        out += " " + std::to_string(cell) + "@" + std::to_string(n.mX) + "," + std::to_string(n.mY) + " frames " + std::to_string(view.WalkFrames(view.CellOf(Who::Abe()), cell));
    }
    return out;
}

std::size_t Rescue::GaitsPerWay() const
{
    return mFrom == From::eStandsThere ? 1 : 2;
}

// He is not to lose it on the way: the ask fails a try in which it stops following
Facts Rescue::Keeps(const View&) const
{
    return mFrom == From::eStandsThere ? Facts{BirdsAt(mPortal)} : Facts{Following(mMud), BirdsAt(mPortal)};
}

Facts Rescue::Ends(const View&) const
{
    return {Rescued(mMud)};
}

std::string Rescue::Text() const
{
    return "Rescue Mudokon#" + std::to_string(mMud) + " via portal#" + std::to_string(mPortal) + (mFrom == From::eHello ? "" : mFrom == From::eFollowing ? " (following)" : " (stands there)") +
           (mChant.mKind == PlaceKind::eChantFar ? " from another floor" : "");
}

// Whether a way leads to the floor the Mudokon is on
static bool GetsToItsFloor(const View& view, const Mudokon& mud)
{
    const auto& nodes = view.Map().Nodes();
    return mud.mCell >= 0 && std::any_of(mud.mTalkCells.begin(), mud.mTalkCells.end(), [&](Cell cell) {
               return nodes[static_cast<std::size_t>(cell)].mLine == nodes[static_cast<std::size_t>(mud.mCell)].mLine && view.WalkFrames(view.CellOf(Who::Abe()), cell) >= 0;
           });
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
            offers.Add<Rescue>(mud.mId, Place{PlaceKind::eChant, portal.mId}, From::eHello);
            offers.Add<Rescue>(mud.mId, Place{PlaceKind::eChant, portal.mId}, From::eFollowing);
            if (!portal.mFarChantCells.empty())
            {
                // (from another floor when his way does not lead to its own)
                if (std::find(mud.mWorksBy.begin(), mud.mWorksBy.end(), portal.mId) != mud.mWorksBy.end() && view.CellOf(Who::Abe()) >= 0 && !GetsToItsFloor(view, mud))
                {
                    offers.Add<Rescue>(mud.mId, Place{PlaceKind::eChantFar, portal.mId}, From::eStandsThere);
                }
            }
        }
    }
}

} // namespace BotCore
