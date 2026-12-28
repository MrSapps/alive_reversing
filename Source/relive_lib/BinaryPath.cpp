#include "stdafx.h"
#include "BinaryPath.hpp"
#include <sstream>
#include "LevelColours.hpp"
#include <algorithm>
#include "FatalError.hpp"
#include "GameType.hpp"
#include "data_conversion/relive_tlvs_serialization.hpp"
#include "../AliveLibAO/Path.hpp"
#include "nlohmann/json.hpp"

#include <typeindex>

// mVhFile/mVbFile/mSeqFiles are filled in by the caller (ResourceManager::LoadPaths)
// from the theme's own sound_info.json once mSoundTheme is known - see PathSoundInfo.
static void from_json(const nlohmann::json& j, PathSoundInfo& s)
{
    j.at("sound_theme").get_to(s.mSoundTheme);
}
class ITlvAllocator
{
public:
    virtual ~ITlvAllocator() = default;
    virtual void Alloc(nlohmann::json& j, BinaryPath::CamEntry* pCamEntry) = 0;
};

template<typename TlvType>
class Allocator : public ITlvAllocator
{
public:
    Allocator() = default;

    void Alloc(nlohmann::json& j, BinaryPath::CamEntry* pCamEntry) override
    {
        auto tlv = std::make_unique<TlvType>();
        j.get_to(*tlv);
        pCamEntry->AddTLV(std::move(tlv));
    }
};


class TlvJsonTypeMap final
{
public:
    TlvJsonTypeMap()
    {
        PopulateTlvJsonMap();
    }

    void DeseralizeTlvJsonType(const std::string& name, nlohmann::json& j, BinaryPath::CamEntry* pCamEntry)
    {
        // This avoids a huge if if if chain in MSVC (compiler limit on huge if/else chains) and should
        // be a little faster at the expensive of more work at program start up.
        auto it = mTlvJsonMap.find(name);
        if (it != std::end(mTlvJsonMap))
        {
            it->second->Alloc(j, pCamEntry);
            
        }
        else
        {
            // ALIVE_FATAL("%s is not a known TLV type", name.c_str());
        }
    }

private:
    void PopulateTlvJsonMap()
    {
#define InsertTlvType(x) {std::string(x::kClassName), std::make_unique<Allocator<x>>()}

        mTlvJsonMap.insert(InsertTlvType(relive::Path_ShadowZone));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_SecurityOrb));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ContinuePoint));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_LiftPoint));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Dove));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_RockSack));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ZBall));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_FallingItem));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_PullRingRope));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_TimedMine));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Hoist));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_TrapDoor));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_LCDScreen));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Mine));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_InvisibleSwitch));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ElectricWall));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_BoomMachine));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_UXB));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_MeatSaw));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Lever));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Edge));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_BirdPortal));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_BirdPortalExit));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_LightEffect));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_MusicTrigger));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_SoftLanding));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_LiftMover));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_HintFly));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_TimerTrigger));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_FlintLockFire));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_HoneySack));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Bat));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_RollingBallStopper));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_RollingBall));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_MotionDetector));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_BellHammer));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_SligBoundLeft));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_SligBoundRight));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_SligPersist));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_BackgroundAnimation));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_MainMenuController));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ElumWall));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ElumStart));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_KillUnsavedMuds));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_InvisibleZone));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_StartController));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ScrabNoFall));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ScrabBoundLeft));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ScrabBoundRight));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_HoneyDripTarget));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ZSligCover));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_DeathDrop));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ChimeLock));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_LCDStatusBoard));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_CreditsController));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ResetPath));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_MeatSack));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_BeeNest));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_BellsongStone));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_MovieStone));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_HandStone));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_PathTransition));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Pulley));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Honey));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_BeeSwarmHole));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Door));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_AbeStart));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_EnemyStopper));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_MovingBombStopper));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_DoorFlame));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Mudokon));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_MovingBomb));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ElumPathTrans));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_MudokonPathTrans));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_SecurityClaw));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_SlingMudokon));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_FootSwitch));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Paramite));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ZzzSpawner));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_BackgroundGlukkon));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_GasEmitter));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_GasCountDown));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_RingCancel));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_SecurityDoor));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_LiftMudokon));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_RingMudokon));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_WellLocal));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_WellExpress));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Slog));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_SlogSpawner));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Scrab));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ScrabSpawner));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Slig));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_SligSpawner));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_TrainDoor));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_TorturedMudokon));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_DoorBlocker));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_GlukkonSwitch));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Greeter));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_BrewMachine));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Alarm));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ParamiteWebLine));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_SlapLock));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_StatusLight));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_MultiSwitchController));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ExplosionSet));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_BoneBag));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_MineCar));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_ColourfulMeter));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_DemoSpawnPoint));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_LevelLoader));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_SlamDoor));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Slurg));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_LaughingGas));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_WorkWheel));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Water));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_WheelSyncer));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Fleech));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_SlurgSpawner));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Drill));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Teleporter));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_Glukkon));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_CrawlingSligButton));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_FlyingSlig));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_FlyingSligSpawner));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_CrawlingSlig));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_SligGetWings));
        mTlvJsonMap.insert(InsertTlvType(relive::Path_SligGetPants));

