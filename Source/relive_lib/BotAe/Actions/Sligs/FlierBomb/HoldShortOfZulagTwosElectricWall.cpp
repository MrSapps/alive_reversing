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

// Zulag 2 (AE, saving them): an electric wall on its leg that the zone turns on and off: held short of it until it
// has just gone off.
std::optional<TaskStep> FlierBombTask::HoldShortOfZulagTwosElectricWall(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const s32& tx = fly.mTx;

    // (AE, saving them, the Brewery: an electric wall on its leg that the zone it is in turns on and off by turns (some
    // 31 frames each way, InvisibleSwitch::VUpdate): held short of it until it has just gone off, then through. Zulag 2:
    // "fly past the lower electric gate and go down to pull a lever", the walls of switch 8 at 1637 and 1712.)
    // The wall kills where it stands, its TLV's left (ElectricWall: its x, 4 to each side), not its box's middle: with the
    // flying Slig's half width (20) and a few to spare, a flying Slig whose middle is within kWallReach of it when it comes
    // on is electrocuted. Measured in r16: the flying Slig from 2134 to Lever#10000 crossed the wall of 1625 at 3 a frame
    // from 1687, where it had just gone off; it came on with it at 1624 and the flying Slig died at 1575 17 frames on.
    // So: not into the wall's reach unless it is out of it on the far side, at kFlierPace from its speed now (and two
    // frames before what is held tells), a frame before the wall comes on again; until then held 12 short of its reach
    // (held at 60 short, at 1704 for the wall of 1625, it never had the time from there).
    if (bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2)
    {
        static const s32 kWallReach = 27;
        static const s32 kWallOffFrames = 31;
        const s32 dir = tx < bx - 2 ? -1 : (tx > bx + 2 ? 1 : 0);
        bool inside = false;
        s32 nearest = 1 << 20;
        s32 far = 0;
        s32 holdX = bx;
        bool on = false;
        s32 offFor = 0;
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind != FeatureKind::eBarrier || !f.mBeam || f.mHalf != flown.mHalf || by < f.mY1 - 80 || by > f.mY2 + 10 || !Domain::ZoneCycled(nav, f.mSwitch, (f.mX1 + f.mX2) / 2, f.mY1))
            {
                continue;
            }
            const s32 wx = f.mX1;
            if (std::abs(bx - wx) > 300)
            {
                continue;
            }
            const bool wallOn = (world.Switch(f.mSwitch) != 0) != f.mStartClosed;
            // (how long it has been off, each wall for itself: one of a zone's walls may start on and another off, and
            // they go on and off by turns. Zulag 2's of switch 8 at 1625 (off) and 1700 (on): through 1625 just as it
            // went off, the time of that one was taken for 1700, off for some 30 frames already, and it came on as the
            // flying Slig got there, z2/runs/t33.)
            const s32 wallOff = wallOn ? 0 : mWallOff[wx] + 1;
            mWallOff[wx] = wallOff;
            if (std::abs(bx - wx) < kWallReach)
            {
                inside = true;
            }
            else if (dir != 0 && (wx - bx) * dir > 0 && std::abs(wx - bx) - kWallReach < nearest)
            {
                nearest = std::abs(wx - bx) - kWallReach;
                far = std::abs(wx - bx) + kWallReach;
                holdX = wx - dir * (kWallReach + 12);
                on = wallOn;
                offFor = wallOff;
            }
        }
        if (!inside && dir != 0 && nearest <= 60)
        {
            // (frames to be out past it: from its speed now, 0.4 a frame more, to kFlierPace)
            s32 v = std::min(kFlierPace, std::max(0, flown.mVelX100 * dir));
            s32 gone = 2 * v;
            s32 frames = 2;
            while (gone < far * 100 && frames < 200)
            {
                v = std::min(kFlierPace, v + 40);
                gone += v;
                frames++;
            }
            if (on || frames + 1 > kWallOffFrames - offFor)
            {
                if (mFrames % 60 == 0)
                {
                    bot.Log("the flying Slig waits at " + std::to_string(bx) + "," + std::to_string(by) + " for the electric wall a zone turns on and off");
                }
                mLegFrames = 0;
                return SteerTo(fly, holdX, by);
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
