#pragma once

#include "Types.hpp"
#include "Factory.hpp"
#include "MapWrapper.hpp"
#include <string>
#include <vector>

// Records what the level data makes, for the automation commands spawn_record and spawn_snapshot (see
// Automation.hpp). The editor's placement work (Source/Tools/editor/REFACTOR_PLAN.md, stage 8) measures
// against it: the same dump before and after a change shows exactly which object moved or changed.
//
// It watches the factory (relive::Factory::ISpawnObserver), so it sees every object a TLV makes, the ones
// made along with it (a door's flame, a boom machine's pipe) too, and changes nothing in how they are made.
class SpawnDump final : public relive::Factory::ISpawnObserver
{
public:
    explicit SpawnDump(relive::Factory& factory);
    ~SpawnDump() override;

    // The camera a start has asked for; the objects made from now on are made by loading it (and the ones
    // next to it, which load with it), and the lines say so.
    void SetContext(EReliveLevelIds level, s32 path, s32 camera);

    // The objects made since the last call, as they are a frame after being made: position, and standing on a line.
    void Snapshot();

    // The lines, sorted, so that two runs of the same script give the same text.
    std::string Text() const;

    // relive::Factory::ISpawnObserver
    void BeforeTlvObject() override;
    void AfterTlvObject(relive::Path_TLV* pTlv, const Guid& tlvInfo, relive::Factory::LoadMode loadMode) override;

private:
    struct Entry final
    {
        std::string mLevel;
        s32 mPath = 0;
        s32 mCamera = 0;
        std::string mTlvId;
        std::string mTlvType;
        s32 mTlvX = 0;
        s32 mTlvY = 0;
        s32 mTlvW = 0;
        s32 mTlvH = 0;
        std::string mObjectId;
        std::string mClass;
        s32 mObjectType = 0;
        // As the constructor leaves the object
        bool mHasPosition = false;
        f64 mX = 0;
        f64 mY = 0;
        f64 mScale = 0;
        bool mFlipX = false;
        std::string mAnim;
        // -1: not a character that can stand on one
        s32 mOnLine = -1;
        // A frame later
        bool mHasLater = false;
        bool mAlive = false;
        f64 mLaterX = 0;
        f64 mLaterY = 0;
        s32 mLaterOnLine = -1;
    };

    relive::Factory& mFactory;
    std::string mLevel;
    s32 mPath = 0;
    s32 mCamera = 0;
    s32 mFirstNew = 0;
    std::vector<Entry> mEntries;
    // Entries from here on have not had a Snapshot yet
    std::size_t mSnapshotFrom = 0;
};
