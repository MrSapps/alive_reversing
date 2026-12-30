#include "OrderPull.hpp"

namespace BotCore {

static const std::size_t kCells = 3; // search: cells it speaks from
static const s32 kForTheFirst = 200; // search: turns until the first Slog is there
static const s32 kForASlog = 40;     // search: turns a Slog takes to come and fall, at most

Lines OrderPull::InputToPerform(const WorldView& view) const
{
    const Cell slig = CellOf(Now(view));
    if (slig < 0)
    {
        return {}; // (it is in the air)
    }
    const bool by = IsBy(view, mLever.mX, slig);
    const Fact stands = SligComesBy(mSlig.mId, mLever.mId);
    Lines lines;
    for (const GlukkonWays::Way& way : GlukkonWays(view, mGlukkon.mId, view.CellOf(WhoDoes())).Nearest(SpeaksFrom(view, mLever.mX, slig), kCells))
    {
        for (const bool comes : {false, true})
        {
            // (one that stands by the lever is only told to pull it)
            if (!view.AreTrue(way.mNeeds) || (!comes && !by))
            {
                continue;
            }
            const Line leads = comes ? LeadIt(view, way, stands) : Line();
            Line line = leads.empty() ? CallIt(view, way, stands, comes) : leads;
            if (mFall.mOn >= 0)
            {
                StepOnTo(view, mGlukkon, way.mEnd, mFall, line);
                line.push_back(Step::Face(mLever.mX < XOf(view, mFall.mOn))); // (it hears who faces it)
            }
            line.push_back(GlukkonPilot::Say(GlukkonWord::eDoIt));
            WaitFor(view, mLever, mFall, line);
            if (const Kennel* kennel = LetsLoose(view, mLever))
            {
                // (the Slogs are after both: it looks at the lever, and fires that way until none comes any more)
                line.push_back(GlukkonPilot::SayUntil(GlukkonWord::eKillEm, Dead(kennel->mId), kForTheFirst + kForASlog * kennel->mMore));
                for (const Hunter& hunter : view.Hunters())
                {
                    // (one that slept there is woken by them)
                    hunter.mId != kennel->mId && hunter.mCell >= 0 && view.Glukkons().FloorOf(hunter.mCell) == view.Glukkons().FloorOf(kennel->mCell) ? line.push_back(GlukkonPilot::SayUntil(GlukkonWord::eKillEm, Dead(hunter.mId), kForTheFirst)) : void();
                }
                line.push_back(Step::Until(SligHears(mSlig.mId))); // (its last shot is over)
            }
            lines.push_back(line);
        }
    }
    return lines;
}

const Kennel* OrderPull::LetsLoose(const WorldView& view, const Lever& lever)
{
    const auto it = std::find_if(view.Kennels().begin(), view.Kennels().end(), [&](const Kennel& kennel) { return kennel.mSwitch > 1 && kennel.mSwitch == lever.mSwitch && !lever.mStands.empty() && view.Glukkons().FloorOf(kennel.mCell) == view.Glukkons().FloorOf(lever.mStands[0].mCell); });
    return it == view.Kennels().end() ? nullptr : &*it;
}

// It gets to the lever on foot: told to come it walks, and goes over no gap but into it
bool OrderPull::Reaches(const WorldView& view, const Sligger& slig, const Lever& lever)
{
    return Hears(slig) && !lever.mStands.empty() && view.Glukkons().FloorOf(CellOf(slig)) == view.Glukkons().FloorOf(lever.mStands[0].mCell);
}

void OrderPull::Find(const WorldView& view, PossibleActions& offers)
{
    const std::vector<Stand> stands = StandsOf(view);
    for (const Glukkon& glukkon : view.Glukkons().mAll)
    {
        const GlukkonWays ways(view, glukkon.mId, glukkon.mCell);
        for (const Lever& lever : view.Levers())
        {
            const bool isSet = lever.mSwitch < 2 || view.IsTrue(SwitchIs(lever.mSwitch, lever.mValueAfterPull));
            for (const Stand& slig : lever.mKind == Lever::Kind::eLever && !isSet ? stands : std::vector<Stand>())
            {
                const GlukkonWays::Way way = Reaches(view, slig.mSlig, lever) ? WayFrom(view, glukkon, slig, SpeaksFrom(view, lever.mX, CellOf(slig.mSlig))) : GlukkonWays::Way();
                if (way.mEnd >= 0)
                {
                    offers.Add<OrderPull>(glukkon, slig, lever, way, FallBy(view, glukkon, ways, lever.mSwitch));
                }
            }
        }
    }
}

} // namespace BotCore
