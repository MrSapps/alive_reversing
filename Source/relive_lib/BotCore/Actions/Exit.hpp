#pragma once

#include "../Action.hpp"

// Leave the path by an exit of the map (walked through, or a door): the goal's last fact, Left(exit). The one tail that is not W frames: its far side is another path
// (a level load), so the try ends at the transition.
// May know: the exit's cell (the map).
namespace BotCore {

class Exit final : public Action
{
public:
    // bits: the key that is held to go through (0: the side it lies on, a walked one); open: what must be so for it to let him (a door's switch), empty when nothing must
    Exit(s32 exitIndex, u32 bits, const Facts& open) : mExit(exitIndex), mBits(bits), mOpen(open) {}
    Who WhoDoes() const override
    {
        return Who::Abe();
    }
    Facts Needs() const override
    {
        Facts needs = mOpen;
        needs.push_back(In(Who::Abe(), {PlaceKind::eExit, static_cast<u32>(mExit)}));
        return needs;
    }
    Cell EndCell(const View&, std::size_t) const override { return -1; } // (the level is left)
    Facts Changes() const override
    {
        return {Left(mExit)};
    }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override
    {
        return kRoughCost;
    }
    std::string Text() const override;
    static void Find(const View& view, Offers& offers);

private:
    u32 KeyTowards(const View& view) const;
    s32 mExit;
    u32 mBits;
    Facts mOpen;
};

} // namespace BotCore
