#pragma once

#include "../Action.hpp"

// A Slig whose beat leads over a bomb walks into it by itself when it is on. From a ledge he can hang from as long as he likes he goes up to the bomb when nobody
// is about, turns it on (Defuse's keys), goes back to a ledge and hangs there until the Slig is dead, all in one line: when to go is the ask's start. On a screen
// with no such ledge he goes up from another floor and stands on one after.
// A hunter (a Slog asleep) with a timed bomb on its floor: he turns the bomb on and goes off along that floor, as far as its screen goes (the bomb is gone with
// its screen), until the game says the hunter is dead. From which cell he lives through it the game says.
// May know: the Slig's floor, the bomb and the ledges (WorldView).
namespace BotCore {

class Ambush final : public Action
{
public:
    Ambush(const Sligger& slig, u32 bomb) : mSlig(slig.mId), mStopKey(slig.StopperKey()), mBomb(bomb) {}
    Ambush(const Hunter& hunter, u32 timed) : mSlig(hunter.mId), mStopKey(NumberOfGuid(hunter.mGuid)), mBomb(timed), mAt(hunter.mCell) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return mAt >= 0 ? Facts{} : Facts{In(Who::Abe(), {PlaceKind::eHide, mBomb})}; }
    Facts ExpectedResult() const override { return {Dead(mSlig), Changed(mStopKey)}; }
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return (mAt >= 0 ? "Blow up hunter#" + std::to_string(mSlig) + " by timed bomb#" : "Hide until Slig#" + std::to_string(mSlig) + " walks into bomb#") + std::to_string(mBomb); }
    Cell EndCell(const WorldView&, std::size_t) const override { return -1; }
    std::size_t GaitsPerWay() const override;
    bool IsAMatterOfWhen() const override { return true; }
    static void Find(const WorldView& view, PossibleActions& offers); // each Slig with a bomb on its own floor
    static void FindTimed(const WorldView& view, PossibleActions& offers); // each hunter with a timed bomb on its own floor

private:
    u32 mSlig;
    u32 mStopKey;
    u32 mBomb;
    Cell mAt = -1; // (a timed bomb's) the hunter's cell: he goes off along the floor away from it and stays on the bomb's screen
};

} // namespace BotCore
