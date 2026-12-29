#pragma once

#include "../../Types.hpp"

// Abe as the bot sees him: the pad buttons, what he is doing and going through, his state. Apart from GameView.hpp so that Pilot.hpp and the look-ahead's
// types need no World.hpp.
namespace Bot {

// Pad buttons, the same bits as InputCommands (checked in GameView.cpp), so the game neutral parts of the bot need
// none of the games' headers
namespace Btn {
enum : u32
{
    eUp = 1u << 0,
    eDown = 1u << 1,
    eLeft = 1u << 2,
    eRight = 1u << 3,
    eRun = 1u << 4,
    eAction = 1u << 5,
    eSneak = 1u << 6,
    eThrow = 1u << 7,
    eHop = 1u << 8,
    eFartOrRoll = 1u << 9,
    eSpeak1 = 1u << 10,
    eSpeak2 = 1u << 11,
    eSpeak3 = 1u << 12,
    eSpeak4 = 1u << 13,
    eSpeak5 = 1u << 14,
    eSpeak6 = 1u << 15,
    eSpeak7 = 1u << 16,
    eSpeak8 = 1u << 17,
    eChant = 1u << 18,
    eConfirm = 1u << 20,
};
} // namespace Btn

// What Abe is going into or through by his motion (observed, both games' motions map to these): what an up, a down or an
// action press is seen to have done
enum class Through : u8
{
    eNone,
    eDoor,
    eWell,
    eHoist,  // up to or down from a ledge, hanging, or a pull ring
    eLift,   // onto a lift's rope, or riding it
    eLever,
    ePickUp,
    eThrow,
    eMachine,   // a boom machine or a Brew machine
    eHandStone,
    eMount,     // onto or off AO's Elum
    eSlap,      // a slap at a UXB or a timed mine (AO: arms or disarms it)
    eWheel,     // turning a work wheel (Exoddus)
    eMineCar,   // into, in or out of a mine car (Exoddus)
};


// What Abe is doing, as far as steering him needs to know. Both games' motions map to these.
enum class Move : u8
{
    eIdle,     // standing still, takes any input
    eCrouch,   // crouched and still
    eHang,     // hanging from a ledge: up climbs, down drops
    eLiftIdle, // holding a lift's rope
    eTurn,
    eWalk,
    eRun,
    eSneak,
    eRoll,
    eAir,  // hopping, jumping or falling
    eDead, // dying or dead
    eBusy, // anything else that has to play out (landing, speaking, a lever, a door, a well...)
};

const char* MoveName(Move move);

struct AbeState final
{
    bool mValid = false;
    // World pixels, and the same in 16.16 fixed point
    s32 mX = 0;
    s32 mY = 0;
    s32 mXFp = 0;
    s32 mYFp = 0;
    s32 mVelXFp = 0;
    s32 mVelYFp = 0;
    bool mFacingLeft = false;
    bool mHalfScale = false;
    Move mMove = Move::eBusy;
    // The game's own motion number and animation frame
    s16 mMotion = 0;
    s16 mAnimFrame = 0;
    bool mOnGround = false;
    // He pulls himself up onto a ledge: he has its floor already and does not stand on it yet (observed)
    bool mPullsUp = false;
    // He lets himself down from a ledge to hang from it (AO's Motion_65_LedgeDescend): on his feet no more, and not hanging yet
    bool mLetsDown = false;
    // The top of what can be hit of him now (his bounding rectangle)
    s32 mTop = 0;
    // and the rest of it
    s32 mBoxX1 = 0;
    s32 mBoxX2 = 0;
    s32 mBoxBottom = 0;
    s32 mHealthFp = 0;
    s32 mLevel = 0;
    s32 mPath = 0;
    s32 mCamera = 0;
    u32 mFrame = 0;
    // A camera change, a door's fade or a movie is under way: nothing to steer
    bool mTransition = false;
    // The game's own ender has taken over (AO::GameEnderController, past its wait for its switch): the ending plays, whatever he does or is done to him now
    bool mGameEnds = false;
    // He rides a beast (AO's Elum): the pad steers it, his place and move are its, and he does nothing on foot
    bool mRiding = false;
    // What his motion takes him into or through (observed)
    Through mThrough = Through::eNone;
    // He chants (both games' chant motion and its end, or turns into the Shrykull by it; observed, as a chant held may not start one)
    bool mChanting = false;

    // Twice the width of a grid cell in pixels (cells are 12.5 pixels at half scale)
    s32 Grid2() const
    {
        return mHalfScale ? 25 : 50;
    }

    // On a floor and not hung from its edge (hanging, the game still has the ledge's line as his)
    bool OnHisFeet() const
    {
        return mOnGround && mMove != Move::eHang && !mPullsUp && !mLetsDown && mThrough != Through::eWell;
    }

    bool Hangs() const
    {
        return mMove == Move::eHang;
    }

    bool Settled() const
    {
        return mMove == Move::eIdle || mMove == Move::eCrouch || mMove == Move::eHang || mMove == Move::eLiftIdle;
    }
};

} // namespace Bot
