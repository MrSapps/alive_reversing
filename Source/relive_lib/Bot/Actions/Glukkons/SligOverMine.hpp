#pragma once

#include "SligOrder.hpp"

// Mines lie between a Slig and the Glukkon he holds: "hey", "come here", and the Slig walks on to the first of them (Slig::Brain_ListenToGlukkon_Moving looks at walls only). Both are gone;
// one that is let out anew for each call for help clears a row (Barracks, General Dripik: "shout Help!, Hey, then C'mere to the Sligs to blow up the mines").
// May know: the mines, the Sligs (WorldView). About 60 lines (SligOverMine.cpp).
namespace BotCore {

class SligOverMine final : public SligOrder
{
public:
    SligOverMine(const Glukkon& glukkon, const Stand& slig, const FloorMine& mine, const std::vector<u32>& before, const GlukkonWays::Way& way) : SligOrder(glukkon, slig, way), mMine(mine), mBefore(before) {}
    Facts Preconditions() const override; // (those that lie nearer to the Slig are gone: it would never come to this one)
    Facts ExpectedResult() const override { return {Dead(mMine.mId), Changed(NumberOfGuid(mMine.mGuid))}; }
    Lines InputToPerform(const WorldView& view) const override;
    std::string Text() const override { return Name() + " has " + ItsName() + " walk on to mine#" + std::to_string(mMine.mId); }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    static std::vector<Cell> Behind(const WorldView& view, const FloorMine& mine, Cell slig);
    FloorMine mMine;
    std::vector<u32> mBefore;
};

} // namespace BotCore
