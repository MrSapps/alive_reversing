#include "ThrowArc.hpp"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <tuple>
#include "../GameObjects/BaseThrowable.hpp"

namespace Bot {

// Where the throwable leaves the hand, from the cell's middle and the floor, full scale (measured in the Mines, path 4, at 962,460, facing right: the
// animation's own point at the throw frame, not a number the game has in code). At half scale the offsets and speeds are half and the pull down is the same.
// The speeds are the game's own (kThrowVelocities, which both games' Abe read), by the game's throw direction of each kind.
struct ThrowStart final
{
    // From the cell's middle and the floor
    double mX;
    double mY;
    // A frame
    double mVelX;
    double mVelY;
};

// The game's mThrowDirection of each kind (ThrowSpot::Kind): up holds 1, back (a lob) 0, forward 2, down 3, crouched 4
static const s32 kGameDirection[] = {1, 0, 2, 3, 4};

static ThrowStart StartOf(s32 kind, double x, double y)
{
    const ThrowVelocity& v = kThrowVelocities[kGameDirection[kind]];
    return {x, y, static_cast<double>(v.mX), static_cast<double>(v.mY)};
}

static const ThrowStart kThrows[] = {
    StartOf(0, 11, -55), // eUp
    StartOf(1, 11, -55), // eLob
    StartOf(2, 11, -55), // eForward
    StartOf(3, 11, -55), // eDown
    StartOf(4, 22, -15), // eCrouched
};

static const double kPullAe = kRockGravityAe;
static const double kPullAo = kThrowableGravity;

enum LineType : s32
{
    eFloor = 0,
    eWallLeft = 1,
    eWallRight = 2,
    eCeiling = 3,
    eBgFloor = 4,
    eBgWallLeft = 5,
    eBgWallRight = 6,
    eBgCeiling = 7,
};

// Where the way from a to b first crosses one of the lines wanted: the line, or nullptr
static const NavLine* FirstCrossed(const NavInput& in, double ax, double ay, double bx, double by, s32 typeA, s32 typeB, double* hitX, double* hitY)
{
    const NavLine* best = nullptr;
    double bestT = 2.0;
    const double dx = bx - ax;
    const double dy = by - ay;
    for (const NavLine& line : in.mLines)
    {
        if (line.mType != typeA && line.mType != typeB)
        {
            continue;
        }
        if (std::min(line.mX1, line.mX2) > std::max(ax, bx) || std::max(line.mX1, line.mX2) < std::min(ax, bx) || std::min(line.mY1, line.mY2) > std::max(ay, by) || std::max(line.mY1, line.mY2) < std::min(ay, by))
        {
            continue;
        }
        const double lx = line.mX2 - line.mX1;
        const double ly = line.mY2 - line.mY1;
        const double det = lx * dy - dx * ly;
        if (std::fabs(det) < 0.004)
        {
            continue;
        }
        // a + t * d = line1 + u * l
        const double t = (lx * (line.mY1 - ay) - ly * (line.mX1 - ax)) / det;
        const double u = (dx * (line.mY1 - ay) - dy * (line.mX1 - ax)) / det;
        if (t < 0.0 || t > 1.0 || u < 0.0 || u > 1.0)
        {
            continue;
        }
        if (t < bestT)
        {
            bestT = t;
            best = &line;
            *hitX = ax + dx * t;
            *hitY = ay + dy * t;
        }
    }
    return best;
}

static ThrowArc::Point Whole(double x, double y)
{
    return {static_cast<s32>(std::floor(x)), static_cast<s32>(std::floor(y))};
}

// AO: Grid.cpp's CamX_VoidSkipper, as AO's Grenade::InTheAir has it (margin 8): a grenade that flies off the side of a
// screen into the gap between screens is put on at the near side of the next one. Thrown from 3687,774 in the Rupture
// Farms return's path 4 it went from 3713 to 4344 and on to 4655 on camera 6's floor of 733 (traced).
static double AoVoidSkipX(double x, double velX)
{
    const s32 margin = 8;
    const s32 v1 = static_cast<s32>(std::floor(x)) - 256;
    const s32 xDiv = v1 / 512;
    const s32 xMod = v1 % 512;
    const s32 xDivEven = xDiv % 2;
    if ((!xDivEven || xMod >= 512 - margin) && (xDivEven || xMod <= margin + 368))
    {
        return x;
    }
    if (velX <= 0.0)
    {
        return (xDiv * 512) + margin + 112;
    }
    return xDivEven ? (xDiv * 512) - margin + 768 : (xDiv * 512) - margin + 1280;
}

// AO: and Grid.cpp's CamY_VoidSkipper (margin 8): one that falls off a ledge out of the bottom of a screen is put on at the top
// of the screen under it (y 848..1072 of rows 1 and 2 is skipped), so it comes down onto a floor a screen below in far fewer
// frames, and far nearer the ledge, than a fall through the gap would. Rupture Farms' path 15: thrown off the ledge of
// 6647,791 at the Slig of 6511,1174, the floor a screen below; without the skip it was still falling there when it went off.
static double AoVoidSkipY(double y, double velY)
{
    const s32 margin = 8;
    const s32 v = static_cast<s32>(std::floor(y)) - 120;
    const s32 idx = v / 240;
    if (idx % 2 == 0)
    {
        return y;
    }
    const s32 block = v % 240;
    if (block >= 240 - margin || block <= margin)
    {
        return y;
    }
    return velY <= 0.0 ? (240 * idx) + margin + 120 : (240 * idx) - margin + 360;
}

struct ThrowMemo final
{
    // x, y, half, left, kind, whether there is a mine, the mine's x and y
    using Key = std::tuple<s32, s32, bool, bool, s32, bool, s32, s32>;
    std::map<Key, ThrowArc::Flight> mFlights;
    // AO's rocks at mines: x, y, half, left, kind, the mines (x, y each)
    using MinesKey = std::tuple<s32, s32, bool, bool, s32, std::vector<s32>>;
    std::map<MinesKey, std::vector<s32>> mRockMines;
    std::map<MinesKey, std::vector<s32>> mRockMinesCounts;
    // AE/AO grenades: x, y, half, left, kind, fuse, skipVoid, the boxes it comes back off (x1, y1, x2, y2 each, in order)
    using GrenadeKey = std::tuple<s32, s32, bool, bool, s32, s32, bool, std::vector<s32>>;
    std::map<GrenadeKey, ThrowArc::Flight> mGrenades;
};

ThrowMemo& NavGraph::Throws() const
{
    if (!mThrows)
    {
        mThrows = std::make_shared<ThrowMemo>();
    }
    return *mThrows;
}

// Grenade.cpp: a pixel a frame faster down each frame with no limit; off a floor it comes down on at half the
// speed both ways, and to rest on it when it is slower than one down; off a wall at half the speed back; through
// a floor it comes up under. At rest it slides on, half as fast each frame. A mine it touches goes off at once
// (Mine::VOnThrowableHit); else it goes off itself at the end of its fuse, and the mines its blast reaches with it.
ThrowArc::Box ThrowArc::BoxOf(s32 orbX, s32 orbY, bool half, const s32* about)
{
    const s32 scale = half ? 2 : 1;
    return {orbX + about[0] / scale, orbY + about[1] / scale, orbX + about[2] / scale, orbY + about[3] / scale};
}

bool ThrowArc::Meets(const Flight& flight, const Box& box, bool half)
{
    const s32 scale = half ? 2 : 1;
    for (const Point& p : flight.mPoints)
    {
        if (!(p.mX + 4 / scale <= box.mX1 || p.mX - 2 / scale >= box.mX2 || p.mY + 3 / scale <= box.mY1 || p.mY - 5 / scale >= box.mY2))
        {
            return true;
        }
    }
    return false;
}

ThrowArc::Flight ThrowArc::FlyGrenade(const NavInput& in, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, const Point* mine, s32 fuse, const std::vector<Box>* off, bool skipVoid)
{
    Flight flight;
    const ThrowStart& start = kThrows[static_cast<s32>(kind)];
    const double scale = half ? 0.5 : 1.0;
    const s32 floorType = half ? eBgFloor : eFloor;
    const s32 wallLeft = half ? eBgWallLeft : eWallLeft;
    const s32 wallRight = half ? eBgWallRight : eWallRight;
    double velX = (left ? -start.mVelX : start.mVelX) * scale;
    double velY = start.mVelY * scale;
    double px = x + (left ? -start.mX : start.mX) * scale;
    double py = y + start.mY * scale;
    double hitX = 0.0;
    double hitY = 0.0;
    if (FirstCrossed(in, x, py, px, py, wallLeft, wallRight, &hitX, &hitY))
    {
        px = hitX;
        velX = -velX;
    }
    flight.mPoints.push_back(Whole(px, py));
    bool resting = false;
    for (s32 frame = 0; frame < fuse; frame++)
    {
        if (resting)
        {
            velX /= 2.0;
            px += velX;
        }
        else
        {
            const double fromX = px;
            const double fromY = py;
            velY += kThrowableGravity;
            px += velX;
            py += velY;
            // (AO: over the gap to the next screen; the floors met are looked for from where it was, as the game does)
            if (skipVoid)
            {
                px = AoVoidSkipX(px, velX);
                // (only on its way into the gap: the game never has one there, but a map made up with its floors in the gap
                // would have it skip off them)
                if (AoVoidSkipY(fromY, velY) == fromY)
                {
                    py = AoVoidSkipY(py, velY);
                }
            }
            const double py0 = py;
            double landY = 0.0;
            // (AE's comes back down off a floor it flies up under, as fast along; AO's goes through it)
            // (going up from a floor it has just come back off, it is not under that floor)
            const NavLine* line = velY > 0.0 ? FirstCrossed(in, fromX, fromY, px, py, floorType, floorType, &hitX, &hitY) : nullptr;
            if (line && velY <= 0.0)
            {
                px = hitX;
                py = hitY + 0.01;
                velY = -velY / 2.0;
                flight.mUnder = true;
            }
            else if (line)
            {
                py = hitY;
                if (velY < 1.0 + 1e-9)
                {
                    resting = true;
                    velY = 0.0;
                }
                else {
                    velY = -velY / 2.0;
                    velX /= 2.0;
                }
            }
            else
            {
                line = FirstCrossed(in, fromX, fromY, px, py, wallLeft, wallRight, &hitX, &hitY);
                if (line && ((line->mType == wallLeft && velX < 0.0) || (line->mType == wallRight && velX > 0.0)))
                {
                    velX = -velX / 2.0;
                    px = hitX;
                    py = hitY;
                }
            }
            // (its own box, read from the game: 2 left to 4 right and from 10 to 2 over where it is; looked for 5
            // lower, Grenade.cpp. Boxes that only touch are taken not to: the orb's box is of one frame of its
            // turning, and in the Barracks' path 1 a grenade lobbed from 387,1240 that by these numbers just
            // touches the orb at 451,1099 went on to the ledge)
            for (std::size_t b = 0; off && b < off->size(); b++)
            {
                const Box& box = (*off)[b];
                if (std::floor(px + 4.0 * scale) <= box.mX1 || std::floor(px - 2.0 * scale) >= box.mX2 || std::floor(py + 3.0 * scale) <= box.mY1 || std::floor(py - 5.0 * scale) >= box.mY2)
                {
                    continue;
                }
                if (fromX < box.mX1 + 12 * scale || fromX > box.mX2 - 12 * scale)
                {
                    px = fromX;
                    velX = -velX / 2.0;
                }
                else
                {
                    py = fromY;
                    velY = -velY / 2.0;
                }
                break;
            }
            if (mine && Touches(Whole(px, py), mine->mX, mine->mY, half, true))
            {
                flight.mPoints.push_back(Whole(px, py));
                flight.mHit = static_cast<s32>(flight.mPoints.size()) - 1;
                flight.mSure = true;
                return flight;
            }
        }
        flight.mPoints.push_back(Whole(px, py));
    }
    if (mine)
    {
        const s32 dx = std::abs(static_cast<s32>(px) - mine->mX) * (half ? 2 : 1);
        const s32 dy = std::abs(static_cast<s32>(py) - mine->mY) * (half ? 2 : 1);
        if (dx <= kGrenadeReach && dy <= 15)
        {
            flight.mHit = static_cast<s32>(flight.mPoints.size()) - 1;
            flight.mSure = resting && dx <= kGrenadeReach - 8;
        }
    }
    return flight;
}

ThrowArc::Flight ThrowArc::Grenade(const NavInput& in, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, s32 fuse, const std::vector<Box>* off, bool skipVoid)
{
    return FlyGrenade(in, x, y, half, left, kind, nullptr, fuse, off, skipVoid);
}

const ThrowArc::Flight& ThrowArc::Grenade(const NavGraph& nav, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, s32 fuse, const std::vector<Box>* off, bool skipVoid)
{
    std::vector<s32> boxes;
    if (off)
    {
        for (const Box& b : *off)
        {
            boxes.push_back(b.mX1);
            boxes.push_back(b.mY1);
            boxes.push_back(b.mX2);
            boxes.push_back(b.mY2);
        }
    }
    std::map<ThrowMemo::GrenadeKey, Flight>& flights = nav.Throws().mGrenades;
    ThrowMemo::GrenadeKey key{x, y, half, left, static_cast<s32>(kind), fuse, skipVoid, std::move(boxes)};
    auto it = flights.find(key);
    if (it == flights.end())
    {
        it = flights.emplace(std::move(key), Grenade(nav.Input(), x, y, half, left, kind, fuse, off, skipVoid)).first;
    }
    return it->second;
}

// The rock's box, five lower, on the mine's (measured: the rock's is 4 or 5 either side of it and 9 or 10 to 2
// to 4 over it, the mine's 4 or 5 left to 5 or 7 right and 9 to 4 over its floor)
bool ThrowArc::Touches(const Point& rock, s32 mineX, s32 mineY, bool half, bool sure)
{
    const s32 dx = rock.mX - mineX;
    const s32 dy = rock.mY - mineY;
    if (half)
    {
        // (not measured: half of the full scale boxes)
        return sure ? (dx >= -3 && dx <= 4 && dy >= -5 && dy <= -1) : (dx >= -5 && dx <= 6 && dy >= -6 && dy <= 0);
    }
    return sure ? (dx >= -7 && dx <= 9 && dy >= -11 && dy <= -1) : (dx >= -9 && dx <= 12 && dy >= -12 && dy <= 0);
}

} // namespace Bot
