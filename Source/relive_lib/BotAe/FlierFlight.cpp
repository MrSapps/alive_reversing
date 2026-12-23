#include "FlierFlight.hpp"
#include "GameView.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace BotAe {

// The whole pixels a frame of a speed, as the game takes them: the root of the whole part of its square
static s32 WholeSpeed(s32 velX, s32 velY)
{
    const s64 square = (static_cast<s64>(velX) * velX + static_cast<s64>(velY) * velY) / 10000;
    s32 root = 0;
    while (static_cast<s64>(root + 1) * (root + 1) <= square)
    {
        root++;
    }
    return root;
}

void FlierFlight::Step(s32& velX, s32& velY, u32 held)
{
    // (up before down and left before right, as the game asks for them; a diagonal only with up or down)
    const s32 diagonal = kSpeedUp * 707 / 1000;
    s32 addX = 0;
    s32 addY = 0;
    const bool left = (held & Btn::eLeft) != 0;
    const bool right = (held & Btn::eRight) != 0;
    if ((held & (Btn::eUp | Btn::eDown)) != 0)
    {
        const s32 sign = (held & Btn::eUp) != 0 ? -1 : 1;
        addY = sign * (left || right ? diagonal : kSpeedUp);
        addX = left ? -diagonal : right ? diagonal : 0;
    }
    else
    {
        addX = left ? -kSpeedUp : right ? kSpeedUp : 0;
    }
    const s32 whole = WholeSpeed(velX, velY);
    if (whole >= 1)
    {
        velX += addX - velX * kSlowDown / (100 * whole);
        velY += addY - velY * kSlowDown / (100 * whole);
    }
    else if (addX != 0 || addY != 0)
    {
        velX += addX;
        velY += addY;
    }
    else
    {
        velX = 0;
        velY = 0;
    }
    const s32 after = WholeSpeed(velX, velY);
    if (after * 100 > kTopSpeed)
    {
        velX = velX * kTopSpeed / (after * 100);
        velY = velY * kTopSpeed / (after * 100);
    }
}

void FlierFlight::Rest(s32 velX, s32 velY, s32& dx, s32& dy)
{
    dx = 0;
    dy = 0;
    for (s32 guard = 0; guard < 200 && (velX != 0 || velY != 0); guard++)
    {
        Step(velX, velY, 0);
        dx += velX;
        dy += velY;
    }
}

u32 FlierFlight::Steer(s32 x, s32 y, s32 velX, s32 velY, s32 tx, s32 ty)
{
    static const u32 kHeld[] = {
        0,
        Btn::eLeft,
        Btn::eRight,
        Btn::eUp,
        Btn::eDown,
        Btn::eUp | Btn::eLeft,
        Btn::eUp | Btn::eRight,
        Btn::eDown | Btn::eLeft,
        Btn::eDown | Btn::eRight,
    };
    // (within two pixels of it and slower than a pixel a frame: let go, it stops dead there. Nearer is not worth
    // having: in the game every press for the last fraction of a pixel overshot and it never came to rest)
    if (WholeSpeed(velX, velY) == 0 && std::abs(tx * 100 - x) <= kNear && std::abs(ty * 100 - y) <= kNear)
    {
        return 0;
    }
    u32 best = 0;
    s64 bestFar = -1;
    for (const u32 held : kHeld)
    {
        s32 vx = velX;
        s32 vy = velY;
        Step(vx, vy, held);
        s32 dx = 0;
        s32 dy = 0;
        Rest(vx, vy, dx, dy);
        const s64 ex = static_cast<s64>(tx) * 100 - (x + vx + dx);
        const s64 ey = static_cast<s64>(ty) * 100 - (y + vy + dy);
        const s64 far = ex * ex + ey * ey;
        if (bestFar < 0 || far < bestFar)
        {
            bestFar = far;
            best = held;
        }
    }
    return best;
}

s32 FlierFlight::GrenadeFrames(s32 drop)
{
    // (on its way down: it is over a floor that is over the Slig's point on its way up too)
    s32 frames = 0;
    s32 y = -kGrenadeUp;
    s32 velY = -6;
    while ((y < drop || velY <= 0) && frames < 400)
    {
        velY++;
        y += velY;
        frames++;
    }
    return frames;
}

void FlierFlight::GrenadeAt(s32 x, s32 y, bool left, s32 frames, s32& gx, s32& gy)
{
    GrenadeAt(x, y, left, frames, kGrenadeSpeed, gx, gy);
}

bool FlierFlight::GrenadeComesDownBy(s32 x, s32 y, bool left, s32 frames, s32 tx, s32 ty, s32 tolX, s32 tolY)
{
    s32 gx = 0;
    s32 gy = 0;
    GrenadeAt(x, y, left, frames, gx, gy);
    return std::abs(gx - tx) <= tolX && std::abs(gy - ty) <= tolY;
}

bool FlierFlight::PastMisses(const std::vector<std::array<s32, 2>>& missed, s32 x, s32 y)
{
    // (a throw that came back off what is short of the bomb is thrown again from lower, which the arc clears, and from no further left:
    // pressed left near the bomb the flier turns, so the way there is by right and down. Played in the Barracks' path 14, 1571,414
    // missed, 1576,419 got it.)
    for (const std::array<s32, 2>& m : missed)
    {
        if (y <= m[1] || x < m[0])
        {
            return false;
        }
    }
    return true;
}

