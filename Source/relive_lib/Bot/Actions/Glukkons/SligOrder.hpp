#pragma once

#include "GlukkonErrand.hpp"

// What is the same for every order a Glukkon he holds gives a Slig: from which cells it speaks (on the Slig's screen, facing it, beyond what the Slig is to stop
// by, as it walks towards the Glukkon and by itself stops before a lever and on a lift: Slig::Brain_ListenToGlukkon_Moving), and the words up to its standing there.
// Which Slig hears "hey" is the game's: the nearest it faces. When another answers the line fails.
// May know: the Sligs (WorldView), the Glukkon's ways and words. About 60 lines (SligOrder.cpp).
namespace BotCore {

class SligOrder : public GlukkonErrand
{
public:
    Facts Preconditions() const override; // (the Slig is alive, and its spawner has let it out)
    bool IsAMatterOfWhen() const override { return true; } // (the Slig walks its beat)

protected:
    SligOrder(const Glukkon& glukkon, const Sligger& slig, const GlukkonWays::Way& way) : GlukkonErrand(glukkon, way), mSlig(slig) {}
    static Cell CellOf(const Sligger& slig) { return slig.mCell >= 0 ? slig.mCell : slig.mFloorCell; }
    static bool Hears(const Sligger& slig) { return slig.mAlive && slig.mAwake && !slig.mHeld && CellOf(slig) >= 0; }
    // The cells of its screen it speaks from to have a Slig come to x (its place now: from anywhere there)
    static std::vector<Cell> SpeaksFrom(const WorldView& view, s32 x, Cell slig);
    // Up to "do it": "hey", heard, and "come here" until it stands where it is to be (stands: what the game says of that; not needed when it is there already)
    Line CallIt(const WorldView& view, const GlukkonWays::Way& way, const Fact& stands, bool comes) const;
    static bool IsBy(const WorldView& view, s32 x, Cell slig);
    // The Slig as the WorldView has it now (the one the offer was made with, when it is gone from there)
    const Sligger& Now(const WorldView& view) const;
    std::string ItsName() const { return "Slig#" + std::to_string(mSlig.mId); }
    Sligger mSlig;
};

} // namespace BotCore
