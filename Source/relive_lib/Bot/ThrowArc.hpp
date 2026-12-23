#pragma once

#include "Domain.hpp"
#include "../GameObjects/Grenade.hpp"
#include "NavGraph.hpp"
#include <vector>

namespace Bot {

// How a thrown rock flies. Not found by trying: where it leaves the hand and how fast, for each kind of throw,
// was measured in the game (the table in ThrowArc.cpp), and from there on a rock only falls and bounces, so
// its place on every frame is known before it is thrown. A mine goes off when the rock's box touches its own,
// which is while the rock is up to a dozen pixels over the mine's floor: higher than that it flies over.
class ThrowArc final
{
public:
    struct Point final
    {
        s32 mX = 0;
        s32 mY = 0;
    };

    struct Flight final
    {
        // Where the rock is at the end of each frame after it leaves the hand
        std::vector<Point> mPoints;
        // The frame the mine aimed at goes off, or -1
        s32 mHit = -1;
        // Whether it goes off whatever frame the mine's light is at (its box is a little wider with the light on)
        bool mSure = false;
        // A grenade of AE's came up under a floor on its way: where it goes from there is not known well
        bool mUnder = false;
    };

    // A throw from a cell (its middle, its floor). With a mine to aim at (its cell's middle, its floor), the
    // rock bounces off it as it sets it off.
    static Flight Throw(const NavInput& in, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, const Point* mine = nullptr);
    // The same, worked out once per path and then looked up (NavGraph::Throws)
    static Flight Throw(const NavGraph& nav, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, const Point* mine = nullptr);

    // A grenade thrown from a cell, to where it lies when its fuse has run down (the last point): it goes off
    // there. AE's comes back down off a floor it flies up under; AO's goes through it.
    // fuse: the frames it flies for. Held in the hand before it is thrown its fuse runs on, so it flies for that
    // many fewer and may go off in the air.
    // off: the boxes of the things it comes back off (BoxOf). A grenade does not go through what a blast can hurt
    // (Grenade::OnCollision_BounceOff): met within 12 of a side it is put back where it was and sent back along
    // at half the speed, else put back and sent back up or down at half the speed; each frame it is on the box.
    struct Box final
    {
        s32 mX1 = 0;
        s32 mY1 = 0;
        s32 mX2 = 0;
        s32 mY2 = 0;
    };
    // The box of a security orb at (x, y), from what its box is about it at full scale (World::mOrbBox)
    static Box BoxOf(s32 orbX, s32 orbY, bool half, const s32* about);
    // Whether a grenade's flight meets a box on its way (by its own box, as FlyGrenade looks for the boxes it comes back off):
    // for AO's claw, which swings, the box of all it covers as it swings (World::mClawBox). Met at
    // the edge of that, it may come back off it or go on by, as the claw is when it gets there: no throw to count on either way.
    static bool Meets(const Flight& flight, const Box& box, bool half);
    // skipVoid (AO): over the gap between screens as the game has it (AoVoidSkipX). On for every grenade: without it a throw
    // that leaves the screen was taken to land in the gap, by a floor's end there. The Rupture Farms return's path 4: "a grenade
    // for Slig#4004 ... from 2563,773, throw 0, to go off at 2693", past camera 4's edge of 2663; it came down at 3531 on
    // camera 5. (Zulag 3's path 5, the run that made this optional, failed the same without it.)
    static Flight Grenade(const NavInput& in, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, s32 fuse = kFuse, const std::vector<Box>* off = nullptr, bool skipVoid = true);
    // The same, worked out once per path and then looked up (NavGraph::Throws). The reference holds until the
    // graph is built again or NavGraph::DropGrenades is called.
    static const Flight& Grenade(const NavGraph& nav, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, s32 fuse = kFuse, const std::vector<Box>* off = nullptr, bool skipVoid = true);

    // AO: the mines (each its x and y as the game has it) a rock thrown from a cell (its middle, its floor) sets off, by
    // their place in mines, in the order it meets them: as AO's Rock flies once thrown (Rock::InTheAir in its bouncing
    // state: off a floor at half the speed if it comes down at 5 or more, else on down through it; off a wall at half the
    // speed) and comes back off each mine it meets (Rock::OnCollision: back along if it came from beside it, else back up,
    // at half the speed), which sets that one off. The mines blink between two shapes, four frames each, all together
    // (AO's Mine): phase is where in that eight-frame round the throw starts.
    static std::vector<s32> RockMines(const NavInput& in, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, const std::vector<Point>& mines, s32 phase);
    // The mines it sets off whatever the phase (worked out once per path for each set of mines: NavGraph::Throws)
    static std::vector<s32> RockMinesSure(const NavGraph& nav, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, const std::vector<Point>& mines);
    // Of 16 tries (each phase, with the mines in their order and the other way round), how many set off each mine. Of two
    // mines the rock meets at once the game sets off the one first in its list of things (Rock::OnCollision), and that
    // list's order is not the map's: it is the order things were made in, shuffled as others die. (Memoized as
    // RockMinesSure is.)
    static std::vector<s32> RockMinesCounts(const NavGraph& nav, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, const std::vector<Point>& mines);

    // Whether a rock there sets off a mine at (x, floor y): sure is on any frame of the mine's light, not sure is
    // on some
    static bool SetsOff(const Point& rock, s32 mineX, s32 mineY, bool half, bool sure);

    // The frame of a flight on which another mine would go off, or -1
    static s32 HitFrame(const Flight& flight, s32 mineX, s32 mineY, bool half, bool sure);

    // Whether the rock's box is on the mine's: it bounces off as the mine goes off
    static bool Touches(const Point& rock, s32 mineX, s32 mineY, bool half, bool sure);

    // Whether the mine's own look-out finds the rock: within its sides and not far over or under its floor
    static bool Sees(const Point& rock, s32 mineX, s32 mineY, bool half, bool sure);

    // How near a mine's blast kills: along its floor, and up and down from it (full scale). The game's box is
    // 113 by 50 about the mine, and it is where Abe stands that has to be in it.
    static const s32 kBlastX = 118;
    static const s32 kBlastY = 55;
    // AO's grenade: the frames it flies and lies before it goes off (its fuse is 90 from when the throw is
    // begun), and how near a mine its blast sets it off and kills (the game's box grows to 60 either side, 60 up
    // and 30 down, and it is the boxes that have to touch)
    // From the first press of throw to the grenade leaving the hand (8 held, then 6 for the throw): the bot's own presses
    static const s32 kThrowBeginToRelease = 14;
    static const s32 kFuse = ::Grenade::kExplodeCountdown - kThrowBeginToRelease;
    static const s32 kGrenadeReach = 45;
    static const s32 kGrenadeKillX = 85;
    static const s32 kGrenadeKillUp = 70;
    static const s32 kGrenadeKillDown = 95;

private:
    static Flight Fly(const NavInput& in, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, const Point* mine, bool sure);
    // AO's grenade: thrown like the rock, but it comes to rest and goes off when its fuse has run down, and its
    // blast sets off the mines in it. mHit is then the last frame.
    // at: where it is put
    static bool LandsOn(const NavLine& floor, double fromY, double toY, double* at = nullptr);
    static Flight FlyGrenade(const NavInput& in, s32 x, s32 y, bool half, bool left, ThrowSpot::Kind kind, const Point* mine, s32 fuse = kFuse, const std::vector<Box>* off = nullptr, bool skipVoid = true);
};

} // namespace Bot