bool FlierFlight::NearMissed(const std::vector<std::array<s32, 2>>& missed, s32 x, s32 y)
{
    for (const std::array<s32, 2>& m : missed)
    {
        if (std::abs(m[0] - x) <= kMissedNear && std::abs(m[1] - y) <= kMissedNear)
        {
            return true;
        }
    }
    return false;
}

void FlierFlight::ParkedBombSpot(s32 baseX, s32 baseY, s32 bombX, s32 bombY, const std::vector<std::array<s32, 2>>& missed, s32 tries, const std::function<bool(s32, s32)>& arcClear, s32& x, s32& y)
{
    s32 bestCost = -1;
    x = baseX + 3 * tries;
    y = baseY + 5 * tries;
    for (s32 dy = 0; dy <= 18; dy += 3)
    {
        for (s32 dx = -12; dx <= 12; dx += 3)
        {
            const s32 cx = baseX + dx;
            const s32 cy = baseY + dy;
            const s32 cost = std::abs(dx) + dy;
            if ((bestCost >= 0 && cost >= bestCost) || NearMissed(missed, cx, cy) || !PastMisses(missed, cx, cy) || !GrenadeComesDownBy(cx, cy, false, 18, bombX, bombY, 20, missed.empty() ? 20 : 30) || !arcClear(cx, cy))
            {
                continue;
            }
            bestCost = cost;
            x = cx;
            y = cy;
        }
    }
}

bool FlierFlight::OrbThrowPlace(s32 orbX, s32 orbY, s32 firstSide, const std::function<bool(s32, s32)>& reachable, s32& x, s32& y, bool& left)
{
    static constexpr s32 kDx[] = {60, 70, 80, 90, 100, 50, 40};
    static constexpr s32 kDy[] = {-40, -50, -30, -60, -20};
    for (s32 dx : kDx)
    {
        for (s32 side : {firstSide, -firstSide})
        {
            for (s32 dy : kDy)
            {
                const s32 tx = orbX + side * dx;
                const s32 ty = orbY + dy;
                // (a place right of the orb throws left, at it)
                if (GrenadeMeets(tx, ty, side > 0, 25, orbX, orbY, 8) && reachable(tx, ty))
                {
                    x = tx;
                    y = ty;
                    left = side > 0;
                    return true;
                }
            }
        }
    }
    return false;
}

bool FlierFlight::FoeThrowPlace(s32 foeX, s32 foeY, bool foeFacesLeft, s32 side, s32 minDx, const std::function<bool(s32, s32)>& reachable, s32& x, s32& y, const std::function<bool(s32, s32)>& safe)
{
    // (in front of it: in its line of fire, and its blast reaches no nearer than 100. Only from above its line, where the
    // grenade drops onto it: Brewery's Zulag 2, thrown from 81 in front at its height it was gone 5 frames on)
    const bool inFront = (side < 0) == foeFacesLeft;
    for (s32 dx = std::max(minDx, inFront ? 100 : 80); dx <= 180; dx += 10)
    {
        for (s32 dy = inFront ? -40 : 0; dy >= -70; dy -= 10)
        {
            const s32 cx = foeX + side * dx;
            const s32 cy = foeY + dy;
            for (s32 t = 3; t <= 18; t++)
            {
                s32 gx = 0;
                s32 gy = 0;
                // (a place right of it throws left, at it)
                GrenadeAt(cx, cy, side > 0, t, gx, gy);
                if (std::abs(gx - foeX) <= 12 && gy >= foeY - 18 && gy <= foeY + 4 && reachable(cx, cy) && (!safe || safe(cx, cy)))
                {
                    x = cx;
                    y = cy;
                    return true;
                }
            }
        }
    }
    return false;
}

bool FlierFlight::FoeStandOff(const std::vector<NavLine>& trackLines, s32 x, s32 y, std::vector<std::pair<s32, s32>>* places)
{
    static constexpr s32 kMargin = 10;
    const s32 drawn = y + kBody;
    bool any = false;
    for (const NavLine& l : trackLines)
    {
        const s32 dx = std::abs(l.mX2 - l.mX1);
        const s32 dy = std::abs(l.mY2 - l.mY1);
        const s32 top = std::min(l.mY1, l.mY2);
        const s32 bottom = std::max(l.mY1, l.mY2);
        const bool steep = dx == 0 || dy / dx >= 4;
        if (steep)
        {
            // (40 over him, and he no more than 120 to either side of the line's first x)
            const s32 sy = drawn - 40;
            if (std::abs(x - l.mX1) <= 120 + kMargin && sy >= top - kMargin && sy <= bottom + kMargin)
            {
                const s32 sx = dy == 0 ? l.mX1 : l.mX1 + (sy - l.mY1) * (l.mX2 - l.mX1) / (l.mY2 - l.mY1);
                any = true;
                if (places)
                {
                    places->push_back({sx, sy});
                }
            }
        }
        else if (drawn >= top - kMargin && drawn <= bottom + 150 + kMargin)
        {
            const s32 left = std::min(l.mX1, l.mX2);
            const s32 right = std::max(l.mX1, l.mX2);
            for (const s32 side : {-80, 80})
            {
                const s32 sx = x + side;
                if (sx >= left && sx <= right)
                {
                    const s32 sy = l.mY1 + (sx - l.mX1) * (l.mY2 - l.mY1) / (l.mX2 - l.mX1);
                    any = true;
                    if (places)
                    {
                        places->push_back({sx, sy});
                    }
                }
            }
        }
    }
    return any;
}

