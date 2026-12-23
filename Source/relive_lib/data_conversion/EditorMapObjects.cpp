#include <algorithm>
#include "EditorMapObjects.hpp"
#include "../Themes.hpp"
#include "relive_tlvs_serialization.hpp"
#include <nlohmann/json.hpp>

std::map<ReliveTypes, MapObjectBase::FactoryFuncs>& MapObjectBase::GetEditorFactoryRegistry()
{
    static std::map<ReliveTypes, FactoryFuncs> registry;
    return registry;
}

// Each Editor_ type below registers itself in GetEditorFactoryRegistry() via registered_ during
// static init - defining the types is enough, nothing refers to them by name.
template<typename DerivedType, ReliveTypes ReliveEnumType>
struct MapObjectBaseInterface : public MapObjectBase
{
    using MapObjectBase::MapObjectBase;

    virtual ~MapObjectBaseInterface()
    {
        if(!registered_)
        {
            // registerd_ needs to be accessed somewhere, otherwise it is opted away
            // which also means the body of this if statement must have side effects (printing to stdout)
            printf("\n");
        }
    }

    static inline bool register_type()
    {
        auto& registry = GetEditorFactoryRegistry();
        registry[ReliveEnumType].mDeserializeFunc = DerivedType::EditorDeserializeFunc;
        registry[ReliveEnumType].mNewFunc = EditorNewFunc;
        return true;
    }

    static std::unique_ptr<MapObjectBase> EditorDeserializeFunc(const nlohmann::json& j)
    {
        auto tmpMapObject = std::make_unique<DerivedType>();
        from_json(j, tmpMapObject->mTlv);

        // Re-purpose to width/height for the editor
        tmpMapObject->mTlv.mBottomRightX = tmpMapObject->mTlv.Width();
        tmpMapObject->mTlv.mBottomRightY = tmpMapObject->mTlv.Height();

        return tmpMapObject;
    }

    nlohmann::json SerializeObject() final
    {
        // Clear end flag (the binary path will automatically set the end flag)
        mBaseTlv->mTlvFlags.Clear(relive::TlvFlags::eBit3_End_TLV_List);

        nlohmann::json mapObj;
        to_json(mapObj, static_cast<DerivedType*>(this)->mTlv);

        // Re-purpose to mBottomRightX/mBottomRightY for ingame use.
        // By modifying the json directly we prevent the in memory
        // objects from being modified and appearing way too big
        // after saving multiple times.
        s32 bottomRightX = mapObj["base"]["bottom_right_x"];
        s32 bottomRightY = mapObj["base"]["bottom_right_y"];

        bottomRightX += mBaseTlv->mTopLeftX;
        bottomRightY += mBaseTlv->mTopLeftY;

        mapObj["base"]["bottom_right_x"] = bottomRightX;
        mapObj["base"]["bottom_right_y"] = bottomRightY;

        return mapObj;
    }

    std::unique_ptr<MapObjectBase> Clone() const final
    {
        // The compiler-generated copy constructor copies mBaseTlv verbatim, leaving it
        // pointing at *this* object's mTlv rather than the clone's own - every getter/setter
        // (and SerializeObject) goes through mBaseTlv, so without this fixup a clone silently
        // aliases and mutates the original object's data instead of owning its own.
        auto clone = std::make_unique<DerivedType>(static_cast<const DerivedType&>(*this));
        clone->mBaseTlv = &clone->mTlv;
        return clone;
    }

    void AssignFrom(const MapObjectBase& rhs) final
    {
        // Only the tlv is copied: mBaseTlv keeps pointing at our own mTlv.
        static_cast<DerivedType&>(*this).mTlv = static_cast<const DerivedType&>(rhs).mTlv;
    }

    static std::unique_ptr<MapObjectBase> EditorNewFunc()
    {
        return std::make_unique<DerivedType>();
    }

    static const bool registered_;

protected:
    void DoNotInheritFromSMapObjectBaseDirectlyButFromMapObjectBaseInterfaceInstead() final {}
};
template<typename DerivedType, ReliveTypes ReliveEnumType>
const bool MapObjectBaseInterface<DerivedType, ReliveEnumType>::registered_ = MapObjectBaseInterface<DerivedType, ReliveEnumType>::register_type();

namespace relive
{


class Editor_TimedMine final : public MapObjectBaseInterface<Editor_TimedMine, Path_TimedMine::kReliveType>
{
public:
    Editor_TimedMine() : MapObjectBaseInterface<Editor_TimedMine, Path_TimedMine::kReliveType>(&mTlv) { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Ticks Before Explosion", mTlv.mTicksUntilExplosion);
    }

    std::string GetIconPath() const override
    {
        return "TimedMine";
    }

    Path_TimedMine mTlv;
};

class Editor_ElectricWall final : public MapObjectBaseInterface<Editor_ElectricWall, Path_ElectricWall::kReliveType>
{
public:
    Editor_ElectricWall()
        : MapObjectBaseInterface<Editor_ElectricWall, Path_ElectricWall::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "lib GameObjects/ElectricWall.cpp:65,97", "The wall is on or off by the switch compared with its Start State.");
        r.Visit("Start State", mTlv.mStartState);
    }

    std::string GetIconPath() const override
    {
        return "ElectricWall";
    }

    Path_ElectricWall mTlv;
};

struct Editor_Mudokon final : public MapObjectBaseInterface<Editor_Mudokon, Path_Mudokon::kReliveType>
{
public:
    Editor_Mudokon()
        : MapObjectBaseInterface<Editor_Mudokon, Path_Mudokon::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Job", mTlv.mJob);
        r.Visit("Facing", mTlv.mFacing);
        r.Visit("Voice Pitch", mTlv.mVoicePitch);
        r.Visit("Rescue Switch ID", mTlv.mRescueSwitchId);
        r.Role("Rescue Switch ID", SwitchRole::Writes, "AE Mudokon.cpp:6113; AO Mudokon.cpp:2203", "Set to 1 when the Mudokon is rescued.");
        r.Visit("Deaf", mTlv.mDeaf);
        r.Visit("Disabled Resources", mTlv.mDisabledResources);
        r.Visit("Persist & Reset Offscreen", mTlv.mPersistAndResetOffscreen);
        r.Visit("Emotion", mTlv.mEmotion);
        r.Visit("Blind", mTlv.mBlind);
        r.Visit("Angry Switch ID", mTlv.mAngrySwitchId);
        r.Role("Angry Switch ID", SwitchRole::Reads, "AE Mudokon.cpp:1895,2341,3004", "AE only: the AO Mudokon never reads it. The Mudokon gets angry when it is set.");
        r.Visit("Work After Turning Wheel", mTlv.mWorkAfterTurningWheel);
        r.Visit("Gets Depressed", mTlv.mGetsDepressed);
        r.Visit("Ring Pulse Interval", mTlv.mRingPulseInterval);
        r.Visit("Give Ring Without Password", mTlv.mGiveRingWithoutPassword);
    }

    std::string GetIconPath() const override
    {
        std::string imagesPath = "Mudokon/";
        if (mTlv.mEmotion == Path_Mudokon::Mud_TLV_Emotion::eAngry)
        {
            imagesPath += "MudAngry";
        }
        else if (mTlv.mEmotion == Path_Mudokon::Mud_TLV_Emotion::eSad)
        {
            imagesPath += "MudSad";
        }
        else if (mTlv.mEmotion == Path_Mudokon::Mud_TLV_Emotion::eSick)
        {
            imagesPath += "MudSick";
        }
        else if (mTlv.mEmotion == Path_Mudokon::Mud_TLV_Emotion::eWired)
        {
            imagesPath += "MudWired";
        }
        else
        {
            imagesPath += "MudNormal";
        }

        if (mTlv.mBlind)
        {
            imagesPath += "B";
        }
        
        return imagesPath;
    }

    Path_Mudokon mTlv;
};

struct Editor_BirdPortal final : public MapObjectBaseInterface<Editor_BirdPortal, Path_BirdPortal::kReliveType>
{
public:
    Editor_BirdPortal()
        : MapObjectBaseInterface<Editor_BirdPortal, Path_BirdPortal::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
        r.Visit("Enter Side", mTlv.mEnterSide);
        r.Visit("BirdPortalExit Level", mTlv.mExitLevel);
        r.Describe("BirdPortalExit Level", "The level the portal leads to (the camera and path below are in that level)");
        r.Visit("BirdPortalExit Path", mTlv.mExitPath);
        r.Visit("BirdPortalExit Camera", mTlv.mExitCamera);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Movie 1", mTlv.mMovie1);
        r.Visit("Movie 2", mTlv.mMovie2);
        r.Visit("Movie 3", mTlv.mMovie3);
        r.Visit("Movie 1 (Paramonia+Scrabania done)", mTlv.mMovieAllDone1);
        r.Visit("Movie 2 (Paramonia+Scrabania done)", mTlv.mMovieAllDone2);
        r.Visit("Movie 3 (Paramonia+Scrabania done)", mTlv.mMovieAllDone3);
        r.Visit("Portal Type", mTlv.mPortalType);
        if (!Path_BirdPortal::UsesExit(mTlv.mPortalType))
        {
            // The values stay in the file; the game just never reads them for this kind of portal
            for (const char* name : {"BirdPortalExit Level", "BirdPortalExit Path", "BirdPortalExit Camera", "Movie 1", "Movie 2", "Movie 3", "Movie 1 (Paramonia+Scrabania done)", "Movie 2 (Paramonia+Scrabania done)", "Movie 3 (Paramonia+Scrabania done)"})
            {
                r.NotUsed(name, "The game does not use this field here (BirdPortal.cpp:445-452, Abe.cpp eSetNewActiveCamera_1). Only a portal Abe walks through (Abe or Mud Teleport) leads anywhere; a worker or shrykull portal ends before that, so the exit is never used.");
            }
        }
        r.Visit("Mudokon Amount For Shrykull", mTlv.mMudCountForShrykull);
        r.Visit("(AE) Create Portal Switch ID", mTlv.mCreatePortalSwitchId);
        r.Role("(AE) Create Portal Switch ID", SwitchRole::Reads, "lib Factory.cpp:1983", "Read once when the portal is created: the portal exists only if it is set.");
        r.Visit("(AE) Delete Portal Switch ID", mTlv.mDeletePortalSwitchId);
        r.Role("(AE) Delete Portal Switch ID", SwitchRole::Reads, "AE BirdPortal.cpp:129", "The portal goes away when it is set.");
        r.Visit("(AO) Movie Switches", mTlv.mMovieSwitches);
        r.Role("(AO) Movie Switches", SwitchRole::Reads, "AO BirdPortal.cpp:696", "The 'all done' movies play when every one of these switches is on (level switch numbers or global switch names).");
    }

    std::string GetIconPath() const override
    {
        if (mTlv.mPortalType == Path_BirdPortal::PortalType::eAbe)
        {
            return "BirdPortalAbe";
        }
        else if (mTlv.mPortalType == Path_BirdPortal::PortalType::eShrykull)
        {
            return "BirdPortalShrykull";
        }
        else
        {
            return "BirdPortal";
        }
    }

    Path_BirdPortal mTlv;
};

struct Editor_LCDStatusBoard final : public MapObjectBaseInterface<Editor_LCDStatusBoard, Path_LCDStatusBoard::kReliveType>
{
public:
    Editor_LCDStatusBoard()
        : MapObjectBaseInterface<Editor_LCDStatusBoard, Path_LCDStatusBoard::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
        r.Visit("(AE) Number of Mudokons", mTlv.mNumberOfMuds);
        r.Visit("(AE) Zulag Number", mTlv.mZulagNumber);
    }

    std::string GetIconPath() const override
    {
        return "LCDStatusBoard";
    }

    Path_LCDStatusBoard mTlv;
};

struct Editor_Door final : public MapObjectBaseInterface<Editor_Door, Path_Door::kReliveType>
{
public:
    Editor_Door()
        : MapObjectBaseInterface<Editor_Door, Path_Door::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
        r.Visit("Next Path", mTlv.mNextPath);
        r.Visit("Next Level", mTlv.mNextLevel);
        r.Visit("Next Camera", mTlv.mNextCamera);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Door ID", mTlv.mDoorId);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Both, "AE Door.cpp:214,226 (Get), 204,208 (Do_Operation); AO Door.cpp:384 (Get), 389,393 (Do_Operation); lib GameObjects/Door.cpp:94,98,104,116", "Opens or closes the door. The door also WRITES it itself: when every Hub ID is set it sets the switch true, else false. Id 1 means none (Door.cpp:119, AO :94 turn it into 0).");
        r.Visit("Target Door ID", mTlv.mTargetDoorId);
        r.Visit("Door Type", mTlv.mDoorType);
        r.Visit("Start State", mTlv.mStartState);
        r.Visit("Hub 1 ID", mTlv.mHub1);
        r.Role("Hub 1 ID", SwitchRole::Reads, "AE Door.cpp:202; AO Door.cpp:374", "Hub switches: the door sets its own switch when all eight are set. 1 = unused (Get(1) is always true).");
        r.Visit("Hub 2 ID", mTlv.mHub2);
        r.Role("Hub 2 ID", SwitchRole::Reads, "AE Door.cpp:202; AO Door.cpp:375", "See Hub 1.");
        r.Visit("Hub 3 ID", mTlv.mHub3);
        r.Role("Hub 3 ID", SwitchRole::Reads, "AE Door.cpp:202; AO Door.cpp:376", "See Hub 1.");
        r.Visit("Hub 4 ID", mTlv.mHub4);
        r.Role("Hub 4 ID", SwitchRole::Reads, "AE Door.cpp:202; AO Door.cpp:377", "See Hub 1.");
        r.Visit("Hub 5 ID", mTlv.mHub5);
        r.Role("Hub 5 ID", SwitchRole::Reads, "AE Door.cpp:202; AO Door.cpp:378", "See Hub 1.");
        r.Visit("Hub 6 ID", mTlv.mHub6);
        r.Role("Hub 6 ID", SwitchRole::Reads, "AE Door.cpp:202; AO Door.cpp:379", "See Hub 1.");
        r.Visit("Hub 7 ID", mTlv.mHub7);
        r.Role("Hub 7 ID", SwitchRole::Reads, "AE Door.cpp:202; AO Door.cpp:380", "See Hub 1.");
        r.Visit("Hub 8 ID", mTlv.mHub8);
        r.Role("Hub 8 ID", SwitchRole::Reads, "AE Door.cpp:202; AO Door.cpp:381", "See Hub 1.");
        if (mTlv.mDoorType == Path_Door::DoorTypes::eBasicDoor)
        {
            // GameObjects/Door.cpp:75-86: the hub ids are only copied for a tasks door, a tasks door with secret music and a hub door
            for (const char* name : {"Hub 1 ID", "Hub 2 ID", "Hub 3 ID", "Hub 4 ID", "Hub 5 ID", "Hub 6 ID", "Hub 7 ID", "Hub 8 ID"})
            {
                r.NotUsed(name, "The game does not use this field for a basic door (Door.cpp:75-86): only a tasks door and a hub door read the hub ids. The value is kept.");
            }
        }
        r.Visit("Wipe Effect", mTlv.mWipeEffect);
        r.Visit("Movie 1", mTlv.mMovie1);
        r.Visit("Movie 2", mTlv.mMovie2);
        r.Visit("Movie 3", mTlv.mMovie3);
        r.Visit("X Offset", mTlv.mDoorOffsetX);
        r.Visit("Y Offset", mTlv.mDoorOffsetY);
        r.Visit("Abe Direction On Exit", mTlv.mExitDirection);
        r.Visit("(AE) Close On Exit", mTlv.mCloseOnExit);
        r.Visit("(AE) Clear Throwables", mTlv.mClearThrowables);
        r.VisitTheme("Theme", mTlv.mTheme, ThemedType::eDoor);
        r.Visit("(AO) Exit Half Scale", mTlv.mExitHalfScale);
    }

    std::string GetIconPath() const override
    {
        return "Door";
    }

    Path_Door mTlv;
};

struct Editor_Lever final : public MapObjectBaseInterface<Editor_Lever, Path_Lever::kReliveType>
{
public:
    Editor_Lever()
        : MapObjectBaseInterface<Editor_Lever, Path_Lever::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
        r.Visit("Action", mTlv.mAction);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("On Sound", mTlv.mOnSound);
        r.Visit("Off Sound", mTlv.mOffSound);
        r.Visit("Sound Direction", mTlv.mSoundDirection);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Writes, "AE Lever.cpp:152; AO Lever.cpp:114", "Pulled: does its Action (set true, set false, toggle...) on the switch. The AO lever also reads it for its picture (AO Lever.cpp:138,219).");
        r.Visit("(AE) Persist Offscreen", mTlv.mPersistOffscreen);
        r.VisitTheme("Theme", mTlv.mTheme, ThemedType::eLever);
    }

    std::string GetIconPath() const override
    {
        return "Lever";
    }

    Path_Lever mTlv;
};

