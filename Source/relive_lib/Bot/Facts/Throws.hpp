#pragma once

#include "../NavGraph.hpp"
#include <functional>
#include <optional>
#include <vector>
#include "../../GameObjects/ThrowStep.hpp"

namespace Bot {

// What a thrown thing does in Oddysee (AO). There is no copy of the game's physics here: the flight runs the very functions the
// game's own objects run each frame (Rock::StepInTheAir, Grenade::StepInTheAir, Meat::StepInTheAir, and what they do to a thing
// they hit: ThrowBody::BounceBackFrom, Grenade::BounceOff) over the map the bot has read, with the game's tables (kThrowVelocities,
// kThrowableGravity, Grenade::kExplodeCountdown). So a point here is the point the game has on that frame, and a change in the
// game's code changes it here.
//
// AO has no bone: a bone is thrown in AE only.
//
// Not looked at: what it hits that is not the map (a mine, a Slig, an orb, a claw: the caller holds what it wants it to meet
// against the points) and what moves (a lift, a trap door).
class Throws final
{
public:
    enum class Kind
    {
        eRock,
        eGrenade,
        eMeat,
    };

    // The game's mThrowDirection: how Abe aims. 0 a lob (back and up), 1 up, 2 forward, 3 down, 4 crouched, 5 crouched with meat.
    static const s32 kAims = 6;

    struct Point final
    {
        s32 mX = 0;
        s32 mY = 0;
    };

    enum class End
    {
        // The frames asked for ran out with it still on its way
        eFlying,
        // A grenade whose fuse ran down: it goes off at the last point
        eBursts,
        // Meat: it came down on a floor and stays there, at the last point
        eLands,
        // A rock that came down on a floor too slowly to bounce, or fell faster than the game lets it fly: it goes on down
        // and is gone. The last point is where it was.
        eFallsAway,
    };

    struct Path final
    {
        // Where it is at the end of each frame: the first is where it leaves the hand, the next after each frame the game
        // updates it
        std::vector<Point> mPoints;
        // The same with what is behind the whole numbers: where it is to the fraction of a pixel, as the game's fixed point has it
        struct Exact final
        {
            f64 mX = 0.0;
            f64 mY = 0.0;
        };
        std::vector<Exact> mExact;
        End mEnd = End::eFlying;
        // A grenade that came to rest slid on to the end of its floor: where it goes from there is not followed
        bool mSlidOffTheEnd = false;
        // The frame (an index into mPoints) of each floor or wall it bounced off or came to rest on
        std::vector<s32> mMet;
        // The things the question was answered with: the frame it met each at, and its id
        struct Hit final
        {
            s32 mFrame = 0;
            s32 mId = 0;
        };
        std::vector<Hit> mHit;
    };

    // The thing a body meets (its id and its box), asked of the caller after each frame as the game asks its objects
    // (CheckPlatformCollision): "at frame n, with the body here, what does it meet?" Answered, the body is bounced off it as the
    // game's OnCollision of the kind does it (a grenade within 12 of its side back along, else up or down; a rock and meat
    // back along or up or down), at half the speed.
    struct Meeting final
    {
        s32 mId = 0;
        ThrowBox mBox;
    };
    using Question = std::function<std::optional<Meeting>(s32 frame, const Point& at)>;

    // How fast an aim sends a thing out of the hand, full scale, facing right
    struct Speed final
    {
        s32 mX = 0;
        s32 mY = 0;
    };
    static Speed OutOfTheHand(s32 aim);

    // How far from where Abe stands (his middle, his feet) it leaves the hand, full scale, facing right: where the throw's
    // animation frame has its point (read from the animation, not in the game's code)
    static Point ReleasePoint(s32 aim);

    // The pull down, a pixel a frame faster each frame
    static s32 Gravity();

    // A grenade's fuse: the frames it is counted down for from when it was picked up
    static s32 Countdown();

    // From here, this kind, this aim: its path frame by frame against the map, until it bursts or lands or `frames` have gone.
    // ask: what it meets besides the map, or none for the pure path. (Meat is asked after every frame in the air.)
    // (x, y): where Abe stands, half: on the far plane (half scale), left: facing left.
    // countdown: a grenade's fuse as it leaves the hand: Countdown() less the frames from the one it was made on to the one it is thrown on, both counted (made on 64, thrown on 76: 13 less). Measured in the game.
    static Path Fly(const NavInput& in, Kind kind, s32 aim, s32 x, s32 y, bool half, bool left, s32 frames, s32 countdown = Countdown(), const Question* ask = nullptr);
};

} // namespace Bot