bool FlierFlight::FoeCanHit(const std::vector<NavLine>& trackLines, s32 x, s32 y)
{
    std::vector<std::pair<s32, s32>> places;
    if (!FoeStandOff(trackLines, x, y, &places))
    {
        return false;
    }
    for (const auto& p : places)
    {
        // (its drawn y is its point + 20; it faces him)
        if (InFoeFire(p.first, p.second + kBody, p.first > x, x, y))
        {
            return true;
        }
    }
    return false;
}

static constexpr s32 kFoeSpeeds[] = {500, 570, 640};

bool FlierFlight::FoeClearPlace(const std::vector<NavLine>& trackLines, s32 bx, s32 by, s32 foeX, const std::function<bool(s32, s32)>& reachable, s32& x, s32& y, const std::function<bool(s32, s32)>& lost)
{
    // (clear by 20 on towards it: the foe's own stand-off moves as it does)
    const s32 away = foeX > bx ? -1 : 1;
    const auto clear = [&](s32 cx, s32 cy)
    {
        return !FoeCanHit(trackLines, cx, cy) && !FoeCanHit(trackLines, cx - away * 20, cy) && (!lost || !lost(cx, cy));
    };
    for (s32 dx = 0; dx <= 400; dx += 5)
    {
        for (const s32 dy : {0, -20, 20, -40, 40})
        {
            const s32 cx = bx + away * dx;
            const s32 cy = by + dy;
            if (clear(cx, cy) && ((dx == 0 && dy == 0) || reachable(cx, cy)))
            {
                x = cx;
                y = cy;
                return true;
            }
        }
    }
    return false;
}

bool FlierFlight::FoeOverPlace(const std::vector<NavLine>& trackLines, const std::function<bool(s32, s32)>& reachable, s32& x, s32& y, s32& sx, s32& sy, const std::function<bool(s32, s32)>& lost)
{
    if (trackLines.empty())
    {
        return false;
    }
    s32 minX = trackLines[0].mX1;
    s32 maxX = trackLines[0].mX1;
    s32 minY = trackLines[0].mY1;
    s32 maxY = trackLines[0].mY1;
    for (const NavLine& l : trackLines)
    {
        minX = std::min({minX, l.mX1, l.mX2});
        maxX = std::max({maxX, l.mX1, l.mX2});
        minY = std::min({minY, l.mY1, l.mY2});
        maxY = std::max({maxY, l.mY1, l.mY2});
    }
    for (s32 cx = minX - 200; cx <= maxX + 200; cx += 4)
    {
        for (s32 cy = minY - 40; cy <= maxY + 40; cy += 4)
        {
            std::vector<std::pair<s32, s32>> places;
            if (!FoeStandOff(trackLines, cx, cy, &places) || FoeCanHit(trackLines, cx, cy) || (lost && lost(cx, cy)))
            {
                continue;
            }
            for (const auto& s : places)
            {
                // (40..55 under him: its grenades, lobbed from there, go under him)
                if (s.second - cy < 40 || s.second - cy > 55)
                {
                    continue;
                }
                bool meets = true;
                for (const s32 speed : kFoeSpeeds)
                {
                    s32 frames = 0;
                    s32 burstOff = 0;
                    meets = meets && GrenadeMeetsBox(cx, cy, s.first < cx, speed, s.first, s.second + kBody, frames, burstOff) && burstOff >= kBurstLeast;
                }
                if (meets && reachable(cx, cy))
                {
                    x = cx;
                    y = cy;
                    sx = s.first;
                    sy = s.second;
                    return true;
                }
            }
        }
    }
    return false;
}

std::vector<NavLine> FlierFlight::FoeTrack(const std::vector<NavLine>& lines, s32 foeX, s32 foeY)
{
    std::vector<NavLine> track;
    s64 bestFar = -1;
    s32 start = -1;
    for (size_t i = 0; i < lines.size(); i++)
    {
        const NavLine& l = lines[i];
        if (l.mType != 8)
        {
            continue;
        }
        // (the distance to the segment, squared)
        const s64 ex = static_cast<s64>(l.mX2) - l.mX1;
        const s64 ey = static_cast<s64>(l.mY2) - l.mY1;
        const s64 len = ex * ex + ey * ey;
        s64 t = len == 0 ? 0 : ((static_cast<s64>(foeX) - l.mX1) * ex + (static_cast<s64>(foeY - kBody) - l.mY1) * ey) * 1000 / len;
        t = std::max<s64>(0, std::min<s64>(1000, t));
        const s64 px = l.mX1 + ex * t / 1000 - foeX;
        const s64 py = l.mY1 + ey * t / 1000 - (foeY - kBody);
        const s64 far = px * px + py * py;
        if (bestFar < 0 || far < bestFar)
        {
            bestFar = far;
            start = static_cast<s32>(i);
        }
    }
    if (start < 0)
    {
        return track;
    }
    std::vector<bool> taken(lines.size(), false);
    // (on by mNext, then the ones before)
    for (s32 at = start; at >= 0 && at < static_cast<s32>(lines.size()) && !taken[at]; at = lines[at].mNext)
    {
        taken[at] = true;
        track.push_back(lines[at]);
    }
    for (bool grew = true; grew;)
    {
        grew = false;
        for (size_t i = 0; i < lines.size(); i++)
        {
            if (!taken[i] && lines[i].mType == 8 && lines[i].mNext >= 0 && lines[i].mNext < static_cast<s32>(lines.size()) && taken[lines[i].mNext])
            {
                taken[i] = true;
                track.push_back(lines[i]);
                grew = true;
            }
        }
    }
    return track;
}