struct Editor_Hoist final : public MapObjectBaseInterface<Editor_Hoist, Path_Hoist::kReliveType>
{
public:
    Editor_Hoist()
        : MapObjectBaseInterface<Editor_Hoist, Path_Hoist::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
        r.Visit("Hoist Type", mTlv.mHoistType);
        r.Visit("Grab Direction", mTlv.mGrabDirection);
        r.Visit("(AE) Scale", mTlv.mScale);
        r.VisitChoice("Rocks", mTlv.mRocks, {"", "RuptureFarms"});
    }

    std::string GetIconPath() const override
    {
        // The picture follows the side the object is grabbed from (left, right) and has no side of its own for either
        switch (mTlv.mGrabDirection)
        {
            case Path_Hoist::GrabDirection::eFacingLeft:
                return "Hoist/Left";
            case Path_Hoist::GrabDirection::eFacingRight:
                return "Hoist/Right";
            default:
                return "Hoist";
        }
    }

    Path_Hoist mTlv;
};

struct Editor_BoomMachine final : public MapObjectBaseInterface<Editor_BoomMachine, Path_BoomMachine::kReliveType>
{
public:
    Editor_BoomMachine()
        : MapObjectBaseInterface<Editor_BoomMachine, Path_BoomMachine::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Pipe Side", mTlv.mPipeSide);
        r.Visit("Number Of Grenades", mTlv.mGrenadeAmount);
    }

    std::string GetIconPath() const override
    {
        return "BoomMachine";
    }

    Path_BoomMachine mTlv;
};

struct Editor_Slig final : public MapObjectBaseInterface<Editor_Slig, Path_Slig::kReliveType>
{
public:
    Editor_Slig()
        : MapObjectBaseInterface<Editor_Slig, Path_Slig::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Start State", mTlv.mStartState);
        r.Visit("(AE) Death Mode", mTlv.mDeathMode);
        r.Visit("(AE) Can Beat", mTlv.mCanBeat);
        r.Visit("(AE) Can Z Shoot", mTlv.mCanZShoot);
        r.Visit("Pause Time", mTlv.mPauseTime);
        r.Visit("Pause Left Min", mTlv.mPauseLeftMin);
        r.Visit("Pause Left Max", mTlv.mPauseLeftMax);
        r.Visit("Pause Right Min", mTlv.mPauseRightMin);
        r.Visit("Pause Right Max", mTlv.mPauseRightMax);
        r.Visit("Shoot Possessed Sligs", mTlv.mShootPossessedSligs);
        r.Visit("Shoot On Sight Delay", mTlv.mShootOnSightDelay);
        r.Visit("Bullet Shoot Count", mTlv.mNumTimesToShoot);

        r.Visit("Code 1", mTlv.mCode1);
        r.Visit("Code 2", mTlv.mCode2);
        r.Visit("Chase Abe When Spotted", mTlv.mChaseAbeWhenSpotted);
        r.Visit("Facing", mTlv.mFacing);
        r.Visit("Panic Timeout", mTlv.mPanicTimeout);
        r.Visit("Stop Chase Delay", mTlv.mStopChaseDelay);
        r.Visit("Time To Wait Before Chase", mTlv.mTimeToWaitBeforeChase);
        r.Visit("Slig Bound/Persist ID", mTlv.mSligBoundId);
        r.Visit("Alerted Listen Time", mTlv.mAlertedListenTime);
        r.Visit("Percent Say What", mTlv.mPercentSayWhat);
        r.Visit("Percent Beat Mudokon", mTlv.mPercentBeatMud);
        r.Visit("Z Shoot Delay", mTlv.mZShootDelay);
        r.Visit("Stay Awake", mTlv.mStayAwake);
        r.Visit("Noise Wake Up Distance (Grids)", mTlv.mNoiseWakeUpDistance);
        r.Visit("Slig Spawner Switch ID", mTlv.mSligSpawnerSwitchId);
        r.Role("Slig Spawner Switch ID", SwitchRole::Unused, "AE Slig.cpp (no use of mSligSpawnerSwitchId)", "The Slig object ignores it; only the Slig spawner TLV (Path_SligSpawner) uses the field.");
        r.Visit("(AE) Unlimited Spawns", mTlv.mUnlimitedSpawns); // HIDDEN
        r.Visit("(AO) Disabled Resources", mTlv.mDisabledResourcesAO.Raw().all);
        r.Visit("(AE) Disabled Resources", mTlv.mDisabledResourcesAE);
        r.Visit("(AE) No Eyes X Offset", mTlv.mNoEyesXOffset);
    }

    std::string GetIconPath() const override
    {
        return "Slig";
    }

    Path_Slig mTlv;
};

struct Editor_Fleech final : public MapObjectBaseInterface<Editor_Fleech, Path_Fleech::kReliveType>
{
public:
    Editor_Fleech()
        : MapObjectBaseInterface<Editor_Fleech, Path_Fleech::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Facing", mTlv.mFacing);
        r.Visit("Asleep", mTlv.mAsleep);
        r.Visit("Attack Anger Increaser", mTlv.mAttackAngerIncreaser);
        r.Visit("Wake Up Switch ID", mTlv.mWakeUpSwitchId);
        r.Role("Wake Up Switch ID", SwitchRole::Reads, "AE Fleech.cpp:90,2036", "The Fleech wakes when the switch changes from its value at start.");
        r.Visit("Hanging", mTlv.mHanging);
        r.Visit("Lost Target Timeout", mTlv.mLostTargetTimeout);
        r.Visit("Goes To Sleep", mTlv.mGoesToSleep);
        r.Visit("Patrol Range (Grids)", mTlv.mPatrolRangeInGrids);
        r.Visit("Wake Up Switch Anger Value", mTlv.mWakeUpSwitchAngerValue);
        r.Role("Wake Up Switch Anger Value", SwitchRole::NotAnId, "AE Fleech.cpp:2828", "A number added to its anger, not an id.");
        r.Visit("Can Wake Up Switch ID", mTlv.mCanWakeUpSwitchId);
        r.Role("Can Wake Up Switch ID", SwitchRole::Reads, "AE Fleech.cpp:2656", "It can only wake while this is set.");
        r.Visit("Persistant", mTlv.mPersistant);
        r.Visit("Disabled", mTlv.mDisabled);
    }

    std::string GetIconPath() const override
    {
        return "Fleech";
    }

    Path_Fleech mTlv;
};

struct Editor_EnemyStopper final : public MapObjectBaseInterface<Editor_EnemyStopper, Path_EnemyStopper::kReliveType>
{
public:
    Editor_EnemyStopper()
        : MapObjectBaseInterface<Editor_EnemyStopper, Path_EnemyStopper::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Stop Direction", mTlv.mStopDirection);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "AE Slig.cpp:5926, Paramite.cpp:5620, Fleech.cpp:2008, Slog.cpp:3396, Scrab.cpp:206,4211, Glukkon.cpp:2477, CrawlingSlig.cpp:467; AO Slig.cpp:1295, Paramite.cpp:885,1875,2667, Slog.cpp:785, Scrab.cpp:2534...", "Read by the enemies that walk into it (the stopper has no object of its own): stops them while the switch is set.");
    }

    std::string GetIconPath() const override
    {
        return "EnemyStopper";
    }

    Path_EnemyStopper mTlv;
};

struct Editor_Teleporter final : public MapObjectBaseInterface<Editor_Teleporter, Path_Teleporter::kReliveType>
{
public:
    Editor_Teleporter()
        : MapObjectBaseInterface<Editor_Teleporter, Path_Teleporter::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Teleporter Switch ID", mTlv.mTeleporterId);
        r.Role("Teleporter Switch ID", SwitchRole::NotAnId, "AE Teleporter.cpp:241,249; AE Map.cpp:473", "Not a switch: the teleporter's own number. The other teleporter is the one with this number in the target camera.");
        r.Visit("Other Teleporter Switch ID", mTlv.mOtherTeleporterId);
        r.Role("Other Teleporter Switch ID", SwitchRole::NotAnId, "AE Teleporter.cpp:226,241,249", "Not a switch: the number of the teleporter this one leads to.");
        r.Visit("Destination Camera", mTlv.mDestCamera);
        r.Visit("Destination Path", mTlv.mDestPath);
        r.Visit("Destination Level", mTlv.mDestLevel);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "AE Teleporter.cpp:43,115,120", "The teleporter fires when this switch changes.");
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Screen Change Effect", mTlv.mWipeEffect);
        r.Visit("Movie 1", mTlv.mMovie1);
        r.Visit("Movie 2", mTlv.mMovie2);
        r.Visit("Movie 3", mTlv.mMovie3);
        r.Visit("Electric X", mTlv.mElectricX);
        r.Visit("Electric Y", mTlv.mElectricY);
    }

    std::string GetIconPath() const override
    {
        return "Teleporter";
    }

    Path_Teleporter mTlv;
};

struct Editor_UXB final : public MapObjectBaseInterface<Editor_UXB, Path_UXB::kReliveType>
{
public:
    Editor_UXB()
        : MapObjectBaseInterface<Editor_UXB, Path_UXB::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Pattern Length (Max 4)", mTlv.mPatternLength);
        r.Visit("Pattern", mTlv.mPattern);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Start State", mTlv.mStartState);
    }

    std::string GetIconPath() const override
    {
        if (mTlv.mStartState == Path_UXB::StartState::eOff)
        {
            return "UXBdisarmed";
        }
        else
        {
            return "UXB";
        }
    }

    Path_UXB mTlv;
};

struct Editor_LCDScreen final : public MapObjectBaseInterface<Editor_LCDScreen, Path_LCDScreen::kReliveType>
{
public:
    Editor_LCDScreen()
        : MapObjectBaseInterface<Editor_LCDScreen, Path_LCDScreen::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Message 1 ID", mTlv.mMessageId1);
        r.Visit("Random Message Min ID", mTlv.mMessageRandMinId);
        r.Visit("Random Message Max ID", mTlv.mMessageRandMaxId);

        r.Visit("(AE) Message 2 ID", mTlv.mMessageId2);
        r.Visit("(AE) Toggle Message Switch ID", mTlv.mToggleMessageSwitchId);
        r.Role("(AE) Toggle Message Switch ID", SwitchRole::Reads, "AE LCDScreen.cpp:49,110", "Shows the second message while it is set. AO has no such field in use (AO LCDScreen.cpp does not read it).");
    }

    std::string GetIconPath() const override
    {
        return "LCDScreen";
    }

    Path_LCDScreen mTlv;
};

struct Editor_Edge final : public MapObjectBaseInterface<Editor_Edge, Path_Edge::kReliveType>
{
public:
    Editor_Edge()
        : MapObjectBaseInterface<Editor_Edge, Path_Edge::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Grab Direction", mTlv.mGrabDirection);
        r.Visit("Can Grab", mTlv.mCanGrab);
        r.Visit("(AE) Scale", mTlv.mScale);
    }

    std::string GetIconPath() const override
    {
        // The picture follows the side the object is grabbed from (left, right) and has no side of its own for either
        switch (mTlv.mGrabDirection)
        {
            case Path_Edge::GrabDirection::eFacingLeft:
                return "Edge/Left";
            case Path_Edge::GrabDirection::eFacingRight:
                return "Edge/Right";
            default:
                return "Edge";
        }
    }

    Path_Edge mTlv;
};

struct Editor_StatusLight final : public MapObjectBaseInterface<Editor_StatusLight, Path_StatusLight::kReliveType>
{
public:
    Editor_StatusLight()
        : MapObjectBaseInterface<Editor_StatusLight, Path_StatusLight::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Input Switch ID", mTlv.mInputSwitchId);
        r.Role("Input Switch ID", SwitchRole::Reads, "AE StatusLight.cpp:124", "The light is on while it is set.");
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Linked Status Light Switch ID 1", mTlv.mLinkedStatusLightSwitchId1);
        r.Role("Linked Status Light Switch ID 1", SwitchRole::Reads, "AE StatusLight.cpp:93,141", "Linked lights: the light turns green when all linked switches are set (read at :126-130, :141-145).");
        r.Visit("Linked Status Light Switch ID 2", mTlv.mLinkedStatusLightSwitchId2);
        r.Role("Linked Status Light Switch ID 2", SwitchRole::Reads, "AE StatusLight.cpp:142", "See 1.");
        r.Visit("Linked Status Light Switch ID 3", mTlv.mLinkedStatusLightSwitchId3);
        r.Role("Linked Status Light Switch ID 3", SwitchRole::Reads, "AE StatusLight.cpp:143", "See 1.");
        r.Visit("Linked Status Light Switch ID 4", mTlv.mLinkedStatusLightSwitchId4);
        r.Role("Linked Status Light Switch ID 4", SwitchRole::Reads, "AE StatusLight.cpp:144", "See 1.");
        r.Visit("Linked Status Light Switch ID 5", mTlv.mLinkedStatusLightSwitchId5);
        r.Role("Linked Status Light Switch ID 5", SwitchRole::Reads, "AE StatusLight.cpp:145", "See 1.");
        r.Visit("Ignore Grid Snapping", mTlv.mIgnoreGridSnapping);
    }

    std::string GetIconPath() const override
    {
        return "StatusLight";
    }

    Path_StatusLight mTlv;
};

struct Editor_ShadowZone final : public MapObjectBaseInterface<Editor_ShadowZone, Path_ShadowZone::kReliveType>
{
public:
    Editor_ShadowZone()
        : MapObjectBaseInterface<Editor_ShadowZone, Path_ShadowZone::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("RGB", mTlv.mRGB);
        r.Visit("Scale", mTlv.mScale);
    }

    std::string GetIconPath() const override
    {
        return "ShadowZone";
    }

    Path_ShadowZone mTlv;
};

struct Editor_WorkWheel final : public MapObjectBaseInterface<Editor_WorkWheel, Path_WorkWheel::kReliveType>
{
public:
    Editor_WorkWheel()
        : MapObjectBaseInterface<Editor_WorkWheel, Path_WorkWheel::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Writes, "AE WorkWheel.cpp:158,162,198", "Set while a Mudokon turns the wheel, cleared when it stops. Mudokon.cpp:1538,1547 read it to know the wheel is turning.");
        r.Visit("Activation Time", mTlv.mActivationTime);
        r.Visit("Turn Off Time", mTlv.mTurnOffTime);
        r.Visit("Turn Off When Stopped", mTlv.mTurnOffWhenStopped);
    }

    std::string GetIconPath() const override
    {
        return "WorkWheel";
    }

    Path_WorkWheel mTlv;
};

struct Editor_MusicTrigger final : public MapObjectBaseInterface<Editor_MusicTrigger, Path_MusicTrigger::kReliveType>
{
public:
    Editor_MusicTrigger()
        : MapObjectBaseInterface<Editor_MusicTrigger, Path_MusicTrigger::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Music Type", mTlv.mMusicType);
        r.Visit("Triggered By", mTlv.mTriggeredBy);
        r.Visit("(AO) Switch ID", mTlv.mSwitchId);
        r.Role("(AO) Switch ID", SwitchRole::Reads, "AO MusicTrigger.cpp:158,183", "AO only (the AE MusicTrigger.cpp does not use it): the music follows the switch when the trigger type says so.");
        r.Visit("Music Delay", mTlv.mMusicDelay);
    }

    std::string GetIconPath() const override
    {
        return "MusicTrigger";
    }

    Path_MusicTrigger mTlv;
};

struct Editor_AbeStart final : public MapObjectBaseInterface<Editor_AbeStart, Path_AbeStart::kReliveType>
{
public:
    Editor_AbeStart()
        : MapObjectBaseInterface<Editor_AbeStart, Path_AbeStart::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }


    std::string GetIconPath() const override
    {
        return "AbeStart";
    }
    Path_AbeStart mTlv;
};

struct Editor_SoftLanding final : public MapObjectBaseInterface<Editor_SoftLanding, Path_SoftLanding::kReliveType>
{
public:
    Editor_SoftLanding()
        : MapObjectBaseInterface<Editor_SoftLanding, Path_SoftLanding::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("(AE) Switch ID", mTlv.mSwitchId);
        r.Role("(AE) Switch ID", SwitchRole::Reads, "AE Abe.cpp:2923", "The soft landing works only while the switch is set.");
    }

    std::string GetIconPath() const override
    {
        return "SoftLanding";
    }

    Path_SoftLanding mTlv;
};

