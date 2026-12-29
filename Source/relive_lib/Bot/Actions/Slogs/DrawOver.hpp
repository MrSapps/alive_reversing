#pragma once

#include "../Action.hpp"

// A mine no rock is left for goes off under a hunter. A Slog that sleeps is woken by a chant from a floor of its screen that it does not come up to. Then he
// shows himself on its own floor with the mine between them, and goes up to another floor as it comes: it runs over the mine, and the line ends when that is gone.
// The barriers of its way to the mine have to be off first (Needs). From which cells he calls it, shows himself and hides, are variants: what works the game says.
// May know: the hunter and the mine (WorldView), the map's ways.
namespace BotCore {

class DrawOver final : public Action
{
public:
    DrawOver(const Hunter& hunter, const FloorMine& mine, const Facts& needs) : mHunter(hunter), mMine(mine), mNeeds(needs) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return mNeeds; }
    Facts ExpectedResult() const override { return {Dead(mMine.mId), Changed(NumberOfGuid(mMine.mGuid)), Dead(mHunter.mId), Changed(NumberOfGuid(mHunter.mGuid))}; }
    Lines InputToPerform(const WorldView& view) const override;
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; }
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return "Draw hunter#" + std::to_string(mHunter.mId) + " over mine#" + std::to_string(mMine.mId); }
    static void Find(const WorldView& view, PossibleActions& offers); // each hunter with the first mine on each side of it

private:
    std::vector<Cell> CallsFrom(const WorldView& view, Cell here) const;
    std::vector<Cell> ShowsAt(const WorldView& view, Cell from) const;
    Hunter mHunter;
    FloorMine mMine;
    Facts mNeeds;
};

} // namespace BotCore
