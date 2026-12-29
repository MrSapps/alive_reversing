#pragma once

#include "../Action.hpp"
#include "../../World/AirThings.hpp"

// With a brew in him his next fart is a cloud that hangs where he lets it go and blows up by itself (EvilFart: 220 frames later), with all that is near. He goes to a
// cell by the thing, or on the floor right below it, lets it go, runs back along the floor and waits until the thing is gone: it needs no chant, so an orb on his screen is nothing to it, as a flight
// (Fly) it would end. How near is near enough and how far is far enough is the game's answer: each is a way of its own.
// May know: the brew machines and what can be blown up (WorldView::Air), the map's cells and ways, the key. About 90 lines.
namespace BotCore {

class LeaveFart final : public Action
{
public:
    explicit LeaveFart(const AirTarget& target) : mTarget(target) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {HasBrew()}; }
    Facts ExpectedResult() const override { return {Dead(mTarget.mId), Changed(NumberOfGuid(mTarget.mGuid)), HasBrew(false)}; }
    Lines InputToPerform(const WorldView& view) const override;
    std::size_t GaitsPerWay() const override { return 2; } // (how far he runs back)
    bool IsHeard() const override { return true; }
    u32 TakesSlig() const override { return mTarget.mSlig ? mTarget.mId : 0; }
    s32 Cost(const Bot::NavGraph&) const override { return kDearer * kRoughCost; }
    std::string Text() const override { return "Leave a fart by #" + std::to_string(mTarget.mId); }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    static const s32 kDearer = 3; // search: after a flight at the same thing (Fly::Cost)
    AirTarget mTarget;
};

} // namespace BotCore