struct Editor_WellExpress final : public MapObjectBaseInterface<Editor_WellExpress, Path_WellExpress::kReliveType>
{
public:
    Editor_WellExpress()
        : MapObjectBaseInterface<Editor_WellExpress, Path_WellExpress::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        // Path_WellBase
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "AE Well.cpp:135, Abe.cpp:5818; AO Well.cpp:179, Abe.cpp:7325", "Picks the enabled (set) or disabled (clear) destination; the well shows when it is on (id 0 = always on).");
        r.Visit("(AO) Other Well ID", mTlv.mOtherWellId);
        r.Visit("(AO) Animation ID", mTlv.mAnimId);  // leftover from AO well FG hack

        // Path_WellExpress
        r.Visit("(AO) Once Switch", mTlv.mOnceSwitch);
        r.Role("(AO) Once Switch", SwitchRole::Both, "AO Abe.cpp:7342-7365", "The first use of the well sets it (a global name: story progress); with it set the well leads nowhere.");
        r.Visit("Exit X", mTlv.mExitX);
        r.Visit("Exit Y", mTlv.mExitY);
        r.Visit("(AO) Disabled XPos", mTlv.mOffDestX);
        r.Visit("(AO) Disabled YPos", mTlv.mOffDestY);
        r.Describe("(AO) Disabled XPos", "AO only (a local well's field kept in the express well's data); the game does not use it for an express well");
        r.Describe("(AO) Disabled YPos", "AO only (a local well's field kept in the express well's data); the game does not use it for an express well");
        r.Visit("Disabled Well Level", mTlv.mOffDestLevel);
        r.Visit("Disabled Well Path", mTlv.mOffDestPath);
        r.Visit("Disabled Well Camera", mTlv.mOffDestCamera);
        r.Visit("Disabled Well ID", mTlv.mOffOtherWellId);
        r.Visit("Enabled Well Level", mTlv.mOnDestLevel);
        r.Visit("Enabled Well Path", mTlv.mOnDestPath);
        r.Visit("Enabled Well Camera", mTlv.mOnDestCamera);
        r.Visit("Enabled Well ID", mTlv.mOnOtherWellId);
        r.Visit("Emit Leaves", mTlv.mEmitLeaves);
        r.Visit("Leaf X", mTlv.mLeafX);
        r.Visit("Leaf Y", mTlv.mLeafY);
        r.Visit("Movie 1", mTlv.mMovie1);
        r.Visit("Movie 2", mTlv.mMovie2);
        r.Visit("Movie 3", mTlv.mMovie3);
        r.Visit("Enabled Well Movie 1", mTlv.mOnMovie1);
        r.Visit("Enabled Well Movie 2", mTlv.mOnMovie2);
        r.Visit("Enabled Well Movie 3", mTlv.mOnMovie3);
    }

    std::string GetIconPath() const override
    {
        return "WellExpress";
    }

    Path_WellExpress mTlv;
};

struct Editor_SlamDoor final : public MapObjectBaseInterface<Editor_SlamDoor, Path_SlamDoor::kReliveType>
{
public:
    Editor_SlamDoor()
        : MapObjectBaseInterface<Editor_SlamDoor, Path_SlamDoor::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Start Shut", mTlv.mStartClosed);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "AE SlamDoor.cpp:96,223", "Opens or closes the slam door (Start Closed says which way round).");
        r.Visit("Flip On Y Axis", mTlv.mFlipY);
        r.Visit("Delete", mTlv.mDelete);
        r.VisitTheme("Theme", mTlv.mTheme, ThemedType::eSlamDoor);
    }

    std::string GetIconPath() const override
    {
        return "SlamDoor";
    }

    Path_SlamDoor mTlv;
};

struct Editor_HandStone final : public MapObjectBaseInterface<Editor_HandStone, Path_HandStone::kReliveType>
{
public:
    Editor_HandStone()
        : MapObjectBaseInterface<Editor_HandStone, Path_HandStone::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Camera ID 1", mTlv.mCameraId1);
        r.Visit("Camera ID 2", mTlv.mCameraId2);
        r.Visit("Camera ID 3", mTlv.mCameraId3);
        r.Visit("(AE) Trigger Switch ID", mTlv.mTriggerSwitchId);
        r.Role("(AE) Trigger Switch ID", SwitchRole::Writes, "AE Abe.cpp:6019,6041", "Set to 1 when Abe uses the stone.");

        r.Visit("(AO) Level 1", mTlv.mLevel1);
        r.Visit("(AO) Path 1", mTlv.mPath1);
        r.Visit("(AO) Level 2", mTlv.mLevel2);
        r.Visit("(AO) Path 2", mTlv.mPath2);
        r.Visit("(AO) Level 3", mTlv.mLevel3);
        r.Visit("(AO) Path 3", mTlv.mPath3);
    }

    std::string GetIconPath() const override
    {
        return "HandStone";
    }

    Path_HandStone mTlv;
};

struct Editor_LaughingGas final : public MapObjectBaseInterface<Editor_LaughingGas, Path_LaughingGas::kReliveType>
{
public:
    Editor_LaughingGas()
        : MapObjectBaseInterface<Editor_LaughingGas, Path_LaughingGas::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Laughing Gas Switch ID", mTlv.mLaughingGasSwitchId);
        r.Role("Laughing Gas Switch ID", SwitchRole::Reads, "AE LaughingGas.cpp:50,261", "The gas works only while it is set.");
    }

    std::string GetIconPath() const override
    {
        return "LaughingGas";
    }

    Path_LaughingGas mTlv;
};

struct Editor_InvisibleSwitch final : public MapObjectBaseInterface<Editor_InvisibleSwitch, Path_InvisibleSwitch::kReliveType>
{
public:
    Editor_InvisibleSwitch()
        : MapObjectBaseInterface<Editor_InvisibleSwitch, Path_InvisibleSwitch::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Writes, "lib GameObjects/InvisibleSwitch.cpp:87", "Abe or a creature walks in: does its Action on the switch.");
        r.Visit("Action", mTlv.mAction);
        r.Visit("Activation Delay", mTlv.mActivationDelay);
        r.Visit("Set Off Alarm", mTlv.mSetOffAlarm);
        r.Visit("Scale", mTlv.mScale);
    }

    std::string GetIconPath() const override
    {
        return "InvisibleSwitch";
    }

    Path_InvisibleSwitch mTlv;
};

struct Editor_Water final : public MapObjectBaseInterface<Editor_Water, Path_Water::kReliveType>
{
public:
    Editor_Water()
        : MapObjectBaseInterface<Editor_Water, Path_Water::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Max Drops", mTlv.mMaxDrops);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "AE Water.cpp:256,313,377", "The water drops while the switch is set.");
        r.Visit("Splash Time", mTlv.mSplashTime);
        r.Visit("Splash X Velocity", mTlv.mSplashVelX);
        r.Visit("Water Duration", mTlv.mWaterDuration);
    }

    std::string GetIconPath() const override
    {
        return "Water";
    }

    Path_Water mTlv;
};

struct Editor_GasEmitter final : public MapObjectBaseInterface<Editor_GasEmitter, Path_GasEmitter::kReliveType>
{
public:
    Editor_GasEmitter()
        : MapObjectBaseInterface<Editor_GasEmitter, Path_GasEmitter::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("(AE) Switch ID", mTlv.mSwitchId);
        r.Role("(AE) Switch ID", SwitchRole::Reads, "lib GameObjects/GasEmitter.cpp:75", "Emits gas while it is set.");
        r.Visit("(AE) Colour", mTlv.mColour);
    }

    std::string GetIconPath() const override
    {
        return "GasEmitter";
    }

    Path_GasEmitter mTlv;
};

struct Editor_BackgroundAnimation final : public MapObjectBaseInterface<Editor_BackgroundAnimation, Path_BackgroundAnimation::kReliveType>
{
public:
    Editor_BackgroundAnimation()
        : MapObjectBaseInterface<Editor_BackgroundAnimation, Path_BackgroundAnimation::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Animation ID", mTlv.mAnimId);
        r.Visit("Is Semi Trans", mTlv.mIsSemiTrans);
        r.Visit("Semi Trans Mode", mTlv.mSemiTransMode);
        r.Visit("(AO) Sound Effect", mTlv.mSoundEffect);
        r.Visit("(AE) Layer", mTlv.mLayer);
    }

    std::string GetIconPath() const override
    {
        return "BackgroundAnimation";
    }

    Path_BackgroundAnimation mTlv;
};

struct Editor_LiftPoint final : public MapObjectBaseInterface<Editor_LiftPoint, Path_LiftPoint::kReliveType>
{
public:
    Editor_LiftPoint()
        : MapObjectBaseInterface<Editor_LiftPoint, Path_LiftPoint::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Lift Point ID", mTlv.mLiftPointId);
        r.Visit("Start Point", mTlv.mIsStartPoint);
        r.Visit("Lift Point Stop Type", mTlv.mLiftPointStopType);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Ignore Lift Mover", mTlv.mIgnoreLiftMover);
        r.VisitTheme("Theme", mTlv.mTheme, ThemedType::eLiftPoint);
        r.Visit("(AE) Wheel Squeaks Every Frame", mTlv.mWheelSqueaksEveryFrame);
        r.Visit("(AE) Wheel In Front Of Lift", mTlv.mWheelInFrontOfLift);
    }

    std::string GetIconPath() const override
    {
        return "LiftPoint";
    }

    Path_LiftPoint mTlv;
};

struct Editor_PullRingRope final : public MapObjectBaseInterface<Editor_PullRingRope, Path_PullRingRope::kReliveType>
{
public:
    Editor_PullRingRope()
        : MapObjectBaseInterface<Editor_PullRingRope, Path_PullRingRope::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Writes, "AE PullRingRope.cpp:162; AO PullRingRope.cpp:239", "Pulled: does its Action on the switch.");
        r.Visit("Action", mTlv.mAction);
        r.Visit("Rope Length", mTlv.mRopeLength);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("On Sound", mTlv.mOnSound);
        r.Visit("Off Sound", mTlv.mOffSound);
        r.Visit("Sound Direction", mTlv.mSoundDirection);
        r.VisitTheme("Theme", mTlv.mTheme, ThemedType::ePullRingRope);
    }

    std::string GetIconPath() const override
    {
        return "PullRingRope";
    }

    Path_PullRingRope mTlv;
};

struct Editor_MultiSwitchController final : public MapObjectBaseInterface<Editor_MultiSwitchController, Path_MultiSwitchController::kReliveType>
{
public:
    Editor_MultiSwitchController()
        : MapObjectBaseInterface<Editor_MultiSwitchController, Path_MultiSwitchController::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Output Switch ID", mTlv.mOutputSwitchId);
        r.Role("Output Switch ID", SwitchRole::Writes, "AE MultiSwitchController.cpp:133,265", "Does the Action on this switch when the inputs are met.");
        r.Visit("Action", mTlv.mAction);
        r.Visit("On/Off Delay", mTlv.mOnOffDelay);
        r.Visit("Input Switch ID 1", mTlv.mInputSwitchId1);
        r.Role("Input Switch ID 1", SwitchRole::Reads, "AE MultiSwitchController.cpp:69,123", "An input; the controller also CLEARS an input id (> 1) after it has fired (:141-168). Id 1 = unused input.");
        r.Visit("Input Switch ID 2", mTlv.mInputSwitchId2);
        r.Role("Input Switch ID 2", SwitchRole::Reads, "AE MultiSwitchController.cpp:78,123", "See 1.");
        r.Visit("Input Switch ID 3", mTlv.mInputSwitchId3);
        r.Role("Input Switch ID 3", SwitchRole::Reads, "AE MultiSwitchController.cpp:87,123", "See 1.");
        r.Visit("Input Switch ID 4", mTlv.mInputSwitchId4);
        r.Role("Input Switch ID 4", SwitchRole::Reads, "AE MultiSwitchController.cpp:96,123", "See 1.");
        r.Visit("Input Switch ID 5", mTlv.mInputSwitchId5);
        r.Role("Input Switch ID 5", SwitchRole::Reads, "AE MultiSwitchController.cpp:105,123", "See 1.");
        r.Visit("Input Switch ID 6", mTlv.mInputSwitchId6);
        r.Role("Input Switch ID 6", SwitchRole::Reads, "AE MultiSwitchController.cpp:114,123", "See 1.");
    }

    std::string GetIconPath() const override
    {
        return "MultiSwitchController";
    }

    Path_MultiSwitchController mTlv;
};

struct Editor_SecurityOrb final : public MapObjectBaseInterface<Editor_SecurityOrb, Path_SecurityOrb::kReliveType>
{
public:
    Editor_SecurityOrb()
        : MapObjectBaseInterface<Editor_SecurityOrb, Path_SecurityOrb::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
    }

    std::string GetIconPath() const override
    {
        return "SecurityOrb";
    }

    Path_SecurityOrb mTlv;
};

struct Editor_InvisibleZone final : public MapObjectBaseInterface<Editor_InvisibleZone, Path_InvisibleZone::kReliveType>
{
public:
    Editor_InvisibleZone()
        : MapObjectBaseInterface<Editor_InvisibleZone, Path_InvisibleZone::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    std::string GetIconPath() const override
    {
        return "InvisibleZone";
    }

    Path_InvisibleZone mTlv;
};

struct Editor_ContinuePoint final : public MapObjectBaseInterface<Editor_ContinuePoint, Path_ContinuePoint::kReliveType>
{
public:
    Editor_ContinuePoint()
        : MapObjectBaseInterface<Editor_ContinuePoint, Path_ContinuePoint::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("(AO) Zone Number", mTlv.mZoneNumber);
        r.Visit("(AO) Clear From ID", mTlv.mClearFromId);
        r.Visit("(AO) Clear To ID", mTlv.mClearToId);
        r.Visit("(AO) Elum Restarts", mTlv.mElumRestarts);
        r.Visit("(AO) Abe Spawn Dir", mTlv.mAbeSpawnDir);
        r.Visit("(AE) Scale", mTlv.mScale);
        r.Visit("(AE) Save File ID", mTlv.mSaveFileId);
    }

    std::string GetIconPath() const override
    {
        return "ContinuePoint";
    }

    Path_ContinuePoint mTlv;
};

struct Editor_WheelSyncer final : public MapObjectBaseInterface<Editor_WheelSyncer, Path_WheelSyncer::kReliveType>
{
public:
    Editor_WheelSyncer()
        : MapObjectBaseInterface<Editor_WheelSyncer, Path_WheelSyncer::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Input Switch ID 1", mTlv.mInputSwitchId1);
        r.Role("Input Switch ID 1", SwitchRole::Reads, "AE WheelSyncer.cpp:25", "The wheels it syncs.");
        r.Visit("Input Switch ID 2", mTlv.mInputSwitchId2);
        r.Role("Input Switch ID 2", SwitchRole::Reads, "AE WheelSyncer.cpp:26", "See 1.");
        r.Visit("Output Switch ID", mTlv.mOutputSwitchId);
        r.Role("Output Switch ID", SwitchRole::Writes, "AE WheelSyncer.cpp:85", "Set to whether the wheels are in sync.");
        r.Visit("Output Requirement", mTlv.mOutputRequirement);
        r.Visit("Input Switch ID 3", mTlv.mInputSwitchId3);
        r.Role("Input Switch ID 3", SwitchRole::Reads, "AE WheelSyncer.cpp:27", "See 1.");
        r.Visit("Input Switch ID 4", mTlv.mInputSwitchId4);
        r.Role("Input Switch ID 4", SwitchRole::Reads, "AE WheelSyncer.cpp:28", "See 1.");
        r.Visit("Input Switch ID 5", mTlv.mInputSwitchId5);
        r.Role("Input Switch ID 5", SwitchRole::Reads, "AE WheelSyncer.cpp:29", "See 1.");
        r.Visit("Input Switch ID 6", mTlv.mInputSwitchId6);
        r.Role("Input Switch ID 6", SwitchRole::Reads, "AE WheelSyncer.cpp:30", "See 1.");
    }

    std::string GetIconPath() const override
    {
        return "WheelSyncer";
    }

    Path_WheelSyncer mTlv;
};

