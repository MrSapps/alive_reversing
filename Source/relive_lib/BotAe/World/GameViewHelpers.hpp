#pragma once
#include <array>
#include "../GameView.hpp"
#include "../BombCycle.hpp"
#include "../TrapCycle.hpp"
#include "../../GameObjects/TrapDoor.hpp"
#include "../Domain.hpp"
#include "../../GameObjects/IBirdPortal.hpp"
#include "../../BaseMap.hpp"
#include "../../BinaryPath.hpp"
#include "../../Collisions.hpp"
#include "../../data_conversion/relive_tlvs.hpp"
#include "../../Engine.hpp"
#include "../../GameType.hpp"
#include "../../GameObjects/BaseAliveGameObject.hpp"
#include "../../data_conversion/EnumSerialization.hpp"
#include "../../../AliveLibAE/Abe.hpp"
#include "../../../AliveLibAE/BrewMachine.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include "../../../AliveLibAO/Abe.hpp"
#include "../../../AliveLibAO/Bat.hpp"
#include "../../../AliveLibAO/ZBall.hpp"
#include "../../../AliveLibAO/FallingItem.hpp"
#include "../../../AliveLibAO/MovingBomb.hpp"
#include "../../../AliveLibAO/Rock.hpp"
#include "../../../AliveLibAE/FallingItem.hpp"
#include "../../../AliveLibAO/Slig.hpp"
#include "../../../AliveLibAO/Slog.hpp"
#include "../../../AliveLibAE/Mudokon.hpp"
#include "../../../AliveLibAE/Greeter.hpp"
#include "../../../AliveLibAE/UXB.hpp"
#include "../../../AliveLibAO/UXB.hpp"
#include "../../../AliveLibAE/Drill.hpp"
#include "../../GameObjects/GasCountDown.hpp"
#include "../../../AliveLibAE/MovingBomb.hpp"
#include "../../../AliveLibAE/MotionDetector.hpp"
#include "../../../AliveLibAE/Slig.hpp"
#include "../../../AliveLibAE/Glukkon.hpp"
#include "../../../AliveLibAE/EvilFart.hpp"
#include "../../../AliveLibAE/FlyingSlig.hpp"
#include "../../../AliveLibAE/Slog.hpp"
#include "../../GameObjects/BaseThrowable.hpp"
#include "../../GameObjects/ThrowableArray.hpp"
#include "../../../AliveLibAE/Fleech.hpp"
#include "../../../AliveLibAE/Paramite.hpp"
#include "../../../AliveLibAE/SlapLock.hpp"
#include "../../../AliveLibAE/SecurityDoor.hpp"
#include "../../../AliveLibAE/GameSpeak.hpp"
#include "../../../AliveLibAO/GameSpeak.hpp"
#include "../../../AliveLibAE/DDCheat.hpp"
#include "../../../AliveLibAO/Mudokon.hpp"
#include "../../../AliveLibAO/DDCheat.hpp"
#include "../../../AliveLibAO/MotionDetector.hpp"
#include "../../../AliveLibAO/Scrab.hpp"
#include "../../../AliveLibAO/Paramite.hpp"
#include "../../../AliveLibAO/SlingMudokon.hpp"
#include "../../../AliveLibAO/ChimeLock.hpp"
#include "../../../AliveLibAO/Elum.hpp"
#include "../../../AliveLibAO/BeeSwarm.hpp"
#include "../../../AliveLibAO/MeatSaw.hpp"
#include "../../../AliveLibAO/SecurityDoor.hpp"
#include "../../../AliveLibAO/SecurityClaw.hpp"
#include "../../SwitchStates.hpp"
#include "../../GameObjects/PlatformBase.hpp"
extern s16 gNumCamSwappers; // Engine.cpp

namespace BotAe {

bool TrackLeavesScreen(const NavInput& in, const NavFeature& mine);

s32 OpOf(relive::reliveSwitchOp op);

s32 DirOf(s32 grabDirection);

bool UxbOff(const relive::Path_TLV& tlv);

std::set<s32> CyclingTrapSwitches(BinaryPath& path);

void SligBeat(BinaryPath& path, s32 boundId, s32 sligX, s32 sligY, s32& beatMin, s32& beatMax, s32* turnMax = nullptr, bool forceNearest = false);

void SpawnerBeat(BinaryPath& path, s32 boundId, s32 sligX, s32 tlvY, s32& beatMin, s32& beatMax);

void BuildEntities(BinaryPath& path, World& world);

void MarkFliers(const NavInput& in, World& world);

void MarkFlierTargets(NavInput& in, const World& world);

void MarkRingSligs(NavInput& in, World& world);

void MarkLockerGates(const NavInput& in, World& world);

void MarkLockers(NavInput& in, World& world);

void MarkSlogPens(NavInput* in, World& world, bool bones);

void MarkParamiteCorners(NavInput* in, World& world);

void MarkBeeHoles(NavInput& in, World& world, bool ballFillsHole);

void MarkBallTriggers(NavInput& in, const World& world);

void MarkSpawnTraps(NavInput& in, const World& world);

// The floors of the Sligs a grenade is to be thrown at (Domain::GrenadeTargets): nothing is crossed onto one
// until its Slig is dead
// When a falling item falls next: 0 now, -1 not until its switch is on, and how often after that
template <typename Item>
static void FallerTiming(const Item& item, bool switchZeroCounts, RockAt& faller)
{
    const s32 state = static_cast<s32>(item.mState);
    const bool on = (switchZeroCounts || item.mSwitchId != 0) && SwitchStates_Get(item.mSwitchId);
    faller.mChasing = state == 3;
    faller.mEvery = item.mFallInterval;
    faller.mFallIn = state == 3 ? 0 : state == 2 ? std::max(0, item.mFallIntervalTimer - static_cast<s32>(sGnFrame)) : state == 4 || on ? item.mFallInterval : -1;
}

void MarkSleeperMines(NavInput& in, const World& world);

void MarkSlogMines(NavInput& in, const World& world);

void MarkAoTunnelSligs(NavInput& in, const World& world);

void MarkAoSligPairs(NavInput& in, const World& world);

void MarkFeecoDropSligs(NavInput& in, const World& world);

void MarkAoKennels(NavInput& in, const World& world);

void MarkSentries(NavInput& in, const World& world);

void MarkZoneSlogs(NavInput& in, const World& world);

void MarkPlateWebs(NavInput& in, const World& world);

void MarkGrenadeTargets(NavInput& in, const World& world);

void MarkDrilledSlogs(NavInput& in, const World& world);

} // namespace BotAe
