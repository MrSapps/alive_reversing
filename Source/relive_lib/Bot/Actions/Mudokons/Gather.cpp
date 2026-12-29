#include "Gather.hpp"

namespace BotCore {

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
    for (const std::vector<u32>& crew : view.Crews())
    {
        offers.Add<Gather>(crew);
    }
}

} // namespace BotCore
