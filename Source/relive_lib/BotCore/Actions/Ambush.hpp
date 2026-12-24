#pragma once

#include "../Action.hpp"

// A Slig whose beat leads over a bomb that is on walks into it by itself: he only has to be out of its sight until then. He goes to a ledge to hang from, or to
// another floor, the nearest first, and waits there until it is dead. Whether it comes by, and whether he is safe there, the game says.
// May know: the Slig's floor, the bomb, the ledges and the floors (View).
namespace BotCore {

class Ambush final : public Action
{
public:
    Ambush(const Sligger& slig, u32 bomb) : mSlig(slig.mId), mStopKey(slig.StopperKey()), mFloor(slig.mFloorCell), mBomb(bomb) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {Armed(mBomb)}; }
    Facts Changes() const override { return {Dead(mSlig), Changed(mStopKey)}; }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return "Hide until Slig#" + std::to_string(mSlig) + " walks into bomb#" + std::to_string(mBomb); }
    Cell EndCell(const View&, std::size_t) const override { return -1; }
    bool IsAMatterOfWhen() const override { return true; }
    static void Find(const View& view, Offers& offers); // each Slig with a bomb on its own floor

private:
    // The ways to where he hides, the nearest first; those that end with his hands on a ledge are hung from
    std::vector<std::vector<s32>> Hides(const View& view) const;
    u32 mSlig;
    u32 mStopKey;
    Cell mFloor;
    u32 mBomb;
};

} // namespace BotCore
