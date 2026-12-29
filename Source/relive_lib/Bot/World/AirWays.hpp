#pragma once

#include "AirMap.hpp"
#include "../Moves/FlyerPilot.hpp"
#include "WorldView.hpp"

// The air of a path as it is now for one kind of body: the map of its lines (AirMap) with the gates that are shut, the mines a flying Slig would set off and what
// held such a body up before. The ways that lead to a point, and the gates that have to be opened for one.
// May know: WorldView (its map, its switches, what can be blown up). About 130 lines (AirWays.cpp).
namespace BotCore {

class AirWays final
{
public:
    // From where it sets out. kept: a thing it flies to and may touch (0: none)
    AirWays(const WorldView& view, bool fart, bool half, const AirPoint& from, u32 kept = 0);
    // There is a way to about that point. Facts: none, or the switches that open the gates on the only one there is (public: the offers need them)
    bool Leads(const AirPoint& to, Facts& gates) const;
    // The map a pilot is given for that point: without the places where one was held up before and with some elbow room if a way has that, else with less. Null: there
    // is no way now (what held one up is no part of that answer: the lines of an action stay as many while it is asked about them)
    const AirMap* MapTo(const AirPoint& to) const;
    // What a pilot is held up by is kept with the path's map
    FlyerPilot::HeldUp Notes() const;

private:
    struct Gate final
    {
        AirBox mBox;
        Fact mOpens;
    };
    // A map and the steps through it from where it sets out
    struct Air final
    {
        AirMap mMap;
        std::vector<s32> mSteps;
    };
    static std::vector<Gate> ShutGates(const WorldView& view, bool half);
    Air With(s32 elbow, bool gates, bool heldUp) const;
    const WorldView& mView;
    bool mFart;
    bool mHalf;
    AirPoint mFrom;
    std::vector<AirBox> mMines;
    std::vector<Gate> mGates;
    Air mShut; // the gates as they are
    Air mOpen; // as if they were open
    mutable std::vector<Air> mForPilots; // (made when the first is asked for)
};

} // namespace BotCore