bool FlierFlight::InFoeFire(s32 foeX, s32 foeY, bool foeFacesLeft, s32 x, s32 y)
{
    for (const s32 speed : kFoeSpeeds)
    {
        for (s32 t = 1; t <= 45; t++)
        {
            s32 gx = 0;
            s32 gy = 0;
            GrenadeAt(foeX, foeY - kBody, foeFacesLeft, t, speed, gx, gy);
            if (std::abs(gx - x) <= kBoxSide && gy >= y - kBoxOver && gy <= y + kBoxUnder)
            {
                return true;
            }
        }
    }
    return false;
}

s32 FlierFlight::FoeRestX(s32 foeX, s32 velX256)
{
    // (in hundredths of a pixel a frame, less 0.4 a frame, moving on what is left)
    s32 v = std::abs(velX256) * 100 / 256;
    s32 along = 0;
    while (v > 40)
    {
        v -= 40;
        along += v;
    }
    return foeX + (velX256 < 0 ? -1 : 1) * (along / 100);
}

bool FlierFlight::GrenadeMeetsBox(s32 x, s32 y, bool left, s32 speed100, s32 foeX, s32 foeY, s32& frames, s32& burstOff)
{
    const s32 point = foeY - kBody;
    for (s32 t = 1; t <= 45; t++)
    {
        s32 gx = 0;
        s32 gy = 0;
        GrenadeAt(x, y, left, t, speed100, gx, gy);
        if (std::abs(gx - foeX) <= kBoxSide && gy >= point - kBoxOver && gy <= point + kBoxUnder)
        {
            frames = t;
            burstOff = std::abs(gx - x);
            return true;
        }
    }
    return false;
}

bool FlierFlight::FoeAmbushPlace(s32 restX, s32 restY, bool foeFacesLeft, const std::function<bool(s32, s32)>& reachable, s32& x, s32& y, const std::function<bool(s32, s32)>& safe)
{
    const s32 point = restY - kBody;
    // (in front of it: it faces left, he is on its left and throws right)
    const s32 side = foeFacesLeft ? -1 : 1;
    const auto holds = [&](s32 cx, s32 cy)
    {
        for (const s32 speed : kFoeSpeeds)
        {
            s32 frames = 0;
            s32 burstOff = 0;
            if (!GrenadeMeetsBox(cx, cy, side > 0, speed, restX, restY, frames, burstOff) || burstOff < kBurstLeast)
            {
                return false;
            }
        }
        return true;
    };
    // (over its point first and out of its fire, the highest first: late there, its grenade goes under him and his still meets
    // it; then in its fire, then its level)
    for (s32 pass = 0; pass < 3; pass++)
    {
        const bool level = pass == 2;
        for (s32 dx = level ? 85 : 92; dx <= 100; dx++)
        {
            for (s32 dy = level ? 0 : (pass == 0 ? 20 : 10); level ? dy <= 0 : (pass == 0 ? dy >= 10 : dy <= 20); dy += (pass == 0 ? -2 : 2))
            {
                const s32 cx = restX + side * dx;
                const s32 cy = point - dy;
                if (pass == 0 && InFoeFire(restX, restY, foeFacesLeft, cx, cy))
                {
                    continue;
                }
                if (holds(cx, cy) && (!safe || safe(cx, cy)) && reachable(cx, cy))
                {
                    x = cx;
                    y = cy;
                    return true;
                }
            }
        }
    }
    return false;
}

bool FlierFlight::GrenadeMeets(s32 x, s32 y, bool left, s32 maxFrames, s32 tx, s32 ty, s32 tol)
{
    for (s32 t = 1; t <= maxFrames; t++)
    {
        s32 gx = 0;
        s32 gy = 0;
        GrenadeAt(x, y, left, t, gx, gy);
        if (std::abs(gx - tx) <= tol && std::abs(gy - ty) <= tol)
        {
            return true;
        }
    }
    return false;
}

void FlierFlight::GrenadeAt(s32 x, s32 y, bool left, s32 frames, s32 speed100, s32& gx, s32& gy)
{
    gx = x + (left ? -1 : 1) * frames * speed100 / 100;
    gy = y - kGrenadeUp;
    s32 velY = -6;
    for (s32 i = 0; i < frames; i++)
    {
        velY++;
        gy += velY;
    }
}

s32 FlierFlight::GrenadeReach(s32 drop)
{
    return GrenadeFrames(drop) * kGrenadeSpeed / 100;
}

FlierFlight::Shot FlierFlight::LeverPull(s32 leverX, s32 floorY, bool fromRight)
{
    Shot pull;
    pull.mX = leverX + (fromRight ? kLeverAlong : -kLeverAlong);
    pull.mY = floorY - kLeverOver;
    pull.mFaceLeft = fromRight;
    pull.mLandX = leverX;
    pull.mWaitX = pull.mX;
    pull.mWaitY = pull.mY;
    return pull;
}

