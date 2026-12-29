#pragma once

#include "../Action.hpp"
#include "../../Moves/GlukkonPilot.hpp"
#include "../../Moves/GlukkonWays.hpp"

// What is the same for everything a Glukkon he holds does: whose it is, what its way there wants first, what comes of a lever or a lock, and what its end leaves.
// Each errand is one line from where it stands to the switch it turns: what is turned stays so if it is lost after, and between two errands it stands and he, who
// does not move while he holds it, is where he was safe to begin with.
// May know: the Glukkon, its ways and its words. About 60 lines (GlukkonErrand.cpp).
namespace BotCore {

class GlukkonErrand : public Action
{
public:
    Who WhoDoes() const override { return Who::Glukkon(mGlukkon.mId); }
    Facts Preconditions() const override; // (it is his, and its way there is open)
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; } // (where it has come to, the game says)
    How DoneBy() const override { return How::eTake; }

protected:
    // A trap door that shuts again and is opened with the Glukkon on it: it is down there then, which is all that is left to be seen of the switch
    struct Fall final
    {
        Cell mOn = -1; // (-1: it falls through none)
        Fact mLands;
    };
    GlukkonErrand(const Glukkon& glukkon, const GlukkonWays::Way& way) : mGlukkon(glukkon), mWay(way.mNeeds) {}
    static Fall FallBy(const WorldView& view, const Glukkon& glukkon, const GlukkonWays& ways, s32 switchId);
    // What a lever or a lock changes, turned; and the waits until it has
    static Facts ChangesOf(const Lever& lever, const Fall& fall);
    static void WaitFor(const WorldView& view, const Lever& lever, const Fall& fall, Line& line);
    // On to the trap door from the cell it stands in
    static void StepOnTo(const WorldView& view, const Glukkon& glukkon, Cell from, const Fall& fall, Line& line);
    // It dies, however: he is himself again, and it is called anew or gone for good
    Facts Spent() const;
    // Its end would let the gas in: a boss whose film has not been shown
    static bool MustLive(const WorldView& view, const Glukkon& glukkon) { return glukkon.mFilm > 1 && !view.IsTrue(SwitchIs(glukkon.mFilm, 1)); }
    static s32 XOf(const WorldView& view, Cell cell) { return view.Map().Nodes()[static_cast<std::size_t>(cell)].mX; }
    std::string Name() const { return "Glukkon#" + std::to_string(mGlukkon.mId); }
    Glukkon mGlukkon;

private:
    Facts mWay;
};

} // namespace BotCore