#undef InsertTlvType
    }

    std::map<std::string, std::unique_ptr<ITlvAllocator>> mTlvJsonMap = {};
};

static TlvJsonTypeMap kTlvJsonTypeMap;

void BinaryPath::CreateFromJson(nlohmann::json& pathJson)
{
    // TODO: Do a pass to collect the total required buffer size

    nlohmann::json& collisions = pathJson["map"]["collisions"];
    mCollisions.resize(collisions.size());
    s32 idx = 0;
    for (auto& collision : collisions)
    {
        collision.get_to(mCollisions[idx]);
        idx++;
    }

    for (auto& cam : pathJson["map"]["cameras"])
    {
        auto camEntry = std::make_unique<CamEntry>();
        camEntry->mX = cam["x"];
        camEntry->mY = cam["y"];
        camEntry->mId = cam["id"];
        camEntry->mName = cam["name"];
        if (cam.contains("zulag_number") && cam.contains("muds_in_area"))
        {
            camEntry->mHasArea = true;
            camEntry->mZulagNumber = cam["zulag_number"];
            camEntry->mMudsInArea = cam["muds_in_area"];
        }

        auto& mapObjects = cam["map_objects"];
        for (auto i = 0u; i < mapObjects.size(); i++)
        {
            const auto& type = mapObjects.at(i)["tlv_type"];

            kTlvJsonTypeMap.DeseralizeTlvJsonType(type, mapObjects.at(i), camEntry.get());
            if (i == mapObjects.size() - 1)
            {
                camEntry->mTlvs.mTlvs.back()->mTlvFlags.Set(relive::TlvFlags::eBit3_End_TLV_List);
            }
        }
        mCameras.emplace_back(std::move(camEntry));
    }

    mSoundInfo = std::make_shared<PathSoundInfo>();
    from_json(pathJson["map"]["sound_info"], *mSoundInfo);

    // A path that has no size says so (a file from before the grid was in it is given one when it is loaded, see PathMeta.hpp); a camera's size is the game's own if the file has none
    const nlohmann::json& map = pathJson["map"];
    const bool isAo = GetGameType() == GameType::eAo;
    if (!map.contains("grid_width") || !map.contains("grid_height"))
    {
        LOG_INFO("Path %u (%s) has no camera size: %d x %d, the game's, is used", mPathId, mJsonFileName.c_str(), isAo ? 1024 : 375, isAo ? 480 : 260);
    }
    if (!map.contains("throwable"))
    {
        LOG_INFO("Path %u (%s) has no throwable: none is used", mPathId, mJsonFileName.c_str());
    }
    const s32 gridWidth = map.value("grid_width", isAo ? 1024 : 375);
    const s32 gridHeight = map.value("grid_height", isAo ? 480 : 260);
    if (gridWidth <= 0 || gridHeight <= 0)
    {
        ALIVE_FATAL("Path %u (%s) has a camera size of %d x %d: it must be more than 0", mPathId, mJsonFileName.c_str(), gridWidth, gridHeight);
    }
    mXSize = map.value("x_size", 0);
    mYSize = map.value("y_size", 0);
    if (!map.contains("x_size") || !map.contains("y_size"))
    {
        // A file from before the size was in it: the cameras it has say how far it goes (as the editor reads one)
        for (const auto& camEntry : mCameras)
        {
            mXSize = std::max(mXSize, camEntry->mX + 1);
            mYSize = std::max(mYSize, camEntry->mY + 1);
        }
        LOG_INFO("Path %u (%s) has no size: %d x %d cameras, as its cameras say", mPathId, mJsonFileName.c_str(), mXSize, mYSize);
    }
    mGeometry.mLeft = 0;
    mGeometry.mRight = 0;
    mGeometry.mGridWidth = static_cast<s16>(gridWidth);
    mGeometry.mGridHeight = static_cast<s16>(gridHeight);
    mGeometry.mTop = static_cast<s16>(mXSize * gridWidth);
    mGeometry.mBottom = static_cast<s16>(mYSize * gridHeight);

    mThrowable = PathThrowableFromString(map.value("throwable", std::string("none")), ("path " + std::to_string(mPathId)).c_str());
    mKillsElum = map.value("kills_elum", false);
}

