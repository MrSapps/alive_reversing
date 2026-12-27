#pragma once

#include "Types.hpp"
#include "nlohmann/json_fwd.hpp"
#include "Collisions.hpp"
#include "FatalError.hpp"
#include "PathData.hpp"
#include "PathInfoTypes.hpp"
#include "data_conversion/guid.hpp"
#include <map>

enum class ReliveTypes : s16;

namespace relive
{
    class Path_TLV;
}

struct PathSoundInfo final
{
    // Populated at load time (ResourceManager::LoadPaths) from sounds/<mSoundTheme>/
    // sound_info.json, not parsed directly out of this path's own path.json - every path
    // sharing a theme used to carry its own copy of these, so changing sound_theme without
    // also hand-updating them left them pointing at the previous theme's files.
    std::string mVhFile;
    std::string mVbFile;
    std::vector<std::string> mSeqFiles;

    // Which sounds/<theme>/ directory mVhFile/mVbFile/mSeqFiles live in - not necessarily this
    // path's own level (see data_conversion.cpp's GetLevelIdFromPathId use for AE's combined
    // "ender" levels). ResourceManager::LoadSoundFile resolves against this instead of
    // the current level, so a mod can reference any theme, including the base game's.
    std::string mSoundTheme;

    // TODO: Runtime only vars - move out when sound refactor done
    s32 mVabId = -1;
    std::vector<u8> mVhFileData;
    std::vector<u8> mBsqFileData;
};

using UP_Path_TLV = std::unique_ptr<relive::Path_TLV>;

struct TlvIterator;
struct TlvList final
{
    TlvList() = default;

    // Prevent copying
    TlvList(const TlvList&) = delete;
    TlvList& operator=(const TlvList&) = delete;

    // Allow moving
    TlvList(TlvList&&) = default;
    TlvList& operator=(TlvList&&) = default;

    std::vector<UP_Path_TLV> mTlvs;

    TlvIterator FirstIterator() const;
};

struct TlvIterator final
{
public:
    TlvIterator(relive::Path_TLV* tlv, const TlvList* list, std::size_t index)
     : mTlv(tlv), mTlvList(list), mIndex(index)
    {

    }

    TlvIterator Next_TLV() const
    {
        if (mTlvList && mIndex + 1 < mTlvList->mTlvs.size())
        {
            return TlvIterator(mTlvList->mTlvs[mIndex + 1].get(), mTlvList, mIndex + 1);
        }
        return Invalid();
    }

    relive::Path_TLV* GetTlv() const 
    {
        return mTlv;
    }

    template<typename T>
    T* GetTlv()
    {
        return static_cast<T*>(mTlv);
    }

    // Use when re-resolving a saved TLV id back to a TLV during save-state
    // load - fatals instead of silently continuing if the id no longer
    // resolves to a TLV of the expected type, since that means the save
    // data is corrupt/stale rather than something safe to route around.
    template<typename T>
    T* GetTlvChecked(ReliveTypes expectedType)
    {
        return static_cast<T*>(GetTlvCheckedImpl(expectedType));
    }

    bool IsValid()
    {
        return mTlvList != nullptr;
    }

    static TlvIterator Invalid()
    {
        return TlvIterator(nullptr, nullptr, 0);
    }

private:
    relive::Path_TLV* GetTlvCheckedImpl(ReliveTypes expectedType);

    relive::Path_TLV* mTlv = nullptr;
    const TlvList* mTlvList = nullptr;
    std::size_t mIndex = 0;
};

inline TlvIterator TlvList::FirstIterator() const
{
    relive::Path_TLV* pTlv = mTlvs.empty() ? nullptr : mTlvs[0].get();
    return TlvIterator(pTlv, this, 0);
}

class BinaryPath final
{
public:
    struct CamEntry final
    {
        s32 mX = 0;
        s32 mY = 0;
        s32 mId = 0;
        std::string mName;
        // AE: the Zulag the camera is in and how many Mudokons that area has ("zulag_number", "muds_in_area"): set when the camera loads its objects
        bool mHasArea = false;
        s32 mZulagNumber = 0;
        s32 mMudsInArea = 0;

        void AddTLV(UP_Path_TLV tlv)
        {
            mTlvs.mTlvs.emplace_back(std::move(tlv));
        }
        TlvList mTlvs;
        
    };

