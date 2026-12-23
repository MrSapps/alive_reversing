#pragma once

#include "../Types.hpp"
#include <algorithm>
#include <array>
#include <functional>
#include "NavGraph.hpp"
#include <vector>

namespace BotAe {

// Flying a flying Slig Abe has taken over (AE's FlyingSlig.cpp). A held direction adds 0.7 of a pixel a frame to
// its speed that way (each way of a diagonal 0.707 of that); every frame it loses a quarter of a pixel a frame,
// along the way it goes, for each whole pixel a frame of its speed (the game divides by the speed rounded down),
// and under one pixel a frame it loses nothing while a direction is held and stops dead when none is. Its speed
// is cut to 5.5 once it is 6 or more. It bounces off what it flies into. Throw sends a grenade the way it faces
// that goes off where it first comes down; action pulls a lever one to two cells ahead of it.
//
// Places and speeds are in hundredths of a pixel, of its own point: the game shows it kBody under that.
class FlierFlight final
{
public:
    static constexpr s32 kSpeedUp = 70;
    static constexpr s32 kSlowDown = 25;
    static constexpr s32 kTopSpeed = 550;
    static constexpr s32 kBody = 20;

    // Its speed a frame on with these buttons (Btn bits) held
    static void Step(s32& velX, s32& velY, u32 held);
    // How far it still goes with nothing held
    static void Rest(s32 velX, s32 velY, s32& dx, s32& dy);
    // What to hold to come to rest at (tx, ty), in pixels: the buttons that leave it nearest to there if they
    // are let go a frame on
    static u32 Steer(s32 x, s32 y, s32 velX, s32 velY, s32 tx, s32 ty);
    // How near to the place asked for it is left to stop (hundredths of a pixel)
    static constexpr s32 kNear = 200;

