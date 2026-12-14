#pragma once

#include "../Types.hpp"
#include <functional>
#include "NavGraph.hpp"
#include <vector>

namespace Bot {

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

} // namespace Bot
