#include "Gather.hpp"
#include <algorithm>

namespace BotCore {

Facts Gather::Preconditions() const
{
    Facts needs = {In(Who::Abe(), {PlaceKind::eHello, mCrew.front()})};
    for (const u32 mud : mScreen >= 0 ? mCrew : std::vector<u32>())
    {
        needs.insert(needs.end(), {BidesOn(mud, mScreen), AtEase(mud)});
    }
    return needs;
}

Facts Gather::ExpectedResult() const
{
    Facts changes;
    for (const u32 mud : mCrew)
    {
        changes.push_back(Following(mud));
    }
    return changes;
}

Lines Gather::InputToPerform(const WorldView&) const
{
    Line line = {Step::Say(Speak::eAllYa)};
    for (const u32 mud : mCrew)
    {
        line.push_back(Step::Until(WaitsForAWord(mud)));
    }
    line.push_back(Step::Say(Speak::eFollowMe));
    for (const u32 mud : mCrew)
    {
        line.push_back(Step::Until(Following(mud)));
    }
    return {line};
}

void Gather::Find(const WorldView& view, PossibleActions& offers)
{
    // (where wheels want more than are on one screen, those of one screen alone are of no use)
    const bool wantsMore = std::any_of(view.AllWorks().begin(), view.AllWorks().end(), [&view](const Works& works) { return works.WantsACrew() && !view.IsTrue(SwitchIs(works.mSwitch, 1)); });
    for (const std::vector<u32>& crew : wantsMore ? std::vector<std::vector<u32>>() : view.Crews())
    {
        offers.Add<Gather>(crew);
    }
    for (const Works& works : view.AllWorks())
    {
        s32 screen = -1;
        for (const std::vector<u32>& crew : works.WantsACrew() && !view.IsTrue(SwitchIs(works.mSwitch, 1)) ? view.CrewsFor(works, screen) : std::vector<std::vector<u32>>())
        {
            offers.Add<Gather>(crew, screen);
        }
    }
}

} // namespace BotCore
