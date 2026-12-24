#include "Runner.hpp"
#include "Widen.hpp"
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
// and that this action has not been planned around yet: a new one, behind the first, is a new early never. What this action acts on itself (the Slig it
// takes over) is none: to change it first is to do without this action
std::vector<u32> Runner::NewChangeableStoppers(const Action& action) const
{
    std::vector<u32> found;
    const Facts own = action.Changes();
    for (const Never::Stopper& stopper : mStoppers)
    {
        const u32 number = NumberOfGuid(stopper.mTlv);
        // (a Scrab or a Slog is drawn away only when every start is used up: he runs off for it and the birds are scared, while to wait for it costs nothing)
        if (stopper.mType == ReliveTypes::eScrab || stopper.mType == ReliveTypes::eSlog)
        {
            continue;
        }
        // (planned around once and changed since, and it still stops him: not again. One not changed yet is the early never again.)
        const auto tried = mLeverTried.find({action.Text(), number});
        if ((tried != mLeverTried.end() && KeyOf(stopper) != tried->second) || std::find(own.begin(), own.end(), Changed(number)) != own.end() || std::find(found.begin(), found.end(), number) != found.end())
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

// What the action keeps ends by itself in some frames, whatever he does (a Mudokon that is about to stop following): believed at every width of every way it cost
// thousands of tries. He stands that long, and then the plan is made again
bool Runner::StandsTillItEnds(const Action& action, const Bot::Answer& answer)
{
    const s32 frame = Widen::EndsByItself(answer);
    if (frame <= 0) // (at once: it does not end, it is not so)
    {
        return false;
    }
    mStandsFor = frame + 1;
    mHavePlan = false;
    mAsk.Log("[core] " + action.Text() + ": what it needs ends by itself in " + std::to_string(frame) + " frames, whatever he does: planned again after that");
    return true;
}

} // namespace BotCore
