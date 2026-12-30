#include "MovesTable.hpp"
#include "NavGraph.hpp"
#include "../../FatalError.hpp"
#include "../../GameType.hpp"
#include <sstream>

namespace Bot {

// Each path begins a piece of its own with "path <level>/<path> <hash>", and a long one goes on in the next
static const char* const kOddysee[] = {
#include "Moves/oddysee.inc"
};

static const char* const kExoddus[] = {
#include "Moves/exoddus.inc"
};

static const std::string kPathWord = "path ";

static const std::string kKinds = "horudtnwsegclx"; // (as MadeMove::Kind)

static bool KindOf(char word, MadeMove::Kind& kind)
{
    const std::size_t at = kKinds.find(word);
    kind = static_cast<MadeMove::Kind>(at);
    return at != std::string::npos;
}

static bool EndOf(char word, MadeMove::End& end)
{
    static const std::string kEnds = "spduon"; // (as MadeMove::End)
    const std::size_t at = kEnds.find(word);
    end = static_cast<MadeMove::End>(at);
    return at != std::string::npos;
}

// <kind><l|r><f|b> <y> <take-off, from where he stands> <s|p|d|u|o|n> [<x> <y>, from where he stands, <f|b> <turns> [<x> <y> where he came down]] : <x>[*<cells one after the other>]...
static bool ReadLine(const std::string& line, std::vector<MadeMove>& moves)
{
    std::istringstream words(line);
    std::string what;
    std::string end;
    std::string scale;
    std::string colon;
    MadeMove move;
    s32 takeOff = 0;
    s32 x = 0;
    s32 y = 0;
    s32 landX = 0;
    s32 landY = 0;
    if (!(words >> what >> move.mY >> takeOff >> end) || what.size() != std::string("hrf").size() || !KindOf(what[0], move.mKind) || !EndOf(end[0], move.mEnd))
    {
        return false;
    }
    if (move.Lands() && !(words >> x >> y >> scale >> move.mTurns))
    {
        return false;
    }
    move.mLeft = what[1] == 'l';
    move.mHalf = what[2] == 'b';
    move.mToHalf = scale == "b";
    move.mToY = move.mY + y;
    words >> colon;
    const bool ranOn = colon != ":" && words >> landY;
    landX = ranOn ? std::stoi(colon) : x;
    move.mLandY = move.mY + (ranOn ? landY : y);
    ranOn ? words >> colon : words;
    std::string cells;
    for (; words >> cells;)
    {
        const std::size_t times = cells.find('*');
        const s32 first = std::stoi(cells);
        const s32 count = times == std::string::npos ? 1 : std::stoi(cells.substr(times + 1));
        for (s32 i = 0; i < count; i++)
        {
            move.mX = first + i * NavGraph::GridStep(move.mHalf);
            move.mToX = move.mX + x;
            move.mLandX = move.mX + landX;
            move.mTakeOff = move.mX + takeOff;
            moves.push_back(move);
        }
    }
    return colon == ":";
}

bool MovesTable::Parse(const std::string& text, std::vector<MadeMove>& moves, std::string& error)
{
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line))
    {
        if (!line.empty() && !ReadLine(line, moves))
        {
            error = "not a line of a table of moves: '" + line + "'";
            return false;
        }
    }
    return true;
}

template <std::size_t Count>
static std::string TextOf(const char* const (&pieces)[Count], const std::string& path)
{
    std::string text;
    bool its = false;
    for (const char* piece : pieces)
    {
        const bool begins = kPathWord.compare(0, kPathWord.size(), piece, kPathWord.size()) == 0;
        its = begins ? std::string(piece).compare(0, kPathWord.size() + path.size() + 1, kPathWord + path + " ") == 0 : its;
        text += its ? piece : "";
    }
    return text;
}

// The name a path was measured under. A level's ender is a level of its own in the game, its paths lie with the level's own data and were measured with them: the same number and the same hash are the same path
template <std::size_t Count>
static std::string MeasuredAs(const char* const (&pieces)[Count], const std::string& path, const std::string& hash)
{
    const std::string its = path.substr(path.find('/')) + " " + hash;
    for (const char* piece : pieces)
    {
        const std::string text = piece;
        const std::string first = text.substr(0, text.find('\n'));
        if (first.compare(0, kPathWord.size(), kPathWord) == 0 && first.size() > its.size() && first.compare(first.size() - its.size(), its.size(), its) == 0)
        {
            return first.substr(kPathWord.size(), first.rfind(' ') - kPathWord.size());
        }
    }
    return path;
}

MovesTable::Found MovesTable::Of(const std::string& asked, const std::string& hash, std::vector<MadeMove>& moves)
{
    const bool ao = GetGameType() == GameType::eAo;
    const std::string path = ao ? MeasuredAs(kOddysee, asked, hash) : MeasuredAs(kExoddus, asked, hash);
    const std::string text = ao ? TextOf(kOddysee, path) : TextOf(kExoddus, path);
    const std::size_t first = text.find('\n');
    if (first == std::string::npos)
    {
        return Found::eNotMeasured;
    }
    if (text.substr(0, first) != kPathWord + path + " " + hash)
    {
        return Found::eOtherData;
    }
    std::string error;
    if (!Parse(text.substr(first + 1), moves, error))
    {
        ALIVE_FATAL("%s: %s", path.c_str(), error.c_str());
    }
    return Found::eMeasured;
}

} // namespace Bot