std::vector<FlierFlight::Shot> FlierFlight::Shots(s32 sligX, s32 floorY, s32 floorX1, s32 floorX2)
{
    std::vector<Shot> shots;
    // From under an end of its floor: thrown kUnder under the floor the grenade is over it from the fourth frame
    // to the frame it comes down on it
    const s32 frames = GrenadeFrames(-kUnder);
    const s32 reach = frames * kGrenadeSpeed / 100;
    if (floorX2 - sligX <= kNearEnd && floorX2 - reach + kOut >= floorX1)
    {
        shots.push_back({floorX2 + kOut, floorY + kUnder, true, floorX2 + kOut - reach, frames, floorX2 + kOut, floorY + kWaitUnder, kOut - kOutLeast});
    }
    if (sligX - floorX1 <= kNearEnd && floorX1 + reach - kOut <= floorX2)
    {
        shots.push_back({floorX1 - kOut, floorY + kUnder, false, floorX1 - kOut + reach, frames, floorX1 - kOut, floorY + kWaitUnder, kOut - kOutLeast});
    }
    static const s32 kOvers[] = {kOver, kOver + 20, kOver + 40};
    for (const s32 over : kOvers)
    {
        const s32 along = GrenadeReach(over);
        shots.push_back({sligX + along, floorY - over, true, sligX, GrenadeFrames(over), sligX + along, floorY - over, 0});
        shots.push_back({sligX - along, floorY - over, false, sligX, GrenadeFrames(over), sligX - along, floorY - over, 0});
    }
    return shots;
}


// A point where the segment a..b crosses the line, nearest to a: false if it does not
static bool SegmentHit(double ax, double ay, double bx, double by, const NavLine& l, double& hx, double& hy)
{
    const double rx = bx - ax;
    const double ry = by - ay;
    const double sx = static_cast<double>(l.mX2) - l.mX1;
    const double sy = static_cast<double>(l.mY2) - l.mY1;
    const double den = rx * sy - ry * sx;
    if (den == 0.0)
    {
        return false;
    }
    const double qx = static_cast<double>(l.mX1) - ax;
    const double qy = static_cast<double>(l.mY1) - ay;
    const double t = (qx * sy - qy * sx) / den;
    const double u = (qx * ry - qy * rx) / den;
    if (t < 0.0 || t > 1.0 || u < 0.0 || u > 1.0)
    {
        return false;
    }
    hx = ax + rx * t;
    hy = ay + ry * t;
    return true;
}

bool FlierFlight::GrenadePath(const std::vector<NavLine>& lines, s32 x, s32 y, bool left, s32 speed100, s32 maxFrames, std::vector<std::pair<s32, s32>>& out)
{
    out.clear();
    double px = x;
    double py = static_cast<double>(y) - kGrenadeUp;
    double vx = (left ? -1.0 : 1.0) * speed100 / 100.0;
    double vy = -6.0;
    for (s32 k = 1; k <= maxFrames; k++)
    {
        const double prevX = px;
        const double prevY = py;
        vy += 1.0;
        px += vx;
        py += vy;
        // (a floor: bounced up off from below, burst on from over it)
        double bestD = -1.0;
        double hitX = 0.0;
        double hitY = 0.0;
        for (const NavLine& l : lines)
        {
            double cx = 0.0;
            double cy = 0.0;
            if (l.mType == 0 && l.mX1 != l.mX2 && SegmentHit(prevX, prevY, px, py, l, cx, cy))
            {
                const double d = (cx - prevX) * (cx - prevX) + (cy - prevY) * (cy - prevY);
                if (bestD < 0.0 || d < bestD)
                {
                    bestD = d;
                    hitX = cx;
                    hitY = cy;
                }
            }
        }
        if (bestD >= 0.0)
        {
            px = hitX;
            py = hitY;
            if (vy <= 0.0)
            {
                vy = -vy / 2.0;
            }
            else
            {
                out.push_back({static_cast<s32>(std::lround(px)), static_cast<s32>(std::lround(py))});
                return true;
            }
        }
        // (a wall: only the one that faces the way it goes turns it)
        bestD = -1.0;
        s32 wallType = 0;
        for (const NavLine& l : lines)
        {
            double cx = 0.0;
            double cy = 0.0;
            if ((l.mType == 1 || l.mType == 2) && SegmentHit(prevX, prevY, px, py, l, cx, cy))
            {
                const double d = (cx - prevX) * (cx - prevX) + (cy - prevY) * (cy - prevY);
                if (bestD < 0.0 || d < bestD)
                {
                    bestD = d;
                    hitX = cx;
                    hitY = cy;
                    wallType = l.mType;
                }
            }
        }
        if (bestD >= 0.0 && ((wallType == 1 && vx < 0.0) || (wallType == 2 && vx > 0.0)))
        {
            px = hitX;
            py = hitY;
            vx = -vx / 2.0;
        }
        out.push_back({static_cast<s32>(std::lround(px)), static_cast<s32>(std::lround(py))});
    }
    return false;
}

