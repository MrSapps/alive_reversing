#include "PutAway.hpp"
#include "../Paramites/BeastErrand.hpp"

namespace BotCore {

static const s32 kTimesAPull = 3; // search: dearer than the pull alone, which may find a moment when the beast is on the right side by itself

Facts PutAway::Preconditions() const
{
    Facts needs = mPull.Preconditions();
    needs.push_back(In(Who::Abe(), {PlaceKind::eSligScreen, mBeast}));
    return needs;
}

Facts PutAway::ExpectedResult() const
{
    Facts changes = mPull.ExpectedResult();
    changes.push_back(Fact{CanVanish().mKey, 0});
    return changes;
}

// The way to the shorter side of the gate first: a pocket keeps it out of more of the floor. Only the order, whether it is out of his way there the game says
bool PutAway::LeftIsShorter(const WorldView& view) const
{
    const auto beast = std::find_if(view.Hunters().begin(), view.Hunters().end(), [this](const Hunter& hunter) { return hunter.mId == mBeast; });
    const std::vector<Bot::NavFeature>& things = view.Map().Input().mFeatures;
    const auto gate = std::find_if(things.begin(), things.end(), [this](const Bot::NavFeature& thing) { return thing.mKind == Bot::FeatureKind::eBarrier && thing.mSwitch == mLever.mSwitch; });
    if (beast == view.Hunters().end() || beast->mCell < 0 || gate == things.end())
    {
        return true;
    }
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Bot::NavNode& its = nodes[static_cast<std::size_t>(beast->mCell)];
    s32 left = its.mX;
    s32 right = its.mX;
    for (const Bot::NavNode& node : nodes)
    {
        left = node.mLine == its.mLine ? std::min(left, node.mX) : left;
        right = node.mLine == its.mLine ? std::max(right, node.mX) : right;
    }
    return gate->mX1 - left <= right - gate->mX2;
}

Lines PutAway::InputToPerform(const WorldView& view) const
{
    Lines lines;
    const bool left = LeftIsShorter(view);
    for (const Line& pull : mPull.InputToPerform(view))
    {
        for (const u32 way : {left ? Bot::Btn::eLeft : Bot::Btn::eRight, left ? Bot::Btn::eRight : Bot::Btn::eLeft})
        {
            Line line = BeastErrand::TakeIt(mBeast);
            for (const Line& part : {BeastErrand::TheLeg(mBeast, {way, -1, false}), BeastErrand::LetItGo(), pull})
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
    return kTimesAPull * mPull.Cost(map);
}

void PutAway::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Lever& lever : view.Levers())
    {
        for (const Hunter& hunter : lever.mKind == Lever::Kind::eLever ? view.Hunters() : std::vector<Hunter>())
        {
            if (hunter.mCanBeTaken && std::find(lever.mShutsIn.begin(), lever.mShutsIn.end(), NumberOfGuid(hunter.mGuid)) != lever.mShutsIn.end())
            {
                offers.Add<PutAway>(hunter.mId, lever);
            }
        }
    }
}

} // namespace BotCore