    // Its grenade leaves kGrenadeUp over its point at 5 to 6.4 pixels a frame along and 6 up, and falls a pixel a
    // frame faster each frame. The frames until it is `drop` pixels under the Slig's point, and how far along
    // it is then at the middle speed.
    static constexpr s32 kGrenadeUp = 5;
    static constexpr s32 kGrenadeSpeed = 570;
    static s32 GrenadeFrames(s32 drop);
    // Where it is a number of frames after it is thrown from (x, y) (the Slig's point), at the middle speed
    static void GrenadeAt(s32 x, s32 y, bool left, s32 frames, s32& gx, s32& gy);
    // The same at a given speed (hundredths of a pixel a frame along: it is random from 500 to 640)
    static void GrenadeAt(s32 x, s32 y, bool left, s32 frames, s32 speed100, s32& gx, s32& gy);
    // Whether a grenade thrown from (x, y) comes down within (tolX, tolY) of (tx, ty) after frames, at the middle speed
    static bool GrenadeComesDownBy(s32 x, s32 y, bool left, s32 frames, s32 tx, s32 ty, s32 tolX, s32 tolY);
    // Where to throw a grenade from at a bomb parked at (bombX, bombY), thrown to the right: the place nearest the usual one (baseX,
    // baseY) where it comes down by the bomb (18 frames, 20 either way) with the arc clear (arcClear), and that is not one that a
    // throw already missed from (`missed`, within kMissedNear). With none, the usual place moved on by the tries made.
    static constexpr s32 kMissedNear = 6;
    static void ParkedBombSpot(s32 baseX, s32 baseY, s32 bombX, s32 bombY, const std::vector<std::array<s32, 2>>& missed, s32 tries, const std::function<bool(s32, s32)>& arcClear, s32& x, s32& y);
    // A bomb still there after the grenade (parked) is thrown at again, up to kParkedThrows throws in all
    static constexpr s32 kParkedThrows = 3;
    static bool ThrowAgain(bool parked, s32 tries)
    {
        return parked && tries + 1 < kParkedThrows;
    }
    static bool PastMisses(const std::vector<std::array<s32, 2>>& missed, s32 x, s32 y);
    static bool NearMissed(const std::vector<std::array<s32, 2>>& missed, s32 x, s32 y);
    // A grenade thrown from x,y passes within tol of tx,ty in its first maxFrames frames (it blows up on what it touches)
    static bool GrenadeMeets(s32 x, s32 y, bool left, s32 maxFrames, s32 tx, s32 ty, s32 tol);
    // Where to throw a grenade at an orb from: beside it and over it (side < 0 is left of it, so it is thrown to the right: left
    // is whether it is thrown left), the first place that meets it and that reachable says is reached
    static bool OrbThrowPlace(s32 orbX, s32 orbY, s32 firstSide, const std::function<bool(s32, s32)>& reachable, s32& x, s32& y, bool& left);
    // Where a grenade thrown level at a flying Slig that hangs still meets it: beside it on `side` (-1 left of it, +1 right),
    // at its height or over it, never nearer than minDx (its blast).
    static bool FoeThrowPlace(s32 foeX, s32 foeY, bool foeFacesLeft, s32 side, s32 minDx, const std::function<bool(s32, s32)>& reachable, s32& x, s32& y, const std::function<bool(s32, s32)>& safe = nullptr);
    static s32 GrenadeReach(s32 drop);
    // (AE, saving them) Measured in the Brewery's Zulag 2, where a flying Slig of the other spawner's kills the one he has:
    // - its grenade is GrenadeAt(foe.mX, foe.mY - 20, foe.mFacingLeft, t, 500..640) and it bursts on what it touches;
    // - the possessed one's box is 26 either side of its point, 23 over and 8 under it (kBoxSide, kBoxOver, kBoxUnder);
    // - a burst 47 off killed a flying Slig, 53..55 off did not: keep his own burst kBurstLeast (62) or more from him;
    // - a chasing one stands at target x +-80 on its track and throws every 30..37 frames, and there nothing is safe: at its
    //   level the hit is direct, under it down to 110 a slow grenade (500) clips the box, lower the floor burst does;
    // - seen facing him on his screen it brakes at 0.4 px a frame less each frame and rests 16..30 frames (its prechase delay)
    //   before it chases; at the ends of its round it rests 30..60;
    // - from 92..100 off, 10..20 over its point, his grenade meets its box at every speed in 11..15 frames with the burst
    //   68..77 from him (at its level only 85..88 works; from 104 on, not at every speed).
    static constexpr s32 kBoxSide = 26;
    static constexpr s32 kBoxOver = 23;
    static constexpr s32 kBoxUnder = 8;
    static constexpr s32 kBurstLeast = 62;
    // The foe's grenade, thrown now, touches the box of one at (x, y) (its point): at the slowest, middle or fastest speed.
    // foeY is the foe's drawn y, its point + 20.
    static bool InFoeFire(s32 foeX, s32 foeY, bool foeFacesLeft, s32 x, s32 y);
    // Where a flying Slig going at velX256 comes to rest if it brakes from now (0.4 px a frame less each frame)
    static s32 FoeRestX(s32 foeX, s32 velX256);
    // Where to meet one that rests at (restX, restY: its drawn y) facing him: 92..100 in front of it, 10..20 over its point
    // (its level at 85..100 if there is no room), the first place reachable from which GrenadeMeetsBox holds at 500, 570 and
    // 640 with the burst kBurstLeast or more off
    static bool FoeAmbushPlace(s32 restX, s32 restY, bool foeFacesLeft, const std::function<bool(s32, s32)>& reachable, s32& x, s32& y, const std::function<bool(s32, s32)>& safe = nullptr);
    // Where a chasing flying Slig on these track lines goes to throw at one whose point is (x, y), as FlyingSlig::sub_436C60 has
    // it: on a line less steep than 4 in 1, the place on it at his x +-80 when that is on the line and his drawn y (point + 20)
    // is from the line's top to 150 under its bottom; on a steeper one, the place at his drawn y - 40 when that is on the line
    // and he is no more than 120 to either side of its first x (10 more on those two bounds, and on the line's y). False: on none
    // of them, it will not throw. Appends each place it has to `places` when given.
    static bool FoeStandOff(const std::vector<NavLine>& trackLines, s32 x, s32 y, std::vector<std::pair<s32, s32>>* places);
    // It can throw at him there and the grenade touches his box (InFoeFire from each stand-off, facing him)
    static bool FoeCanHit(const std::vector<NavLine>& trackLines, s32 x, s32 y);
    // Where to wait so that it can not hit him: from (bx, by) away from the foe (foeX), the nearest place `reachable` finds
    // (searched back along the way he came first: same height, then 20 over and under) that FoeCanHit is false for, and is
    // still false for 20 on towards the foe, and `lost` does not call a place it was lost at. (bx, by) itself when it is
    static bool FoeClearPlace(const std::vector<NavLine>& trackLines, s32 bx, s32 by, s32 foeX, const std::function<bool(s32, s32)>& reachable, s32& x, s32& y, const std::function<bool(s32, s32)>& lost = nullptr);
    // Where to throw from for the foe to be got as it comes to its stand-off s (FoeStandOff of the place) by itself: a place
    // `reachable` finds with no FoeCanHit, from which his grenade meets its box at s at 500, 570 and 640 with the burst
    // kBurstLeast or more from him, the stand-off 40..55 under him. The lowest x first. sx, sy: the stand-off (its point)
    static bool FoeOverPlace(const std::vector<NavLine>& trackLines, const std::function<bool(s32, s32)>& reachable, s32& x, s32& y, s32& sx, s32& sy, const std::function<bool(s32, s32)>& lost = nullptr);
    // The lines of type 8 that make up the track the foe (at foeX, foeY: drawn) is on: the one nearest it, and the lines on
    // from it and before it by mNext
    static std::vector<NavLine> FoeTrack(const std::vector<NavLine>& lines, s32 foeX, s32 foeY);

