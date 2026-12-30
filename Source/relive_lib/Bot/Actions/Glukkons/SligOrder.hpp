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
    // A Slig where it is, or on a floor a Glukkon can bring it to before: over an end of its own, or on a lift
    struct Stand final
    {
        Sligger mSlig;
        s32 mFloor = 0; // (GlukkonsHere::FloorOf; 0: where it is now)
    };
    SligOrder(const Glukkon& glukkon, const Stand& stand, const GlukkonWays::Way& way) : GlukkonErrand(glukkon, way), mSlig(stand.mSlig), mBroughtTo(stand.mFloor) {}
    static std::vector<Stand> StandsOf(const WorldView& view);
    // The Glukkon's way to one of the cells: from where it is, or from the floor it has brought the Slig to
    static GlukkonWays::Way WayFrom(const WorldView& view, const Glukkon& glukkon, const Stand& stand, const std::vector<Cell>& to);
    static Fact IsOn(u32 slig, s32 floor) { return SligOnFloorOf(slig, floor - 1); } // (a floor goes by its first cell)
    static Cell CellOf(const Sligger& slig) { return slig.mCell >= 0 ? slig.mCell : slig.mFloorCell; }
    // (one that is dead and is let out anew by its switch does when it has been called: Preconditions)
    static bool Hears(const Sligger& slig) { return (slig.mAlive || (slig.mComesAgain && slig.mMadeBy != 0)) && slig.mAwake && !slig.mHeld && CellOf(slig) >= 0; }
    // The mines on its floor that lie between it and x: called, it walks on to the first of them (Slig::Brain_ListenToGlukkon_Moving looks at walls only)
    static std::vector<u32> MinesBefore(const WorldView& view, Cell slig, s32 x);
    // The cells of its screen it speaks from to have a Slig come to x (its place now: from anywhere there)
    static std::vector<Cell> SpeaksFrom(const WorldView& view, s32 x, Cell slig);
    // Those it speaks from for the Slig to come up to x from that side and stop there
    static std::vector<Cell> Beyond(const WorldView& view, s32 x, Cell slig, bool fromTheLeft);
    // Up to "do it": "hey", heard, and "come here" until it stands where it is to be (stands: what the game says of that; not needed when it is there already)
    Line CallIt(const WorldView& view, const GlukkonWays::Way& way, const Fact& stands, bool comes) const;
    // The same for one on another screen than the way's end: called where it hears, it follows from screen to screen, one that is only waited for hears nothing from there. No step: it is
    // on that screen, or nowhere to be called
    Line LeadIt(const WorldView& view, const GlukkonWays::Way& way, const Fact& stands) const;
    static bool IsBy(const WorldView& view, s32 x, Cell slig);
    // The Slig as the WorldView has it now (the one the offer was made with, when it is gone from there)
    const Sligger& Now(const WorldView& view) const;
    std::string ItsName() const { return "Slig#" + std::to_string(mSlig.mId) + (mBroughtTo > 0 ? " brought to floor " + std::to_string(mBroughtTo) : ""); }
    Sligger mSlig;
    s32 mBroughtTo;
};

} // namespace BotCore
