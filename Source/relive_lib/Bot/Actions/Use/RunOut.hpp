#pragma once

#include "../Action.hpp"

// Out of the path at a run, with no stop before the way out: one who hunts on that floor is right behind him, and to stand where the way out begins is the end of him. The whole way and the
// run through the exit are one line. Dearer than to go there and leave: for when he can not stay there.
// May know: the exit and its cells, the map's way (WorldView). About 50 lines (RunOut.cpp).
namespace BotCore {

static const s32 kTimesToRunOut = 3; // search: more than to go and to leave together, less than to do away with who hunts there

class RunOut final : public Action
{
public:
    explicit RunOut(s32 exitIndex) : mExit(exitIndex) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {}; }
    Facts ExpectedResult() const override { return {Left(mExit)}; }
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (the path is left)
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kTimesToRunOut * kRoughCost; }
    std::string Text() const override { return "Run out by exit " + std::to_string(mExit); }
    static void Find(const WorldView& view, PossibleActions& offers); // each way out he walks through that lies on a floor somebody hunts on

private:
    s32 mExit;
};

} // namespace BotCore