    BinaryPath(const std::string& jsonFileName, u32 pathId)
        : mJsonFileName(jsonFileName), mPathId(pathId)
    {
    }

    void CreateFromJson(nlohmann::json& pathJson);
    void SetLevelInfo(const nlohmann::json& levelInfoJson);

    // The camera grid: cameras across and down, and a camera's size in game units (path.json "x_size", "y_size", "grid_width", "grid_height")
    relive::PathData* Geometry() { return &mGeometry; }
    s32 CamsX() const { return mXSize; }
    s32 CamsY() const { return mYSize; }
    PathThrowable Throwable() const { return mThrowable; }
    // AO: the Elum does not follow Abe into this path (path.json map "kills_elum")
    bool KillsElum() const { return mKillsElum; }
    const LevelInfo& GetLevelInfo() const { return mLevelInfo; }

    u32 GetPathId() const
    {
        return mPathId;
    }

    const char* CameraName(s32 x, s32 y) const
    {
        for (auto& cam : mCameras)
        {
            if (cam && cam->mX == x && cam->mY == y)
            {
                return cam->mName.c_str();
            }
        }
        return nullptr;
    }

    u32 CameraNameAsInteger(const char* pCamName) const
    {
        if (!pCamName)
        {
            // CameraName() found no camera at that grid position
            ALIVE_FATAL("Can't get the number of a camera that doesn't exist");
        }

        if (pCamName[1] != 0)
        {
            // Handle 10-99
            return 1 * (pCamName[1] - '0') + 10 * (pCamName[0] - '0');
        }
        else
        {
            // Handle 0-9
            return 1 * (pCamName[0] - '0');
        }
    }

    TlvIterator TlvById(const Guid& id);
    // The TLV whose first object has this id (Guid::FromTlvId), null when none has
    relive::Path_TLV* TlvOfFirstObject(const Guid& objectId);

    // Makes every TLV spawnable again, as when the path was freshly loaded: objects that removed
    // themselves for good (a slam door that opened) leave theirs flagged as spawned
    void ClearSpawnedFlags();
    // The TLVs reset while their camera was loaded are made again by the next screen change
    // Except the TLVs given
    void ClearResetThisVisitFlags(const std::vector<const relive::Path_TLV*>& except = {});

    CamEntry* CameraAt(s32 x, s32 y)
    {
        for (auto& cam : mCameras)
        {
            if (cam && cam->mX == x && cam->mY == y)
            {
                return cam.get();
            }
        }
        return nullptr;
    }

    TlvIterator TlvsForCamera(s32 x, s32 y)
    {
        for (auto& cam : mCameras)
        {
            if (cam && cam->mX == x && cam->mY == y)
            {
                return cam->mTlvs.FirstIterator();
            }
        }
        return TlvIterator::Invalid();
    }

    std::vector<std::unique_ptr<CamEntry>>& GetCameras()
    {
        return mCameras;
    }

    std::vector<PathLine>& GetCollisions()
    {
        return mCollisions;
    }

    const std::shared_ptr<PathSoundInfo>& GetSoundInfo() const
    {
        return mSoundInfo;
    }

    std::shared_ptr<PathSoundInfo>& GetSoundInfo()
    {
        return mSoundInfo;
    }

    // A hash of what lies where: the collision lines, the screens, and each TLV's kind and rectangle. What the TLVs say (switches, times) is not in it
    std::string LayoutHash() const;

    const std::string& JsonFileName() const
    {
        return mJsonFileName;
    }

private:
    std::string mJsonFileName;
    std::vector<std::unique_ptr<CamEntry>> mCameras;
    std::map<Guid, relive::Path_TLV*> mByFirstObject; // made when it is first asked for
    std::vector<PathLine> mCollisions;

    // TODO: Don't make this a ptr, just done for now because SND_Load_VABS keeps a ptr to it
    std::shared_ptr<PathSoundInfo> mSoundInfo;
    u32 mPathId = 0;
    relive::PathData mGeometry = {};
    s32 mXSize = 0;
    s32 mYSize = 0;
    PathThrowable mThrowable = PathThrowable::eNone;
    bool mKillsElum = false;
    LevelInfo mLevelInfo;
};