bool FlierFlight::FoeRound(const std::vector<NavLine>& lines, s32 drawnX, s32 drawnY, s32 velX256, s32 velY256, bool facingLeft, s32 top, s32 frames, std::vector<FoePose>& out)
{
    out.clear();
    // (it has to be on its way: a foe at a standstill or braking is not on its round)
    if (std::abs(velX256) + std::abs(velY256) < 4 * 256)
    {
        return false;
    }
    const double fx = drawnX;
    const double fy = static_cast<double>(drawnY) - kBody;
    s32 cur = -1;
    double bestFar = -1.0;
    double along = 0.0;
    for (size_t i = 0; i < lines.size(); i++)
    {
        const NavLine& l = lines[i];
        if (l.mType != 8)
        {
            continue;
        }
        const double ex = static_cast<double>(l.mX2) - l.mX1;
        const double ey = static_cast<double>(l.mY2) - l.mY1;
        const double len2 = ex * ex + ey * ey;
        double t = len2 == 0.0 ? 0.0 : ((fx - l.mX1) * ex + (fy - l.mY1) * ey) / len2;
        t = std::max(0.0, std::min(1.0, t));
        const double dx = l.mX1 + ex * t - fx;
        const double dy = l.mY1 + ey * t - fy;
        const double far = dx * dx + dy * dy;
        if (bestFar < 0.0 || far < bestFar)
        {
            bestFar = far;
            cur = static_cast<s32>(i);
            along = t;
        }
    }
    if (cur < 0)
    {
        return false;
    }
    // (the way it goes along that line: the one its speed is the most with)
    const NavLine& first = lines[static_cast<size_t>(cur)];
    bool forward = (static_cast<double>(velX256) * (first.mX2 - first.mX1) + static_cast<double>(velY256) * (first.mY2 - first.mY1)) >= 0.0;
    double pos = forward ? along : 1.0 - along;
    bool left = facingLeft;
    const auto push = [&](s32 line, double at, bool fwd)
    {
        const NavLine& l = lines[static_cast<size_t>(line)];
        const double t = fwd ? at : 1.0 - at;
        FoePose p;
        p.mX = static_cast<s32>(std::lround(l.mX1 + (static_cast<double>(l.mX2) - l.mX1) * t));
        p.mY = static_cast<s32>(std::lround(l.mY1 + (static_cast<double>(l.mY2) - l.mY1) * t));
        const double dirX = fwd ? static_cast<double>(l.mX2) - l.mX1 : static_cast<double>(l.mX1) - l.mX2;
        if (dirX != 0.0)
        {
            left = dirX < 0.0;
        }
        p.mLeft = left;
        out.push_back(p);
    };
    push(cur, pos, forward);
    for (s32 f = 0; f < frames; f++)
    {
        double left2go = top;
        while (left2go > 0.0)
        {
            const NavLine& l = lines[static_cast<size_t>(cur)];
            const double len = std::sqrt((static_cast<double>(l.mX2) - l.mX1) * (static_cast<double>(l.mX2) - l.mX1) + (static_cast<double>(l.mY2) - l.mY1) * (static_cast<double>(l.mY2) - l.mY1));
            const double room = len * (1.0 - pos);
            if (len == 0.0 || left2go < room)
            {
                pos += len == 0.0 ? 1.0 : left2go / len;
                left2go = 0.0;
            }
            else
            {
                left2go -= room;
                // (on to the next line: its mNext forward, the line whose mNext it is going back; a track that ends is no round)
                s32 next = -1;
                if (forward)
                {
                    next = l.mNext;
                }
                else
                {
                    for (size_t i = 0; i < lines.size(); i++)
                    {
                        if (lines[i].mType == 8 && lines[i].mNext == cur)
                        {
                            next = static_cast<s32>(i);
                        }
                    }
                }
                if (next < 0 || next >= static_cast<s32>(lines.size()) || lines[static_cast<size_t>(next)].mType != 8)
                {
                    out.clear();
                    return false;
                }
                cur = next;
                pos = 0.0;
            }
        }
        push(cur, pos, forward);
    }
    return true;
}

bool FlierFlight::TrackBounded(const std::vector<NavLine>& track, const std::vector<std::pair<std::pair<s32, s32>, std::pair<s32, s32>>>& bounds, bool half)
{
    // (ScaleToGridSize: 25 at full size, 13 at half)
    const s32 grid = half ? 13 : 25;
    for (const NavLine& l : track)
    {
        for (const std::pair<s32, s32> end : {std::make_pair(l.mX1, l.mY1), std::make_pair(l.mX2, l.mY2)})
        {
            for (const auto& b : bounds)
            {
                if (b.second.first >= end.first - grid && b.first.first <= end.first + grid && b.second.second >= end.second - grid && b.first.second <= end.second + grid)
                {
                    return true;
                }
            }
        }
    }
    return false;
}

static bool MudInBlast(s32 bx, s32 by, const std::vector<std::pair<s32, s32>>& muds)
{
    for (const auto& m : muds)
    {
        // (a small blast: 30 either side, 35 over and 10 under the burst; a Mudokon 15 either side of its feet and 60 over them)
        if (m.first + 15 >= bx - 30 && m.first - 15 <= bx + 30 && m.second >= by - 35 && m.second - 60 <= by + 10)
        {
            return true;
        }
    }
    return false;
}

