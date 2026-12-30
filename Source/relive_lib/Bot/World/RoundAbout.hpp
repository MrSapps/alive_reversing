#pragma once

#include "LeadsOn.hpp"
#include "../Planner/Order.hpp"
#include <functional>
#include <utility>

// A path cut into pieces, and what bars the one piece hangs on a lever in another, which only another door of the path he is in leads to (FeeCo Depot's path 9: "go in the door marked
// 'Employees only', pull the lever, return through the door on the right and now enter the 'Slig Barracks' door"). Found from the maps of the two paths before he goes in: he goes in
// by that other door first, turns the switch, comes back, and then the route goes on.
// May know: the maps (Maps, LeadsOn), the levers of the next path and the switches as they are.
namespace BotCore {

class RoundAbout final
{
public:
    struct Errand final
    {
        s32 mExit = -1; // of the path he is in (-1: there is none to do)
        s32 mSwitch = 0;
        s32 mValue = 0;
    };
    struct Pull final
    {
        s32 mCell = -1;
        s32 mSwitch = 0;
    };
    // exits: those of the path he is in to the next one, the one to take first; levers: the next path's. The route goes on from there to the path after
    static Errand Before(const Bot::NavGraph& here, const std::vector<s32>& exits, const Bot::NavGraph& next, s32 afterLevel, s32 afterPath, const std::vector<Pull>& levers, const std::function<s32(s32)>& switchIs);
    // On the way in to a path. The route has the errand in it from then on, once for each switch: true when it was changed
    bool Begins(BaseMap& map, const Bot::NavGraph& here, const std::string& level, const Route::Stop& stop, Route& route, const std::function<void(const std::string&)>& log);
    // The ways out to take while it lasts: the one door (else they are left as they are)
    std::vector<s32> Exits(s32 path, std::vector<s32> exits) const;
    // What is wanted in that path (no text: nothing)
    Order::Wish WantedIn(s32 path) const;
    void Left(s32 path); // the errand is over with the path it was in

private:
    static std::vector<Pull> LeversOf(BaseMap& map, const Bot::NavGraph& next);
    Errand mErrand;
    s32 mFrom = -1;
    s32 mIn = -1;
    std::vector<std::pair<std::string, s32>> mDone; // the path it was in, the switch
};

} // namespace BotCore
