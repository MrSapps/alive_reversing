#include "Runner.hpp"
#include <algorithm>

namespace BotCore {

// The stoppers an early never plans around are noted with their state now: tried for good only once changed since
void Runner::NoteTried(const Action& action)
{
    for (const u32 number : NewChangeableStoppers(action))
    {
        for (const Never::Stopper& stopper : mStoppers)
        {
            if (NumberOfGuid(stopper.mTlv) == number)
            {
                mLeverTried[{action.Text(), number}] = KeyOf(stopper);
            }
        }
    }
}

// The stoppers (by the number of their TLV) that an action other than this one changes (the game says what stopped him; an action says what it changes)
// and that this action has not been planned around yet: a new one, behind the first, is a new early never
std::vector<u32> Runner::NewChangeableStoppers(const Action& action) const
{
    std::vector<u32> found;
    for (const Never::Stopper& stopper : mStoppers)
    {
        const u32 number = NumberOfGuid(stopper.mTlv);
        // (planned around once and changed since, and it still stops him: not again. One not changed yet is the early never again.)
        const auto tried = mLeverTried.find({action.Text(), number});
        if ((tried != mLeverTried.end() && KeyOf(stopper) != tried->second) || std::find(found.begin(), found.end(), number) != found.end())
        {
            continue;
        }
        for (const auto& other : mOffers.All())
        {
            for (const Fact& effect : other->Changes())
            {
                if (other.get() != &action && effect.mKey == Changed(number).mKey && std::find(found.begin(), found.end(), number) == found.end())
                {
                    found.push_back(number);
                }
            }
        }
    }
    return found;
}

} // namespace BotCore
