#pragma once

#include "../World/WorldView.hpp"
#include <vector>

// Who takes which of several wheels: the Mudokon and the wheel that are nearest to each other first, one that does what it is told before one that is to be
// soothed, until one wheel is left, which is his. Those that turn theirs already stay at them. And who can work a wheel or a lever he has no way to himself.
// Only the order of the offers: whether it gets there and turns it the game says.
// May know: the Mudokons, the wheels and the levers (WorldView). About 110 lines (Crew.cpp).
namespace BotCore {

struct Post final
{
    Mudokon mMud;
    Lever mThing; // the wheel, or a lever
};

class Crew final
{
public:
    // The posts of a set of wheels that are not manned yet, in the order they are manned in, and the wheel that is left for him (null: they are enough without him)
    static std::vector<Post> PostsOf(const WorldView& view, const Works& works, const Lever*& own);
    // Each wheel with a switch of its own, and each lever, that he has no way to and a Mudokon has
    static std::vector<Post> BeyondHim(const WorldView& view);
};

} // namespace BotCore
