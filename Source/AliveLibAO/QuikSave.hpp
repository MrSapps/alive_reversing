#pragma once

#include "../relive_lib/QuikSaveTypes.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "../relive_lib/data_conversion/SaveFile.hpp"
#include "Abe.hpp"
#include <memory>

class BaseMap;
class ResourceManager;
class SerializedObjectData;

namespace AO {

struct SaveData;

// What a death goes back to
struct RestartPoint
{
    // The "continue at last checkpoint" snapshot Abe takes when he passes a
    // continue point TLV. Abe's own state is restored synchronously via
    // mRestartPathAbeState (RestoreCheckpoint needs gAbe's fields updated
    // immediately, mid-respawn-motion, rather than deferred like everything
    // else - see RestoreCheckpoint). Every other live object gets the same
    // generic per-object snapshot/restore as the quicksave slot above, via
    // mRestartPathObjectData.
    QuicksaveWorldInfoBase mRestartPathWorldInfo;
    AbeSaveState mRestartPathAbeState;
    SwitchStates mRestartPathSwitchStates;
    PendingObjectRestoreData mRestartPathObjectData;
};

// AO's quicksave format, sharing PendingObjectRestoreData (TLV bly flags,
// via relive::QuiksaveAttribute) and QuicksaveWorldInfoBase (player position
// and progress counters) with AE - see relive_lib/QuikSaveTypes.hpp. AO has
// no zulags/meter bars/visited-level tracking, so unlike AE's own
// Quicksave_WorldInfo there's nothing AO-specific to add on top of the
// shared base.
//
// Per-object state is generic (see QuikSave::RestoreBlyData in QuikSave.cpp):
// every live object's VGetSaveState() gets called, and the base class
// default is a no-op, so only types that actually override it end up in
// the stream - currently Abe, plus the relive_lib GameObjects that already
// implement VGetSaveState/CreateFromSaveState identically for both engines
// (Grenade, TrapDoor, TimerTrigger, AbilityRing, ThrowableArray). AO's own
// enemy/NPC types don't implement it yet, so they keep whatever state
// their own VUpdate() naturally gives them on reload (freshly spawned from
// their TLV) - same as any AE object type that doesn't implement it either.
struct Quicksave final : PendingObjectRestoreData, RestartPoint
{
    // The manual/F5 quicksave: world info + switches + (via PendingObjectRestoreData)
    // TLV bly flags and per-object state.
    QuicksaveWorldInfoBase mWorldInfo;
    SwitchStates mSwitchStates;

    // The checkpoint there was when the quick save was made, which a load puts back: the one above goes on with the game that is played. With it
    // the save the pause menu writes (gSaveBuffer), which is of the same continue point; a world out of a file has none.
    std::shared_ptr<const RestartPoint> mRestartPointOfSave;
    std::shared_ptr<const SaveData> mMenuSaveOfSave;
};

class QuikSave final
{
public:
    static void DoQuicksave(BaseMap& map);
    static void LoadActive(BaseMap& map);
    // A file save_world wrote, made the active one, which is as it was if there is a problem with the text
    static SaveFile::Problem ActivateText(const std::string& text, SaveFile::Unversioned unversioned);
    // Keeps the active quicksave, and puts it back after a later one has replaced it
    static void StashActive();
    static void UnstashActive();
    static void StashStart();
    static void UnstashStart();
    static void SaveWorldInfo(QuicksaveWorldInfoBase& pInfo, BaseMap& map);
    static void RestoreWorldInfo(const QuicksaveWorldInfoBase& pInfo);
    // The variables outside any object are put back before the objects are made, since making them changes some
    static void RestoreWorldStatics(const SerializedObjectData& pData);

    // Deferred restore consumed by GoTo_Camera() via BaseMap::mPendingSaveRestore.
    // Restores per-object state (currently just Abe - see the Quicksave
    // comment above) then TLV bly flags. Named to match AE's own
    // QuikSave::RestoreBlyData, which does the same two-part job.
    static void RestoreBlyData(PendingObjectRestoreData& pSaveData, ResourceManager& resMan, BaseMap& map);

    // Checkpoint snapshot/respawn - see mRestartPath* fields above.
    static void SaveCheckpoint(BaseMap& map);
    static void RestoreCheckpoint(ResourceManager& resMan, BaseMap& map);
    // The end of RestoreCheckpoint, once its objects are made
    static void FinishDeathRestore();

public:
    static Quicksave gActiveQuicksaveData;
};

} // namespace AO