bool FlierFlight::ThrowMeetsRound(const std::vector<NavLine>& lines, s32 x, s32 y, bool left, const std::vector<FoePose>& poses, s32 shift, const std::vector<std::pair<s32, s32>>& muds, s32& meetFrames, s32& meetX, s32& meetY)
{
    for (const s32 speed : {500, 570, 640})
    {
        std::vector<std::pair<s32, s32>> path;
        GrenadePath(lines, x, y, left, speed, 80, path);
        bool met = false;
        for (size_t i = 0; i < path.size() && !met; i++)
        {
            const s32 k = static_cast<s32>(i) + 1;
            // (the grenade is spawned a frame after the decision; the k-th update is k frames after that)
            const s32 at = k + 1 + shift;
            if (at < 0)
            {
                continue;
            }
            if (at >= static_cast<s32>(poses.size()))
            {
                break;
            }
            const FoePose& f = poses[static_cast<size_t>(at)];
            const s32 gx = path[i].first;
            const s32 gy = path[i].second;
            // (4 in from the sides; the grenade comes down 20 a frame at a foe climbing 6, and the box is 31 high: no frame is skipped)
            if (std::abs(gx - f.mX) <= kBoxSide - 4 && gy >= f.mY - kBoxOver && gy <= f.mY + kBoxUnder)
            {
                met = true;
                if (speed == 570)
                {
                    meetFrames = k;
                    meetX = gx;
                    meetY = gy;
                }
                // (ours is not in the blast, nor a Mudokon)
                if ((std::abs(gx - x) < kBurstLeast && gy - y < 45) || MudInBlast(gx, gy, muds))
                {
                    return false;
                }
            }
        }
        if (!met)
        {
            return false;
        }
        // (and where it bursts if it is not met after all)
        if (!path.empty() && MudInBlast(path.back().first, path.back().second, muds))
        {
            return false;
        }
    }
    return true;
}

// Whether the segment between two points crosses a floor or a wall
static bool Blocked(const std::vector<NavLine>& lines, s32 ax, s32 ay, s32 bx, s32 by)
{
    for (const NavLine& l : lines)
    {
        double hx = 0.0;
        double hy = 0.0;
        if ((l.mType == 0 || l.mType == 1 || l.mType == 2) && SegmentHit(ax, ay, bx, by, l, hx, hy))
        {
            return true;
        }
    }
    return false;
}

bool FlierFlight::FoeSeesAt(const std::vector<NavLine>& lines, const FoePose& p, s32 x, s32 y, const std::function<s32(s32, s32)>& camOf)
{
    return p.mLeft == (x < p.mX) && camOf(p.mX, p.mY - kBody) == camOf(x, y - kBody) && !Blocked(lines, p.mX, p.mY, x, y);
}

bool FlierFlight::FoeSees(const std::vector<NavLine>& lines, const std::vector<FoePose>& poses, s32 x, s32 y, const std::function<s32(s32, s32)>& camOf)
{
    const s32 mine = camOf(x, y - kBody);
    for (const FoePose& p : poses)
    {
        if (p.mLeft == (x < p.mX) && camOf(p.mX, p.mY - kBody) == mine && !Blocked(lines, p.mX, p.mY, x, y))
        {
            return true;
        }
    }
    return false;
}

s32 FlierFlight::CrossingDelay(const std::vector<NavLine>& lines, const std::vector<std::vector<FoePose>>& rounds, s32 x1, s32 x2, s32 y, s32 pace100, s32 margin, s32 maxDelay, const std::function<s32(s32, s32)>& camOf)
{
    // The places along the way, a cell (25) apart, and the frame after the start Abe is at each
    std::vector<std::pair<s32, s32>> stops;
    const s32 dir = x2 >= x1 ? 1 : -1;
    for (s32 x = x1;; x += dir * 25)
    {
        const bool last = dir > 0 ? x >= x2 : x <= x2;
        const s32 at = last ? x2 : x;
        stops.push_back({at, std::abs(at - x1) * 100 / std::max(1, pace100)});
        if (last)
        {
            break;
        }
    }
    // seen[round][frame][stop], lazily
    std::vector<std::vector<std::vector<s8>>> seen;
    for (const auto& round : rounds)
    {
        seen.emplace_back(round.size(), std::vector<s8>(stops.size(), -1));
    }
    const auto seenAt = [&](std::size_t r, s32 frame, std::size_t k)
    {
        if (frame < 0 || frame >= static_cast<s32>(rounds[r].size()))
        {
            return false;
        }
        s8& memo = seen[r][static_cast<std::size_t>(frame)][k];
        if (memo < 0)
        {
            memo = FoeSeesAt(lines, rounds[r][static_cast<std::size_t>(frame)], stops[k].first, y, camOf) ? 1 : 0;
        }
        return memo == 1;
    };
    for (s32 d = 0; d <= maxDelay; d++)
    {
        bool clear = true;
        for (std::size_t r = 0; r < rounds.size() && clear; r++)
        {
            for (std::size_t k = 0; k < stops.size() && clear; k++)
            {
                for (s32 m = -margin; m <= margin && clear; m++)
                {
                    clear = !seenAt(r, d + stops[k].second + m, k);
                }
            }
        }
        if (clear)
        {
            return d;
        }
    }
    return -1;
}

