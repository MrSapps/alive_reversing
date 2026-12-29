#pragma once

#include "../Ask/LinePlayer.hpp"
#include "../Ask/Checkpoint.hpp"
#include "NavGraph.hpp"
#include "../../BinaryPath.hpp"
#include <memory>
#include <string>
#include <vector>

class BaseMap;

// Has the game do each move from each cell of a path once (a hop, a step off the end of the floor, a running jump, up or down where there is something to go up
// or down), and writes down where Abe comes to rest, where he came down before that and how many turns it took. He faces the side of the move before its turns
// are counted; what a turn round and some cells of each gait take is measured once a path and scale. The floors never change, so once is enough.
// The path's creatures and machines are taken out of it first: what is wanted is the way, whether it is safe now is asked when he goes (the Oracle).
// May know: the game's Abe, to stand him in a cell. The script's command is bot_moves.
namespace Bot {

class MoveProbe final
{
public:
    enum class Kind : u8
    {
        eHop,
        eStepOff,
        eRunJump,
        eUp,
        eDown,
        eTurn, // from the other side to mLeft
        eRun,  // some cells of a gait, from a stand to a stand
        eWalk,
        eSneak,
        eWell,   // into the well he stands at, with its switch off
        eWellOn, // and with it on
    };
    struct Move final
    {
        Kind mKind = Kind::eHop;
        bool mLeft = false;
        s32 mFrom = 0; // the cell he stands in as it begins
        s32 mTakeOff = 0; // of a running jump: where he takes off; of a gait: where he goes to
    };

    explicit MoveProbe(std::unique_ptr<NavGraph> map);
    // One turn of the game's loop; false when every move has been made
    bool Step(BaseMap& map, bool betweenFrames);
    const std::string& Text() const { return mText; }
    static s32 CellsBack(const NavGraph& map, s32 cell, bool left, s32 cells);

private:
    enum class Phase : u8
    {
        eEmptyThePath,
        eKeep,    // the emptied path is saved as it is
        eStartAnew, // and put back after a move he did not come out of whole: the game remembers a death in more places than one
        eStand,
        eWaitForTheScreen,
        eStands,
        eFaces,
        eMoves,
    };
    std::vector<Move> Moves() const;
    void AddRunJumps(std::vector<Move>& moves) const;
    void AddGait(std::vector<Move>& moves, Kind gait, const std::vector<s32>& cells) const;
    void AddWells(std::vector<Move>& moves) const;
    void TurnTheWell(const Move& move);
    static void NothingIsMade(BaseMap& map);
    void EmptyThePath(BaseMap& map) const;
    bool PutHimThere(BaseMap& map, const NavNode& node) const;
    std::vector<LineStep> LineOf(const Move& move) const;
    void Note(const Move& move, const char* how, s32 x, s32 y, bool half);
    void Next(bool whole);
    void Stands(const AbeState& abe);
    void Hangs(const AbeState& abe, u32& bits);
    bool IsShown(BinaryPath& path, const BinaryPath::CamEntry* camera) const; // the path has a screen there, and the data a picture of it
    bool GoesOut(BaseMap& map, const AbeState& abe) const;
    void Watch(BaseMap& map, const AbeState& abe);

    const std::unique_ptr<NavGraph> mOwned;
    const NavGraph& mMap;
    std::vector<Move> mMoves;
    std::size_t mAt = 0;
    Phase mPhase = Phase::eEmptyThePath;
    s32 mTurns = 0; // since the phase began
    s32 mStill = 0; // turns he has been at rest
    LinePlayer mPlayer;
    bool mLineOver = false;
    std::vector<s32> mNoPicture; // the path's cameras the data has no picture of
    bool mMovedThings = false; // he stood on a lift or a trap door in this move, or turned a switch: the path is put back as it was before the next one
    s32 mTurnedSwitch = 0; // the switch of the well he goes into (0: none was turned for this move), and what it was before
    s32 mSwitchWas = 0;
    bool mHung = false;
    bool mLoading = false;
    bool mInTheAir = false;
    s32 mLandX = 0; // where he came down last in this move, if he was in the air
    s32 mLandY = 0;
    s16 mScreen = -1; // the camera the move is made in
    bool mSkipKey = false; // a film (behind a way out) is skipped as a person would: the key let go and pressed by turns
    s32 mLevel = -1;       // the path that is measured: a move may lead out of it
    s32 mPath = -1;
    Checkpoint mClean;
    std::string mText;
};

} // namespace Bot
