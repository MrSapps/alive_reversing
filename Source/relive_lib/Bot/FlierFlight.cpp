#include "FlierFlight.hpp"
#include "GameView.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace Bot {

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

static constexpr s32 kFoeSpeeds[] = {500, 570, 640};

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
