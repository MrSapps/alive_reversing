#pragma once

#include "GlukkonErrand.hpp"

// A Glukkon he holds walks on to a mine: both are gone (it sets off what lies on a floor: Glukkon's constructor). Never a boss whose film has not been shown, and
// one that does not come again only when nothing else does it.
// May know: the mines (WorldView). About 40 lines (StepOnMine.cpp).
namespace BotCore {

class StepOnMine final : public GlukkonErrand
{
public:
    StepOnMine(const Glukkon& glukkon, const FloorMine& mine, const GlukkonWays::Way& way) : GlukkonErrand(glukkon, way), mMine(mine) {}
    Facts ExpectedResult() const override;
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override;
    bool EndsPossession() const override { return true; }
    std::string Text() const override { return Name() + " steps on mine#" + std::to_string(mMine.mId); }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    static std::vector<Cell> Beside(const WorldView& view, const FloorMine& mine);
    FloorMine mMine;
};

} // namespace BotCore
