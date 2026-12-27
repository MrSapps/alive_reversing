#include "PutAway.hpp"
#include "BeastErrand.hpp"

namespace BotCore {

static const s32 kTimesAPull = 3; // search: dearer than the pull alone, which may find a moment when the beast is on the right side by itself
static const s32 kOneFloor = 60;  // search: a gate and a floor no further apart than this belong together

Facts PutAway::Needs() const
{
    Facts needs = mAfar ? Facts() : mPull.Needs();
    needs.push_back(In(Who::Abe(), {PlaceKind::eSligScreen, mBeast}));
    return needs;
}

Facts PutAway::Changes() const
{
    Facts changes = mPull.Changes();
    if (std::find(changes.begin(), changes.end(), Changed(mGuid)) == changes.end())
    {
        changes.push_back(Changed(mGuid));
    }
    changes.push_back(Fact{CanVanish().mKey, 0});
    return changes;
}

Lines PutAway::Do(const View& view) const
{
    Lines lines;
    for (const Line& pull : mAfar ? mRun.Do(view) : mPull.Do(view))
    {
        for (const u32 way : {mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight, mLeft ? Bot::Btn::eRight : Bot::Btn::eLeft})
        {
            Line line = pull.empty() ? Line() : BeastErrand::TakeIt(mBeast);
            for (const Line& part : pull.empty() ? Lines() : Lines{BeastErrand::TheLeg(mBeast, {way, -1, false}), BeastErrand::LetItGo(), pull})
            {
                line.insert(line.end(), part.begin(), part.end());
            }
            lines.push_back(line);
        }
    }
    return lines;
}

s32 PutAway::Cost(const Bot::NavGraph& map) const
{
    return mAfar ? mRun.Cost(map) : kTimesAPull * mPull.Cost(map); // (from afar it is a last resort: the ways he had before come first)
}

// The gates that stand open and shut when the lever is pulled: its own, and those a timer turns after it
static std::vector<Bot::NavFeature> GatesItShuts(const View& view, const Lever& lever)
{
    Facts turned = lever.mFollow;
    turned.push_back(SwitchIs(lever.mSwitch, lever.mValueAfterPull));
    std::vector<Bot::NavFeature> gates;
    std::copy_if(view.Map().Input().mFeatures.begin(), view.Map().Input().mFeatures.end(), std::back_inserter(gates), [&](const Bot::NavFeature& gate) {
        const Fact shut = SwitchIs(gate.mSwitch, gate.mStartClosed ? 0 : 1);
        return gate.mKind == Bot::FeatureKind::eBarrier && gate.mSolid && gate.mSwitch > 1 && !view.IsTrue(shut) && std::find(turned.begin(), turned.end(), shut) != turned.end();
    });
    return gates;
}

// The floor of the beast goes on at both sides of one of the gates: 1 when the left side is the shorter one, 0 when the right side is, -1: there is no such gate
static s32 ShorterSide(const View& view, const std::vector<Bot::NavFeature>& gates, const Hunter& beast)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    for (const Bot::NavFeature& gate : beast.mCell >= 0 ? gates : std::vector<Bot::NavFeature>())
    {
        const Bot::NavNode& its = nodes[static_cast<std::size_t>(beast.mCell)];
        s32 left = its.mX;
        s32 right = its.mX;
        for (const Bot::NavNode& node : nodes)
        {
            left = node.mLine == its.mLine ? std::min(left, node.mX) : left;
            right = node.mLine == its.mLine ? std::max(right, node.mX) : right;
        }
        if (its.mHalf == gate.mHalf && std::abs(its.mY - gate.mY2) <= kOneFloor && left < gate.mX1 && right > gate.mX2)
        {
            return gate.mX1 - left <= right - gate.mX2 ? 1 : 0;
        }
    }
    return -1;
}

void PutAway::Find(const View& view, Offers& offers)
{
    for (const Lever& lever : view.Levers())
    {
        const std::vector<Bot::NavFeature> gates = lever.mKind == Lever::Kind::eLever ? GatesItShuts(view, lever) : std::vector<Bot::NavFeature>();
        for (const Hunter& beast : gates.empty() ? std::vector<Hunter>() : view.Hunters())
        {
            const s32 shorter = beast.mCanBeTaken ? ShorterSide(view, gates, beast) : -1;
            if (beast.mCanBeTaken && std::find(lever.mShutsIn.begin(), lever.mShutsIn.end(), NumberOfGuid(beast.mGuid)) != lever.mShutsIn.end())
            {
                offers.Add<PutAway>(beast, lever, shorter != 0, false);
            }
            const bool there = std::any_of(lever.mStands.begin(), lever.mStands.end(), [&](const Lever::Stand& stand) { return beast.mCell >= 0 && view.ScreenOfCell(stand.mCell) == view.ScreenOfCell(beast.mCell); });
            if (shorter >= 0 && !there)
            {
                offers.Add<PutAway>(beast, lever, shorter == 1, true);
            }
        }
    }
}

} // namespace BotCore
