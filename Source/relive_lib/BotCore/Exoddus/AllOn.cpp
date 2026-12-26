#include "AllOn.hpp"
#include <algorithm>

namespace BotCore {

Facts AllOn::Needs() const
{
    Facts needs;
    for (const s32 input : mWorks.mInputs)
    {
        needs.push_back(SwitchIs(input, 1));
    }
    needs.insert(needs.end(), mExit >= 0 ? 1 : 0, In(Who::Abe(), {PlaceKind::eExit, static_cast<u32>(mExit)}));
    return needs;
}

Facts AllOn::Changes() const
{
    Facts changes = {SwitchIs(mWorks.mSwitch, 1)};
    for (const u32 thing : mWorks.mHangs)
    {
        changes.push_back(Changed(thing));
    }
    return changes;
}

void AllOn::Find(const View& view, Offers& offers)
{
    for (const Works& works : view.AllWorks())
    {
        if (!works.mAtOnce && !view.IsTrue(SwitchIs(works.mSwitch, 1)))
        {
            const Bot::NavGraph& map = view.Map();
            const auto exit = std::find_if(map.Exits().begin(), map.Exits().end(), [&](const Bot::NavExit& e) { return map.Input().mFeatures[static_cast<std::size_t>(e.mFeature)].mSwitch == works.mSwitch; });
            offers.Add<AllOn>(works, exit == map.Exits().end() ? -1 : static_cast<s32>(exit - map.Exits().begin()));
        }
    }
}

} // namespace BotCore
