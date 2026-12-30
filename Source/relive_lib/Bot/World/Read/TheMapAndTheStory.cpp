#include "../GameViewHelpers.hpp"
#include "../GameSide.hpp"

namespace Bot {

// When the game is in a path the bot has not seen yet: makes the path's entities, and marks on the floors the Sligs,
// Slogs, Paramites, bees and flying Sligs that change where Abe can go.
void GameView::MakeTheEntitiesOfANewPath(Reading& reading)
{
    World& world = reading.mWorld;
    BaseMap& map = reading.mMap;
    BinaryPath* pPath = reading.mPath;

    if (!world.IsOf(pPath, static_cast<s32>(map.mCurrentLevel), static_cast<s32>(map.mCurrentPath)))
    {
        BuildEntities(*pPath, world);
        world.mLevelOfPath = static_cast<s32>(map.mCurrentLevel);
        world.mNumberOfPath = static_cast<s32>(map.mCurrentPath);
        bool slogs = false;
        for (const Entity& e : world.mEntities)
        {
            slogs = slogs || e.mKind == EntityKind::eSlog;
        }
        // (the Sligs over a pull ring's trap doors, marked as the nav graph's input has them)
        bool sligs = false;
        bool rings = false;
        for (const Entity& e : world.mEntities)
        {
            sligs = sligs || e.mKind == EntityKind::eSlig;
            rings = rings || e.mKind == EntityKind::ePullRing;
        }
        if (sligs && rings)
        {
            NavInput scratch = BuildNavInput(map);
            MarkRingSligs(scratch, world);
        }
        // (AO: the corners of the Paramites' floors, kept in their mInputs)
        if (GetGameType() != GameType::eAe)
        {
            NavInput scratch = BuildNavInput(map);
            MarkParamiteCorners(&scratch, world);
            MarkBeeHoles(scratch, world);
        }
        if (slogs)
        {
            NavInput in = BuildNavInput(map);
            NavInput scratch = in;
            MarkSlogPens(&scratch, world, GetGameType() == GameType::eAe && map.mThrowable == PathThrowable::eBone);
        }
    }
}

// Copies the game's 256 switches.
void GameView::ReadTheSwitches(Reading& reading)
{
    World& world = reading.mWorld;

    for (s32 i = 0; i < 256; i++)
    {
        world.mSwitches[i] = gSwitchStates.mData[i];
    }
}

// Who the pad drives now (Abe, a Slig, a Glukkon...), and the words of GameSpeak said since the last read.
void GameView::ReadWhoThePadDrivesAndWhatWasSaid(Reading& reading)
{
    World& world = reading.mWorld;

    // Who the pad drives, and the words of GameSpeak said since the last read (the game's event buffer: GameSpeak::PushEvent)
    {
        const ReliveTypes driven = sControlledCharacter ? sControlledCharacter->Type() : ReliveTypes::eNone;
        world.mControlled = driven == ReliveTypes::eAbe                                     ? Speaker::eAbe :
                            driven == ReliveTypes::eSlig || driven == ReliveTypes::eFlyingSlig ? Speaker::eSlig :
                            driven == ReliveTypes::eGlukkon                                 ? Speaker::eGlukkon :
                            driven == ReliveTypes::eParamite                                ? Speaker::eParamite :
                            driven == ReliveTypes::eScrab                                   ? Speaker::eScrab :
                            driven == ReliveTypes::eChimeLock                               ? Speaker::eChimeLock :
                            driven == ReliveTypes::eElum                                    ? Speaker::eElum :
                                                                                              Speaker::eNone;
        Word events[32] = {};
        const s32 index = GameSide::Now().WordsSaid(events);
        if (index >= 0 && index < 32)
        {
            world.NoteSpeech(sGnFrame, index, events);
        }
    }
}

// The game has a living object of that TLV
static bool IsThere(const Guid& tlv)
{
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        const BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->VTlvId() == tlv)
        {
            return true;
        }
    }
    return false;
}