struct Editor_LevelLoader final : public MapObjectBaseInterface<Editor_LevelLoader, Path_LevelLoader::kReliveType>
{
public:
    Editor_LevelLoader()
        : MapObjectBaseInterface<Editor_LevelLoader, Path_LevelLoader::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "AE LevelLoader.cpp:37; AE Abe.cpp:7416", "Loads the destination when set.");
        r.Visit("Destination Level", mTlv.mDestLevel);
        r.Visit("Destination Path", mTlv.mDestPath);
        r.Visit("Destination Camera", mTlv.mDestCamera);
        r.Visit("Movie 1", mTlv.mMovie1);
        r.Visit("Movie 2", mTlv.mMovie2);
        r.Visit("Movie 3", mTlv.mMovie3);
    }

    std::string GetIconPath() const override
    {
        return "LevelLoader";
    }

    Path_LevelLoader mTlv;
};

struct Editor_Pulley final : public MapObjectBaseInterface<Editor_Pulley, Path_Pulley::kReliveType>
{
public:
    Editor_Pulley()
        : MapObjectBaseInterface<Editor_Pulley, Path_Pulley::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    std::string GetIconPath() const override
    {
        return "Pulley";
    }

    Path_Pulley mTlv;
};

struct Editor_FlyingSlig final : public MapObjectBaseInterface<Editor_FlyingSlig, Path_FlyingSlig::kReliveType>
{
public:
    Editor_FlyingSlig()
        : MapObjectBaseInterface<Editor_FlyingSlig, Path_FlyingSlig::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Spawn Delay State", mTlv.mSpawnDelayState);
        r.Visit("Spawn Move Delay", mTlv.mSpawnMoveDelay);
        r.Visit("Patrol Pause Min", mTlv.mPatrolPauseMin);
        r.Visit("Patrol Pause Max", mTlv.mPatrolPauseMax);
        r.Visit("Start Direction", mTlv.mFacing);
        r.Visit("Panic Delay", mTlv.mPanicDelay);
        r.Visit("Give Up Chase Delay", mTlv.mGiveUpChaseDelay);
        r.Visit("Pre-chase Delay", mTlv.mPrechaseDelay);
        r.Visit("Slig Bound/Persist ID", mTlv.mSligBoundId);
        r.Visit("Alerted Listen Time", mTlv.mAlertedListenTime);
        r.Visit("Spawner Switch ID", mTlv.mSpawnerSwitchId);
        r.Role("Spawner Switch ID", SwitchRole::Unused, "AE FlyingSlig.cpp (no use)", "The flying Slig ignores it; the spawner TLV uses the field.");
        r.Visit("Grenade Delay", mTlv.mGrenadeDelay);
        r.Visit("Max Velocity", mTlv.mMaxVelocity);
        r.Visit("Launch Grenade Switch ID", mTlv.mLaunchGrenadeSwitchId);
        r.Role("Launch Grenade Switch ID", SwitchRole::Reads, "AE FlyingSlig.cpp:202,721", "Throws grenades while it is set.");
        r.Visit("Persistant", mTlv.mPersistant);
    }

    std::string GetIconPath() const override
    {
        return "FlyingSlig";
    }

    Path_FlyingSlig mTlv;
};

struct Editor_FlyingSligSpawner final : public MapObjectBaseInterface<Editor_FlyingSligSpawner, Path_FlyingSligSpawner::kReliveType>
{
public:
    Editor_FlyingSligSpawner()
        : MapObjectBaseInterface<Editor_FlyingSligSpawner, Path_FlyingSligSpawner::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Spawn Delay State", mTlv.mSpawnDelayState);
        r.Visit("Spawn Move Delay", mTlv.mSpawnMoveDelay);
        r.Visit("Patrol Pause Min", mTlv.mPatrolPauseMin);
        r.Visit("Patrol Pause Max", mTlv.mPatrolPauseMax);
        r.Visit("Start Direction", mTlv.mFacing);
        r.Visit("Panic Delay", mTlv.mPanicDelay);
        r.Visit("Give Up Chase Delay", mTlv.mGiveUpChaseDelay);
        r.Visit("Pre-chase Delay", mTlv.mPrechaseDelay);
        r.Visit("Slig Bound/Persist ID", mTlv.mSligBoundId);
        r.Visit("Listen Time", mTlv.mAlertedListenTime);
        r.Visit("Spawner Switch ID", mTlv.mSpawnerSwitchId);
        r.Role("Spawner Switch ID", SwitchRole::Both, "AE FlyingSligSpawner.cpp:85 (Do_Operation false), :90 (Get)", "Spawns when set and clears it again.");
        r.Visit("Grenade Delay", mTlv.mGrenadeDelay);
        r.Visit("Max Velocity", mTlv.mMaxVelocity);
        r.Visit("Launch Grenade Switch ID", mTlv.mLaunchGrenadeSwitchId);
        r.Role("Launch Grenade Switch ID", SwitchRole::Reads, "AE FlyingSlig.cpp:202,721 (passed to the Slig it spawns)", "Handed to the spawned Slig.");
        r.Visit("Persistant", mTlv.mPersistant);
    }

    std::string GetIconPath() const override
    {
        return "FlyingSligSpawner";
    }

    Path_FlyingSligSpawner mTlv;
};

struct Editor_DeathDrop final : public MapObjectBaseInterface<Editor_DeathDrop, Path_DeathDrop::kReliveType>
{
public:
    Editor_DeathDrop()
        : MapObjectBaseInterface<Editor_DeathDrop, Path_DeathDrop::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
        r.Visit("(AE) Silent For Mine Car", mTlv.mSilentForMineCar);
    }

    std::string GetIconPath() const override
    {
        return "DeathDrop";
    }

    Path_DeathDrop mTlv;
};

struct Editor_SligSpawner final : public MapObjectBaseInterface<Editor_SligSpawner, Path_SligSpawner::kReliveType>
{
public:
    Editor_SligSpawner()
        : MapObjectBaseInterface<Editor_SligSpawner, Path_SligSpawner::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Start State", mTlv.mStartState);
        r.Visit("(AE) Death Mode", mTlv.mDeathMode);
        r.Visit("(AE) Can Beat", mTlv.mCanBeat);
        r.Visit("(AE) Can Z Shoot", mTlv.mCanZShoot);
        r.Visit("Pause Time", mTlv.mPauseTime);
        r.Visit("Pause Left Min", mTlv.mPauseLeftMin);
        r.Visit("Pause Left Max", mTlv.mPauseLeftMax);
        r.Visit("Pause Right Min", mTlv.mPauseRightMin);
        r.Visit("Pause Right Max", mTlv.mPauseRightMax);
        r.Visit("Shoot Possessed Sligs", mTlv.mShootPossessedSligs);
        r.Visit("Shoot On Sight Delay", mTlv.mShootOnSightDelay);
        r.Visit("Bullet Shoot Count", mTlv.mNumTimesToShoot);

        r.Visit("Code 1", mTlv.mCode1);
        r.Visit("Code 2", mTlv.mCode2);
        r.Visit("Chase Abe When Spotted", mTlv.mChaseAbeWhenSpotted);
        r.Visit("Facing", mTlv.mFacing);
        r.Visit("Panic Timeout", mTlv.mPanicTimeout);
        r.Visit("Stop Chase Delay", mTlv.mStopChaseDelay);
        r.Visit("Time To Wait Before Chase", mTlv.mTimeToWaitBeforeChase);
        r.Visit("Slig Bound/Persist ID", mTlv.mSligBoundId);
        r.Visit("Alerted Listen Time", mTlv.mAlertedListenTime);
        r.Visit("Percent Say What", mTlv.mPercentSayWhat);
        r.Visit("Percent Beat Mudokon", mTlv.mPercentBeatMud);
        r.Visit("Z Shoot Delay", mTlv.mZShootDelay);
        r.Visit("Stay Awake", mTlv.mStayAwake);
        r.Visit("Noise Wake Up Distance (Grids)", mTlv.mNoiseWakeUpDistance);
        r.Visit("Slig Spawner Switch ID", mTlv.mSligSpawnerSwitchId);
        r.Role("Slig Spawner Switch ID", SwitchRole::Both, "AE SligSpawner.cpp:74 (Set 0), :80 (Get); AO SligSpawner.cpp:45 (Get)", "Spawns a Slig when set (the AE spawner clears it again).");
        r.Visit("(AE) Unlimited Spawns", mTlv.mUnlimitedSpawns); // HIDDEN
        r.Visit("(AO) Disabled Resources", mTlv.mDisabledResourcesAO.Raw().all);
        r.Visit("(AE) Disabled Resources", mTlv.mDisabledResourcesAE);
    }

    std::string GetIconPath() const override
    {
        return "SligSpawner";
    }

    Path_SligSpawner mTlv;
};

struct Editor_SligBoundLeft final : public MapObjectBaseInterface<Editor_SligBoundLeft, Path_SligBoundLeft::kReliveType>
{
public:
    Editor_SligBoundLeft()
        : MapObjectBaseInterface<Editor_SligBoundLeft, Path_SligBoundLeft::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
        r.Visit("Slig Bound ID", mTlv.mSligBoundId);
        r.Describe("Slig Bound ID", "Ties this bound to the Sligs that have the same Slig Bound/Persist ID: they patrol between the left and right bounds of that id");
        r.Visit("(AO) Disabled Resources", mTlv.mDisabledResourcesAO.Raw().all);
        r.Visit("(AE) Disabled Resources", mTlv.mDisabledResourcesAE);
        r.Visit("(AE) No Eyes X Offset", mTlv.mNoEyesXOffset);
    }

    std::string GetIconPath() const override
    {
        return "SligLeftBound";
    }

    Path_SligBoundLeft mTlv;
};

struct Editor_SligBoundRight final : public MapObjectBaseInterface<Editor_SligBoundRight, Path_SligBoundRight::kReliveType>
{
public:
    Editor_SligBoundRight()
        : MapObjectBaseInterface<Editor_SligBoundRight, Path_SligBoundRight::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
        r.Visit("Slig Bound ID", mTlv.mSligBoundId);
        r.Describe("Slig Bound ID", "Ties this bound to the Sligs that have the same Slig Bound/Persist ID: they patrol between the left and right bounds of that id");
        r.Visit("(AO) Disabled Resources", mTlv.mDisabledResourcesAO.Raw().all);
        r.Visit("(AE) Disabled Resources", mTlv.mDisabledResourcesAE);
        r.Visit("(AE) No Eyes X Offset", mTlv.mNoEyesXOffset);
    }

    std::string GetIconPath() const override
    {
        return "SligRightBound";
    }

    Path_SligBoundRight mTlv;
};

struct Editor_SligPersist final : public MapObjectBaseInterface<Editor_SligPersist, Path_SligPersist::kReliveType>
{
public:
    Editor_SligPersist()
        : MapObjectBaseInterface<Editor_SligPersist, Path_SligPersist::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
        r.Visit("Slig Bound ID", mTlv.mSligBoundId);
        r.Describe("Slig Bound ID", "Ties this bound to the Sligs that have the same Slig Bound/Persist ID: they patrol between the left and right bounds of that id");
        r.Visit("(AO) Disabled Resources", mTlv.mDisabledResourcesAO.Raw().all);
        r.Visit("(AE) Disabled Resources", mTlv.mDisabledResourcesAE);
        r.Visit("(AE) No Eyes X Offset", mTlv.mNoEyesXOffset);
    }

    std::string GetIconPath() const override
    {
        return "SligPersist";
    }

    Path_SligPersist mTlv;
};

struct Editor_ZSligCover final : public MapObjectBaseInterface<Editor_ZSligCover, Path_ZSligCover::kReliveType>
{
public:
    Editor_ZSligCover()
        : MapObjectBaseInterface<Editor_ZSligCover, Path_ZSligCover::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    std::string GetIconPath() const override
    {
        return "ZSligCover";
    }

    Path_ZSligCover mTlv;
};

struct Editor_WellLocal final : public MapObjectBaseInterface<Editor_WellLocal, Path_WellLocal::kReliveType>
{
public:
    Editor_WellLocal()
        : MapObjectBaseInterface<Editor_WellLocal, Path_WellLocal::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        // Path_WellBase
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "AE Well.cpp:135, Abe.cpp:5687; AO Well.cpp:179, Abe.cpp:7201", "Picks the on or off destination.");
        r.Visit("(AO) Other Well ID", mTlv.mOtherWellId);     // hidden because this is only used by the well express
        r.Visit("(AO) Animation ID (Unused?)", mTlv.mAnimId); // leftover from AO well FG hack
        r.Visit("(AO) Exit X", mTlv.mExitX);
        r.Visit("(AO) Exit Y", mTlv.mExitY);

        // Path_WellLocal
        r.Visit("(AO) Disabled XPos", mTlv.mOffDestX);
        r.Visit("(AO) Disabled YPos", mTlv.mOffDestY);
        r.Visit("(AO) Disabled Level", mTlv.mOffDestLevel);
        r.Visit("(AO) Disabled Path", mTlv.mOffDestPath);
        r.Describe("(AO) Disabled Level", "AO only: kept in a local well's data; the game uses the level and path of an express well only");
        r.Describe("(AO) Disabled Path", "AO only: kept in a local well's data; the game uses the level and path of an express well only");
        r.Visit("Enabled XPos", mTlv.mOnDestX);
        r.Visit("Enabled YPos", mTlv.mOnDestY);
        r.Visit("Emit Leaves", mTlv.mEmitLeaves);
        r.Visit("Leaf XPos", mTlv.mLeafX);
        r.Visit("Leaf YPos", mTlv.mLeafY);
    }

    std::string GetIconPath() const override
    {
        return "WellLocal";
    }

    Path_WellLocal mTlv;
};

struct Editor_BrewMachine final : public MapObjectBaseInterface<Editor_BrewMachine, Path_BrewMachine::kReliveType>
{
public:
    Editor_BrewMachine()
        : MapObjectBaseInterface<Editor_BrewMachine, Path_BrewMachine::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Brew Count", mTlv.mBrewCount);
    }

    std::string GetIconPath() const override
    {
        return "BrewMachine";
    }

    Path_BrewMachine mTlv;
};

struct Editor_Drill final : public MapObjectBaseInterface<Editor_Drill, Path_Drill::kReliveType>
{
public:
    Editor_Drill()
        : MapObjectBaseInterface<Editor_Drill, Path_Drill::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Min Off Time", mTlv.mOnMinPauseTime);
        r.Visit("Max Off Time", mTlv.mOnMaxPauseTime);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "AE Drill.cpp:81", "The drill runs while it is set (for a drill on a switch).");
        r.Visit("Behavior", mTlv.mDrillBehavior);
        r.Visit("Speed", mTlv.mOnSpeed);
        r.Visit("Start State On", mTlv.mStartStateOn);
        r.Visit("Off Speed", mTlv.mOffSpeed);
        r.Visit("Min Off Time Speed Change", mTlv.mOffMinPauseTime);
        r.Visit("Max Off Time Speed Change", mTlv.mOffMaxPauseTime);
        r.Visit("Start Position Bottom", mTlv.mStartPositionBottom);
        r.Visit("Start Direction", mTlv.mDrillDirection);
    }

    std::string GetIconPath() const override
    {
        std::string imagesPath = "Drill/Drill_";
        if (mTlv.Width() > 25)
        {
            return imagesPath + std::to_string(std::min(mTlv.Width() / 25, 9)) + "_1";
        }
        else
        {
            return imagesPath + "1_" + std::to_string(std::min(mTlv.Height() / 20, 9));
        }
    }

    Path_Drill mTlv;
};

struct Editor_Mine final : public MapObjectBaseInterface<Editor_Mine, Path_Mine::kReliveType>
{
public:
    Editor_Mine()
        : MapObjectBaseInterface<Editor_Mine, Path_Mine::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Persist Offscreen", mTlv.mPersistOffscreen);
    }

    std::string GetIconPath() const override
    {
        return "Mine";
    }

    Path_Mine mTlv;
};

struct Editor_Slog final : public MapObjectBaseInterface<Editor_Slog, Path_Slog::kReliveType>
{
public:
    Editor_Slog()
        : MapObjectBaseInterface<Editor_Slog, Path_Slog::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Start Direction", mTlv.mFacing);
        r.Visit("Asleep", mTlv.mAsleep);
        r.Visit("Wake Up Anger", mTlv.mWakeUpAnger);
        r.Visit("Bark Anger", mTlv.mBarkAnger);
        r.Visit("Chase Anger", mTlv.mChaseAnger);
        r.Visit("Chase Delay", mTlv.mChaseDelay);
        r.Visit("Anger Switch ID", mTlv.mAngerSwitchId);
        r.Role("Anger Switch ID", SwitchRole::Reads, "AE Slog.cpp:1578; AO Slog.cpp:1995", "The Slog gets angry when set.");
        r.Visit("(AE) Bone Eating Time", mTlv.mBoneEatingTime);
    }

    std::string GetIconPath() const override
    {
        return "Slog";
    }

    Path_Slog mTlv;
};

