#include "Maps.hpp"
#include "GameView.hpp"
#include "NavGraph.hpp"
#include "../../BaseMap.hpp"
#include "../../BinaryPath.hpp"
#include "../../FatalError.hpp"

namespace BotCore {

struct Maps::One final
{
    s32 mLevel = 0;
    s32 mPath = 0;
    std::unique_ptr<Bot::NavGraph> mNav;
};

Maps::Maps() = default;
Maps::~Maps() = default;

// The moves the game made on that path. Made on other data they are none, and a path without any is not played: there is nothing to fall back on
static void TakeTheMoves(BaseMap& map, const std::string& name, Bot::NavInput& input)
{
    const Bot::MovesTable::Found found = Bot::MovesTable::Of(name, map.GetPathResourceBlockPtr(static_cast<u32>(map.mCurrentPath))->LayoutHash(), input.mMade);
    if (found == Bot::MovesTable::Found::eOtherData)
    {
        ALIVE_FATAL("%s is not the path its table of moves was made on: make it anew (Source/Tools/bot_runs/probe_moves.py and bake_moves.py)", name.c_str());
    }
    if (found == Bot::MovesTable::Found::eNotMeasured)
    {
        ALIVE_FATAL("%s has no moves of the game's own: measure it (Source/Tools/bot_runs/probe_moves.py and bake_moves.py), nothing is reckoned in their place", name.c_str());
    }
    input.mMeasured = true;
}

std::unique_ptr<Bot::NavGraph> Maps::Reckoned(BaseMap& map)
{
    auto nav = std::make_unique<Bot::NavGraph>();
    nav->Build(Bot::GameView::BuildNavInput(map));
    return nav;
}

Bot::NavGraph& Maps::Of(BaseMap& map, s32 level, s32 path, bool saves, const std::function<void(const std::string&)>& log)
{
    for (const One& m : mMaps)
    {
        if (m.mLevel == level && m.mPath == path)
        {
            return *m.mNav;
        }
    }
    Bot::NavInput input = Bot::GameView::BuildNavInput(map, saves);
    input.mSaves = saves;
    const std::string name = Bot::GameView::LevelName(level) + "/" + std::to_string(path);
    TakeTheMoves(map, name, input);
    One made;
    made.mLevel = level;
    made.mPath = path;
    made.mNav = std::make_unique<Bot::NavGraph>();
    made.mNav->Build(input);
    log("nav graph for " + name + ": " + std::to_string(made.mNav->Nodes().size()) + " cells, " + std::to_string(made.mNav->Edges().size()) + " edges, " + std::to_string(input.mMade.size()) + " moves of the game's own");
    mMaps.push_back(std::move(made));
    return *mMaps.back().mNav;
}

std::unique_ptr<Bot::NavGraph> Maps::OfAnother(BaseMap& map, const std::string& level, s32 path)
{
    const s32 here = static_cast<s32>(map.mCurrentLevel);
    BinaryPath* itsPath = level.empty() || level == Bot::GameView::LevelName(here) ? map.GetPathResourceBlockPtr(static_cast<u32>(path)) : nullptr; // (another level's paths are not loaded)
    if (itsPath == nullptr)
    {
        return nullptr;
    }
    auto made = std::make_unique<Bot::NavGraph>();
    made->Build(Bot::GameView::BuildNavInput(*itsPath, here, path));
    return made;
}

void Maps::OpenAgain(s32 level, s32 path)
{
    for (const One& m : mMaps)
    {
        if (m.mLevel == level && m.mPath == path)
        {
            m.mNav->OpenAgain();
        }
    }
}

s32 Maps::LevelOfAWayOut(const Bot::NavGraph& map, const std::string& name)
{
    for (const Bot::NavExit& exit : map.Exits())
    {
        const Bot::NavFeature& way = map.Input().mFeatures[static_cast<std::size_t>(exit.mFeature)];
        for (const s32 level : {way.mDestLevel, way.mOnDestLevel})
        {
            if (level >= 0 && Bot::GameView::LevelName(level) == name)
            {
                return level;
            }
        }
    }
    return -1;
}

} // namespace BotCore