bool FlierFlight::HoldForRound(const std::vector<NavLine>& lines, const std::vector<NavLine>& track, const std::vector<FoePose>& poses, s32 lap, const std::function<s32(s32, s32)>& camOf, const std::function<bool(s32, s32)>& reachable,
                               s32 bx, s32 by, const std::vector<std::pair<s32, s32>>& muds, s32& x, s32& y, bool& left)
{
    std::vector<FoePose> oneLap(poses.begin(), poses.begin() + std::min<s32>(lap, static_cast<s32>(poses.size())));
    std::vector<std::pair<s32, s32>> cands;
    for (s32 dy = -300; dy <= 300; dy += 10)
    {
        for (s32 dx = -300; dx <= 300; dx += 10)
        {
            cands.push_back({bx + dx, by + dy});
        }
    }
    std::stable_sort(cands.begin(), cands.end(), [&](const auto& a, const auto& b)
                     { return std::abs(a.first - bx) + std::abs(a.second - by) < std::abs(b.first - bx) + std::abs(b.second - by); });
    for (const auto& c : cands)
    {
        if (FoeStandOff(track, c.first, c.second, nullptr) || FoeSees(lines, oneLap, c.first, c.second, camOf))
        {
            continue;
        }
        for (const bool dirLeft : {true, false})
        {
            bool found = false;
            for (s32 f0 = 0; f0 < lap && !found; f0++)
            {
                // (the poses from frame f0 on, read as frames from the decision)
                const std::vector<FoePose> from(poses.begin() + f0, poses.end());
                s32 mf = 0;
                s32 mx = 0;
                s32 my = 0;
                found = ThrowMeetsRound(lines, c.first, c.second, dirLeft, from, -3, muds, mf, mx, my) && ThrowMeetsRound(lines, c.first, c.second, dirLeft, from, 3, muds, mf, mx, my);
            }
            if (found && reachable(c.first, c.second))
            {
                x = c.first;
                y = c.second;
                left = dirLeft;
                return true;
            }
        }
    }
    return false;
}


bool FlierFlight::FoeSeesNow(const std::vector<NavLine>& lines, const FoePose& pose, s32 x, s32 y, const std::function<s32(s32, s32)>& camOf)
{
    return pose.mLeft == (x < pose.mX) && camOf(pose.mX, pose.mY - kBody) == camOf(x, y - kBody) && !Blocked(lines, pose.mX, pose.mY, x, y);
}

s32 FlierFlight::FirstUnseenStart(const std::vector<NavLine>& lines, const std::vector<FoePose>& poses, s32 fx, s32 fy, s32 tx, s32 ty, s32 speed, s32 pullFrames, s32 maxStart, const std::function<s32(s32, s32)>& camOf)
{
    const double dx = static_cast<double>(tx) - fx;
    const double dy = static_cast<double>(ty) - fy;
    const s32 leg = static_cast<s32>(std::lround(std::sqrt(dx * dx + dy * dy) / std::max(1, speed)));
    const s32 total = leg + pullFrames;
    for (s32 f0 = 0; f0 <= maxStart; f0++)
    {
        bool unseen = true;
        for (s32 t = -5; t <= total + 5 && unseen; t++)
        {
            const s32 at = f0 + t;
            if (at < 0)
            {
                continue;
            }
            if (at >= static_cast<s32>(poses.size()))
            {
                unseen = false;
                break;
            }
            const double u = leg == 0 ? 1.0 : std::max(0.0, std::min(1.0, static_cast<double>(t) / leg));
            const s32 px = static_cast<s32>(std::lround(fx + dx * u));
            const s32 py = static_cast<s32>(std::lround(fy + dy * u));
            unseen = !FoeSeesNow(lines, poses[static_cast<size_t>(at)], px, py, camOf);
        }
        if (unseen)
        {
            return f0;
        }
    }
    return -1;
}

std::vector<s32> FlierFlight::ZRoute(s32 count, s32 from, s32 to, const std::function<s32(s32, s32)>& legCost)
{
    const std::size_t n = static_cast<std::size_t>(count);
    std::vector<s32> cost(n, -1);
    std::vector<s32> via(n, -1);
    std::vector<bool> done(n, false);
    cost[static_cast<std::size_t>(from)] = 0;
    for (s32 round = 0; round < count; round++)
    {
        s32 at = -1;
        for (s32 i = 0; i < count; i++)
        {
            const std::size_t u = static_cast<std::size_t>(i);
            if (!done[u] && cost[u] >= 0 && (at < 0 || cost[u] < cost[static_cast<std::size_t>(at)]))
            {
                at = i;
            }
        }
        if (at < 0 || at == to)
        {
            break;
        }
        done[static_cast<std::size_t>(at)] = true;
        for (s32 j = 0; j < count; j++)
        {
            const std::size_t u = static_cast<std::size_t>(j);
            if (done[u])
            {
                continue;
            }
            const s32 leg = legCost(at, j);
            if (leg >= 0 && (cost[u] < 0 || cost[static_cast<std::size_t>(at)] + leg < cost[u]))
            {
                cost[u] = cost[static_cast<std::size_t>(at)] + leg;
                via[u] = at;
            }
        }
    }
    std::vector<s32> way;
    if (cost[static_cast<std::size_t>(to)] < 0)
    {
        return way;
    }
    for (s32 at = to; at >= 0; at = via[static_cast<std::size_t>(at)])
    {
        way.insert(way.begin(), at);
    }
    return way;
}

} // namespace BotAe
