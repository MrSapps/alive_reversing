#include "AllOn.hpp"

namespace BotCore {

Facts AllOn::Needs() const
{
    Facts needs;
    for (const s32 input : mWorks.mInputs)
    {
        needs.push_back(SwitchIs(input, 1));
    }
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
            offers.Add<AllOn>(works);
        }
    }
}

} // namespace BotCore
