#pragma once
#include "../../../Types.hpp"

namespace Bot {

// What the Glukkon he is in has told the Sligs of its floor, for the orders that take several: a lift worked for
// it, a Slog shot for it
struct GlukkonOrders final
{
    // Frames nothing more is said for
    s32 mQuiet = 0;
    // "Hey" has been said to the Slig that is to do it
    bool mHey = false;
    s32 mSaid = 0;
    bool mLogged = false;
    // A Slig has been told to come along ("Come here" once it listens: it follows from then on)
    bool mFollow = false;
    s32 mWaited = 0;
    // The frame the Slig's shots last began, whether the order for after them has been given, and the frame of
    // the last order to shoot
    // Frames the Slig has stood still more than two cells behind
    s32 mBehind = 0;
    s32 mFireFrame = -1000;
    bool mFireOrdered = false;
    s32 mOrderFrame = -1000;
    // (AE, saving them, the Brewery's path 15, Secret 27: where the Slig it has along is, -1 for none known. Only that one is
    // called again and told to shoot: "Hey" is heard by the Slig nearest it alone (Slig::HeardGlukkonToListenTo), and
    // called again when the nearest was another, the Slig of 1205..1420 came along instead of Slig#3008, which it then
    // shot, and was left walking its beat in his way back for the ring, s27 builds 20 to 22)
    s32 mFollowX = -1;
    // (and frames waited for the Slig to be shot to have its back to the one that shoots)
    s32 mFaceWaits = 0;
};

} // namespace Bot
