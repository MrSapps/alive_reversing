#include "FlierFlight.hpp"
#include "GameView.hpp"
#include <algorithm>
#include <cstdlib>

namespace Bot {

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

} // namespace Bot
