#pragma once

#include "../Action.hpp"

// Leave the path by an exit of the map: the goal's last fact, Left(exit). The one tail that is not W frames: its far side is another path
// (a level load), so the try ends at the transition.
// May know: the exit's cell (the map).
namespace BotCore {

class Exit final : public Action
{
public:
    Exit(s32 exitIndex, bool left) : mExit(exitIndex), mLeft(left) {}
    Who WhoDoes() const override
    {
        return Who::Abe();
    }
    Facts Needs() const override
    {
        return {In(Who::Abe(), {PlaceKind::eExit, static_cast<u32>(mExit)})};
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
    s32 mExit;
    bool mLeft; // the side the exit is on
};

} // namespace BotCore