void BinaryPath::SetLevelInfo(const nlohmann::json& levelInfo)
{
    // Only what the json has: it may be the level's, or a path's own (an ender's) laid over it
    if (levelInfo.contains("reverb"))
    {
        mLevelInfo.mReverb = levelInfo["reverb"].get<s16>();
    }
    if (levelInfo.contains("background_music"))
    {
        mLevelInfo.mBackgroundMusic = levelInfo["background_music"].get<s16>();
    }
    if (levelInfo.contains("world_rules"))
    {
        mLevelInfo.mPurpleLight = levelInfo["world_rules"].value("purple_light", true);
        mLevelInfo.mAlarmFlash = levelInfo["world_rules"].value("alarm_flash", true);
        mLevelInfo.mKeepSoundChannels = levelInfo["world_rules"].value("keep_sound_channels", false);
    }
    LevelColours::Read(levelInfo, mLevelInfo);
    if (levelInfo.contains("sound_environment"))
    {
        // Replaces what the level had (a path of an ender level has its own)
        const nlohmann::json& env = levelInfo["sound_environment"];
        SoundEnvironment parsed;
        if (env.contains("ambient"))
        {
            for (size_t i = 0; i < 3 && i < env["ambient"].size(); i++)
            {
                parsed.mAmbient[i].mCount = env["ambient"][i][0].get<s32>();
                parsed.mAmbient[i].mMin = env["ambient"][i][1].get<s32>();
                parsed.mAmbient[i].mMax = env["ambient"][i][2].get<s32>();
            }
        }
        parsed.mAmbientRepeat = env.value("ambient_repeat", 1);
        parsed.mBeat = env.value("beat", 16);
        if (env.contains("records"))
        {
            for (auto& [name, r] : env["records"].items())
            {
                parsed.mRecords[name] = {r[0].get<s32>(), r[1].get<s32>(), r[2].get<s32>() != 0};
            }
        }
        if (env.contains("overrides"))
        {
            for (auto& [name, o] : env["overrides"].items())
            {
                parsed.mOverrides[name] = {o[0].get<s32>(), o[1].get<s32>()};
            }
        }
        parsed.mIndustrialMachines = env.value("industrial_machines", false);
        parsed.mIndustrialSteps = env.value("industrial_steps", false);
        parsed.mDoorAlarm = env.value("door_alarm", false);
        parsed.mLaughVariant = env.value("laugh_variant", false);
        mLevelInfo.mSound = std::move(parsed);
    }
    if (levelInfo.contains("mudokons"))
    {
        const nlohmann::json& muds = levelInfo["mudokons"];
        mLevelInfo.mMudsTotal = muds.value("total", mLevelInfo.mMudsTotal);
        mLevelInfo.mMudsGoodEnding = muds.value("good_ending", mLevelInfo.mMudsGoodEnding);
        mLevelInfo.mMudsBadEnding = muds.value("bad_ending", mLevelInfo.mMudsBadEnding);
        mLevelInfo.mMudsInLevel = muds.value("in_level", mLevelInfo.mMudsInLevel);
    }
}

