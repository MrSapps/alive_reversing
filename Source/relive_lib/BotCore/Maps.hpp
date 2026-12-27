#pragma once

#include "../Types.hpp"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class BaseMap;
namespace Bot
{
class MovesTable;
class NavGraph;
} // namespace Bot

// The map of each path he has been in, built when he first comes into it. May know: Bot::NavGraph and how it is built from the game's path.
namespace BotCore {

class Maps final
{
public:
    Maps();
    ~Maps();
    // The table of the moves the game made on each path: the maps built from then on have them
    bool TakeMoves(const std::string& text, std::string& error);
    Bot::NavGraph& Of(BaseMap& map, s32 level, s32 path, bool saves, const std::function<void(const std::string&)>& log);
    // The map of another path of the level he is in, as its floors and things are laid out: he has not been there, so nothing of it is kept. None when it is of another level
    static std::unique_ptr<Bot::NavGraph> OfAnother(BaseMap& map, const std::string& level, s32 path);
    // He has left the path: what was shut in its map was shut in the world he left it in. He comes in to another one
    void OpenAgain(s32 level, s32 path);
    // The way out's own level by its name (-1: none of the path's ways out leads to such a level)
    static s32 LevelOfAWayOut(const Bot::NavGraph& map, const std::string& name);

private:
    struct One;
    std::vector<One> mMaps;
    std::unique_ptr<Bot::MovesTable> mMoves;
};

} // namespace BotCore