// Whether this is the game's last path, how often a Scrab turns, which doors are shut for good, and the FeeCo Depot's
// walls as the story will leave them.
void GameView::ReadWhatTheStoryHasDoneToTheDoorsAndWalls(Reading& reading)
{
    World& world = reading.mWorld;
    world.mShutForGood.clear();
    world.mGatesGone.clear();
    if (!world.mPath || GetGameType() != GameType::eAe)
    {
        return;
    }
    for (auto& cam : static_cast<BinaryPath*>(const_cast<void*>(world.mPath))->GetCameras())
    {
        for (std::size_t i = 0; cam && i < cam->mTlvs.mTlvs.size(); i++)
        {
            const relive::Path_TLV& tlv = *cam->mTlvs.mTlvs[i];
            if (tlv.mTlvType == ReliveTypes::eDoor && static_cast<const relive::Path_Door&>(tlv).mCloseOnExit && tlv.mTlvSpecificMeaning)
            {
                world.mShutForGood.push_back(tlv.mId);
            }
            // (the game made it and has no object of it any more, and no other of its kind leaves its TLV marked so)
            if (tlv.mTlvType == ReliveTypes::eSlamDoor && static_cast<const relive::Path_SlamDoor&>(tlv).mDelete && tlv.mTlvFlags.Get(relive::TlvFlags::eBit1_Created) && !IsThere(tlv.mId))
            {
                world.mGatesGone.push_back(tlv.mId);
            }
        }
    }
}

// How many Mudokons are saved and killed so far, and whether the death gas is running.
void GameView::ReadHowManyAreSavedAndKilled(Reading& reading)
{
    World& world = reading.mWorld;

    world.mRescued = GameSide::Now().Rescued();
    world.mKilled = GameSide::Now().Killed();
}

// Which sleeping Slogs and Slog spawners the map says are used up.
void GameView::ReadWhichSlogsAreGoneForGood(Reading& reading)
{
    World& world = reading.mWorld;

    for (std::size_t i = 0; i < world.mSlogAsleepTlvs.size(); i++)
    {
        const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mSlogAsleepTlvs[i]);
        world.mSlogsAsleepGone[i] = pTlv->mTlvFlags.Get(relive::eBit2_Destroyed) && !pTlv->mTlvFlags.Get(relive::eBit1_Created);
    }
    for (std::size_t i = 0; i < world.mAoSlogAsleepTlvs.size() && i < world.mAoSlogsAsleep.size(); i++)
    {
        const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mAoSlogAsleepTlvs[i]);
        world.mAoSlogsAsleep[i].mGone = pTlv->mTlvFlags.Get(relive::eBit2_Destroyed) && !pTlv->mTlvFlags.Get(relive::eBit1_Created);
    }
    for (std::size_t i = 0; i < world.mSlogSpawnerTlvs.size(); i++)
    {
        const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mSlogSpawnerTlvs[i]);
        world.mSlogSpawnersSpent[i] = pTlv->mTlvFlags.Get(relive::eBit2_Destroyed) && !pTlv->mTlvFlags.Get(relive::eBit1_Created);
    }
}

// For each entity of the path: whether the map says it is gone for good, and no live thing is matched to it yet.
void GameView::ReadWhichPlacesOfThePathAreGone(Reading& reading)
{
    World& world = reading.mWorld;

    for (std::size_t i = 0; i < world.mEntities.size(); i++)
    {
        Entity& e = world.mEntities[i];
        const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[i]);
        // Both are set while its object is about: gone for good is destroyed and not there
        e.mGone = pTlv->mTlvFlags.Get(relive::eBit2_Destroyed) && !pTlv->mTlvFlags.Get(relive::eBit1_Created);
        e.mGone = e.mGone || (e.mKind == EntityKind::eUxb && UxbOff(*pTlv));
        e.mLive = false;
        e.mAlerted = false;
    }
}

} // namespace Bot
