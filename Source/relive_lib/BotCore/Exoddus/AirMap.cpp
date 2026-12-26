#include "AirMap.hpp"
#include "../../Collisions.hpp"
#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <utility>

namespace BotCore {

static const s32 kCell = 12;          // search: half a step of the map's grid: a shaft two steps wide has a cell in its middle
static const s32 kRim = 120;          // search: the air looked at beyond the outermost lines
static const s32 kNear = 60;          // search: how far from the point asked for a way may end; whether that is near enough the game says
static const s32 kLeast = kCell / 2;  // search: a body smaller than a cell is as big as one: no line slips through between two cells
static const s32 kBefore = 6;         // search: how thick the thing is taken to be that held a body up

// What a body that flies is stopped by (EvilFart::VUpdate, FlyingSlig::CollisionUp, CollisionDown and CollisionLeftRight): walls, floors, ceilings and the lines made for what flies
static bool StopsWhatFlies(s32 type, bool half)
{
    switch (static_cast<eLineTypes>(type))
    {
        case eLineTypes::eFloor_0:
        case eLineTypes::eWallLeft_1:
        case eLineTypes::eWallRight_2:
        case eLineTypes::eCeiling_3:
        case eLineTypes::eFlyingObjectWall_17:
            return !half;
        case eLineTypes::eBackgroundFloor_4:
        case eLineTypes::eBackgroundWallLeft_5:
        case eLineTypes::eBackgroundWallRight_6:
        case eLineTypes::eBackgroundCeiling_7:
        case eLineTypes::eBackgroundFlyingObjectWall_18:
            return half;
        default:
            return false;
    }
}

static bool Overlap(const AirBox& a, const AirBox& b)
{
    return a.mX1 <= b.mX2 && b.mX1 <= a.mX2 && a.mY1 <= b.mY2 && b.mY1 <= a.mY2;
}

static AirBox BoxOf(const Bot::NavLine& l)
{
    return {std::min(l.mX1, l.mX2), std::min(l.mY1, l.mY2), std::max(l.mX1, l.mX2), std::max(l.mY1, l.mY2)};
}

// A line goes through a box: they overlap, and the box's corners are not all on the one side of it
static bool GoesThrough(const Bot::NavLine& l, const AirBox& box)
{
    const auto side = [&l](s32 x, s32 y) { return static_cast<s64>(l.mX2 - l.mX1) * (y - l.mY1) - static_cast<s64>(l.mY2 - l.mY1) * (x - l.mX1); };
    const s64 corners[] = {side(box.mX1, box.mY1), side(box.mX2, box.mY1), side(box.mX1, box.mY2), side(box.mX2, box.mY2)};
    return Overlap(BoxOf(l), box) && *std::min_element(std::begin(corners), std::end(corners)) <= 0 && *std::max_element(std::begin(corners), std::end(corners)) >= 0;
}

AirMap::AirMap(const Bot::NavInput& path, const Bot::AirRoom& room, s32 elbow, bool half)
{
    const auto reach = [&](s32 far) { return std::max(half ? far / 2 : far, kLeast) + elbow; };
    mRoom = {reach(room.mSide), reach(room.mOver), reach(room.mUnder)};
    std::vector<Bot::NavLine> lines;
    std::copy_if(path.mLines.begin(), path.mLines.end(), std::back_inserter(lines), [half](const Bot::NavLine& l) { return StopsWhatFlies(l.mType, half); });
    if (lines.empty())
    {
        return;
    }
    AirBox all = BoxOf(lines[0]);
    for (const Bot::NavLine& l : lines)
    {
        const AirBox box = BoxOf(l);
        all = {std::min(all.mX1, box.mX1), std::min(all.mY1, box.mY1), std::max(all.mX2, box.mX2), std::max(all.mY2, box.mY2)};
    }
    mLeft = all.mX1 - kRim;
    mTop = all.mY1 - kRim;
    mColumns = (all.mX2 + kRim - mLeft) / kCell + 1;
    mRows = (all.mY2 + kRim - mTop) / kCell + 1;
    mShut.assign(static_cast<std::size_t>(mColumns) * static_cast<std::size_t>(mRows), false);
    for (const Bot::NavLine& l : lines)
    {
        Shut(BoxOf(l), [&l](const AirBox& body) { return GoesThrough(l, body); });
    }
}

// The cells a body can not be in the middle of, of those near a box
template <class Test>
void AirMap::Shut(const AirBox& about, const Test& test)
{
    const auto within = [](s32 at, s32 most) { return std::max(0, std::min(at, most - 1)); };
    for (s32 row = within((about.mY1 - mRoom.mUnder - mTop) / kCell, mRows); row <= within((about.mY2 + mRoom.mOver - mTop) / kCell, mRows) && mRows > 0; row++)
    {
        for (s32 column = within((about.mX1 - mRoom.mSide - mLeft) / kCell, mColumns); column <= within((about.mX2 + mRoom.mSide - mLeft) / kCell, mColumns); column++)
        {
            const s32 cell = row * mColumns + column;
            if (test(BodyAt(MiddleOf(cell))))
            {
                mShut[static_cast<std::size_t>(cell)] = true;
            }
        }
    }
}

void AirMap::Bar(const AirBox& box)
{
    Shut(box, [&box](const AirBox& body) { return Overlap(body, box); });
}

AirBox AirMap::BodyAt(const AirPoint& at) const
{
    return {at.mX - mRoom.mSide, at.mY - mRoom.mOver, at.mX + mRoom.mSide, at.mY + mRoom.mUnder};
}

AirPoint AirMap::MiddleOf(s32 cell) const
{
    return {mLeft + cell % mColumns * kCell + kCell / 2, mTop + cell / mColumns * kCell + kCell / 2};
}

s32 AirMap::CellOf(const AirPoint& at) const
{
    const s32 column = at.mX < mLeft ? -1 : (at.mX - mLeft) / kCell;
    const s32 row = at.mY < mTop ? -1 : (at.mY - mTop) / kCell;
    return column < 0 || row < 0 || column >= mColumns || row >= mRows ? -1 : row * mColumns + column;
}

s32 AirMap::NearestFree(const std::vector<s32>* steps, const AirPoint& to) const
{
    s32 best = -1;
    s32 bestFar = kNear * kNear + 1;
    for (s32 y = to.mY - kNear; y <= to.mY + kNear; y += kCell)
    {
        for (s32 x = to.mX - kNear; x <= to.mX + kNear; x += kCell)
        {
            const s32 cell = CellOf({x, y});
            if (cell < 0 || mShut[static_cast<std::size_t>(cell)] || (steps && (*steps)[static_cast<std::size_t>(cell)] < 0))
            {
                continue;
            }
            const AirPoint middle = MiddleOf(cell);
            const s32 far = (middle.mX - to.mX) * (middle.mX - to.mX) + (middle.mY - to.mY) * (middle.mY - to.mY);
            best = far < bestFar ? cell : best;
            bestFar = std::min(far, bestFar);
        }
    }
    return best;
}

// (from the nearest cell it has room in: it may touch a wall where it is)
std::vector<s32> AirMap::StepsFrom(const AirPoint& from) const
{
    std::vector<s32> steps(mShut.size(), -1);
    const s32 begin = NearestFree(nullptr, from);
    std::vector<s32> open;
    if (begin >= 0)
    {
        steps[static_cast<std::size_t>(begin)] = 0;
        open.push_back(begin);
    }
    for (std::size_t i = 0; i < open.size(); i++)
    {
        const s32 at = open[i];
        const s32 column = at % mColumns;
        const s32 row = at / mColumns;
        const std::pair<bool, s32> next[] = {{column + 1 < mColumns, at + 1}, {column > 0, at - 1}, {row + 1 < mRows, at + mColumns}, {row > 0, at - mColumns}};
        for (const auto& [inside, cell] : next)
        {
            if (inside && !mShut[static_cast<std::size_t>(cell)] && steps[static_cast<std::size_t>(cell)] < 0)
            {
                steps[static_cast<std::size_t>(cell)] = steps[static_cast<std::size_t>(at)] + 1;
                open.push_back(cell);
            }
        }
    }
    return steps;
}

// (back from the end, on the way it goes for as long as that is no longer: each corner is a stop)
std::vector<AirPoint> AirMap::Way(const std::vector<s32>& steps, const AirPoint& to) const
{
    std::vector<AirPoint> way;
    s32 at = steps.empty() ? -1 : NearestFree(&steps, to);
    if (at < 0)
    {
        return way;
    }
    way.push_back(at == CellOf(to) ? to : MiddleOf(at));
    s32 going = 0;
    while (steps[static_cast<std::size_t>(at)] > 0)
    {
        const auto leads = [&](s32 by) {
            const s32 cell = at + by;
            const bool inside = by != 0 && cell >= 0 && cell < static_cast<s32>(steps.size()) && (std::abs(by) != 1 || cell / mColumns == at / mColumns);
            return inside && steps[static_cast<std::size_t>(cell)] == steps[static_cast<std::size_t>(at)] - 1;
        };
        s32 by = leads(going) ? going : 0;
        for (const s32 other : {1, -1, mColumns, -mColumns})
        {
            by = by == 0 && leads(other) ? other : by;
        }
        if (going != 0 && by != going)
        {
            way.push_back(MiddleOf(at));
        }
        going = by;
        at += by;
    }
    std::reverse(way.begin(), way.end());
    return way;
}

bool AirMap::Meets(const AirPoint& from, const AirPoint& to, const AirBox& box) const
{
    const AirBox a = BodyAt(from);
    const AirBox b = BodyAt(to);
    return Overlap({std::min(a.mX1, b.mX1), std::min(a.mY1, b.mY1), std::max(a.mX2, b.mX2), std::max(a.mY2, b.mY2)}, box);
}

AirBox AirMap::Before(const AirPoint& at, const AirPoint& towards) const
{
    const AirBox body = BodyAt(at);
    const s32 x = towards.mX - at.mX;
    const s32 y = towards.mY - at.mY;
    // (as wide as a cell to either side of its middle: the next way past it is the one a cell over)
    if (std::abs(x) >= std::abs(y))
    {
        return x > 0 ? AirBox{body.mX2, at.mY - kCell, body.mX2 + kBefore, at.mY + kCell} : AirBox{body.mX1 - kBefore, at.mY - kCell, body.mX1, at.mY + kCell};
    }
    return y > 0 ? AirBox{at.mX - kCell, body.mY2, at.mX + kCell, body.mY2 + kBefore} : AirBox{at.mX - kCell, body.mY1 - kBefore, at.mX + kCell, body.mY1};
}

} // namespace BotCore
