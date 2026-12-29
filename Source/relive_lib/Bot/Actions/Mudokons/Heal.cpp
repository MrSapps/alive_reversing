#include "Heal.hpp"
#include <map>

namespace BotCore {

Facts Heal::ExpectedResult() const
{
    Facts changes;
    for (const u32 mud : mSick)
    {
        changes.push_back(AtEase(mud));
    }
    return changes;
}

Lines Heal::InputToPerform(const WorldView&) const
{
    Line line = {Step::HoldUntil(Bot::Btn::eChant, AtEase(mSick.front()))};
    for (const u32 mud : mSick)
    {
        line.push_back(Step::Until(AtEase(mud)));
    }
    return {line};
}

void Heal::Find(const WorldView& view, PossibleActions& offers)
{
    std::map<s32, std::vector<u32>> byScreen;
    for (const Mudokon& mud : view.Mudokons())
    {
        if (mud.mAlive && !mud.mRescuedNow && mud.mSick && mud.mCell >= 0)
        {
            byScreen[view.ScreenOfCell(mud.mCell)].push_back(mud.mId);
        }
    }
    for (const auto& [screen, sick] : byScreen)
    {
        offers.Add<Heal>(sick);
    }
}

} // namespace BotCore
