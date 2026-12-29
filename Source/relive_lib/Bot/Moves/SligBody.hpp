#pragma once

#include "../World/GameSide.hpp"
#include "../World/GameView.hpp"
#include "../../data_conversion/guid.hpp"
#include <functional>

class BaseMap;

// The game's Slig that Abe drives (or the Glukkon: Read alone): found, read into the state the Ask's line players read (Ask::mReadBody), and asked whether the pad is its.
// May know: the game's Slig object and its motion enum (SligBody.cpp only). Nothing is reckoned: every fact is the game's own, read now.
namespace BotCore {

class SligBody final
{
public:
    // The game's object of the Slig the map's TLV (by its Guid) made, or none: its own id is what the Ask names it by (Ask::mDriven)
    static Guid ObjectOf(const Guid& tlvGuid);
    // The body as the line steps read it: his place, facing, health, and its own motion in mMotion (the game's own enum). mValid is false when it is gone.
    static Bot::AbeState Read(BaseMap& map, const Guid& object);
    static std::function<Bot::AbeState(BaseMap&)> Reader(const Guid& object);
    // The pad is the Slig's and it is up to it: the game's own test for a player controlled Slig (controlled, and health over 0, which
    // Brain_Possessed gives it about 70 frames after the take-over, AliveLibAO/Slig.cpp:4190)
    static bool Held(const Guid& object);
    // The pad is its, up to it or not (a taken over Slig has no health for about 70 frames: the world takes it for dead then)
    static bool Controlled(const Guid& object);
    // Whether it is dead or gone
    static bool Gone(const Guid& object);
    // What the body is doing, by its motion enum: the classes the pilot steers by
    using Doing = Bot::SligDoing;
    static Doing DoingOf(s16 motion);
};

} // namespace BotCore