    // ---- A foe on its round (a patrol with no bound to pause at: it laps its closed track like a clock, the game's Brain_2) ----
    // Where it is on a frame to come: its own point (not the drawn one) and the way it faces
    struct FoePose final
    {
        s32 mX = 0;
        s32 mY = 0;
        bool mLeft = false;
    };
    // A grenade of the flier's own or the foe's: thrown at `speed100` (5.0..6.4 pixels a frame along, 6 up, 5 over the point),
    // flown as Grenade::InTheAir does until it bursts on a floor: bounces off a wall that faces it (at half speed along), up
    // through a floor. out[k - 1] is where it is after k updates; the last is where it bursts (true) or where it still is at maxFrames.
    static bool GrenadePath(const std::vector<NavLine>& lines, s32 x, s32 y, bool left, s32 speed100, s32 maxFrames, std::vector<std::pair<s32, s32>>& out);
    // The foe's poses for frames 0..frames from now, from its drawn place and speed: along its track line by line at `top` pixels a
    // frame, the way it goes now. False when it is not going along a line of a closed track (it stands, or the track ends).
    static bool FoeRound(const std::vector<NavLine>& lines, s32 drawnX, s32 drawnY, s32 velX256, s32 velY256, bool facingLeft, s32 top, s32 frames, std::vector<FoePose>& out);
    // A Slig bound within a grid (the game's FindLeftOrRightBound) of an end of a line of the track: there it pauses
    static bool TrackBounded(const std::vector<NavLine>& track, const std::vector<std::pair<std::pair<s32, s32>, std::pair<s32, s32>>>& bounds, bool half);
    // A grenade thrown from (x, y) a frame after the decision, at all three speeds, meets the foe's box at some frame before it bursts,
    // when the foe's poses are read `shift` frames on. meet: where at the middle speed. No living Mudokon (feet at muds) is in the blast
    // of a burst at the meeting or at the floor, and ours is not either (62 beside, or 45 under).
    static bool ThrowMeetsRound(const std::vector<NavLine>& lines, s32 x, s32 y, bool left, const std::vector<FoePose>& poses, s32 shift, const std::vector<std::pair<s32, s32>>& muds, s32& meetFrames, s32& meetX, s32& meetY);
    // It sees a place: on the screen of it (camOf), facing its side, with no wall or floor between. Over one lap of its poses.
    static bool FoeSees(const std::vector<NavLine>& lines, const std::vector<FoePose>& poses, s32 x, s32 y, const std::function<s32(s32, s32)>& camOf);
    // It sees a place at one frame: the pose, on the screen of the place, facing its side, nothing between
    static bool FoeSeesNow(const std::vector<NavLine>& lines, const FoePose& pose, s32 x, s32 y, const std::function<s32(s32, s32)>& camOf);
    // The first frame f0 from now (0..maxStart) from which a leg from (fx, fy) to (tx, ty) at `speed` pixels a frame and then `pullFrames`
    // more at its end is flown with the foe on its round (its poses, frame f0 + t at frame t of the leg) never seeing him, 5 frames
    // either side as well; -1 if no frame does. The leg to a lever the foe guards is begun then, not at "150 past the lever".
    // A Slig of the background (Zulag 11's) shoots a burst of `shots` from the frame it first faces him and looks, `delay` frames on, one
    // every 5. It is not aimed at him: bullets 1 and 2 of 5 (64 and 48 off) never touch, the third (32 off) only if he flies towards it at
    // 3 px a frame or more, the fourth at rest, the last always. So the frames from its first look until a bullet can touch him, at
    // least: its delay and 5 a bullet up to the first that can (the third from last).
    static s32 ZBulletBonus(s32 delay, s32 shots)
    {
        return delay + 5 * std::max<s32>(1, shots - 2);
    }
    // The least of the frames he can be out of cover for, with the Slig's back to him for `back` frames more
    static constexpr s32 kZMargin = 4;
    // His box at most, as the game looks him up in a cover (Slig.cpp / Bullet.cpp), measured 31/31/36/13
    static constexpr s32 kZBoxSide = 31;
    static constexpr s32 kZBoxOver = 36;
    static constexpr s32 kZBoxUnder = 13;
    static bool ZLegFits(s32 back, s32 openFrames, s32 delay, s32 shots)
    {
        return back >= 0 && back + ZBulletBonus(delay, shots) >= openFrames + kZMargin;
    }
    // No hold in the open on a screen with a Slig of the background: a place is held only wholly in a cover (as the covers' boxes of the
    // map: x1, y1, x2, y2) or on a screen without one
    struct CoverBox final
    {
        s32 mX1;
        s32 mY1;
        s32 mX2;
        s32 mY2;
    };
    static bool HoldAllowedOnScreen(bool sligOnItsScreen, const std::vector<CoverBox>& covers, s32 x, s32 y, s32 side, s32 over, s32 under)
    {
        if (!sligOnItsScreen)
        {
            return true;
        }
        for (const CoverBox& c : covers)
        {
            if (c.mX1 <= x - side && x + side <= c.mX2 && c.mY1 <= y - over && y + under <= c.mY2)
            {
                return true;
            }
        }
        return false;
    }
    // ---- The crossing of the screens of the Sligs of the background (Zulag 11), one decision ----
    // A stop is a place where his whole box (kZBoxSide etc. and a margin) is inside one cover (x1, y1, x2, y2 of the cover)
    static bool ZStopOk(const CoverBox& c, s32 x, s32 y)
    {
        return c.mX1 <= x - kZBoxSide - 2 && x + kZBoxSide + 2 <= c.mX2 && c.mY1 <= y - kZBoxOver - 3 && y + kZBoxUnder + 3 <= c.mY2;
    }
    // The place aimed at in a stop: the one nearest (tx, ty) of those 8 inside the edge of the places that are stops (its middle where it
    // is under 16 wide): not on the edge, where 1 px out is out
    static void ZAim(const CoverBox& c, s32 tx, s32 ty, s32& outX, s32& outY)
    {
        const s32 x1 = c.mX1 + kZBoxSide + 3;
        const s32 x2 = c.mX2 - kZBoxSide - 3;
        const s32 y1 = c.mY1 + kZBoxOver + 4;
        const s32 y2 = c.mY2 - kZBoxUnder - 4;
        outX = x2 - x1 < 16 ? (x1 + x2) / 2 : std::max(x1 + 8, std::min(x2 - 8, tx));
        outY = y2 - y1 < 16 ? (y1 + y2) / 2 : std::max(y1 + 8, std::min(y2 - 8, ty));
    }
    // The two places aimed at in a cover: the one nearest the goal and the one nearest where he is (a leg into a cover is as short as it can
    // be, and the hop inside the cover is in cover), the second only when 16 px or more from the first
    static std::vector<std::pair<s32, s32>> ZAims(const CoverBox& c, s32 goalX, s32 goalY, s32 fromX, s32 fromY)
    {
        std::vector<std::pair<s32, s32>> out(1);
        ZAim(c, goalX, goalY, out[0].first, out[0].second);
        std::pair<s32, s32> near{0, 0};
        ZAim(c, fromX, fromY, near.first, near.second);
        if (std::abs(near.first - out[0].first) > 16 || std::abs(near.second - out[0].second) > 16)
        {
            out.push_back(near);
        }
        return out;
    }
    // ---- Meeting a flying Slig that sits at an errand's place point-blank ----
    // One that sits (moves under 12 px for 20 frames) cannot be hit from a stand-off its throw reaches (the ceiling stops the grenade, which
    // is thrown up and over, 15 px over it); hovered next to at 26 px and its own height, its own grenade takes both of them (Zulag 11: 4 of 5
    // by hand). The place: 26 px to the side he is on, 4 over (his point is 21 over the drawn y of the foe's, whose box is his and its)
    static bool FoeSits(s32 movedPx, s32 frames)
    {
        return frames >= 20 && movedPx <= 12;
    }
    static std::pair<s32, s32> MeetPlace(s32 foeX, s32 foeY, s32 ourX)
    {
        return {foeX + (ourX >= foeX ? 26 : -26), foeY - 4};
    }
    // Most frames to hold there (then the flier counts as spent: the next one does the errand)
    static constexpr s32 kMeetFrames = 600;
    enum class ZMove : u8
    {
        eHold,
        eFly,
        eLook
    };
    struct ZCrossIn final
    {
        // a leg begun is flown to its stop, whatever the Sligs do on the way
        bool mLegBegun = false;
        // frames of the next leg in the open (0: from cover to cover)
        s32 mOpenFrames = 0;
        // the frames the Sligs known leave him to the first bullet that can touch (FlierFlight::ZBulletBonus counted), 100000 for none, -1 not known
        s32 mBack = 100000;
        // the leg goes onto a screen whose Slig of the background is in the map and not in the world yet, and the screen's edge is mEdgeDist px along
        bool mUnseenAhead = false;
        s32 mEdgeDist = 0;
        // the leg is to a lever and the other flying Slig's round is known: 1 it has its back (start now), 0 not yet, -1 not known
        s32 mFoeGo = -1;
    };
    static ZMove ZCross(const ZCrossIn& in)
    {
        if (in.mLegBegun)
        {
            return ZMove::eFly;
        }
        if (in.mUnseenAhead && in.mEdgeDist <= 12)
        {
            return ZMove::eLook;
        }
        if (in.mOpenFrames <= 0)
        {
            return ZMove::eFly;
        }
        // (the other flying Slig's round and the Sligs of the background both have to give the time: its back to him is no leave
        // to fly past a Slig of the background that faces him. Zulag 11: flown at 1961,1384 with the Slig at 2063 still walking left to 2050.)
        if (in.mFoeGo == 0)
        {
            return ZMove::eHold;
        }
        return in.mBack >= in.mOpenFrames + kZMargin ? ZMove::eFly : ZMove::eHold;
    }
    // The way from node `from` to node `to` through the nodes (here, the goal and the stops), by the least of its legs' costs: the indices from `from` to `to`, none when
    // there is no way. legCost(a, b) is -1 for no leg.
    // What a leg costs the route: its length, 3 for each px of it in the open, and much more when the open part is longer than the least
    // the Sligs of the background have been seen to keep their backs (37 frames) and their first bullet that can touch (17) give:
    // a leg longer than that is only for want of stops between
    static s32 ZLegCost(s32 length, s32 openPx)
    {
        return length + 3 * openPx + (openPx > 135 ? 40 * (openPx - 135) : 0);
    }
    // A leg may be in the open only on the screens of its two ends (else it is no leg: the stops between are the way)
    static bool ZOpenOnlyOnEnds(const std::vector<s32>& openCams, s32 camA, s32 camB)
    {
        for (const s32 c : openCams)
        {
            if (c != camA && c != camB)
            {
                return false;
            }
        }
        return true;
    }
    // The game looks a cover up at (his x, his box's top) in the screen cell of that point only, and a cover belongs to the cell of its middle:
    // the cover counts for the places whose lookup point is in its cell
    static bool ZStopOkCell(const CoverBox& c, s32 x, s32 y, s32 camW, s32 camH)
    {
        const s32 top = y - kZBoxOver;
        return (x / camW) == (((c.mX1 + c.mX2) / 2) / camW) && (top / camH) == (((c.mY1 + c.mY2) / 2) / camH) && ZStopOk(c, x, y);
    }
    // His whole box is clear of the floors, ceilings and platforms (flat lines): a flying Slig is stopped by them
    static bool ZStopClear(const std::vector<NavLine>& lines, s32 x, s32 y)
    {
        for (const NavLine& l : lines)
        {
            if (std::abs(l.mX2 - l.mX1) < std::abs(l.mY2 - l.mY1) || l.mY1 != l.mY2)
            {
                continue;
            }
            if (std::min(l.mX1, l.mX2) <= x + kZBoxSide && std::max(l.mX1, l.mX2) >= x - kZBoxSide && l.mY1 >= y - kZBoxOver && l.mY1 <= y + kZBoxUnder)
            {
                return false;
            }
        }
        return true;
    }
    // A leg that has gone nowhere for this many frames is not flown: it is pressed against something the way through the air does not know
    static constexpr s32 kZStuckFrames = 120;
    static bool ZNoProgress(s32 movedPx, s32 frames)
    {
        return frames >= kZStuckFrames && movedPx < 8;
    }
    // The cells shut after that: a box of 22 around the place 28 on in the way he pressed (dirX, dirY: -1, 0 or 1), as four lines
    static std::vector<NavLine> ZBlockLines(s32 x, s32 y, s32 dirX, s32 dirY)
    {
        const s32 cx = x + dirX * 28;
        const s32 cy = y + dirY * 28;
        return {NavLine{cx - 22, cy - 22, cx - 22, cy + 22, 1}, NavLine{cx + 22, cy - 22, cx + 22, cy + 22, 1}, NavLine{cx - 22, cy - 22, cx + 22, cy - 22, 0}, NavLine{cx - 22, cy + 22, cx + 22, cy + 22, 0}};
    }
    static std::vector<s32> ZRoute(s32 count, s32 from, s32 to, const std::function<s32(s32, s32)>& legCost);
    static s32 FirstUnseenStart(const std::vector<NavLine>& lines, const std::vector<FoePose>& poses, s32 fx, s32 fy, s32 tx, s32 ty, s32 speed, s32 pullFrames, s32 maxStart, const std::function<s32(s32, s32)>& camOf);
    // One pose of it sees a place (the test of FoeSees for one frame)
    static bool FoeSeesAt(const std::vector<NavLine>& lines, const FoePose& pose, s32 x, s32 y, const std::function<s32(s32, s32)>& camOf);
    // (ae2) A crossing from x1 to x2 along y at `pace100` hundredths of a pixel a frame, begun `delay` frames from now, is never seen by any of
    // the rounds (each one's poses from now, one a frame), give or take `margin` frames: the least such delay in 0..maxDelay, or -1 if none
    static s32 CrossingDelay(const std::vector<NavLine>& lines, const std::vector<std::vector<FoePose>>& rounds, s32 x1, s32 x2, s32 y, s32 pace100, s32 margin, s32 maxDelay, const std::function<s32(s32, s32)>& camOf);
    // The nearest place to (bx, by) that is no stand-off of the track, is never seen, and from which a throw meets the foe on its round
    // at the frame `frame` of its poses with margin (3 frames before and after, all three speeds): the place, the way to throw and the frame.
    static bool HoldForRound(const std::vector<NavLine>& lines, const std::vector<NavLine>& track, const std::vector<FoePose>& poses, s32 lap, const std::function<s32(s32, s32)>& camOf, const std::function<bool(s32, s32)>& reachable,
                             s32 bx, s32 by, const std::vector<std::pair<s32, s32>>& muds, s32& x, s32& y, bool& left);
    // His grenade thrown from (x, y) facing `left` at speed100 meets the box of a flying Slig at foeX, foeY (drawn y): in
    // how many frames, and how far from him it bursts
    static bool GrenadeMeetsBox(s32 x, s32 y, bool left, s32 speed100, s32 foeX, s32 foeY, s32& frames, s32& burstOff);
    // The blast of one (a small one: half an explosion's box) about where it went off, against a thing's box
    static constexpr s32 kBlastX = 30;
    static constexpr s32 kBlastUp = 30;
    static constexpr s32 kBlastDown = 15;

