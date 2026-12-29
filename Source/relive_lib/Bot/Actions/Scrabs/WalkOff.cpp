#include "WalkOff.hpp"
#include "../Paramites/BeastErrand.hpp"

namespace BotCore {

static const s32 kTimes = 40; // search: dearer than to draw it off for the third time: only where none of the other ways does it

Facts WalkOff::Preconditions() const
{
    return {In(Who::Abe(), {PlaceKind::eSligScreen, mBeast.mId})};
}

Facts WalkOff::ExpectedResult() const
{
    Facts changes = {Changed(NumberOfGuid(mBeast.mGuid))};
    changes.insert(changes.end(), mSpends ? 1 : 0, Fact{CanVanish().mKey, 0}); // (told only when it is one: what is so already would be done before it is asked)
    return changes;
}

// The way with more of its floor first: the farther off it is let go, the longer it takes to come back
Lines WalkOff::InputToPerform(const WorldView& view) const
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Bot::NavNode& its = nodes[static_cast<std::size_t>(mBeast.mCell)];
    s32 left = its.mX;
    s32 right = its.mX;
    for (const Bot::NavNode& node : nodes)
    {
        left = node.mLine == its.mLine ? std::min(left, node.mX) : left;
        right = node.mLine == its.mLine ? std::max(right, node.mX) : right;
    }
    Lines lines;
    const bool leftFirst = its.mX - left >= right - its.mX;
    for (const u32 way : {leftFirst ? Bot::Btn::eLeft : Bot::Btn::eRight, leftFirst ? Bot::Btn::eRight : Bot::Btn::eLeft})
    {
        Line line = BeastErrand::TakeIt(mBeast.mId);
        for (const Line& part : {BeastErrand::TheLeg(mBeast.mId, {static_cast<u32>(way) | static_cast<u32>(Bot::Btn::eRun), -1, false}), BeastErrand::LetItGo()})
        {
            line.insert(line.end(), part.begin(), part.end());
        }
        lines.push_back(line);
    }
    return lines;
}

s32 WalkOff::Cost(const Bot::NavGraph&) const
{
    return kTimes * kRoughCost;
}

void WalkOff::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Hunter& beast : view.Hunters())
    {
        if (beast.mCanBeTaken && beast.mCell >= 0)
        {
            offers.Add<WalkOff>(beast, view.IsTrue(CanVanish()));
        }
    }
}

} // namespace BotCore
