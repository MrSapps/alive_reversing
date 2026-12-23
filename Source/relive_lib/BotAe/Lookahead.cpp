#include "Lookahead.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotAe {

s32 Lookahead::Count()
{
    return kWindow / kFinest;
}

s32 Lookahead::Delay(s32 index)
{
    if (index < 0)
    {
        return -1;
    }
    // The first pass has every multiple of the coarsest step, each pass after it the odd multiples of half the
    // step before
    const s32 first = kWindow / kCoarsest;
    if (index < first)
    {
        return index * kCoarsest;
    }
    index -= first;
    for (s32 step = kCoarsest / 2; step >= kFinest; step /= 2)
    {
        const s32 count = kWindow / (2 * step);
        if (index < count)
        {
            return step + index * 2 * step;
        }
        index -= count;
    }
    return -1;
}

bool Lookahead::Repeats(Way way)
{
    return way == Way::eSame || way == Way::eFine || way == Way::eEvery;
}

// The delays a way is tried at: [first, end) of Delay()
static s32 FirstOf(Lookahead::Way way)
{
    switch (way)
    {
        case Lookahead::Way::eSame:
        case Lookahead::Way::eAgain:
            // (the try the bot played itself was both of these, straight on)
            return 1;
        case Lookahead::Way::eFine:
            return Lookahead::kWindow / Lookahead::kCoarsest;
        case Lookahead::Way::eEvery:
            // (the frame itself, not an index of Delay)
            return 1;
        default:
            return 0;
    }
}

static s32 EndOf(Lookahead::Way way)
{
    return way == Lookahead::Way::eEvery ? Lookahead::kWindow : way == Lookahead::Way::eFine ? Lookahead::Count() : Lookahead::kWindow / Lookahead::kCoarsest;
}

static s32 NextDelay(Lookahead::Stretch& stretch)
{
    if (stretch.mWay == Lookahead::Way::eEvery)
    {
        // Every frame below the ceiling that the steps of the passes before did not try
        while (stretch.mNext < EndOf(stretch.mWay) && stretch.mNext < stretch.mCeiling)
        {
            const s32 delay = stretch.mNext++;
            if (delay % Lookahead::kFinest != 0)
            {
                stretch.mDelay = delay;
                return delay;
            }
        }
        return -1;
    }
    while (stretch.mNext < EndOf(stretch.mWay))
    {
        const s32 delay = Lookahead::Delay(stretch.mNext++);
        if (delay < stretch.mCeiling)
        {
            stretch.mDelay = delay;
            return delay;
        }
    }
    return -1;
}

s32 Lookahead::NextWay(Stretch& stretch, bool every)
{
    const Way last = every ? Way::eEvery : Way::eFine;
    while (stretch.mWay != last)
    {
        stretch.mWay = static_cast<Way>(static_cast<s32>(stretch.mWay) + 1);
        if (stretch.mWay == Way::eEvery && stretch.mCeiling > kEveryCeiling)
        {
            return -1;
        }
        stretch.mNext = FirstOf(stretch.mWay);
        stretch.mAlike = 0;
        const s32 delay = NextDelay(stretch);
        if (delay >= 0)
        {
            return delay;
        }
    }
    return -1;
}

s32 Lookahead::Failed(Stretch& stretch, s32 frames, s32 place)
{
    if (frames <= stretch.mDelay)
    {
        // (sooner than any before: this try held back less than the ceiling there was)
        stretch.mCeiling = std::max(frames, 0);
    }
    else
    {
        const s32 after = frames - stretch.mDelay;
        if (stretch.mAlike > 0 && std::abs(after - stretch.mAfter) <= 1 && place == stretch.mPlace)
        {
            stretch.mAlike++;
        }
        else
        {
            stretch.mAlike = 1;
            stretch.mAfter = after;
            stretch.mPlace = place;
        }
        if (stretch.mAlike >= kAlike && stretch.mWay != Way::eEvery)
        {
            stretch.mNext = EndOf(stretch.mWay);
            return -1;
        }
    }
    return NextDelay(stretch);
}

s32 Lookahead::Again(Stretch& stretch)
{
    stretch.mRounds++;
    stretch.mAlike = 0;
    stretch.mWay = Way::eSame;
    stretch.mNext = 1;
    stretch.mDelay = 0;
    return 0;
}

} // namespace BotAe
