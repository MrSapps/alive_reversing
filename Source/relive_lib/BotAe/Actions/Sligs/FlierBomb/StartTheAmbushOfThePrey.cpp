#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
#include "../SligLock.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Flying.hpp"

namespace BotAe {

// A prey found: the place to wait for it and the way there.
std::optional<TaskStep> FlierBombTask::StartTheAmbushOfThePrey(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const FlierAt*& prey = fly.mPrey;
    std::array<s32, 4>& preyKey = fly.mPreyKey;
    std::vector<NavLine>& preyTrack = fly.mPreyTrack;

    if (prey && mAmbush == 0)
    {
        // A place for it: on this screen, a grenade from it on the other's track, on the other's screen
        const bool left = prey->mX < bx;
        const s32 camW = nav.Input().mCamW;
        const s32 edge = left ? (bx / camW) * camW : (bx / camW + 1) * camW - 1;
        const s32 preyCam = nav.CameraOf(prey->mX, prey->mY - 20);
        bool found = false;
        // (the stretch of its track it is on now is one it flies: that one first, then any)
        std::size_t on = 0;
        s64 onFar = -1;
        for (std::size_t i = 0; i < preyTrack.size(); i++)
        {
            const NavLine& line = preyTrack[i];
            const s64 lx = line.mX2 - line.mX1;
            const s64 ly = line.mY2 - line.mY1;
            const s64 sq = lx * lx + ly * ly;
            s64 k = sq == 0 ? 0 : ((prey->mX - line.mX1) * lx + (prey->mY - 15 - line.mY1) * ly) * 1000 / sq;
            k = std::max<s64>(0, std::min<s64>(1000, k));
            const s64 dx = line.mX1 + lx * k / 1000 - prey->mX;
            const s64 dy = line.mY1 + ly * k / 1000 - (prey->mY - 15);
            if (onFar < 0 || dx * dx + dy * dy < onFar)
            {
                onFar = dx * dx + dy * dy;
                on = i;
            }
        }
        for (s32 pass = 0; pass < 2 && !found; pass++)
        for (s32 back = 5; back <= 110 && !found; back += 5)
        {
            for (s32 y = prey->mY - 160; y <= prey->mY + 80 && !found; y += 5)
            {
                const s32 x = left ? edge + back : edge - back;
                for (s32 t = 18; t >= 8 && !found; t--)
                {
                    s32 gx = 0;
                    s32 gy = 0;
                    if (!ClearTo(fly, x, y, left, t, gx, gy) || std::abs(gx - x) < 70 || nav.CameraOf(gx, gy) != preyCam)
                    {
                        continue;
                    }
                    for (std::size_t li = 0; li < preyTrack.size(); li++)
                    {
                        if (pass == 0 && li != on)
                        {
                            continue;
                        }
                        const NavLine& line = preyTrack[li];
                        // (the flying Slig is drawn, and hit, some 15 under its track)
                        const s64 lx = line.mX2 - line.mX1;
                        const s64 ly = line.mY2 - line.mY1;
                        const s64 sq = lx * lx + ly * ly;
                        s64 k = sq == 0 ? 0 : ((gx - line.mX1) * lx + (gy - 15 - line.mY1) * ly) * 1000 / sq;
                        k = std::max<s64>(0, std::min<s64>(1000, k));
                        const s64 dx = line.mX1 + lx * k / 1000 - gx;
                        const s64 dy = line.mY1 + ly * k / 1000 - (gy - 15);
                        std::vector<std::pair<s32, s32>> corners;
                        const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
                        if (dx * dx + dy * dy <= 100 && Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, x, y, &gatesNow, corners, &bot.GetWorld()))
                        {
                            found = true;
                            mAmbushX = x;
                            mAmbushY = y;
                            break;
                        }
                    }
                }
            }
        }
        if (found)
        {
            mAmbush = 1;
            mAmbushFrames = 0;
            mAmbushFromX = bx;
            mAmbushFromY = by;
            mAmbushKey = preyKey;
            bot.Log("another flying Slig at " + std::to_string(prey->mX) + "," + std::to_string(prey->mY) + " on the next screen: waited for from " + std::to_string(mAmbushX) + "," + std::to_string(mAmbushY) + " on this one, with a grenade");
        }
        else
        {
            mAmbushed.push_back(preyKey);
        }
    }
    return std::nullopt;
}

} // namespace BotAe