relive::Path_TLV* BinaryPath::TlvOfFirstObject(const Guid& objectId)
{
    if (mByFirstObject.empty())
    {
        for (auto& cam : mCameras)
        {
            for (auto& pTlv : cam->mTlvs.mTlvs)
            {
                mByFirstObject.emplace(Guid::FromTlvId(pTlv->mId), pTlv.get()); // (the first of two with one id stays)
            }
        }
    }
    const auto it = mByFirstObject.find(objectId);
    return it == mByFirstObject.end() ? nullptr : it->second;
}

TlvIterator BinaryPath::TlvById(const Guid& id)
{
    for (auto& cam : mCameras)
    {
        u32 idx = 0;
        for (auto& pTlvIter : cam->mTlvs.mTlvs)
        {
            if (pTlvIter->mId == id)
            {
                return TlvIterator(pTlvIter.get(), &cam->mTlvs, idx);
            }

            if (pTlvIter->mTlvFlags.Get(relive::eBit3_End_TLV_List))
            {
                break;
            }
            idx++;
        }
    }
    return TlvIterator::Invalid();
}

relive::Path_TLV* TlvIterator::GetTlvCheckedImpl(ReliveTypes expectedType)
{
    if (!mTlv || mTlv->mTlvType != expectedType)
    {
        ALIVE_FATAL("Save state TLV id did not resolve back to a TLV of the expected type %d", static_cast<s32>(expectedType));
    }
    return mTlv;
}

void BinaryPath::ClearResetThisVisitFlags(const std::vector<const relive::Path_TLV*>& except)
{
    for (auto& cam : mCameras)
    {
        for (auto& pTlv : cam->mTlvs.mTlvs)
        {
            if (std::find(except.begin(), except.end(), pTlv.get()) == except.end())
            {
                pTlv->mTlvFlags.Clear(relive::TlvFlags::eBit4_ResetThisVisit);
            }
        }
    }
}

void BinaryPath::ClearSpawnedFlags()
{
    for (auto& cam : mCameras)
    {
        for (auto& pTlv : cam->mTlvs.mTlvs)
        {
            pTlv->mTlvFlags.Clear(relive::TlvFlags::eBit1_Created);
            pTlv->mTlvFlags.Clear(relive::TlvFlags::eBit2_Destroyed);
        }
    }
}

PathThrowable PathThrowableFromString(const std::string& name, const char* where)
{
    PathThrowable result = PathThrowable::eNone;
    if (!PathThrowableByName(name, result))
    {
        LOG_ERROR("%s has throwable \"%s\", which is not rock, meat, bone, grenade or none: none is used", where, name.c_str());
    }
    return result;
}

std::string BinaryPath::LayoutHash() const
{
    std::ostringstream all;
    for (const PathLine& line : mCollisions)
    {
        all << static_cast<s32>(line.mLineType) << ' ' << line.mRect.x << ' ' << line.mRect.y << ' ' << line.mRect.w << ' ' << line.mRect.h << '\n';
    }
    for (const auto& pCam : mCameras)
    {
        all << pCam->mX << ' ' << pCam->mY << ' ' << pCam->mName << '\n';
        for (const auto& pTlv : pCam->mTlvs.mTlvs)
        {
            all << static_cast<s32>(pTlv->mTlvType) << ' ' << pTlv->mTopLeftX << ' ' << pTlv->mTopLeftY << ' ' << pTlv->mBottomRightX << ' ' << pTlv->mBottomRightY << '\n';
        }
    }

    // FNV-1a, 64 bits
    u64 hash = 0xcbf29ce484222325ull;
    for (const char c : all.str())
    {
        hash = (hash ^ static_cast<u8>(c)) * 0x100000001b3ull;
    }
    std::ostringstream text;
    text << std::hex << hash;
    return text.str();
}
