#pragma once
// Shared by the BotTests*.cpp files: what more than one test builds its scene from.
#include <iostream>
#include <gtest/gtest.h>
#include <cmath>
#include "Bot/Moves/Pilot.hpp"
#include "Bot/World/Domain.hpp"
#include "Bot/World/World.hpp"
#include "data_conversion/relive_tlvs.hpp"

using namespace Bot;

// ---- Goap ----

// ---- NavGraph ----

inline NavLine Line(s32 x1, s32 y1, s32 x2, s32 y2, s32 type)
{
    NavLine l;
    l.mX1 = x1;
    l.mY1 = y1;
    l.mX2 = x2;
    l.mY2 = y2;
    l.mType = type;
    return l;
}

inline NavFeature Feature(FeatureKind kind, s32 x1, s32 y1, s32 x2, s32 y2)
{
    NavFeature f;
    f.mKind = kind;
    f.mX1 = x1;
    f.mY1 = y1;
    f.mX2 = x2;
    f.mY2 = y2;
    return f;
}

// ---- Regions and the planning domain ----

inline Entity MakeEntity(EntityKind kind, u32 id, s32 x1, s32 y1, s32 x2, s32 y2)
{
    Entity e;
    e.mKind = kind;
    e.mId = id;
    e.mX1 = x1;
    e.mY1 = y1;
    e.mX2 = x2;
    e.mY2 = y2;
    return e;
}

// ---- Pilot ----

// ---- What the Mudanchee vault's path 5 took ----

// ---- A Paramite that is played: its way, its floors, its rings ----

// ---- Wells ----

// ---- Foot switches that turn a gate over ----

// ---- AO (Rupture Farms) ----

inline const ThrowSpot::Kind kAllThrows[] = {ThrowSpot::eUp, ThrowSpot::eLob, ThrowSpot::eForward, ThrowSpot::eDown, ThrowSpot::eCrouched};

// ---- AO nav ----

// ---- AO saw ----

// ---- A fart that is flown (Feeco Depot) ----

// ---- Mudanchee Vault 5's express wells on the switch that is always on ----

// ---- A Slig that stands guard (the Slig Barracks' first path) ----

// ---- Flying mines ----

// ---- What Bonewerkz taught (the things that fall, the Sligs asleep, the shot's reach, the far flier) ----

// ---- Kept grenade flights and the switch zones over him ----

// ---- aosa h10: the Stock Yards' path 2 after h9 ----

// ---- Zulag 4's Sligs that turn where they stand ----

// ---- r15a: floors swapped with a Slig that comes after him (the Rupture Farms return's path 15, Slig#11006) ----

