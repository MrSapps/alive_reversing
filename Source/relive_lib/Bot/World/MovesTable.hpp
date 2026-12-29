#pragma once

#include "../../Types.hpp"
#include <string>
#include <vector>

// What the game itself made of each hop, step off a floor, running jump and climb from each cell of a path, and the turns of a turn round and of some cells of each
// gait (MoveProbe has it make them, bake_moves.py writes the table, Moves/*.inc). May know: the table's lines and the data of the path it was made on. Nothing here is reckoned.
namespace Bot {

struct MadeMove final
{
    enum class Kind : u8
    {
        eHop,
        eStepOff,
        eRunJump,
        eUp,
        eDown,
        eTurn, // from the other side to mLeft
        eRun,  // from a stand to a stand in the cell of mTakeOff
        eWalk,
        eSneak,
        eWell,   // into the well he stands at, with its switch off
        eWellOn, // and with it on
        eRollOff,  // crouched and rolled off the end of the floor, from a crouch in its end cell (mTakeOff) or rolled in from the cell before it
        eHopLetGo, // a hop that left his hands on a ledge, with down held once he hangs: he lets go
        eRunOff,   // off the end of the floor (mTakeOff: its end cell) at a run
    };
    enum class End : u8
    {
        eStands,
        ePullsUp, // his hands caught a ledge: he stands there once he has pulled himself up
        eDies,
        eNotSeen, // the probe saw no end of it: he could not stand there, left the path or never came to rest
        eOffTheScreens, // he went where the path has no screen: no way
        eNotBegun, // the game does not let it begin: no screen where the cell is, down does not crouch him there, the roll does not take him off the floor
    };
    Kind mKind = Kind::eHop;
    End mEnd = End::eStands;
    bool mLeft = false;
    s32 mX = 0; // the cell he stands in as it begins
    s32 mY = 0;
    bool mHalf = false;
    s32 mToX = 0;
    s32 mToY = 0;
    bool mToHalf = false;
    s32 mLandX = 0; // where he came down first: he runs on, or slides, from there to where he stands
    s32 mLandY = 0;
    s32 mTakeOff = 0; // of a running jump: where he takes off
    s32 mTurns = 0;   // from where he stands, facing that side, until he stands again

    bool Crosses() const { return mKind == Kind::eHop || mKind == Kind::eStepOff || mKind == Kind::eRunJump || mKind == Kind::eRollOff || mKind == Kind::eHopLetGo || mKind == Kind::eRunOff; } // (from floor to floor, or over what lies on one)
    bool IsSaid() const { return mEnd != End::eNotSeen; } // the game gave an answer, a way or none
    s32 StartX() const { return mKind == Kind::eRollOff || mKind == Kind::eRunOff ? mTakeOff : mX; } // the cell the map's edge of it begins in
    bool Lands() const { return mEnd == End::eStands || mEnd == End::ePullsUp; }
};

class MovesTable final
{
public:
    enum class Found : u8
    {
        eMeasured,
        eNotMeasured,
        eOtherData, // measured, but the path was another then: its lines, its screens or what lies in it
    };
    // The moves of <level>/<path>, whose data has that hash (BinaryPath::LayoutHash)
    static Found Of(const std::string& path, const std::string& hash, std::vector<MadeMove>& moves);
    // The lines of one path after its first; false and the line that is none
    static bool Parse(const std::string& text, std::vector<MadeMove>& moves, std::string& error);
};

} // namespace Bot
