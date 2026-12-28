#include "BeastErrand.hpp"
#include <cstdlib>

namespace BotCore {

static const s32 kAcross = 600; // search: turns a walk to a place across the screen may take
static const s32 kScreensOff = 3;  // search: a ring further off is not its errand
static const s32 kForAScreen = 25; // search: the price of a screen between the creature and the ring: three of them are less than a step more
static const s32 kTimesHisOwn = 4; // search: dearer than his own way to it
static const s32 kStands = 300; // search: turns until it stands again after a jump, a pull or a climb
static const s32 kBegins = 6;   // search: the frames a key is held for it to begin something
static const u64 kMix = 1099511628211ull; // packing: a hash's factor

Line BeastErrand::TakeIt(u32 beast)
{
    return {Step::HoldUntil(Bot::Btn::eChant, HoldsBeast(beast), kStands)};
}

Line BeastErrand::TheLeg(u32 beast, const Bot::NavErrand::Leg& leg)
{
    if (leg.mTo >= 0)
    {
        return {Step::HoldUntil(leg.mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight, BeastReaches(leg.mTo, leg.mLeft), kAcross), Step::Until(HoldsBeast(beast), kStands)};
    }
    // (a hop is over as it comes down: with the key still held then it hops once more. The others are held on: up takes hold of a web, a step goes on)
    const Step on = leg.mKeys == Bot::Btn::eHop ? Step::Until(HoldsBeast(beast), kStands) : Step::HoldUntil(leg.mKeys, HoldsBeast(beast), kStands);
    Line line = {Step::Hold(leg.mKeys, kBegins), on};
    if (leg.mTwice)
    {
        line.push_back(Step::Hold(0, kBegins)); // (let go between the two: the game wants them pressed)
        line.insert(line.end(), {line[0], line[1]});
    }
    return line;
}

Line BeastErrand::LetItGo()
{
    return {Step::HoldUntil(Bot::Btn::eChant, HoldsBeast(0), kStands), Step::Until(ChantOver())};
}

Facts BeastErrand::Changes() const
{
    Facts changes = {SwitchIs(mRing.mSwitch, mRing.mValueAfterPull)};
    changes.insert(changes.end(), mRing.mFollow.begin(), mRing.mFollow.end());
    for (const u32 thing : mRing.mHangs)
    {
        changes.push_back(Changed(thing));
    }
    return changes;
}

Lines BeastErrand::Do(const View& view) const
{
    Lines lines;
    for (const Bot::NavErrand& errand : view.Map().Errands())
    {
        if (errand.mBeast != mBeast || errand.mSwitch != mRing.mSwitch)
        {
            continue;
        }
        Line line = TakeIt(mBeast);
        for (const Bot::NavErrand::Leg& leg : errand.mLegs)
        {
            const Line steps = TheLeg(mBeast, leg);
            line.insert(line.end(), steps.begin(), steps.end());
        }
        const Line back = LetItGo();
        line.insert(line.end(), back.begin(), back.end());
        lines.push_back(line);
    }
    if (lines.empty() && !view.Map().ErrandsKnownOf(mBeast, SwitchesOf(view)))
    {
        view.Map().WantErrands(mBeast);
    }
    return lines;
}

s32 BeastErrand::Cost(const Bot::NavGraph&) const
{
    return (mHimself ? kTimesHisOwn : 1) * kRoughCost + mFarOff;
}

std::vector<Lever> BeastErrand::RingsNotPulled(const View& view)
{
    std::vector<Lever> rings;
    std::copy_if(view.Levers().begin(), view.Levers().end(), std::back_inserter(rings), [&view](const Lever& ring) { return ring.mKind == Lever::Kind::eRing && ring.mSwitch > 1 && !view.IsTrue(SwitchIs(ring.mSwitch, ring.mValueAfterPull)); });
    return rings;
}

u64 BeastErrand::SwitchesOf(const View& view)
{
    u64 all = 0;
    for (const Bot::NavFeature& thing : view.Map().Input().mFeatures)
    {
        const bool gate = thing.mSwitch > 1 && (thing.mKind == Bot::FeatureKind::eBarrier || thing.mKind == Bot::FeatureKind::eTrapDoor);
        all = gate ? all * kMix + static_cast<u64>(thing.mSwitch) * 2 + (view.IsTrue(SwitchIs(thing.mSwitch, 1)) ? 1 : 0) : all;
    }
    return all;
}

void BeastErrand::Find(const View& view, Offers& offers)
{
    if (std::none_of(view.Hunters().begin(), view.Hunters().end(), [](const Hunter& hunter) { return hunter.mCanBeTaken; }))
    {
        return;
    }
    const Bot::NavInput& in = view.Map().Input();
    const std::vector<Lever> rings = RingsNotPulled(view);
    const std::vector<s32> frames = view.FramesFrom(view.CellOf(Who::Abe()));
    const u64 switches = SwitchesOf(view);
    for (const Hunter& hunter : view.Hunters())
    {
        for (const Lever& ring : hunter.mCanBeTaken && hunter.mCell >= 0 ? rings : std::vector<Lever>())
        {
            // (some screens off at most; once the game was asked, only what it said)
            const s32 away = std::abs(view.Map().Nodes()[static_cast<std::size_t>(hunter.mCell)].mX - ring.mX);
            const bool near = away <= kScreensOff * in.mCamW;
            const auto& errands = view.Map().Errands();
            const bool can = std::any_of(errands.begin(), errands.end(), [&](const Bot::NavErrand& e) { return e.mBeast == hunter.mId && e.mSwitch == ring.mSwitch; });
            if (can || (near && !view.Map().ErrandsKnownOf(hunter.mId, switches)))
            {
                const bool himself = std::any_of(ring.mStands.begin(), ring.mStands.end(), [&frames](const Lever::Stand& stand) { return !frames.empty() && frames[static_cast<std::size_t>(stand.mCell)] >= 0 && !View::GoesThroughAThing(frames[static_cast<std::size_t>(stand.mCell)]); });
                offers.Add<BeastErrand>(hunter.mId, ring, himself, away * kForAScreen / std::max(1, in.mCamW));
            }
        }
    }
}

} // namespace BotCore
