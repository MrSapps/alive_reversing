#pragma once

#include "../Planner/Facts.hpp"
#include <vector>

// The things the throwing actions work on, as the view lists them (WorldView::Givers, WorldView::Targets).
namespace BotCore {

static const s32 kMostGiven = 9; // packing: the number over his head has one digit (ThrowableTotalIndicator)
// A boom machine or a sack: it drops what he throws beside it. The game's rule, for both: none gives anything while one is on him or lies about, however few that is and of
// whatever kind (gThrowableArray->mCount: BoomMachine::VUpdate puts its button out, RockSack and MeatSack only shake). Who has one and wants three throws it away first (ThrowAway)
struct Giver final
{
    u32 mId = 0;
    std::vector<Cell> mStands;
    bool mSack = false; // it hangs over the cells: he jumps up at it, there is no button
    bool mLies = false; // no giver any more: what one gave lies there, or falls to there (a sack gives as soon as he runs into it, on his way or not)
    std::vector<s32> mThrough; // a sack: the map's jumps and drops that carry him through where it hangs (their first cells are stands too)
    Cell mAt = -1;             // mLies: the cell it lies in (-1: in the air still)
    s32 mGives = 1;            // how many he has once he has picked up what it gives
};
// A bomb he can turn on and off by hand (UXB), and the cells beside it from which he reaches it
struct Bomb final
{
    u32 mId = 0;
    u32 mStopKey = 0;
    s32 mX = 0;
    std::vector<Cell> mStands;
    std::vector<Cell> mHides; // where he is out of its blast (PlaceKind::eHide)
    bool mOn = true; // it blinks: whoever walks over it is blown up
    bool mTimed = false; // a timed one: turned on by hand it goes off by itself, with all that is near
};
// What a throw can do away with: a Slig, a mine, a UXB, a security orb, a sack of honey
struct Target final
{
    u32 mId = 0;
    u32 mStopKey = 0; // the number of its TLV's Guid: what a never names it by
    s32 mX = 0;       // where it is now, else its place in the path's data
    s32 mY = 0;
    bool mHalf = false;
    bool mSlig = false;
    bool mLive = true; // the game has an object of it now: what it has none of (its screen not loaded) no throw hits
    bool mHere = false; // it is made anew with its screen (an orb): thrown at from there only, where he stays
    bool mEats = false; // a Paramite: what is thrown is meat for it; a Slog where the sacks give bones
    u32 mFrees = 0;      // (a honey sack) the honey under it, the number of its Guid
    bool mForBeast = false; // (a honey sack) the beast is here and goes to that honey: it has to be there when the bees come, they take it then
    bool mFalls = false; // a honey sack: hit it falls, and its bees drive off a beast that eats there
    bool mAnyEats = false; // (a Slog) all of its screen go for it and one of them eats it: whichever, the others stand by
};
// What a chant with the ring's power does away with, and the screen it is on (NavGraph::CameraOf)
struct RingTarget final
{
    u32 mId = 0;
    u32 mStopKey = 0;
    u32 mScreen = 0;
};

} // namespace BotCore
