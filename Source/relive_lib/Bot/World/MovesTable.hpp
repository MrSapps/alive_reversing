#pragma once

#include "../../Types.hpp"
#include <map>
#include <string>
#include <vector>

// Where the game itself put Abe down after each hop, step off a floor and running jump of every path (MoveProbe has it do them, bake_moves.py keeps what
// leads somewhere). May know: the file's lines. Nothing here is reckoned.
namespace Bot {

struct MadeMove final
{
    enum class Kind : u8
    {
        eHop,
        eStepOff,
        eRunJump,
    };
    Kind mKind = Kind::eHop;
    bool mLeft = false;
    s32 mX = 0; // the cell he stands in as it begins
    s32 mY = 0;
    bool mHalf = false;
    s32 mToX = 0;
    s32 mToY = 0;
    bool mToHalf = false;
    bool mPullsUp = false; // his hands caught a ledge: he stands there once he has pulled himself up
    s32 mTakeOff = 0;      // of a running jump: where he takes off
    s32 mTurns = 0;
};

class MovesTable final
{
public:
    static bool Parse(const std::string& text, MovesTable& table, std::string& error);
    // Of <level>/<path>; null: the path has not been measured
    const std::vector<MadeMove>* Of(const std::string& path) const;

private:
    std::map<std::string, std::vector<MadeMove>> mPaths;
};

} // namespace Bot
