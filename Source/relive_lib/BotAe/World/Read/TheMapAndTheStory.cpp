#include "../GameViewHelpers.hpp"

namespace BotAe {

// When the game is in a path the bot has not seen yet: makes the path's entities, and marks on the floors the Sligs,
// Slogs, Paramites, bees and flying Sligs that change where Abe can go.
void GameView::MakeTheEntitiesOfANewPath(Reading& reading)
{
    World& world = reading.mWorld;
    BaseMap& map = reading.mMap;
    BinaryPath* pPath = reading.mPath;

    if (world.mPath != pPath)
    {
        BuildEntities(*pPath, world);
        bool fliers = false;
        for (const Entity& e : world.mEntities)
        {
            fliers = fliers || e.mKind == EntityKind::eFlier;
        }
        bool lockers = false;
        bool slogs = false;
        for (const Entity& e : world.mEntities)
        {
            lockers = lockers || e.mKind == EntityKind::ePantsLocker;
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
            MarkBeeHoles(scratch, world, map.mCurrentLevel == EReliveLevelIds::eForestTemple && map.mCurrentPath == 2);
        }
        if (slogs && !fliers && !lockers)
        {
            NavInput in = BuildNavInput(map);
            NavInput scratch = in;
            MarkSlogPens(&scratch, world, GetGameType() == GameType::eAe && map.mThrowable == PathThrowable::eBone);
        }
        if (fliers || lockers)
        {
            const NavInput in = BuildNavInput(map);
            if (slogs)
            {
                NavInput scratch = in;
                MarkSlogPens(&scratch, world, GetGameType() == GameType::eAe && map.mThrowable == PathThrowable::eBone);
            }
            if (fliers)
            {
                MarkFliers(in, world);
            }
            MarkLockerGates(in, world);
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
    const bool isAe = reading.mGameIsAe;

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
        s32 index = -1;
        if (isAe && gEventSystem)
        {
            index = gEventSystem->mLastEventIndex;
            for (s32 i = 0; i < 32; i++)
            {
                events[i] = WordOf(true, static_cast<s32>(gEventSystem->EventAt(i)));
            }
        }
        else if (!isAe && AO::gEventSystem)
        {
            index = AO::gEventSystem->mLastEventIndex;
            for (s32 i = 0; i < 32; i++)
            {
                events[i] = WordOf(false, static_cast<s32>(AO::gEventSystem->mEventBuffer[i]));
            }
        }
        if (index >= 0 && index < 32)
        {
            world.NoteSpeech(sGnFrame, index, events);
        }
    }
}

// Whether this is the game's last path, how often a Scrab turns, which doors are shut for good, and the FeeCo Depot's
// walls as the story will leave them.
void GameView::ReadWhatTheStoryHasDoneToTheDoorsAndWalls(Reading& reading)
{
    World& world = reading.mWorld;
    BaseMap& map = reading.mMap;
    const bool isAe = reading.mGameIsAe;

    // FeeCo Depot's electric walls by the ways to the executive offices and the brewery: their switches are set by
    // two doors as their screens are shown, from the game's record of which bosses are dealt with (Door.cpp).
    // Taken as they will be then: seen from anywhere else those walls looked shut for good.
    world.mGameEnds = isAe && map.mCurrentLevel == EReliveLevelIds::eBrewery_Ender;
    world.mScrabTurnsAgain = isAe ? 0 : 2;
    world.mShutDoors.clear();
    if (world.mPath)
    {
        for (auto& cam : static_cast<BinaryPath*>(const_cast<void*>(world.mPath))->GetCameras())
        {
            if (!cam)
            {
                continue;
            }
            for (auto& upTlv : cam->mTlvs.mTlvs)
            {
                const relive::Path_TLV& tlv = *upTlv;
                if (tlv.mTlvType == ReliveTypes::eDoor && static_cast<const relive::Path_Door&>(tlv).mCloseOnExit && tlv.mTlvSpecificMeaning)
                {
                    world.mShutDoors.push_back({tlv.mTopLeftX, tlv.mBottomRightY});
                }
            }
        }
    }
    if (isAe && map.mCurrentLevel == EReliveLevelIds::eFeeCoDepot)
    {
        if (!(SwitchStates_Get(StorySwitch::VisitedFeecoEnder()) != 0))
        {
            world.mSwitches[255] = (SwitchStates_Get(StorySwitch::VisitedBonewerkz()) != 0) ? 1 : world.mSwitches[255];
            world.mSwitches[254] = (SwitchStates_Get(StorySwitch::VisitedBarracks()) != 0) ? 1 : world.mSwitches[254];
        }
        world.mSwitches[250] = (SwitchStates_Get(StorySwitch::VisitedBonewerkz()) != 0) ? 1 : world.mSwitches[250];
        world.mSwitches[251] = (SwitchStates_Get(StorySwitch::VisitedBarracks()) != 0) ? 1 : world.mSwitches[251];
        world.mSwitches[253] = (SwitchStates_Get(StorySwitch::VisitedFeecoEnder()) != 0) ? 1 : world.mSwitches[253];
    }
}

// How many Mudokons are saved and killed so far, and whether the death gas is running.
void GameView::ReadHowManyAreSavedAndKilled(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    world.mRescued = isAe ? gRescuedMudokons : AO::gRescuedMudokons;
    world.mGasClock = isAe && gDeathGasTimer != 0;
    world.mKilled = isAe ? gKilledMudokons : AO::gKilledMudokons;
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
        e.mFollowing = false;
        e.mAlerted = false;
        e.mMood = MudMood::eNormal;
    }
}

} // namespace BotAe