struct Editor_ResetPath final : public MapObjectBaseInterface<Editor_ResetPath, Path_ResetPath::kReliveType>
{
public:
    Editor_ResetPath()
        : MapObjectBaseInterface<Editor_ResetPath, Path_ResetPath::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Clear Ids", mTlv.mClearIds);
        r.Visit("From", mTlv.mFrom);
        r.Visit("To", mTlv.mTo);
        r.Visit("Exclude", mTlv.mExclude);
        r.Visit("Clear Objects", mTlv.mClearObjects);
        r.Visit("Path", mTlv.mPath);
        r.Visit("(AE) Enabled", mTlv.mEnabled);
    }

    std::string GetIconPath() const override
    {
        return "ResetPath";
    }

    Path_ResetPath mTlv;
};

struct Editor_TrapDoor final : public MapObjectBaseInterface<Editor_TrapDoor, Path_TrapDoor::kReliveType>
{
public:
    Editor_TrapDoor()
        : MapObjectBaseInterface<Editor_TrapDoor, Path_TrapDoor::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Both, "lib GameObjects/TrapDoor.cpp:69,163,244,277,305", "Opens when the switch differs from its start state; the trap door also SETS the switch itself when it opens or closes (:163,305).");
        r.Visit("Start State", mTlv.mStartState);
        r.Visit("Self Closing", mTlv.mSelfClosing);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Direction", mTlv.mDirection);
        r.Visit("X Offset", mTlv.mXOff);
        r.Visit("(AE) Stay Open Time", mTlv.mStayOpenTime);
        r.VisitTheme("Theme", mTlv.mTheme, ThemedType::eTrapDoor);
    }

    std::string GetIconPath() const override
    {
        return "TrapDoor";
    }

    Path_TrapDoor mTlv;
};

struct Editor_PathTransition final : public MapObjectBaseInterface<Editor_PathTransition, Path_PathTransition::kReliveType>
{
public:
    Editor_PathTransition()
        : MapObjectBaseInterface<Editor_PathTransition, Path_PathTransition::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Next Level", mTlv.mNextLevel);
        r.Visit("Next Path", mTlv.mNextPath);
        r.Visit("Next Camera", mTlv.mNextCamera);
        r.Visit("Movie 1", mTlv.mMovie1);
        r.Visit("Movie 2", mTlv.mMovie2);
        r.Visit("Movie 3", mTlv.mMovie3);
        r.Visit("Wipe Effect", mTlv.mWipeEffect);
        r.Visit("Next Path Scale", mTlv.mNextPathScale);
    }

    std::string GetIconPath() const override
    {
        return "PathTransition";
    }

    Path_PathTransition mTlv;
};

struct Editor_LiftMover final : public MapObjectBaseInterface<Editor_LiftMover, Path_LiftMover::kReliveType>
{
public:
    Editor_LiftMover()
        : MapObjectBaseInterface<Editor_LiftMover, Path_LiftMover::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Lift Mover Switch ID", mTlv.mLiftMoverSwitchId);
        r.Role("Lift Mover Switch ID", SwitchRole::Reads, "AE LiftMover.cpp:65,170; AO LiftMover.cpp:74,190", "Moves the lift while it is set.");
        r.Visit("Target Lift Point ID", mTlv.mTargetLiftPointId);
        r.Visit("Move Direction", mTlv.mMoveDirection);
    }

    std::string GetIconPath() const override
    {
        return "LiftMover";
    }

    Path_LiftMover mTlv;
};

struct Editor_RockSack final : public MapObjectBaseInterface<Editor_RockSack, Path_RockSack::kReliveType>
{
public:
    Editor_RockSack()
        : MapObjectBaseInterface<Editor_RockSack, Path_RockSack::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Rock Fall Direction", mTlv.mRockFallDirection);
        r.Visit("X Velocity", mTlv.mVelX);
        r.Visit("Y Velocity", mTlv.mVelY);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Rock Amount", mTlv.mRockAmount);
        r.VisitChoice("Theme", mTlv.mTheme, {"", "Rock", "Meat", "Bone"});
        r.Describe("Theme", "The look of the sack: empty is the look of what the path gives (the path's Throwable), as the sack gives that; a name is the look of that throwable's sack (a game without its art uses the sack's own)");
    }

    std::string GetIconPath() const override
    {
        return "RockSack";
    }

    Path_RockSack mTlv;
};

struct Editor_TimerTrigger final : public MapObjectBaseInterface<Editor_TimerTrigger, Path_TimerTrigger::kReliveType>
{
public:
    Editor_TimerTrigger()
        : MapObjectBaseInterface<Editor_TimerTrigger, Path_TimerTrigger::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Input Switch ID", mTlv.mInputSwitchId);
        r.Role("Input Switch ID", SwitchRole::Reads, "lib GameObjects/TimerTrigger.cpp:24,44,60", "Starts the timer when it changes.");
        r.Visit("Activation Delay", mTlv.mActivationDelay);
        r.Visit("Output Switch ID 1", mTlv.mOutputSwitchId1);
        r.Role("Output Switch ID 1", SwitchRole::Writes, "lib GameObjects/TimerTrigger.cpp:29-33", "Toggled when the timer ends.");
        r.Visit("Output Switch ID 2", mTlv.mOutputSwitchId2);
        r.Role("Output Switch ID 2", SwitchRole::Writes, "lib GameObjects/TimerTrigger.cpp:29-33", "See 1.");
        r.Visit("Output Switch ID 3", mTlv.mOutputSwitchId3);
        r.Role("Output Switch ID 3", SwitchRole::Writes, "lib GameObjects/TimerTrigger.cpp:29-33", "See 1.");
        r.Visit("Output Switch ID 4", mTlv.mOutputSwitchId4);
        r.Role("Output Switch ID 4", SwitchRole::Writes, "lib GameObjects/TimerTrigger.cpp:29-33", "See 1.");
    }

    std::string GetIconPath() const override
    {
        return "TimerTrigger";
    }

    Path_TimerTrigger mTlv;
};

struct Editor_MotionDetector final : public MapObjectBaseInterface<Editor_MotionDetector, Path_MotionDetector::kReliveType>
{
public:
    Editor_MotionDetector()
        : MapObjectBaseInterface<Editor_MotionDetector, Path_MotionDetector::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Device X", mTlv.mDeviceX);
        r.Visit("Device Y", mTlv.mDeviceY);
        r.Visit("Speed", mTlv.mSpeedx256); // Note the potential scaling factor of 256 based on field name
        r.Visit("Initial Move Direction", mTlv.mInitialMoveDirection);
        r.Visit("Draw Flare", mTlv.mDrawFlare);
        r.Visit("Disable Switch ID", mTlv.mDisableSwitchId);
        r.Role("Disable Switch ID", SwitchRole::Reads, "AE MotionDetector.cpp:110,186,263; AO MotionDetector.cpp:112,159,296", "The detector is off while set.");
        r.Visit("Alarm Switch ID", mTlv.mAlarmSwitchId);
        r.Role("Alarm Switch ID", SwitchRole::Writes, "AE MotionDetector.cpp:311; AO MotionDetector.cpp:219; lib GameObjects/Alarm.cpp:127,218", "Handed to the Alarm it creates, which sets it to 1 while the alarm sounds and clears it after.");
        r.Visit("Alarm Duration", mTlv.mAlarmDuration);
    }

    std::string GetIconPath() const override
    {
        return "MotionDetector/" + std::to_string(std::max(std::min((mTlv.Width() / 26), 10), 0));
    }

    bool OwnPosition(int& x, int& y) const override
    {
        x = mTlv.mDeviceX;
        y = mTlv.mDeviceY;
        return true;
    }
    void SetOwnPosition(int x, int y) override
    {
        mTlv.mDeviceX = static_cast<decltype(mTlv.mDeviceX)>(std::max(0, std::min(x, 65535)));
        mTlv.mDeviceY = static_cast<decltype(mTlv.mDeviceY)>(std::max(0, std::min(y, 65535)));
    }
    void TranslateOwnPosition(int dx, int dy) override
    {
        if (mTlv.mDeviceX > 0)
        {
            mTlv.mDeviceX = static_cast<decltype(mTlv.mDeviceX)>(std::max(1, mTlv.mDeviceX + dx));
        }
        if (mTlv.mDeviceY > 0)
        {
            mTlv.mDeviceY = static_cast<decltype(mTlv.mDeviceY)>(std::max(1, mTlv.mDeviceY + dy));
        }
    }
    void DefaultOwnPosition(int& x, int& y) const override
    {
        // (the editor keeps the size in the bottom right fields)
        x = mTlv.mTopLeftX + mTlv.mBottomRightX / 2;
        y = mTlv.mTopLeftY + mTlv.mBottomRightY - 36;
    }

    Path_MotionDetector mTlv;
};

struct Editor_MineCar final : public MapObjectBaseInterface<Editor_MineCar, Path_MineCar::kReliveType>
{
public:
    Editor_MineCar()
        : MapObjectBaseInterface<Editor_MineCar, Path_MineCar::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
    }

    std::string GetIconPath() const override
    {
        return "MineCar";
    }

    Path_MineCar mTlv;
};

struct Editor_ExplosionSet final : public MapObjectBaseInterface<Editor_ExplosionSet, Path_ExplosionSet::kReliveType>
{
public:
    Editor_ExplosionSet()
        : MapObjectBaseInterface<Editor_ExplosionSet, Path_ExplosionSet::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Start Enabled", mTlv.mStartEnabled);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "AE ExplosionSet.cpp:126", "Explodes when set (an id > 0).");
        r.Visit("Spawn Assets", mTlv.mSpawnAssets);
        r.Visit("Start Delay", mTlv.mStartDelay);
        r.Visit("Start Direction", mTlv.mStartDirection);
        r.Visit("Asset Interval", mTlv.mAssetInterval);
        r.Visit("Grid Spacing", mTlv.mGridSpacing);
        r.Visit("Increasing Grid Spacing", mTlv.mIncreasingGridSpacing);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Air Explosions", mTlv.mAirExplosions);
        r.Visit("Falling Item Theme", mTlv.mFallingItemTheme);
    }

    std::string GetIconPath() const override
    {
        return "ExplosionSet";
    }

    Path_ExplosionSet mTlv;
};

struct Editor_ColourfulMeter final : public MapObjectBaseInterface<Editor_ColourfulMeter, Path_ColourfulMeter::kReliveType>
{
public:
    Editor_ColourfulMeter()
        : MapObjectBaseInterface<Editor_ColourfulMeter, Path_ColourfulMeter::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "AE ColourfulMeter.cpp:39,80,97", "The meter fills (or empties) when the switch changes.");
        r.Visit("Number Of Meter Bars", mTlv.mNumberOfMeterBars);
        r.Visit("Mines Alarm Countdown (Seconds)", mTlv.mMinesAlarmCountdown);
        r.Visit("Start Filled", mTlv.mStartFilled);
    }

    std::string GetIconPath() const override
    {
        return "ColourfulMeter";
    }

    Path_ColourfulMeter mTlv;
};

struct Editor_Alarm final : public MapObjectBaseInterface<Editor_Alarm, Path_Alarm::kReliveType>
{
public:
    Editor_Alarm()
        : MapObjectBaseInterface<Editor_Alarm, Path_Alarm::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Both, "lib GameObjects/Alarm.cpp:127,175,213,218", "The alarm sets it to 1 while it sounds and clears it again; it starts counting only when it is enabled (:19).");
        r.Visit("Duration", mTlv.mAlarmDuration);
    }

    std::string GetIconPath() const override
    {
        return "Alarm";
    }

    Path_Alarm mTlv;
};

struct Editor_DemoSpawnPoint final : public MapObjectBaseInterface<Editor_DemoSpawnPoint, Path_DemoSpawnPoint::kReliveType>
{
public:
    Editor_DemoSpawnPoint()
        : MapObjectBaseInterface<Editor_DemoSpawnPoint, Path_DemoSpawnPoint::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    std::string GetIconPath() const override
    {
        return "DemoSpawnPoint";
    }

    Path_DemoSpawnPoint mTlv;
};

struct Editor_SlapLock final : public MapObjectBaseInterface<Editor_SlapLock, Path_SlapLock::kReliveType>
{
public:
    Editor_SlapLock()
        : MapObjectBaseInterface<Editor_SlapLock, Path_SlapLock::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Target Tomb ID 1", mTlv.mTargetTombSwitchId1);
        r.Role("Target Tomb ID 1", SwitchRole::Writes, "AE SlapLock.cpp:438 -> SlapLockWhirlWind.cpp:20,141", "Handed to the whirlwind the lock releases, which sets it.");
        r.Visit("Target Tomb ID 2", mTlv.mTargetTombSwitchId2);
        r.Role("Target Tomb ID 2", SwitchRole::Both, "AE SlapLock.cpp:71,77,439 -> SlapLockWhirlWind.cpp:20,141", "Read to see the tomb is already open, and handed to the whirlwind, which sets it.");
        r.Visit("Has Ghost", mTlv.mHasGhost);
        r.Visit("Give Invisibility Power-up", mTlv.mGiveInvisibilityPowerup);
        r.Visit("Invisibility Duration", mTlv.mInvisibilityDuration);
        r.Visit("Toggle Switch ID", mTlv.mSlapOutputSwitchId);
        r.Role("Toggle Switch ID", SwitchRole::Writes, "AE SlapLock.cpp:451", "Toggled when the lock is solved.");
    }

    std::string GetIconPath() const override
    {
        return "SlapLock";
    }

    Path_SlapLock mTlv;
};

struct Editor_Slurg final : public MapObjectBaseInterface<Editor_Slurg, Path_Slurg::kReliveType>
{
public:
    Editor_Slurg()
        : MapObjectBaseInterface<Editor_Slurg, Path_Slurg::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Time Until Turning Around", mTlv.mMovingTimer);
        r.Visit("Start Direction", mTlv.mFacing);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Switch ID (increment by 1 on death)", mTlv.mSlurgSwitchId);
        r.Role("Switch ID (increment by 1 on death)", SwitchRole::Writes, "AE Slurg.cpp:188 (SwitchStates_Add)", "A COUNTER: every Slurg that dies adds 1 (ids > 1). Not a boolean.");
    }

    std::string GetIconPath() const override
    {
        return "Slurg";
    }

    Path_Slurg mTlv;
};

struct Editor_DoorBlocker final : public MapObjectBaseInterface<Editor_DoorBlocker, Path_DoorBlocker::kReliveType>
{
public:
    Editor_DoorBlocker()
        : MapObjectBaseInterface<Editor_DoorBlocker, Path_DoorBlocker::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "AE DoorBlocker.cpp:39,74", "Removes the blocker when set.");
    }

    std::string GetIconPath() const override
    {
        return "DoorBlocker";
    }

    Path_DoorBlocker mTlv;
};

struct Editor_Dove final : public MapObjectBaseInterface<Editor_Dove, Path_Dove::kReliveType>
{
public:
    Editor_Dove()
        : MapObjectBaseInterface<Editor_Dove, Path_Dove::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Dove Count", mTlv.mDoveCount);
        r.Visit("Pixel Perfect", mTlv.mPixelPerfect);
        r.Visit("Scale", mTlv.mScale);
    }

    std::string GetIconPath() const override
    {
        return "Dove";
    }

    Path_Dove mTlv;
};

struct Editor_BirdPortalExit final : public MapObjectBaseInterface<Editor_BirdPortalExit, Path_BirdPortalExit::kReliveType>
{
public:
    Editor_BirdPortalExit()
        : MapObjectBaseInterface<Editor_BirdPortalExit, Path_BirdPortalExit::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Exit Direction", mTlv.mExitSide);
        r.Visit("Scale", mTlv.mScale);
    }

    std::string GetIconPath() const override
    {
        return "BirdPortalExit";
    }

    Path_BirdPortalExit mTlv;
};

struct Editor_DoorFlame final : public MapObjectBaseInterface<Editor_DoorFlame, Path_DoorFlame::kReliveType>
{
public:
    Editor_DoorFlame()
        : MapObjectBaseInterface<Editor_DoorFlame, Path_DoorFlame::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "AE DoorFlame.cpp:333,420,456; AO DoorFlame.cpp:324,388,427", "The flame is on while set.");
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Colour", mTlv.mColour);
    }

    std::string GetIconPath() const override
    {
        return "DoorFlame";
    }

    Path_DoorFlame mTlv;
};

