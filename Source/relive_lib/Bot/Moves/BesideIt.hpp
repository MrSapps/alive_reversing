#pragma once

#include "../Ask/AskTypes.hpp"
#include "../World/NavGraph.hpp"
#include "Pilot.hpp"
#include <functional>

// A step of Abe's: to the cell beside what lies there, on his side of it, and turned to it. Where it lies is asked of the game as the step begins: what a machine or a sack
// gives rolls on, and nobody knows before where it comes to rest. From there, crouched, the action key takes it, also from a cell he can not crouch in (the end of a floor
// he would climb down from).
// May know: the map, and the place it is told (ThrowFacts::ToPickUp).
namespace BotCore {

class BesideIt final : public Bot::BodyStep
{
public:
    using Where = std::function<bool(s32& x, s32& y, bool& half)>;
    BesideIt(const Bot::NavGraph& map, Where where, Bot::Gait gait = Bot::Gait::eWalk) : mMap(map), mWhere(std::move(where)), mGait(gait) {}
    void Start(const Bot::AbeState& abe) override;
    Bot::PilotStatus Step(const Bot::AbeState& abe, u32& bits) override;

private:
    const Bot::NavGraph& mMap;
    Where mWhere;
    Bot::Gait mGait;
    Bot::Pilot mPilot;
    bool mGoes = false; // there is such a cell
    bool mTurns = false; // he is there
    bool mFaceLeft = false;
};

} // namespace BotCore
