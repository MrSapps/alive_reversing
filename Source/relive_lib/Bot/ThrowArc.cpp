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

ThrowArc::Flight ThrowArc::Throw(const NavInput& in, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, const Point* mine)
{
    // A frame on which the rock is sure to set the mine off, whatever came of the frames it only may have
    if (!in.mIsAe)
    {
        return FlyGrenade(in, x, y, half, left, kind, mine);
    }
    Flight flight = Fly(in, x, y, half, left, kind, mine, true);
    if (mine && flight.mHit < 0)
    {
        flight = Fly(in, x, y, half, left, kind, mine, false);
    }
    return flight;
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

std::vector<s32> ThrowArc::RockMines(const NavInput& in, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, const std::vector<Point>& mines, s32 phase)
{
    std::vector<s32> met;
    const ThrowStart& start = kThrows[static_cast<s32>(kind)];
    const double scale = half ? 0.5 : 1.0;
    const s32 floorType = half ? eBgFloor : eFloor;
    const s32 wallLeft = half ? eBgWallLeft : eWallLeft;
    const s32 wallRight = half ? eBgWallRight : eWallRight;
    double vx = (left ? -start.mVelX : start.mVelX) * scale;
    double vy = start.mVelY * scale;
    double px = x + (left ? -start.mX : start.mX) * scale;
    double py = y + start.mY * scale;
    double hitX = 0.0;
    double hitY = 0.0;
    if (FirstCrossed(in, x, py, px, py, wallLeft, wallRight, &hitX, &hitY))
    {
        px = hitX;
        vx = -vx;
    }
    std::vector<bool> gone(mines.size(), false);
    for (s32 f = 0; f < 150 && vy <= 30.0; f++)
    {
        const double fx = px;
        const double fy = py;
        vy += 1.0;
        px += vx;
        py += vy;
        // (a floor met on the way, or one it starts on: not one it only comes to at the end of the frame, measured)
        const NavLine* line = vy > 0.0 ? FirstCrossed(in, fx, fy, px, py, floorType, floorType, &hitX, &hitY) : nullptr;
        if (line && !(std::fabs(hitY - py) < 1e-6 && std::fabs(hitY - fy) > 1e-6))
        {
            if (vy < 5.0)
            {
                // (on down through it, and nothing more to meet)
                break;
            }
            py = hitY;
            vy = -vy / 2.0;
            vx = vx / 2.0;
        }
        line = FirstCrossed(in, fx, fy, px, py, wallLeft, wallRight, &hitX, &hitY);
        if (line && ((line->mType == wallLeft && vx < 0.0) || (line->mType == wallRight && vx > 0.0)))
        {
            vx = -vx / 2.0;
            px = hitX;
            py = hitY;
        }
        // (its box, read from the game: 8 to its left and 7 to its right (the other way round thrown left), 9 to 3 over
        // it, looked for 5 lower (BaseThrowable's platform look). A mine's: 4 left to 5 right and 5 left to 7 right in
        // turn, 8 to 3 over it. The Stock Yards' way back, path 3, traced frame by frame: from 4361,697 the rock came back
        // off 4635, 4612 and 4589 and set off all three; from 4386 only 4612.)
        const s32 ix = static_cast<s32>(std::floor(px));
        const s32 iy = static_cast<s32>(std::floor(py));
        const s32 rx1 = ix - static_cast<s32>((left ? 7 : 8) * scale);
        const s32 rx2 = ix + static_cast<s32>((left ? 8 : 7) * scale);
        const s32 ry1 = iy - static_cast<s32>(9 * scale) + 5;
        const s32 ry2 = iy - static_cast<s32>(3 * scale) + 5;
        const bool wide = ((f + phase) / 4) % 2 == 1;
        for (std::size_t m = 0; m < mines.size(); m++)
        {
            if (gone[m])
            {
                continue;
            }
            const s32 bx1 = mines[m].mX - static_cast<s32>((wide ? 5 : 4) * scale);
            const s32 bx2 = mines[m].mX + static_cast<s32>((wide ? 7 : 5) * scale);
            const s32 by1 = mines[m].mY - static_cast<s32>(8 * scale);
            const s32 by2 = mines[m].mY - static_cast<s32>(3 * scale);
            if (rx1 > bx2 || rx2 < bx1 || ry1 > by2 || ry2 < by1)
            {
                continue;
            }
            if (fx < bx1 || fx > bx2)
            {
                px -= vx;
                vx = -vx / 2.0;
            }
            else
            {
                py -= vy;
                vy = -vy / 2.0;
            }
            gone[m] = true;
            met.push_back(static_cast<s32>(m));
            break;
        }
    }
    return met;
}

std::vector<s32> ThrowArc::RockMinesSure(const NavGraph& nav, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, const std::vector<Point>& mines)
{
    std::vector<s32> at;
    for (const Point& m : mines)
    {
        at.push_back(m.mX);
        at.push_back(m.mY);
    }
    std::map<ThrowMemo::MinesKey, std::vector<s32>>& memo = nav.Throws().mRockMines;
    const ThrowMemo::MinesKey key{x, y, half, left, static_cast<s32>(kind), at};
    auto it = memo.find(key);
    if (it != memo.end())
    {
        return it->second;
    }
    std::vector<s32> sure;
    for (s32 phase = 0; phase < 8; phase++)
    {
        std::vector<s32> met = RockMines(nav.Input(), x, y, half, left, kind, mines, phase);
        std::sort(met.begin(), met.end());
        if (phase == 0)
        {
            sure = met;
            continue;
        }
        std::vector<s32> both;
        std::set_intersection(sure.begin(), sure.end(), met.begin(), met.end(), std::back_inserter(both));
        sure = both;
    }
    memo.emplace(key, sure);
    return sure;
}

std::vector<s32> ThrowArc::RockMinesCounts(const NavGraph& nav, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, const std::vector<Point>& mines)
{
    std::vector<s32> at;
    for (const Point& m : mines)
    {
        at.push_back(m.mX);
        at.push_back(m.mY);
    }
    std::map<ThrowMemo::MinesKey, std::vector<s32>>& memo = nav.Throws().mRockMinesCounts;
    const ThrowMemo::MinesKey key{x, y, half, left, static_cast<s32>(kind), at};
    auto it = memo.find(key);
    if (it != memo.end())
    {
        return it->second;
    }
    std::vector<Point> reversed(mines.rbegin(), mines.rend());
    std::vector<s32> count(mines.size(), 0);
    for (s32 phase = 0; phase < 8; phase++)
    {
        for (const s32 m : RockMines(nav.Input(), x, y, half, left, kind, mines, phase))
        {
            count[static_cast<std::size_t>(m)]++;
        }
        for (const s32 m : RockMines(nav.Input(), x, y, half, left, kind, reversed, phase))
        {
            count[mines.size() - 1 - static_cast<std::size_t>(m)]++;
        }
    }
    memo.emplace(key, count);
    return count;
}

ThrowMemo& NavGraph::Throws() const
{
    if (!mThrows)
    {
        mThrows = std::make_shared<ThrowMemo>();
    }
    return *mThrows;
}

void NavGraph::DropGrenades() const
{
    if (mThrows)
    {
        mThrows->mGrenades.clear();
    }
}

ThrowArc::Flight ThrowArc::Throw(const NavGraph& nav, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, const Point* mine)
{
    std::map<ThrowMemo::Key, Flight>& flights = nav.Throws().mFlights;
    const ThrowMemo::Key key{x, y, half, left, static_cast<s32>(kind), mine != nullptr, mine ? mine->mX : 0, mine ? mine->mY : 0};
    auto it = flights.find(key);
    if (it == flights.end())
    {
        it = flights.emplace(key, Throw(nav.Input(), x, y, half, left, kind, mine)).first;
    }
    return it->second;
}

ThrowArc::Flight ThrowArc::Fly(const NavInput& in, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, const Point* mine, bool sure)
{
    Flight flight;
    const ThrowStart& start = kThrows[static_cast<s32>(kind)];
    const double scale = half ? 0.5 : 1.0;
    const double pull = in.mIsAe ? kPullAe : kPullAo;
    const s32 floorType = half ? eBgFloor : eFloor;
    const s32 ceilingType = half ? eBgCeiling : eCeiling;
    const s32 wallLeft = half ? eBgWallLeft : eWallLeft;
    const s32 wallRight = half ? eBgWallRight : eWallRight;
    // The screen it is thrown on: off it a rock goes through floors
    const s32 camX = (x / in.mCamW) * in.mCamW;
    const s32 camY = ((y - 1) / in.mCamH) * in.mCamH;

    double velX = (left ? -start.mVelX : start.mVelX) * scale;
    double velY = start.mVelY * scale;
    double px = x + (left ? -start.mX : start.mX) * scale;
    double py = y + start.mY * scale;
    double hitX = 0.0;
    double hitY = 0.0;
    // A wall between hand and rock: it starts at the wall and goes the other way
    if (FirstCrossed(in, x, py, px, py, wallLeft, wallRight, &hitX, &hitY))
    {
        px = hitX;
        velX = -velX;
    }
    flight.mPoints.push_back(Whole(px, py));

    // Through a floor it was too slow to bounce off: from then on it only falls, through everything, and can
    // still come down on a mine on a floor below
    s32 falling = 0;
    for (s32 frame = 0; frame < 120 && velY <= 30.0 && falling < 40 && py < camY + 260; frame++)
    {
        const double fromX = px;
        const double fromY = py;
        velY += pull;
        px += velX;
        py += velY;
        if (falling > 0)
        {
            falling++;
        }
        else
        {
            bool through = false;
            // (the game takes the first floor or ceiling crossed, then asks which it is)
            const NavLine* line = FirstCrossed(in, fromX, fromY, px, py, floorType, ceilingType, &hitX, &hitY);
            if (line && line->mType == floorType && velY > 0.0)
            {
                const bool onScreen = px >= camX && px <= camX + 368 && py >= camY && py <= camY + 240;
                if (!onScreen)
                {
                    through = true;
                }
                else if (velY < 5.0)
                {
                    falling = 1;
                    through = true;
                }
                else
                {
                    py = hitY;
                    velX /= 2.0;
                    velY = -velY / 2.0;
                }
            }
            else if (line && line->mType == ceilingType && velY < 0.0)
            {
                py = hitY;
                velY = -velY / 2.0;
            }
            if (!through)
            {
                line = FirstCrossed(in, fromX, fromY, px, py, wallLeft, wallRight, &hitX, &hitY);
                if (line && ((line->mType == wallLeft && velX < 0.0) || (line->mType == wallRight && velX > 0.0)))
                {
                    velX = -velX / 2.0;
                    px = hitX;
                    py = hitY;
                }
            }
        }
        // The mine: it goes off, and the rock comes back off it at half the speed (off its side if the rock
        // came from beside it, else off its top)
        // (one falling through the floors no longer looks for what it touches: the mine has to see it)
        if (mine && flight.mHit < 0 && (falling > 0 ? Sees(Whole(px, py), mine->mX, mine->mY, half, sure) : SetsOff(Whole(px, py), mine->mX, mine->mY, half, sure)))
        {
            flight.mHit = static_cast<s32>(flight.mPoints.size());
            flight.mSure = sure;
            if (falling == 0 && Touches(Whole(px, py), mine->mX, mine->mY, half, sure))
            {
                const double halfWidth = half ? 2.5 : 5.0;
                if (fromX < mine->mX - halfWidth || fromX > mine->mX + halfWidth)
                {
                    px -= velX;
                    velX = -velX / 2.0;
                }
                else
                {
                    py -= velY;
                    velY = -velY / 2.0;
                }
            }
        }
        flight.mPoints.push_back(Whole(px, py));
    }
    return flight;
}

// Whether the game puts a thing that comes down from fromY to toY in a frame onto a level floor to the last bit, or
// a little over it. Collisions::Raycast works in 256ths: how far along its way the floor is met is the 256ths of
// that way to the floor (times the floor's length) over the whole pixels of the 256ths of the frame's way down
// (times that length), cut off; and where it is put is that far along, cut off again. Only a way that divides
// evenly ends on the floor.
bool ThrowArc::LandsOn(const NavLine& floor, double fromY, double toY, double* at)
{
    if (at)
    {
        *at = floor.mY1;
    }
    const s64 length = static_cast<s64>(floor.mX2) - floor.mX1;
    if (floor.mY1 != floor.mY2 || length <= 0)
    {
        return false;
    }
    const s64 y1 = static_cast<s64>(fromY * 65536.0) / 256;
    const s64 y2 = static_cast<s64>(toY * 65536.0) / 256;
    const s64 down = y2 - y1;
    const s64 to = static_cast<s64>(floor.mY1) * 256 - y1;
    const s64 det = length * down / 256;
    if (down <= 0 || det == 0)
    {
        return false;
    }
    const s64 along = length * to / det;
    if (at)
    {
        *at = static_cast<double>(y1 + down * along / 256) / 256.0;
    }
    return y1 + down * along / 256 == static_cast<s64>(floor.mY1) * 256;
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
            if (!in.mIsAe && skipVoid)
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
            const NavLine* line = velY > 0.0 ? FirstCrossed(in, fromX, fromY, px, py, floorType, floorType, &hitX, &hitY) : in.mIsAe ? FirstCrossed(in, fromX, fromY - 0.01, px, py, floorType, floorType, &hitX, &hitY) : nullptr;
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
                else if (in.mIsAe && LandsOn(*line, fromY, py0, &landY))
                {
                    // AE's that is put on the floor to the last bit does not come up off it again. It is sent
                    // up at half the speed; the next frame's way up starts on that floor, which the game takes
                    // for one it has come up under and sends it down again, onto the floor at once: there and
                    // back at half the speed each time until it is slower than one down, at the place it landed
                    // (twice halved along by then). Traced in the Barracks' path 7: thrown from 662,100 it met
                    // the floor at 968,200, was there for five frames and slid to 970; thrown far from 687,100
                    // it met the ledge at 1004,100 a little over it and bounced on past 1119.
                    px = hitX;
                    velX /= 4.0;
                    velY = 0.0;
                    resting = true;
                }
                else
                {
                    // (AE's: a little over the floor, where the game put it)
                    if (in.mIsAe)
                    {
                        py = landY;
                    }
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

bool ThrowArc::SetsOff(const Point& rock, s32 mineX, s32 mineY, bool half, bool sure)
{
    return Touches(rock, mineX, mineY, half, sure) || Sees(rock, mineX, mineY, half, sure);
}

// The mine looks for itself as well: something within its sides and not far over or under its floor
bool ThrowArc::Sees(const Point& rock, s32 mineX, s32 mineY, bool half, bool sure)
{
    const s32 dx = rock.mX - mineX;
    const s32 dy = rock.mY - mineY;
    if (half)
    {
        return sure ? (dx >= -1 && dx <= 2 && dy >= -2 && dy <= 2) : (dx >= -2 && dx <= 3 && dy >= -4 && dy <= 3);
    }
    return sure ? (dx >= -3 && dx <= 4 && dy >= -5 && dy <= 5) : (dx >= -4 && dx <= 6 && dy >= -7 && dy <= 6);
}

s32 ThrowArc::HitFrame(const Flight& flight, s32 mineX, s32 mineY, bool half, bool sure)
{
    for (std::size_t i = 0; i < flight.mPoints.size(); i++)
    {
        if (SetsOff(flight.mPoints[i], mineX, mineY, half, sure))
        {
            return static_cast<s32>(i);
        }
    }
    return -1;
}

} // namespace Bot
