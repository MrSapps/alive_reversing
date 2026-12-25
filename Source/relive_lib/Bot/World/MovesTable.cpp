#include "MovesTable.hpp"
#include <sstream>

namespace Bot {

static bool Read(std::istringstream& words, const std::string& what, MadeMove& move)
{
    std::string scale;
    std::string toScale;
    std::string end;
    if (what.size() != 2 || !(words >> move.mX >> move.mY >> scale >> move.mToX >> move.mToY >> toScale >> end >> move.mTakeOff >> move.mTurns))
    {
        return false;
    }
    static const std::map<char, MadeMove::Kind> kinds = {{'h', MadeMove::Kind::eHop}, {'o', MadeMove::Kind::eStepOff}, {'r', MadeMove::Kind::eRunJump}};
    const auto kind = kinds.find(what[0]);
    if (kind == kinds.end())
    {
        return false;
    }
    move.mKind = kind->second;
    move.mLeft = what[1] == 'l';
    move.mHalf = scale[0] == 'b';
    move.mToHalf = toScale[0] == 'b';
    move.mPullsUp = end[0] == 'p';
    return true;
}

bool MovesTable::Parse(const std::string& text, MovesTable& table, std::string& error)
{
    static const char* const kPathWord = "path"; // (a word of the file)
    table = {};
    std::istringstream lines(text);
    std::string line;
    std::vector<MadeMove>* moves = nullptr;
    while (std::getline(lines, line))
    {
        std::istringstream words(line);
        std::string first;
        MadeMove move;
        if (!(words >> first))
        {
            continue;
        }
        if (first == kPathWord && words >> first)
        {
            moves = &table.mPaths[first];
        }
        else if (moves && Read(words, first, move))
        {
            moves->push_back(move);
        }
        else
        {
            error = "not a line of a table of moves: '" + line + "'";
            return false;
        }
    }
    return true;
}

const std::vector<MadeMove>* MovesTable::Of(const std::string& path) const
{
    const auto found = mPaths.find(path);
    return found == mPaths.end() ? nullptr : &found->second;
}

} // namespace Bot