struct Editor_TrainDoor final : public MapObjectBaseInterface<Editor_TrainDoor, Path_TrainDoor::kReliveType>
{
public:
    Editor_TrainDoor()
        : MapObjectBaseInterface<Editor_TrainDoor, Path_TrainDoor::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Direction", mTlv.mDirection);
    }

    std::string GetIconPath() const override
    {
        return "TrainDoor";
    }

    Path_TrainDoor mTlv;
};

struct Editor_Greeter final : public MapObjectBaseInterface<Editor_Greeter, Path_Greeter::kReliveType>
{
public:
    Editor_Greeter()
        : MapObjectBaseInterface<Editor_Greeter, Path_Greeter::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Motion Detector Speed", mTlv.mMotionDetectorSpeed);
        r.Visit("Facing", mTlv.mFacing);
    }

    std::string GetIconPath() const override
    {
        return "Greeter";
    }

    Path_Greeter mTlv;
};

struct Editor_ScrabBoundLeft final : public MapObjectBaseInterface<Editor_ScrabBoundLeft, Path_ScrabBoundLeft::kReliveType>
{
public:
    Editor_ScrabBoundLeft()
        : MapObjectBaseInterface<Editor_ScrabBoundLeft, Path_ScrabBoundLeft::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    std::string GetIconPath() const override
    {
        return "ScrabLeftBound";
    }

    Path_ScrabBoundLeft mTlv;
};

struct Editor_ScrabBoundRight final : public MapObjectBaseInterface<Editor_ScrabBoundRight, Path_ScrabBoundRight::kReliveType>
{
public:
    Editor_ScrabBoundRight()
        : MapObjectBaseInterface<Editor_ScrabBoundRight, Path_ScrabBoundRight::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    std::string GetIconPath() const override
    {
        return "ScrabRightBound";
    }

    Path_ScrabBoundRight mTlv;
};

struct Editor_CreditsController final : public MapObjectBaseInterface<Editor_CreditsController, Path_CreditsController::kReliveType>
{
public:
    Editor_CreditsController()
        : MapObjectBaseInterface<Editor_CreditsController, Path_CreditsController::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    Path_CreditsController mTlv;
};

struct Editor_MovieStone final : public MapObjectBaseInterface<Editor_MovieStone, Path_MovieStone::kReliveType>
{
public:
    Editor_MovieStone()
        : MapObjectBaseInterface<Editor_MovieStone, Path_MovieStone::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Movie Name", mTlv.mMovieName);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("(AE) Trigger Switch ID", mTlv.mTriggerSwitchId);
        r.Role("(AE) Trigger Switch ID", SwitchRole::Writes, "AE Abe.cpp:6030,6041", "Set to 1 when Abe uses the stone.");
    }

    std::string GetIconPath() const override
    {
        return "MovieStone";
    }

    Path_MovieStone mTlv;
};

struct Editor_MovingBomb final : public MapObjectBaseInterface<Editor_MovingBomb, Path_MovingBomb::kReliveType>
{
public:
    Editor_MovingBomb()
        : MapObjectBaseInterface<Editor_MovingBomb, Path_MovingBomb::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Speed", mTlv.mSpeed);
        r.Visit("Start Moving Switch ID", mTlv.mStartMovingSwitchId);
        r.Role("Start Moving Switch ID", SwitchRole::Reads, "AE MovingBomb.cpp:333; AO MovingBomb.cpp:372", "The bomb starts moving when set.");
        r.Visit("Triggered By Alarm", mTlv.mTriggeredByAlarm);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Start Speed", mTlv.mStartSpeed);
        r.Visit("Persist Offscreen", mTlv.mPersistOffscreen);
    }

    std::string GetIconPath() const override
    {
        return "MovingBomb";
    }

    Path_MovingBomb mTlv;
};

struct Editor_MovingBombStopper final : public MapObjectBaseInterface<Editor_MovingBombStopper, Path_MovingBombStopper::kReliveType>
{
public:
    Editor_MovingBombStopper()
        : MapObjectBaseInterface<Editor_MovingBombStopper, Path_MovingBombStopper::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Min Stop Time", mTlv.mMinStopTime);
        r.Visit("Max Stop Time", mTlv.mMaxStopTime);
    }

    std::string GetIconPath() const override
    {
        return "MovingBombStopper";
    }

    Path_MovingBombStopper mTlv;
};

struct Editor_SecurityDoor final : public MapObjectBaseInterface<Editor_SecurityDoor, Path_SecurityDoor::kReliveType>
{
public:
    Editor_SecurityDoor()
        : MapObjectBaseInterface<Editor_SecurityDoor, Path_SecurityDoor::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Writes, "AE SecurityDoor.cpp:286; AO SecurityDoor.cpp:251", "Set to 1 when Abe says the right password.");
        r.Visit("Code 1", mTlv.mCode1);
        r.Visit("Code 2", mTlv.mCode2);
        r.Visit("X Position", mTlv.mXPos);
        r.Visit("Y Position", mTlv.mYPos);
    }

    std::string GetIconPath() const override
    {
        return "SecurityDoor";
    }

    bool OwnPosition(int& x, int& y) const override
    {
        x = mTlv.mXPos;
        y = mTlv.mYPos;
        return true;
    }
    void SetOwnPosition(int x, int y) override
    {
        mTlv.mXPos = static_cast<decltype(mTlv.mXPos)>(std::max(0, std::min(x, 65535)));
        mTlv.mYPos = static_cast<decltype(mTlv.mYPos)>(std::max(0, std::min(y, 65535)));
    }
    void TranslateOwnPosition(int dx, int dy) override
    {
        if (mTlv.mXPos > 0)
        {
            mTlv.mXPos = static_cast<decltype(mTlv.mXPos)>(std::max(1, mTlv.mXPos + dx));
        }
        if (mTlv.mYPos > 0)
        {
            mTlv.mYPos = static_cast<decltype(mTlv.mYPos)>(std::max(1, mTlv.mYPos + dy));
        }
    }
    void DefaultOwnPosition(int& x, int& y) const override
    {
        // (the editor keeps the size in the bottom right fields)
        x = mTlv.mTopLeftX + mTlv.mBottomRightX / 2;
        y = mTlv.mTopLeftY + mTlv.mBottomRightY - 36;
    }

    Path_SecurityDoor mTlv;
};

struct Editor_CrawlingSlig final : public MapObjectBaseInterface<Editor_CrawlingSlig, Path_CrawlingSlig::kReliveType>
{
public:
    Editor_CrawlingSlig()
        : MapObjectBaseInterface<Editor_CrawlingSlig, Path_CrawlingSlig::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Start State", mTlv.mStartState);
        r.Visit("Crawl Direction", mTlv.mCrawlDirection);
        r.Visit("Panic Switch ID", mTlv.mPanicSwitchId);
        r.Role("Panic Switch ID", SwitchRole::Reads, "AE CrawlingSlig.cpp:680", "The crawling Slig panics when set.");
        r.Visit("Respawn On Death", mTlv.mRespawnOnDeath);
    }

    std::string GetIconPath() const override
    {
        return "CrawlingSlig";
    }

    Path_CrawlingSlig mTlv;
};

struct Editor_SligGetPants final : public MapObjectBaseInterface<Editor_SligGetPants, Path_SligGetPants::kReliveType>
{
public:
    Editor_SligGetPants()
        : MapObjectBaseInterface<Editor_SligGetPants, Path_SligGetPants::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Start State", mTlv.mStartState);
        r.Visit("(AE) Death Mode", mTlv.mDeathMode);
        r.Visit("(AE) Can Beat", mTlv.mCanBeat);
        r.Visit("(AE) Can Z Shoot", mTlv.mCanZShoot);
        r.Visit("Pause Time", mTlv.mPauseTime);
        r.Visit("Pause Left Min", mTlv.mPauseLeftMin);
        r.Visit("Pause Left Max", mTlv.mPauseLeftMax);
        r.Visit("Pause Right Min", mTlv.mPauseRightMin);
        r.Visit("Pause Right Max", mTlv.mPauseRightMax);
        r.Visit("Shoot Possessed Sligs", mTlv.mShootPossessedSligs);
        r.Visit("Shoot On Sight Delay", mTlv.mShootOnSightDelay);
        r.Visit("Bullet Shoot Count", mTlv.mNumTimesToShoot);

        r.Visit("Code 1", mTlv.mCode1);
        r.Visit("Code 2", mTlv.mCode2);
        r.Visit("Chase Abe When Spotted", mTlv.mChaseAbeWhenSpotted);
        r.Visit("Facing", mTlv.mFacing);
        r.Visit("Panic Timeout", mTlv.mPanicTimeout);
        r.Visit("Stop Chase Delay", mTlv.mStopChaseDelay);
        r.Visit("Time To Wait Before Chase", mTlv.mTimeToWaitBeforeChase);
        r.Visit("Slig Bound/Persist ID", mTlv.mSligBoundId);
        r.Visit("Alerted Listen Time", mTlv.mAlertedListenTime);
        r.Visit("Percent Say What", mTlv.mPercentSayWhat);
        r.Visit("Percent Beat Mudokon", mTlv.mPercentBeatMud);
        r.Visit("Z Shoot Delay", mTlv.mZShootDelay);
        r.Visit("Stay Awake", mTlv.mStayAwake);
        r.Visit("Noise Wake Up Distance (Grids)", mTlv.mNoiseWakeUpDistance);
        r.Visit("Slig Spawner Switch ID", mTlv.mSligSpawnerSwitchId);
        r.Role("Slig Spawner Switch ID", SwitchRole::Unused, "AE SligGetPantsAndWings.cpp (no use)", "Ignored by the object.");
        r.Visit("(AE) Unlimited Spawns", mTlv.mUnlimitedSpawns); // HIDDEN
        r.Visit("(AO) Disabled Resources", mTlv.mDisabledResourcesAO.Raw().all);
        r.Visit("(AE) Disabled Resources", mTlv.mDisabledResourcesAE);
    }

    std::string GetIconPath() const override
    {
        return "SligGetPants";
    }

    Path_SligGetPants mTlv;
};

struct Editor_SligGetWings final : public MapObjectBaseInterface<Editor_SligGetWings, Path_SligGetWings::kReliveType>
{
public:
    Editor_SligGetWings()
        : MapObjectBaseInterface<Editor_SligGetWings, Path_SligGetWings::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Spawn Delay State", mTlv.mSpawnDelayState);
        r.Visit("Spawn Move Delay", mTlv.mSpawnMoveDelay);
        r.Visit("Patrol Pause Min", mTlv.mPatrolPauseMin);
        r.Visit("Patrol Pause Max", mTlv.mPatrolPauseMax);
        r.Visit("Start Direction", mTlv.mFacing);
        r.Visit("Panic Delay", mTlv.mPanicDelay);
        r.Visit("Give Up Chase Delay", mTlv.mGiveUpChaseDelay);
        r.Visit("Pre-chase Delay", mTlv.mPrechaseDelay);
        r.Visit("Slig Bound/Persist ID", mTlv.mSligBoundId);
        r.Visit("Alerted Listen Time", mTlv.mAlertedListenTime);
        r.Visit("Spawner Switch ID", mTlv.mSpawnerSwitchId);
        r.Role("Spawner Switch ID", SwitchRole::Unused, "AE SligGetPantsAndWings.cpp (no use)", "Ignored by the object.");
        r.Visit("Grenade Delay", mTlv.mGrenadeDelay);
        r.Visit("Max Velocity", mTlv.mMaxVelocity);
        r.Visit("Launch Grenade Switch ID", mTlv.mLaunchGrenadeSwitchId);
        r.Role("Launch Grenade Switch ID", SwitchRole::Unused, "AE SligGetPantsAndWings.cpp (no use)", "Ignored by the object.");
        r.Visit("Persistant", mTlv.mPersistant);
    }

    std::string GetIconPath() const override
    {
        return "SligGetWings";
    }

    Path_SligGetWings mTlv;
};

struct Editor_CrawlingSligButton final : public MapObjectBaseInterface<Editor_CrawlingSligButton, Path_CrawlingSligButton::kReliveType>
{
public:
    Editor_CrawlingSligButton()
        : MapObjectBaseInterface<Editor_CrawlingSligButton, Path_CrawlingSligButton::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Writes, "AE CrawlingSligButton.cpp:94", "Pressed: does its Action on the switch.");
        r.Visit("Action", mTlv.mAction);
        r.Visit("On Sound", mTlv.mOnSound);
        r.Visit("Off Sound", mTlv.mOffSound);
        r.Visit("Sound Direction", mTlv.mSoundDirection); // HIDDEN
    }

    std::string GetIconPath() const override
    {
        return "CrawlingSligButton";
    }

    Path_CrawlingSligButton mTlv;
};

struct Editor_Glukkon final : public MapObjectBaseInterface<Editor_Glukkon, Path_Glukkon::kReliveType>
{
public:
    Editor_Glukkon()
        : MapObjectBaseInterface<Editor_Glukkon, Path_Glukkon::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Starting Direction", mTlv.mFacing);
        r.Visit("Behavior", mTlv.mBehavior);
        r.Visit("Scream Help Delay", mTlv.mScreamHelpDelay);
        r.Visit("Help Switch ID", mTlv.mHelpSwitchId);
        r.Role("Help Switch ID", SwitchRole::Writes, "AE Glukkon.cpp:888,1371,1503,2150,2790,2945", "Set while it calls for help, cleared again.");
        r.Visit("To Calm Delay", mTlv.mToCalmDelay);
        r.Visit("Spawner Switch ID", mTlv.mSpawnSwitchId);
        r.Role("Spawner Switch ID", SwitchRole::Both, "AE Glukkon.cpp:1878 (Get), 2811 (Do_Operation false)", "Spawns when set and clears it again (ids > 1).");
        r.Visit("Spawn Type", mTlv.mSpawnType);
        r.Visit("Spawn Delay", mTlv.mSpawnDelay);
        r.Visit("Glukkon Type", mTlv.mGlukkonType);
        r.Visit("Death Switch ID", mTlv.mDeathSwitchId);
        r.Role("Death Switch ID", SwitchRole::Writes, "AE Glukkon.cpp:2798", "Set when it dies.");
        r.Visit("Play Movie Switch ID", mTlv.mPlayMovieSwitchId);
        r.Role("Play Movie Switch ID", SwitchRole::Reads, "AE Glukkon.cpp:1603,1639,2795", "Plays its movie when set.");
        r.Visit("Movie To Play (Name)", mTlv.mMovieName);
        r.Visit("Done Switch", mTlv.mDoneSwitch);
        r.Role("Done Switch", SwitchRole::Writes, "AE Glukkon.cpp:1617-1625", "Set when his movie is over: the story's progress (a global switch name; the original story Glukkons set theirs).");
    }

    std::string GetIconPath() const override
    {
        return "Glukkon";
    }

    Path_Glukkon mTlv;
};

struct Editor_GlukkonSwitch final : public MapObjectBaseInterface<Editor_GlukkonSwitch, Path_GlukkonSwitch::kReliveType>
{
public:
    Editor_GlukkonSwitch()
        : MapObjectBaseInterface<Editor_GlukkonSwitch, Path_GlukkonSwitch::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("OK Switch ID", mTlv.mOkSwitchId);
        r.Role("OK Switch ID", SwitchRole::Writes, "AE GlukkonSwitch.cpp:244", "Toggled when the Glukkon answers right.");
        r.Visit("Fail Switch ID", mTlv.mFailSwitchId);
        r.Role("Fail Switch ID", SwitchRole::Writes, "AE GlukkonSwitch.cpp:269", "Set when it answers wrong.");
        r.Visit("X Position", mTlv.mXPos);
        r.Visit("Y Position", mTlv.mYPos);
    }

    std::string GetIconPath() const override
    {
        return "GlukkonSwitch";
    }

    bool OwnPosition(int& x, int& y) const override
    {
        x = mTlv.mXPos;
        y = mTlv.mYPos;
        return true;
    }
    void SetOwnPosition(int x, int y) override
    {
        mTlv.mXPos = static_cast<decltype(mTlv.mXPos)>(std::max(0, std::min(x, 65535)));
        mTlv.mYPos = static_cast<decltype(mTlv.mYPos)>(std::max(0, std::min(y, 65535)));
    }
    void TranslateOwnPosition(int dx, int dy) override
    {
        if (mTlv.mXPos > 0)
        {
            mTlv.mXPos = static_cast<decltype(mTlv.mXPos)>(std::max(1, mTlv.mXPos + dx));
        }
        if (mTlv.mYPos > 0)
        {
            mTlv.mYPos = static_cast<decltype(mTlv.mYPos)>(std::max(1, mTlv.mYPos + dy));
        }
    }
    void DefaultOwnPosition(int& x, int& y) const override
    {
        // (the editor keeps the size in the bottom right fields)
        x = mTlv.mTopLeftX + mTlv.mBottomRightX / 2;
        y = mTlv.mTopLeftY + mTlv.mBottomRightY - 36;
    }

    Path_GlukkonSwitch mTlv;
};

