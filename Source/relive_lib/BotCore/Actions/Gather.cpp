#include "Gather.hpp"

namespace BotCore {

Facts Gather::Changes() const
{
    Facts changes;
    for (const u32 mud : mCrew)
    {
        changes.push_back(Following(mud));
    }
    return changes;
}

Lines Gather::Do(const View&) const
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

void Gather::Find(const View& view, Offers& offers)
{
    for (const std::vector<u32>& crew : view.Crews())
    {
        offers.Add<Gather>(crew);
    }
}

} // namespace BotCore
