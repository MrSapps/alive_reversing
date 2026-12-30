#include "OrderPull.hpp"
#include <iterator>

namespace BotCore {

static const std::size_t kCells = 3; // search: cells it speaks from
static const s32 kToComeOn = 600;    // search: turns until it has come from the other end of the screen
static const s32 kForTheFirst = 200; // search: turns until the first Slog is there
static const s32 kForASlog = 40;     // search: turns a Slog takes to come and fall, at most

Facts OrderPull::Preconditions() const
{
    Facts needs = SligOrder::Preconditions();
    std::transform(mBefore.begin(), mBefore.end(), std::back_inserter(needs), [](u32 mine) { return Dead(mine); });
    return needs;
}

// What the lever lets loose is after both. The Slig pulls it from the side away from the kennel, so that it looks that way, and fires until none comes any more. The Glukkon stands in the
// very cell (the bullets go past one that is so near: Bullet::ShootObject) and has it come on, past the lever it stops before, until it is there too
Lines OrderPull::AgainstTheKennel(const WorldView& view, const Kennel& kennel) const
{
    const Bot::NavNode& floor = view.Map().Nodes()[static_cast<std::size_t>(mLever.mStands[0].mCell)];
    const s32 step = Bot::NavGraph::GridStep(floor.mHalf);
    const bool left = XOf(view, kennel.mCell) < mLever.mX;
    const Cell behind = view.Map().NodeAt(mLever.mX + (left ? step : -step), floor.mY, floor.mHalf);
    const GlukkonWays::Way way = GlukkonWays(view, mGlukkon.mId, view.CellOf(WhoDoes())).To({behind});
    if (way.mEnd < 0 || !view.AreTrue(way.mNeeds))
    {
        return {};
    }
    const Fact there = At(Who::Slig(mSlig.mId), behind);
    Line line = CallIt(view, way, SligHears(mSlig.mId), false);
    line.insert(line.end(), {GlukkonPilot::SayUntil(GlukkonWord::eComeHere, there, kToComeOn), Step::Until(SligHears(mSlig.mId)), GlukkonPilot::Say(GlukkonWord::eDoIt)});
    WaitFor(view, mLever, mFall, line);
    line.push_back(GlukkonPilot::SayUntil(GlukkonWord::eKillEm, Dead(kennel.mId), kForTheFirst + kForASlog * kennel.mMore, FiresAtTheLast(mSlig.mId)));
    for (const Hunter& hunter : view.Hunters())
    {
        // (one that slept there is woken by them)
        hunter.mId != kennel.mId && hunter.mCell >= 0 && view.Glukkons().FloorOf(hunter.mCell) == view.Glukkons().FloorOf(kennel.mCell) ? line.push_back(GlukkonPilot::SayUntil(GlukkonWord::eKillEm, Dead(hunter.mId), kForTheFirst, FiresAtTheLast(mSlig.mId))) : void();
    }
    Line rests = line;
    rests.push_back(Step::Until(SligHears(mSlig.mId))); // (its last shot is over)
    return {line, rests}; // (at once first: what the pull has set going comes down on the Glukkon where it stands, a drill in Phleg's office)
}

Lines OrderPull::InputToPerform(const WorldView& view) const
{
    const Cell slig = CellOf(Now(view));
    if (slig < 0)
    {
        return {}; // (it is in the air)
    }
    if (const Kennel* kennel = LetsLoose(view, mLever))
    {
        return AgainstTheKennel(view, *kennel);
    }
    const Fact stands = SligComesBy(mSlig.mId, mLever.mId);
    const bool isLeft = XOf(view, slig) < mLever.mX;
    const GlukkonWays from(view, mGlukkon.mId, view.CellOf(WhoDoes()));
    struct Way final
    {
        GlukkonWays::Way mTo;
        bool mComes;
    };
    std::vector<Way> ways;
    const auto add = [&](const std::vector<Cell>& cells, bool comes) {
        for (const GlukkonWays::Way& to : from.Nearest(cells, kCells))
        {
            view.AreTrue(to.mNeeds) ? ways.push_back({to, comes}) : void();
        }
    };
    // (one that stands by the lever is only told to pull it. One that comes stops before it from either side, and it may be on its way to the other)
    add(IsBy(view, mLever.mX, slig) ? SpeaksFrom(view, mLever.mX, slig) : std::vector<Cell>(), false);
    add(Beyond(view, mLever.mX, slig, isLeft), true);
    add(Beyond(view, mLever.mX, slig, !isLeft), true);
    Lines lines;
    for (const Way& way : ways)
    {
        const Line leads = way.mComes ? LeadIt(view, way.mTo, stands) : Line();
        Line line = leads.empty() ? CallIt(view, way.mTo, stands, way.mComes) : leads;
        if (mFall.mOn >= 0)
        {
            StepOnTo(view, mGlukkon, way.mTo.mEnd, mFall, line);
            line.push_back(Step::Face(mLever.mX < XOf(view, mFall.mOn))); // (it hears who faces it)
        }
        line.push_back(GlukkonPilot::Say(GlukkonWord::eDoIt));
        WaitFor(view, mLever, mFall, line);
        lines.push_back(line);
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
    // (it is pulled from either side, and the floor on one of them may be another one: Barracks' War Room, by the trap door)
    const s32 its = view.Glukkons().FloorOf(CellOf(slig));
    return Hears(slig) && std::any_of(lever.mStands.begin(), lever.mStands.end(), [&](const Lever::Stand& stand) { return view.Glukkons().FloorOf(stand.mCell) == its; });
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
                    offers.Add<OrderPull>(glukkon, slig, lever, MinesBefore(view, CellOf(slig.mSlig), lever.mX), way, FallBy(view, glukkon, ways, lever.mSwitch));
                }
            }
        }
    }
}

} // namespace BotCore