struct Editor_GasCountDown final : public MapObjectBaseInterface<Editor_GasCountDown, Path_GasCountDown::kReliveType>
{
public:
    Editor_GasCountDown()
        : MapObjectBaseInterface<Editor_GasCountDown, Path_GasCountDown::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Start Timer Switch ID", mTlv.mStartTimerSwitchId);
        r.Role("Start Timer Switch ID", SwitchRole::Reads, "lib GameObjects/GasCountDown.cpp:100", "The countdown starts when set. AO uses a fixed id 70 (GasCountDown.cpp:22).");
        r.Visit("(AE) Gas Countdown Time", mTlv.mGasCountdownTimer);
        r.Visit("(AE) Stop Timer Switch ID", mTlv.mStopTimerSwitchId);
        r.Role("(AE) Stop Timer Switch ID", SwitchRole::Reads, "lib GameObjects/GasCountDown.cpp:100,114", "The countdown stops when set.");
    }

    std::string GetIconPath() const override
    {
        return "GasCountDown";
    }

    Path_GasCountDown mTlv;
};

struct Editor_FallingItem final : public MapObjectBaseInterface<Editor_FallingItem, Path_FallingItem::kReliveType>
{
public:
    Editor_FallingItem()
        : MapObjectBaseInterface<Editor_FallingItem, Path_FallingItem::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Both, "AE FallingItem.cpp:196 (Get), 347 (Do_Operation false); AO FallingItem.cpp:134, 271", "Falls when set; clears the id after use when \"Reset Switch ID After Use\" is on.");
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Fall Interval", mTlv.mFallInterval);
        r.Visit("Maximum Falling Items", mTlv.mMaxFallingItems);
        r.Visit("Reset Switch ID After Use", mTlv.mResetSwitchIdAfterUse);
        r.VisitTheme("Theme", mTlv.mTheme, ThemedType::eFallingItem);
        r.Visit("Tinted", mTlv.mTinted);
        r.Visit("Tint R", mTlv.mTintR);
        r.Visit("Tint G", mTlv.mTintG);
        r.Visit("Tint B", mTlv.mTintB);
    }

    std::string GetIconPath() const override
    {
        return "FallingItem";
    }

    Path_FallingItem mTlv;
};

struct Editor_BoneBag final : public MapObjectBaseInterface<Editor_BoneBag, Path_BoneBag::kReliveType>
{
public:
    Editor_BoneBag()
        : MapObjectBaseInterface<Editor_BoneBag, Path_BoneBag::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Bone Fall Direction", mTlv.mBoneFallDirection);
        r.Visit("X Velocity", mTlv.mVelX);
        r.Visit("Y Velocity", mTlv.mVelY);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Bone Amount", mTlv.mBoneAmount);
        r.VisitChoice("Theme", mTlv.mTheme, {"", "Rock", "Meat", "Bone"});
        r.Describe("Theme", "The look of the sack: empty is the look of what the path gives (the path's Throwable), as the sack gives that; a name is the look of that throwable's sack (a game without its art uses the sack's own)");
    }

    std::string GetIconPath() const override
    {
        return "BoneBag";
    }

    Path_BoneBag mTlv;
};

struct Editor_SecurityClaw final : public MapObjectBaseInterface<Editor_SecurityClaw, Path_SecurityClaw::kReliveType>
{
public:
    Editor_SecurityClaw()
        : MapObjectBaseInterface<Editor_SecurityClaw, Path_SecurityClaw::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Alarm Switch ID", mTlv.mAlarmSwitchId);
        r.Role("Alarm Switch ID", SwitchRole::Writes, "AO SecurityClaw.cpp:332 -> lib GameObjects/Alarm.cpp:218", "Handed to the Alarm it creates.");
        r.Visit("Alarm Duration", mTlv.mAlarmDuration);
    }

    std::string GetIconPath() const override
    {
        return "SecurityClaw";
    }

    Path_SecurityClaw mTlv;
};

struct Editor_FootSwitch final : public MapObjectBaseInterface<Editor_FootSwitch, Path_FootSwitch::kReliveType>
{
public:
    Editor_FootSwitch()
        : MapObjectBaseInterface<Editor_FootSwitch, Path_FootSwitch::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Writes, "AE FootSwitch.cpp:112; AO FootSwitch.cpp:50,72", "Stepped on: does its Action on the switch (AO also clears it at start).");
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Action", mTlv.mAction);
        r.Visit("Triggered By", mTlv.mTriggeredBy);
        r.VisitTheme("Theme", mTlv.mTheme, ThemedType::eFootSwitch);
    }

    std::string GetIconPath() const override
    {
        return "FootSwitch";
    }

    Path_FootSwitch mTlv;
};

struct Editor_ZzzSpawner final : public MapObjectBaseInterface<Editor_ZzzSpawner, Path_ZzzSpawner::kReliveType>
{
public:
    Editor_ZzzSpawner()
        : MapObjectBaseInterface<Editor_ZzzSpawner, Path_ZzzSpawner::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "lib GameObjects/ZzzSpawner.cpp:51", "Spawns Zzz while NOT set.");
        r.Visit("Zzz Interval", mTlv.mZzzInterval);
    }

    std::string GetIconPath() const override
    {
        return "SlogHut";
    }
    Path_ZzzSpawner mTlv;
};

struct Editor_SlogSpawner final : public MapObjectBaseInterface<Editor_SlogSpawner, Path_SlogSpawner::kReliveType>
{
public:
    Editor_SlogSpawner()
        : MapObjectBaseInterface<Editor_SlogSpawner, Path_SlogSpawner::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Max Slogs", mTlv.mMaxSlogs);
        r.Visit("Max Slogs At A Time", mTlv.mMaxSlogsAtATime);
        r.Visit("Start Direction", mTlv.mStartDirection);
        r.Visit("Slog Spawn Interval", mTlv.mSlogSpawnInterval);
        r.Visit("Spawner Switch ID", mTlv.mSpawnerSwitchId);
        r.Role("Spawner Switch ID", SwitchRole::Reads, "AE SlogSpawner.cpp:51; AO SlogSpawner.cpp:51", "Spawns when set.");
        r.Visit("(AE) Listen To Sligs", mTlv.mListenToSligs);
        r.Visit("(AE) Chase Delay", mTlv.mChaseDelay);
    }

    std::string GetIconPath() const override
    {
        return "SlogSpawner";
    }

    Path_SlogSpawner mTlv;
};

struct Editor_MainMenuController final : public MapObjectBaseInterface<Editor_MainMenuController, Path_MainMenuController::kReliveType>
{
public:
    Editor_MainMenuController()
        : MapObjectBaseInterface<Editor_MainMenuController, Path_MainMenuController::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    Path_MainMenuController mTlv;
};

struct Editor_Scrab final : public MapObjectBaseInterface<Editor_Scrab, Path_Scrab::kReliveType>
{
public:
    Editor_Scrab()
        : MapObjectBaseInterface<Editor_Scrab, Path_Scrab::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Attack Delay", mTlv.mAttackDelay);
        r.Visit("(AE) Patrol Type Run Or Walk Chance (6 Max)", mTlv.mPatrolTypeRunOrWalkChance);
        r.Visit("(AO) Patrol Type", mTlv.mPatrolType);
        r.Visit("Left Min Delay", mTlv.mPauseLeftMin);
        r.Visit("Left Max Delay", mTlv.mPauseLeftMax);
        r.Visit("Right Min Delay", mTlv.mPauseRightMin);
        r.Visit("Right Max Delay", mTlv.mPauseRightMax);
        r.Visit("Pause After Chase Delay", mTlv.mPauseAfterChaseTime);
        r.Visit("Spotting Abe Delay", mTlv.mSpottingAbeDelay);
        r.Visit("Roar Randomly", mTlv.mRoarRandomly);
        r.Visit("(AE) Persistant", mTlv.mPersistant);
        r.Visit("(AE) Possessed Max Whirl Attack Duration", mTlv.mPossessedMaxWhirlAttackDuration);
        r.Visit("(AE) Kill Enemy", mTlv.mKillEnemy);
    }

    std::string GetIconPath() const override
    {
        return "Scrab";
    }

    Path_Scrab mTlv;
};

struct Editor_ScrabSpawner final : public MapObjectBaseInterface<Editor_ScrabSpawner, Path_ScrabSpawner::kReliveType>
{
public:
    Editor_ScrabSpawner()
        : MapObjectBaseInterface<Editor_ScrabSpawner, Path_ScrabSpawner::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        // Scrab properties
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Attack Delay", mTlv.mAttackDelay);
        r.Visit("(AE) Patrol Type Run Or Walk Chance (6 Max)", mTlv.mPatrolTypeRunOrWalkChance);
        r.Visit("(AO) Patrol Type", mTlv.mPatrolType);
        r.Visit("Left Min Delay", mTlv.mPauseLeftMin);
        r.Visit("Left Max Delay", mTlv.mPauseLeftMax);
        r.Visit("Right Min Delay", mTlv.mPauseRightMin);
        r.Visit("Right Max Delay", mTlv.mPauseRightMax);
        r.Visit("Pause After Chase Delay", mTlv.mPauseAfterChaseTime);
        r.Visit("Spotting Abe Delay", mTlv.mSpottingAbeDelay);
        r.Visit("Roar Randomly", mTlv.mRoarRandomly);
        r.Visit("(AE) Persistant", mTlv.mPersistant);
        r.Visit("(AE) Possessed Max Whirl Attack Duration", mTlv.mPossessedMaxWhirlAttackDuration);
        r.Visit("(AE) Kill Enemy", mTlv.mKillEnemy);

        // Spawner properties
        r.Visit("Spawner Switch ID", mTlv.mSpawnerSwitchId);
        r.Role("Spawner Switch ID", SwitchRole::Both, "AE ScrabSpawner.cpp:114 (false), :121 (Get)", "Spawns when set and clears it again.");
        r.Visit("Facing", mTlv.mFacing);
    }

    std::string GetIconPath() const override
    {
        return "ScrabSpawner";
    }

    Path_ScrabSpawner mTlv;
};

struct Editor_SlurgSpawner final : public MapObjectBaseInterface<Editor_SlurgSpawner, Path_SlurgSpawner::kReliveType>
{
public:
    Editor_SlurgSpawner()
        : MapObjectBaseInterface<Editor_SlurgSpawner, Path_SlurgSpawner::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        // Slurg properties
        r.Visit("Time Until Turning Around", mTlv.mMovingTimer);
        r.Visit("Facing", mTlv.mFacing);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Switch ID (increment by 1 on death)", mTlv.mSlurgSwitchId);
        r.Role("Switch ID (increment by 1 on death)", SwitchRole::Unused, "AE SlurgSpawner.cpp (not used)", "Ignored by the spawner.");

        // Spawner properties
        r.Visit("Spawn Interval", mTlv.mSpawnInterval);
        r.Visit("Max Slurgs", mTlv.mMaxSlurgs);
        r.Visit("Spawner Switch ID", mTlv.mSpawnerSwitchId);
        r.Role("Spawner Switch ID", SwitchRole::Reads, "AE SlurgSpawner.cpp:16,46", "Spawns when set.");
    }

    std::string GetIconPath() const override
    {
        return "SlurgSpawner";
    }

    Path_SlurgSpawner mTlv;
};

struct Editor_Paramite final : public MapObjectBaseInterface<Editor_Paramite, Path_Paramite::kReliveType>
{
public:
    Editor_Paramite()
        : MapObjectBaseInterface<Editor_Paramite, Path_Paramite::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Entrance Type", mTlv.mEntranceType);
        r.Visit("Alone - Chase Delay", mTlv.mAloneChaseDelay);
        r.Visit("Surprise Web Delay", mTlv.mSurpriseWebDelayTimer);
        r.Visit("Meat Eating Time", mTlv.mMeatEatingTime);
        r.Visit("Group - Chase Delay", mTlv.mGroupChaseDelay);
        r.Visit("Surprise Web Switch ID", mTlv.mSurpriseWebSwitchId);
        r.Role("Surprise Web Switch ID", SwitchRole::Reads, "AE Paramite.cpp:1931,2886; AO Paramite.cpp:1402,1421", "Drops its web when set.");
        r.Visit("Hiss Before Attacking", mTlv.mHissBeforeAttack);
        r.Visit("Delete When Out Of Sight", mTlv.mDeleteWhenOutOfSight);
        r.Visit("(AE) Attack Fleeches", mTlv.mAttackFleeches);
    }

    std::string GetIconPath() const override
    {
        return "Paramite";
    }

    Path_Paramite mTlv;
};

struct Editor_ParamiteWebLine final : public MapObjectBaseInterface<Editor_ParamiteWebLine, Path_ParamiteWebLine::kReliveType>
{
public:
    Editor_ParamiteWebLine()
        : MapObjectBaseInterface<Editor_ParamiteWebLine, Path_ParamiteWebLine::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
    }

    std::string GetIconPath() const override
    {
        return "ParamiteWebLine";
    }

    Path_ParamiteWebLine mTlv;
};

struct Editor_MeatSack final : public MapObjectBaseInterface<Editor_MeatSack, Path_MeatSack::kReliveType>
{
public:
    Editor_MeatSack()
        : MapObjectBaseInterface<Editor_MeatSack, Path_MeatSack::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Meat Fall Direction", mTlv.mMeatFallDirection);
        r.Visit("X Velocity", mTlv.mVelX);
        r.Visit("Y Velocity", mTlv.mVelY);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Amount Of Meat", mTlv.mMeatAmount);
        r.VisitChoice("Theme", mTlv.mTheme, {"", "Rock", "Meat", "Bone"});
        r.Describe("Theme", "The look of the sack: empty is the look of what the path gives (the path's Throwable), as the sack gives that; a name is the look of that throwable's sack (a game without its art uses the sack's own)");
    }

    std::string GetIconPath() const override
    {
        return "MeatSack";
    }

    Path_MeatSack mTlv;
};

struct Editor_TorturedMudokon final : public MapObjectBaseInterface<Editor_TorturedMudokon, Path_TorturedMudokon::kReliveType>
{
public:
    Editor_TorturedMudokon()
        : MapObjectBaseInterface<Editor_TorturedMudokon, Path_TorturedMudokon::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Kill Switch ID", mTlv.mKillSwitchId);
        r.Role("Kill Switch ID", SwitchRole::Reads, "AE TorturedMudokon.cpp:125", "Dies when set.");
        r.Visit("Release Switch ID", mTlv.mReleaseSwitchId);
        r.Role("Release Switch ID", SwitchRole::Reads, "AE TorturedMudokon.cpp:210", "Is released when set.");
    }

    std::string GetIconPath() const override
    {
        return "TorturedMudokon";
    }

    Path_TorturedMudokon mTlv;
};

struct Editor_KillUnsavedMuds final : public MapObjectBaseInterface<Editor_KillUnsavedMuds, Path_KillUnsavedMuds::kReliveType>
{
public:
    Editor_KillUnsavedMuds()
        : MapObjectBaseInterface<Editor_KillUnsavedMuds, Path_KillUnsavedMuds::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
        r.Visit("Muds to kill count", mTlv.mMudsToKillCount);
    }

    std::string GetIconPath() const override
    {
        return "KillUnsavedMuds";
    }

    Path_KillUnsavedMuds mTlv;
};

struct Editor_BackgroundGlukkon final : public MapObjectBaseInterface<Editor_BackgroundGlukkon, Path_BackgroundGlukkon::kReliveType>
{
public:
    Editor_BackgroundGlukkon()
        : MapObjectBaseInterface<Editor_BackgroundGlukkon, Path_BackgroundGlukkon::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale Percent", mTlv.mScalePercent);
        r.Visit("Pal ID", mTlv.mPalId);
    }

    std::string GetIconPath() const override
    {
        return "BackgroundGlukkon";
    }

    Path_BackgroundGlukkon mTlv;
};

struct Editor_BellsongStone final : public MapObjectBaseInterface<Editor_BellsongStone, Path_BellsongStone::kReliveType>
{
public:
    Editor_BellsongStone()
        : MapObjectBaseInterface<Editor_BellsongStone, Path_BellsongStone::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Type", mTlv.mType);
        r.Visit("Code 1", mTlv.mCode1);
        r.Visit("Code 2", mTlv.mCode2);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Writes, "AO Abe.cpp:7614", "Set true when Abe finishes the bellsong.");
    }

    std::string GetIconPath() const override
    {
        return "BellSongStone";
    }

    Path_BellsongStone mTlv;
};

