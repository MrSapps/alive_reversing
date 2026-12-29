#pragma once

#include "../World/AirMap.hpp"
#include "../Ask/AskTypes.hpp"
#include <functional>
#include <memory>

// The keys of what he flies (his fart after a brew, a flying Slig he has taken over), the way SligPilot has a Slig's: by watching it. A direction speeds it up, let go it
// slows down by itself; the pilot lets go when it is faster than what is left of the way, and presses against it when it is much faster. A miss is mended the next turn.
// Its steps stand in the middle of Abe's line (Step::ByItsPilot), so what it flies is read from the game and not from the state the line is played by.
// May know: AirMap, what the game says he flies (Bot::FlownAt). About 270 lines (FlyerPilot.cpp).
namespace BotCore {

class FlyerPilot final
{
public:
    using Read = std::function<Bot::FlownAt()>;
    using Where = std::function<AirPoint()>;           // the point it is to come to, as it is now (what it goes for may walk)
    using HeldUp = std::function<void(const AirBox&)>; // told of each thing that held it up that the map did not have
    // The game's own word (GameSide::Flown); a unit test has its own
    static Read OfTheGame();
    // Come to rest at the point, by the map's way. Held up where the map has nothing, it bars that place and goes round, in the same try: so one question finds a way
    // that a row of keys chosen beforehand would need many for. Each try begins with the map as it was given
    static std::shared_ptr<Bot::BodyStep> To(const AirMap& air, const Where& where, const HeldUp& heldUp, const Read& read = OfTheGame());
    // (a flying Slig) Hang still, facing left or right
    static std::shared_ptr<Bot::BodyStep> Face(bool left, const Read& read = OfTheGame());
    // (a flying Slig) Say one word and be done when it is said
    static std::shared_ptr<Bot::BodyStep> Say(u32 key, const Read& read = OfTheGame());
    // Press a key anew every other turn (a throw, a lever: the game takes them as they are pressed) until the fact is true
    static std::shared_ptr<Bot::BodyStep> Tap(u32 key, const std::function<bool()>& until, s32 frames, const Read& read = OfTheGame());
    // The keys towards what is left of the way, given its speed (public for the unit tests)
    static u32 KeysFor(s32 restX, s32 restY, const Bot::FlownAt& at);
};

} // namespace BotCore
