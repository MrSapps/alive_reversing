#pragma once

#include "../../Bot/NavGraph.hpp"
#include "../../Bot/World/GameSide.hpp"
#include <vector>

// The air of a path in small cells: which of them a body that flies has room in, by the path's own lines, and the fewest steps through them. It only proposes: whether a
// body gets through is the game's answer, and what held it up there is barred here (Bar) and gone round. No speed and no time in it.
// May know: the path's lines and their types. About 180 lines (AirMap.cpp).
namespace BotCore {

struct AirPoint final
{
    s32 mX = 0;
    s32 mY = 0;
};

struct AirBox final
{
    s32 mX1 = 0;
    s32 mY1 = 0;
    s32 mX2 = 0;
    s32 mY2 = 0;
};

class AirMap final
{
public:
    // room: how far the body reaches from its point (GameSide::AirRoomOf); elbow: how much more is kept free to every side
    AirMap(const Bot::NavInput& path, const Bot::AirRoom& room, s32 elbow, bool half);
    // Nothing goes there
    void Bar(const AirBox& box);
    // The steps from a point to each cell (-1: there is no way)
    std::vector<s32> StepsFrom(const AirPoint& from) const;
    // The corners of the way to a point, and at last the point itself, or where there is no room for that the nearest there is within a few cells. Empty: no way
    std::vector<AirPoint> Way(const std::vector<s32>& steps, const AirPoint& to) const;
    std::vector<AirPoint> WayFrom(const AirPoint& from, const AirPoint& to) const { return Way(StepsFrom(from), to); }
    // The body on its way from one point to the next comes into the box
    bool Meets(const AirPoint& from, const AirPoint& to, const AirBox& box) const;
    // What is right before the body on its way from a point towards another: what held it up there
    AirBox Before(const AirPoint& at, const AirPoint& towards) const;

private:
    AirBox BodyAt(const AirPoint& at) const;
    AirPoint MiddleOf(s32 cell) const;
    s32 CellOf(const AirPoint& at) const; // (-1: outside)
    s32 NearestFree(const std::vector<s32>* steps, const AirPoint& to) const; // of the cells a way leads to, or of all
    template <class Test>
    void Shut(const AirBox& about, const Test& test);
    s32 mLeft = 0;
    s32 mTop = 0;
    s32 mColumns = 0;
    s32 mRows = 0;
    Bot::AirRoom mRoom;
    std::vector<bool> mShut;
};

} // namespace BotCore