struct Editor_LightEffect final : public MapObjectBaseInterface<Editor_LightEffect, Path_LightEffect::kReliveType>
{
public:
    Editor_LightEffect()
        : MapObjectBaseInterface<Editor_LightEffect, Path_LightEffect::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Type", mTlv.mType);
        r.Visit("Size", mTlv.mSize);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "AO DoorLight.cpp:36,44,124", "The light is lit while set.");
        r.Visit("Direction", mTlv.mDirection);
    }

    std::string GetIconPath() const override
    {
        return "LightEffect";
    }

    Path_LightEffect mTlv;
};

struct Editor_StartController final : public MapObjectBaseInterface<Editor_StartController, Path_StartController::kReliveType>
{
public:
    Editor_StartController()
        : MapObjectBaseInterface<Editor_StartController, Path_StartController::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    std::string GetIconPath() const override
    {
        return "StartController";
    }

    Path_StartController mTlv;
};

struct Editor_HintFly final : public MapObjectBaseInterface<Editor_HintFly, Path_HintFly::kReliveType>
{
public:
    Editor_HintFly()
        : MapObjectBaseInterface<Editor_HintFly, Path_HintFly::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Message ID", mTlv.mMessageId);
    }

    std::string GetIconPath() const override
    {
        return "HintFly";
    }

    Path_HintFly mTlv;
};

struct Editor_Bat final : public MapObjectBaseInterface<Editor_Bat, Path_Bat::kReliveType>
{
public:
    Editor_Bat()
        : MapObjectBaseInterface<Editor_Bat, Path_Bat::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Time Before Moving", mTlv.mTimeBeforeMoving);
        r.Visit("Speed", mTlv.mSpeed);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Attack Duration", mTlv.mAttackDuration);
    }

    std::string GetIconPath() const override
    {
        return "Bat";
    }

    Path_Bat mTlv;
};

struct Editor_BellHammer final : public MapObjectBaseInterface<Editor_BellHammer, Path_BellHammer::kReliveType>
{
public:
    Editor_BellHammer()
        : MapObjectBaseInterface<Editor_BellHammer, Path_BellHammer::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Both, "AO BellHammer.cpp:80 (Get), 92 (Set 0)", "Rings when set and clears it.");
        r.Visit("Action", mTlv.mAction);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Direction", mTlv.mDirection);
    }

    std::string GetIconPath() const override
    {
        return "BellHammer";
    }

    Path_BellHammer mTlv;
};

struct Editor_ElumPathTrans final : public MapObjectBaseInterface<Editor_ElumPathTrans, Path_ElumPathTrans::kReliveType>
{
public:
    Editor_ElumPathTrans()
        : MapObjectBaseInterface<Editor_ElumPathTrans, Path_ElumPathTrans::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Next Level", mTlv.mNextLevel);
        r.Visit("Next Path", mTlv.mNextPath);
        r.Visit("Next Camera", mTlv.mNextCamera);
    }

    std::string GetIconPath() const override
    {
        return "ElumPathTrans";
    }

    Path_ElumPathTrans mTlv;
};

struct Editor_ElumStart final : public MapObjectBaseInterface<Editor_ElumStart, Path_ElumStart::kReliveType>
{
public:
    Editor_ElumStart()
        : MapObjectBaseInterface<Editor_ElumStart, Path_ElumStart::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    std::string GetIconPath() const override
    {
        return "ElumStart";
    }

    Path_ElumStart mTlv;
};

struct Editor_ElumWall final : public MapObjectBaseInterface<Editor_ElumWall, Path_ElumWall::kReliveType>
{
public:
    Editor_ElumWall()
        : MapObjectBaseInterface<Editor_ElumWall, Path_ElumWall::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    std::string GetIconPath() const override
    {
        return "ElumWall";
    }

    Path_ElumWall mTlv;
};

struct Editor_RingMudokon final : public MapObjectBaseInterface<Editor_RingMudokon, Path_RingMudokon::kReliveType>
{
public:
    Editor_RingMudokon()
        : MapObjectBaseInterface<Editor_RingMudokon, Path_RingMudokon::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Facing", mTlv.mFacing);
        r.Visit("Abe Must Face Mudokon", mTlv.mAbeMustFaceMud);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Give Password", mTlv.mGivePassword);
        r.Visit("Code 1", mTlv.mCode1);
        r.Visit("Code 2", mTlv.mCode2);
        r.Visit("Action", mTlv.mAction);
        r.Visit("Ring And Angry Mudokon Timeout", mTlv.mRingTimeout);
        r.Visit("Give Ring Without Password", mTlv.mGiveRingWithoutPassword);
    }

    std::string GetIconPath() const override
    {
        return "RingMudokon";
    }

    Path_RingMudokon mTlv;
};

struct Editor_RingCancel final : public MapObjectBaseInterface<Editor_RingCancel, Path_RingCancel::kReliveType>
{
public:
    Editor_RingCancel()
        : MapObjectBaseInterface<Editor_RingCancel, Path_RingCancel::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    std::string GetIconPath() const override
    {
        return "RingCancel";
    }

    Path_RingCancel mTlv;
};

struct Editor_MeatSaw final : public MapObjectBaseInterface<Editor_MeatSaw, Path_MeatSaw::kReliveType>
{
public:
    Editor_MeatSaw()
        : MapObjectBaseInterface<Editor_MeatSaw, Path_MeatSaw::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Switch Min Time Off", mTlv.mSwitchMinTimeOff);
        r.Role("Switch Min Time Off", SwitchRole::NotAnId, "AO MeatSaw.cpp", "A time, not an id.");
        r.Visit("Switch Max Time Off", mTlv.mSwitchMaxTimeOff);
        r.Role("Switch Max Time Off", SwitchRole::NotAnId, "AO MeatSaw.cpp", "A time, not an id.");
        r.Visit("Y Travel Distance", mTlv.mYTravelDistance);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "AO MeatSaw.cpp:23,99,105,115", "Runs by the switch (id 0 = always).");
        r.Visit("Type", mTlv.mType);
        r.Visit("Switch Speed", mTlv.mSwitchSpeed);
        r.Role("Switch Speed", SwitchRole::NotAnId, "AO MeatSaw.cpp", "A speed, not an id.");
        r.Visit("Start State", mTlv.mStartState);
        r.Visit("Automatic Speed", mTlv.mAutomaticSpeed);
        r.Visit("Automatic Min Time Off", mTlv.mAutomaticMinTimeOff);
        r.Visit("Automatic Max Time Off", mTlv.mAutomaticMaxTimeOff);
        r.Visit("Start At Bottom", mTlv.mStartAtBottom);
    }

    std::string GetIconPath() const override
    {
        return "MeatSaw";
    }

    Path_MeatSaw mTlv;
};

struct Editor_ChimeLock final : public MapObjectBaseInterface<Editor_ChimeLock, Path_ChimeLock::kReliveType>
{
public:
    Editor_ChimeLock()
        : MapObjectBaseInterface<Editor_ChimeLock, Path_ChimeLock::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Solve Switch ID", mTlv.mSolveSwitchId);
        r.Role("Solve Switch ID", SwitchRole::Both, "AO ChimeLock.cpp:125 (Get), 410 (Do_Operation true)", "Set when the lock is solved; read at start to see it is already solved.");
        r.Visit("Code 1", mTlv.mCode1);
        r.Visit("Code 2", mTlv.mCode2);
        r.Visit("Password Switch ID", mTlv.mPasswordSwitchId);
        r.Role("Password Switch ID", SwitchRole::Reads, "AO ChimeLock.cpp:123", "The lock only works when this is set.");
    }

    std::string GetIconPath() const override
    {
        return "ChimeLock";
    }

    Path_ChimeLock mTlv;
};

struct Editor_FlintLockFire final : public MapObjectBaseInterface<Editor_FlintLockFire, Path_FlintLockFire::kReliveType>
{
public:
    Editor_FlintLockFire()
        : MapObjectBaseInterface<Editor_FlintLockFire, Path_FlintLockFire::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Reads, "AO FlintLockFire.cpp:150,184", "Fires while set.");
    }

    std::string GetIconPath() const override
    {
        return "FlintLockFire";
    }

    Path_FlintLockFire mTlv;
};

struct Editor_MudokonPathTrans final : public MapObjectBaseInterface<Editor_MudokonPathTrans, Path_MudokonPathTrans::kReliveType>
{
public:
    Editor_MudokonPathTrans()
        : MapObjectBaseInterface<Editor_MudokonPathTrans, Path_MudokonPathTrans::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Next Level", mTlv.mNextLevel);
        r.Visit("Next Path", mTlv.mNextPath);
        r.Visit("Next Camera", mTlv.mNextCamera);
    }

    Path_MudokonPathTrans mTlv;
};

struct Editor_ScrabNoFall final : public MapObjectBaseInterface<Editor_ScrabNoFall, Path_ScrabNoFall::kReliveType>
{
public:
    Editor_ScrabNoFall()
        : MapObjectBaseInterface<Editor_ScrabNoFall, Path_ScrabNoFall::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    Path_ScrabNoFall mTlv;
};

struct Editor_LiftMudokon final : public MapObjectBaseInterface<Editor_LiftMudokon, Path_LiftMudokon::kReliveType>
{
public:
    Editor_LiftMudokon()
        : MapObjectBaseInterface<Editor_LiftMudokon, Path_LiftMudokon::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("How Far To Walk", mTlv.mHowFarToWalk);
        r.Visit("Lift Switch ID", mTlv.mLiftSwitchId);
        r.Role("Lift Switch ID", SwitchRole::NotAnId, "AO Mudokon.cpp:3012", "Not a switch: compared with a Lift Point ID.");
        r.Visit("Facing", mTlv.mFacing);
        r.Visit("Give Password", mTlv.mGivePassword);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Code 1", mTlv.mCode1);
        r.Visit("Code 2", mTlv.mCode2);
    }

    std::string GetIconPath() const override
    {
        return "LiftMudokon";
    }

    Path_LiftMudokon mTlv;
};

struct Editor_HoneySack final : public MapObjectBaseInterface<Editor_HoneySack, Path_HoneySack::kReliveType>
{
public:
    Editor_HoneySack()
        : MapObjectBaseInterface<Editor_HoneySack, Path_HoneySack::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Chase Time", mTlv.mChaseTime);
        r.Visit("Scale", mTlv.mScale);
    }

    std::string GetIconPath() const override
    {
        return "HoneySack";
    }

    Path_HoneySack mTlv;
};

struct Editor_SlingMudokon final : public MapObjectBaseInterface<Editor_SlingMudokon, Path_SlingMudokon::kReliveType>
{
public:
    Editor_SlingMudokon()
        : MapObjectBaseInterface<Editor_SlingMudokon, Path_SlingMudokon::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Don't Whistle Password", mTlv.mDontWhistlePassword);
        r.Visit("Code 1", mTlv.mCode1);
        r.Visit("Code 2", mTlv.mCode2);
    }

    std::string GetIconPath() const override
    {
        return "SlingMudokon";
    }

    Path_SlingMudokon mTlv;
};

struct Editor_BeeSwarmHole final : public MapObjectBaseInterface<Editor_BeeSwarmHole, Path_BeeSwarmHole::kReliveType>
{
public:
    Editor_BeeSwarmHole()
        : MapObjectBaseInterface<Editor_BeeSwarmHole, Path_BeeSwarmHole::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Start Interval", mTlv.mStartInterval);
        r.Visit("Movement Type", mTlv.mMovementType);
        r.Visit("Bees Amount", mTlv.mBeesAmount);
        r.Visit("Chase Time", mTlv.mChaseTime);
        r.Visit("Speed", mTlv.mSpeed);
    }

    std::string GetIconPath() const override
    {
        return "BeeSwarmHole";
    }

    Path_BeeSwarmHole mTlv;
};

struct Editor_RollingBall final : public MapObjectBaseInterface<Editor_RollingBall, Path_RollingBall::kReliveType>
{
public:
    Editor_RollingBall()
        : MapObjectBaseInterface<Editor_RollingBall, Path_RollingBall::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Scale", mTlv.mScale);
        r.Visit("Roll Direction", mTlv.mRollDirection);
        r.Visit("Release Switch ID", mTlv.mReleaseSwitchId);
        r.Role("Release Switch ID", SwitchRole::Reads, "AE RollingBall.cpp:104,163; AO RollingBall.cpp:106,233", "The ball is released when set.");
        r.Visit("Max Speed", mTlv.mMaxSpeed);
        r.Visit("Acceleration", mTlv.mAcceleration);
        r.Visit("Ends As Crushed Bees", mTlv.mEndsAsCrushedBees);
        r.Visit("Crushed Bees X", mTlv.mCrushedBeesX);
        r.Visit("Crushed Bees Y", mTlv.mCrushedBeesY);
    }

    std::string GetIconPath() const override
    {
        return "RollingBall";
    }

    Path_RollingBall mTlv;
};

struct Editor_RollingBallStopper final : public MapObjectBaseInterface<Editor_RollingBallStopper, Path_RollingBallStopper::kReliveType>
{
public:
    Editor_RollingBallStopper()
        : MapObjectBaseInterface<Editor_RollingBallStopper, Path_RollingBallStopper::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Stopper Switch ID", mTlv.mStopperSwitchId);
        r.Role("Stopper Switch ID", SwitchRole::Both, "lib GameObjects/RollingBallStopper.cpp:66 (Set 0), :126 (Get)", "Lets the ball through when set; cleared at start.");
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Ball Switch ID", mTlv.mBallSwitchId);
        r.Role("Ball Switch ID", SwitchRole::Writes, "lib GameObjects/RollingBallStopper.cpp:65,116,146", "Set to 1 when the ball is stopped/released; cleared at start.");
        r.Visit("Stop Direction", mTlv.mStopDirection);
    }

    std::string GetIconPath() const override
    {
        return "RollingBallStopper";
    }

    Path_RollingBallStopper mTlv;
};

struct Editor_BeeNest final : public MapObjectBaseInterface<Editor_BeeNest, Path_BeeNest::kReliveType>
{
public:
    Editor_BeeNest()
        : MapObjectBaseInterface<Editor_BeeNest, Path_BeeNest::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Switch ID", mTlv.mSwitchId);
        r.Role("Switch ID", SwitchRole::Both, "AO BeeNest.cpp:61 (Get), 87 (Set 0)", "The bees come when set; cleared again.");
        r.Visit("Swarm Size", mTlv.mSwarmSize);
        r.Visit("Chase Time", mTlv.mChaseTime);
        r.Visit("Speed", mTlv.mSpeed);
        r.Visit("Amount Of Bees", mTlv.mBeesAmount);
    }

    std::string GetIconPath() const override
    {
        return "Bees";
    }

    Path_BeeNest mTlv;
};

struct Editor_ZBall final : public MapObjectBaseInterface<Editor_ZBall, Path_ZBall::kReliveType>
{
public:
    Editor_ZBall()
        : MapObjectBaseInterface<Editor_ZBall, Path_ZBall::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);

        r.Visit("Start Position", mTlv.mStartPos);
        r.Visit("Scale", mTlv.mScale);
        r.Visit("Speed", mTlv.mSpeed);
        r.Visit("Use Start Position Effects", mTlv.mUseStartPosEffects);
    }

    std::string GetIconPath() const override
    {
        return "ZBall";
    }

    Path_ZBall mTlv;
};

struct Editor_Honey final : public MapObjectBaseInterface<Editor_Honey, Path_Honey::kReliveType>
{
public:
    Editor_Honey()
        : MapObjectBaseInterface<Editor_Honey, Path_Honey::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    std::string GetIconPath() const override
    {
        return "Honey";
    }

    Path_Honey mTlv;
};

struct Editor_HoneyDripTarget final : public MapObjectBaseInterface<Editor_HoneyDripTarget, Path_HoneyDripTarget::kReliveType>
{
public:
    Editor_HoneyDripTarget()
        : MapObjectBaseInterface<Editor_HoneyDripTarget, Path_HoneyDripTarget::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    std::string GetIconPath() const override
    {
        return "HoneyDripTarget";
    }

    Path_HoneyDripTarget mTlv;
};

struct Editor_Elum final : public MapObjectBaseInterface<Editor_Elum, Path_Elum::kReliveType>
{
public:
    Editor_Elum()
        : MapObjectBaseInterface<Editor_Elum, Path_Elum::kReliveType>(&mTlv)
    { }

    void Visit(IReflector& r) override
    {
        MapObjectBase::Visit(r);
    }

    Path_Elum mTlv;
};
} // namespace relive
