#include "RunIn.hpp"
#include "PullLever.hpp"
#include "../../World/Drops.hpp"
#include <algorithm>
#include <iterator>

namespace BotCore {

Facts RunIn::ExpectedResult() const
{
    Facts changes = {Through(mLever.mId)};
    std::transform(mLever.mHangs.begin(), mLever.mHangs.end(), std::back_inserter(changes), [](u32 thing) { return Changed(thing); });
    return changes;
}

Lines RunIn::InputToPerform(const WorldView& view) const
{
    const Cell here = view.CellOf(Who::Abe());
    const Cell door = Drops::DoorOf(view.Map(), mLever.mSwitch);
    if (here < 0 || door < 0)
    {
        return {};
    }
    const auto& nodes = view.Map().Nodes();
    const u32 to = nodes[static_cast<std::size_t>(door)].mX < nodes[static_cast<std::size_t>(here)].mX ? Bot::Btn::eLeft : Bot::Btn::eRight;
    Lines lines;
    for (Line line : PullLever(Who::Abe(), mLever).InputToPerform(view))
    {
        const Step run = Step::HoldUntil(to | Bot::Btn::eRun, Through(mLever.mId));
        if (mLever.mKind == Lever::Kind::eRing)
        {
            line.insert(line.begin(), Step::Face(to == Bot::Btn::eLeft));
            line.push_back(run); // (held as he comes down from the ring: he lands running)
        }
        else
        {
            line.back() = run;
        }
        lines.push_back(line);
    }
    return lines;
}

std::string RunIn::Text() const
{
    return (mLever.mKind == Lever::Kind::eRing ? "Pull ring#" : "Pull lever#") + std::to_string(mLever.mId) + " and run in";
}

void RunIn::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Lever& lever : view.Levers())
    {
        if (Drops::UnderDoor(view.Map(), lever.mSwitch) >= 0)
        {
            offers.Add<RunIn>(lever);
        }
    }
}

} // namespace BotCore
