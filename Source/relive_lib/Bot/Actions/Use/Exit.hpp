#pragma once

#include "../Action.hpp"

// Leave the path by an exit of the map (walked through, or a door): the goal's last fact, Left(exit). The one tail that is not W frames: its far side is another path
// (a level load), so the try ends at the transition.
// May know: the exit's cell (the map).
namespace BotCore {

class Exit final : public Action
{
public:
    // needs: what must be so for it to let him (a door's switch), and where he stands to take it
    Exit(s32 exitIndex, const Facts& needs) : mExit(exitIndex), mNeeds(needs) {}
    Who WhoDoes() const override
    {
        return Who::Abe();
    }
    Facts Preconditions() const override
    {
        return mNeeds;
    }
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (the level is left)
    Facts ExpectedResult() const override
    {
        return {Left(mExit)};
    }
    Facts Ends(const WorldView&) const override { return ExpectedResult(); } // (what stays behind is no longer his to keep)
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override
    {
        return kRoughCost;
    }
    std::string Text() const override;
    static bool LeftBy(const Bot::NavGraph& map, u32 exit, s32 level, s32 path); // in that path of that level now, he has left this one by that way out
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    u32 KeyTowards(const WorldView& view) const;
    s32 mExit;
    Facts mNeeds;
};

} // namespace BotCore
