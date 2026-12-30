#include "CallHelp.hpp"

namespace BotCore {

Facts CallHelp::ExpectedResult() const
{
    Facts changes = {SwitchIs(mGlukkon.mHelp, 1), Changed(mSlig.StopperKey()), Fact{Dead(mSlig.mId).mKey, 0}}; // (the last one it let out may lie there yet)
    changes.insert(changes.end(), mGlukkon.mHelpFollows.begin(), mGlukkon.mHelpFollows.end());
    return changes;
}

std::vector<Cell> CallHelp::ScreenOf(const WorldView& view, const Sligger& slig)
{
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < view.Map().Nodes().size(); i++)
    {
        if (view.ScreenOfCell(static_cast<Cell>(i)) == slig.mCamera)
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

Lines CallHelp::InputToPerform(const WorldView& view) const
{
    const GlukkonWays::Way way = GlukkonWays(view, mGlukkon.mId, view.CellOf(WhoDoes())).To(ScreenOf(view, mSlig));
    if (way.mEnd < 0 || !view.AreTrue(way.mNeeds))
    {
        return {};
    }
    Line line = GlukkonWays::LineOf(way);
    line.insert(line.end(), {GlukkonPilot::Say(GlukkonWord::eHelp), Step::Until(SwitchIs(mGlukkon.mHelp, 1)), Step::Until(SligOnFloorOf(mSlig.mId, mSlig.mFloorCell))});
    return {line};
}

void CallHelp::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Glukkon& glukkon : view.Glukkons().mAll)
    {
        const GlukkonWays ways(view, glukkon.mId, glukkon.mHelp == 0 ? -1 : glukkon.mCell);
        for (const Sligger& slig : glukkon.mHelp == 0 ? std::vector<Sligger>() : view.Sligs())
        {
            const Fact out = SwitchIs(slig.mMadeBy, 1);
            const bool comes = slig.mMadeBy != 0 && (slig.mMadeBy == glukkon.mHelp || std::find(glukkon.mHelpFollows.begin(), glukkon.mHelpFollows.end(), out) != glukkon.mHelpFollows.end());
            const GlukkonWays::Way way = comes && (slig.mAlive || slig.mComesAgain) && slig.mFloorCell >= 0 ? ways.To(ScreenOf(view, slig)) : GlukkonWays::Way();
            if (way.mEnd >= 0)
            {
                offers.Add<CallHelp>(glukkon, slig, way);
            }
        }
    }
}

} // namespace BotCore
