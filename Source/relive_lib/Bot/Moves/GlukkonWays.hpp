#pragma once

#include "Line.hpp"
#include "../World/WorldView.hpp"

// The ways of a Glukkon he holds, over the cells of the map: steps, drops off a floor's end or into an open trap door, and its own jump over a hole or a mine (as
// long as the game has it: GameSide::GlukkonJump). It neither climbs nor uses doors and wells. Where others have to take it (a lift a Slig sends, a teleporter or a
// trap door that shuts again, by whoever turns their switch) the way names that as a need. It proposes: whether a way works the game says.
// Made once for where it stands: one search to every cell. May know: the map, the WorldView's barriers, mines and locks. About 240 lines (GlukkonWays.cpp).
namespace BotCore {

class GlukkonWays final
{
public:
    struct Leg final
    {
        enum class Kind : u8
        {
            eStep,
            eJump,
            eDrop,
            eTaken, // it stands there, and is brought to the far cell by what another does
        };
        Kind mKind = Kind::eStep;
        Cell mFrom = -1;
        Cell mTo = -1;
        bool mLeft = false;
        s32 mEdge = -1; // the map's (-1: a jump, a teleporter)
    };
    struct Way final
    {
        Cell mEnd = -1;  // (-1: there is no way)
        s32 mFrames = 0; // orders the ways, no more
        std::vector<Leg> mLegs;
        Facts mNeeds = {}; // what has to be so before it can go the last of it by itself: gates open, mines gone, itself on the floor it is brought to
    };
    GlukkonWays(const WorldView& view, u32 glukkonId, Cell from);
    // The cheapest to one of the cells; over what bars it now only when there is no other
    Way To(const std::vector<Cell>& to) const;
    // One to each of the cheapest cells, so many at most
    std::vector<Way> Nearest(std::vector<Cell> to, std::size_t most) const;
    // Its steps as a line (nothing for a way with a leg that others have to do); from the cell itself it is a line with no step
    static Line LineOf(const Way& way);
    // The trap door that shuts again by itself which a switch opens: a cell on it, and the one below it (-1: there is none such)
    struct Door final
    {
        Cell mOn = -1;
        Cell mBelow = -1;
    };
    static Door DoorOf(const WorldView& view, s32 switchId);

private:
    struct Came final
    {
        s32 mFrames = -1; // (-1: it can not get there)
        Leg mLeg;
        Facts mNeeds = {}; // of that leg
    };
    const WorldView& mView;
    u32 mGlukkon;
    Cell mFrom;
    std::vector<Came> mCame; // by cell
};

} // namespace BotCore