    // A Slig shoots what is on its level and in front of it (see kLevelOver). This far over a Slig's floor the
    // flying Slig is off its level.
    static constexpr s32 kOver = 60;
    // What is on a Slig's level: the flying Slig's point from this far over the Slig's floor to this far under
    // it. Its box is from 23 over its point to 8 under, a Slig's from 38 over its floor to 2 over (read from
    // the game in the Barracks' path 1), and a Slig shoots what has its middle no lower than the Slig's feet
    // and its bottom no higher than the Slig's head: from 46 over the floor to 5 under. With a little to spare.
    static constexpr s32 kLevelOver = 52;
    static constexpr s32 kLevelUnder = 10;

    // Where to throw from at a Slig that stands at x on a floor that goes from x1 to x2, off its level, and where
    // and when the grenade then comes down: the likeliest first. From just under an end of the floor the Slig
    // is near, a little way out from it: the grenade goes up over the edge and comes down on the floor (nothing
    // on that floor sees the flying Slig there, nor does a Slig of the floor above). Then from over its head,
    // to either side.
    struct Shot final
    {
        s32 mX = 0;
        s32 mY = 0;
        bool mFaceLeft = false;
        s32 mLandX = 0;
        s32 mFrames = 0;
        // Where it waits for the moment to throw, off the Slig's level: the place itself, or under it
        s32 mWaitX = 0;
        s32 mWaitY = 0;
        // How much nearer the Slig it may throw from, for the grenade to come down that much further on (from
        // under the end of a floor: up to where its own side is still clear of the floor's end, and the
        // grenade, which is level with the floor a pixel or two out from it, still gets over the edge)
        s32 mNearer = 0;
    };
    static std::vector<Shot> Shots(s32 sligX, s32 floorY, s32 floorX1, s32 floorX2);
    // Where it pulls a lever from: action, at rest and facing it, with the lever one to two cells ahead and not
    // much over or under it, takes it to the lever and pulls. The lever stands at x on the floor floorY (its
    // box is from 38 over the floor to it). From its left, or from its right.
    static Shot LeverPull(s32 leverX, s32 floorY, bool fromRight);
    static constexpr s32 kLeverAlong = 46;
    static constexpr s32 kLeverOver = 23;
    // How far under the floor and out from its end the throw from under it is made, and how near that end the
    // Slig has to be for it
    static constexpr s32 kUnder = 12;
    static constexpr s32 kWaitUnder = 36;
    static constexpr s32 kOut = 40;
    static constexpr s32 kOutLeast = 20;
    static constexpr s32 kNearEnd = 90;
};

} // namespace BotAe
