#include "AoSide.hpp"
#include "../../../../AliveLibAO/GameEnderController.hpp"
#include "../../../../AliveLibAO/SlogSpawner.hpp"

namespace Bot {

const GameSide& AoGameSide()
{
    static const AoSide side;
    return side;
}

bool AoSide::ThingOf(const relive::Path_TLV& tlv, Entity& thing) const
{
    if (tlv.mTlvType != ReliveTypes::eSlogSpawner)
    {
        return false;
    }
    const auto& kennel = static_cast<const relive::Path_SlogSpawner&>(tlv);
    // (a hunter that is not there yet: the switch sets it going, and it is after him once a Slog of it is)
    thing.mKind = EntityKind::eSlog;
    thing.mSpawner = true;
    thing.mHalf = kennel.mScale == relive::reliveScale::eHalf;
    thing.mInputs[1] = kennel.mMaxSlogs;
    thing.mInputs[5] = kennel.mSpawnerSwitchId;
    return true;
}

// A Slog that has no TLV of its own (it goes by its own id) is a kennel's: the stopper is named by the kennel it is nearest to
Guid AoSide::MakerOf(ReliveTypes type, const Guid& id, const Guid& tlvId) const
{
    const BaseAliveGameObject* slog = nullptr;
    for (s32 i = 0; type == ReliveTypes::eSlog && tlvId == id && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        slog = pObj && pObj->mBaseGameObjectId == id ? pObj : slog;
    }
    const AO::SlogSpawner* made = nullptr;
    for (s32 i = 0; slog && i < gBaseGameObjects->Size(); i++)
    {
        const AO::SlogSpawner* pSpawner = dynamic_cast<const AO::SlogSpawner*>(gBaseGameObjects->ItemAt(i));
        made = pSpawner && (!made || std::abs(FP_GetExponent(pSpawner->mXPos - slog->mXPos)) < std::abs(FP_GetExponent(made->mXPos - slog->mXPos))) ? pSpawner : made;
    }
    return made ? made->mTlvInfo : tlvId;
}

void AoSide::StandAbeIdle() const
{
    AO::gAbe->ToIdle();
    AO::gAbe->mLandSoft = false; // (the first fall after a level's beginning is forgiven however deep: he stands here as one who has come down long ago)
    AO::gAbe->mbMotionChanged = true; // (his animation too: a hop on the frames of a fall is over at once)
}

const char* AoSide::DeathWithoutObject(s16 motion) const
{
    using M = AO::eAbeMotions;
    switch (static_cast<M>(motion))
    {
        case M::Motion_59_DeathDropFall: return "pit";
        case M::Motion_86_FallLandDie: return "fall";
        case M::Motion_164_PoisonGasDeath: return "gas";
        default: return "";
    }
}

bool AoSide::SligKnowsOfAbe(BaseAliveGameObject& slig) const
{
    return static_cast<AO::Slig&>(slig).KnowsOfAbe();
}

Word AoSide::WordOf(s32 event) const
{
    if (event < 0)
    {
        return Word::eNone;
    }
    switch (static_cast<AO::GameSpeakEvents>(event))
    {
        case AO::GameSpeakEvents::eAbe_WhistleHigh: return Word::eWhistleHigh;
        case AO::GameSpeakEvents::eAbe_WhistleLow: return Word::eWhistleLow;
        case AO::GameSpeakEvents::eAbe_Fart: return Word::eFart;
        case AO::GameSpeakEvents::eAbe_Laugh: return Word::eLaugh;
        case AO::GameSpeakEvents::eSlig_BS: return Word::eSligBS;
        case AO::GameSpeakEvents::eSlig_LookOut: return Word::eSligLookOut;
        case AO::GameSpeakEvents::eSlig_BS2: return Word::eSligBS2;
        case AO::GameSpeakEvents::eSlig_Laugh: return Word::eSligLaugh;
        case AO::GameSpeakEvents::eAbe_Hello: return Word::eHello;
        case AO::GameSpeakEvents::eAbe_FollowMe: return Word::eFollowMe;
        case AO::GameSpeakEvents::eAbe_Anger: return Word::eAnger;
        case AO::GameSpeakEvents::eAbe_Wait: return Word::eWait;
        case AO::GameSpeakEvents::eSlig_Hi: return Word::eSligHi;
        case AO::GameSpeakEvents::eSlig_HereBoy: return Word::eSligHereBoy;
        case AO::GameSpeakEvents::eSlig_GetEm: return Word::eSligGetEm;
        case AO::GameSpeakEvents::eSlig_Freeze: return Word::eSligFreeze;
        default: return Word::eOther;
    }
}

s32 AoSide::WordsSaid(Word (&events)[32]) const
{
    if (!AO::gEventSystem)
    {
        return -1;
    }
    for (s32 i = 0; i < 32; i++)
    {
        events[i] = WordOf(static_cast<s32>(AO::gEventSystem->mEventBuffer[i]));
    }
    return AO::gEventSystem->mLastEventIndex;
}

MudDoing AoSide::MudAct(s32 motion) const
{
    switch (static_cast<AO::eMudMotions>(motion))
    {
        case AO::eMudMotions::Motion_3_Speak:
        case AO::eMudMotions::Motion_4_Speak:
        case AO::eMudMotions::Motion_5_Speak:
        case AO::eMudMotions::Motion_6_Speak:
            return MudDoing::eSpeaking;
        case AO::eMudMotions::Motion_54_ToDuck:
        case AO::eMudMotions::Motion_55_Duck:
        case AO::eMudMotions::Motion_56_DuckToCrouch:
        case AO::eMudMotions::Motion_61_DuckKnockback:
            return MudDoing::eDucking;
        case AO::eMudMotions::Motion_22_CrouchScrub:
        case AO::eMudMotions::Motion_23_CrouchIdle:
        case AO::eMudMotions::Motion_24_CrouchTurn:
        case AO::eMudMotions::Motion_25_StandToCrouch:
            return MudDoing::eCrouched;
        case AO::eMudMotions::Motion_47_Knockback:
        case AO::eMudMotions::Motion_48_KnockbackGetUp:
            return MudDoing::eBeaten;
        case AO::eMudMotions::Motion_46_FallLandDie:
        case AO::eMudMotions::Motion_62_PoisonGasDeath:
            return MudDoing::eDead;
        default:
            return MudDoing::eOther;
    }
}

// The ender is made by who waits for the end (AO::Slig::Brain_Paused) and sleeps until its switch is set: then nothing stops the ending
bool AoSide::GameEnds() const
{
    if (!gBaseGameObjects || !SwitchStates_Get(AO::GameEnderController::kEndSwitchId))
    {
        return false;
    }
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && pObj->Type() == ReliveTypes::eGameEnderController && !pObj->GetDead())
        {
            return static_cast<const AO::GameEnderController*>(pObj)->mState != AO::GameEnderControllerStates::eInit_0;
        }
    }
    return false;
}

s32 AoSide::SwitchOfTheEnd() const
{
    return AO::GameEnderController::kEndSwitchId;
}

MapRules AoSide::Rules() const
{
    MapRules rules;
    rules.mCamW = 1024;
    rules.mCamH = 480;
    rules.mMapLaps = true;
    rules.mHopHighWallRay = true;
    rules.mZBodyScale = 170;
    rules.mStandRoom = 60;
    rules.mFallForgive = 240;
    rules.mWalkedOffDrifts = true;
    rules.mLedgesAtAnyScale = true;
    rules.mWellsThrowBySpeed = true;
    rules.mHubDoorsAtAnyScale = true;
    return rules;
}

// The order of the pieces is the behaviour: a later one may take what an earlier one made. What each piece reads: World/Read/<Piece>.cpp, over the piece.
void AoSide::ReadWorld(Reading& reading) const
{
    // TheMapAndTheStory: the path the game is in, and the things the story has changed in it
    GameView::MakeTheEntitiesOfANewPath(reading);
    GameView::ReadTheSwitches(reading);
    GameView::ReadWhoThePadDrivesAndWhatWasSaid(reading);
    GameView::ReadWhatTheStoryHasDoneToTheDoorsAndWalls(reading);
    GameView::ReadHowManyAreSavedAndKilled(reading);
    GameView::ReadWhichSlogsAreGoneForGood(reading);
    GameView::ReadWhichPlacesOfThePathAreGone(reading);
    // Lifts: the lifts
    GameView::ReadTheLiftsThatAreAbout(reading);
    GameView::ReadTheLiftsThatAreNotAboutNow(reading);
    // Sligs: the Sligs
    GameView::ReadTheSligs(reading);
    GameView::ReadAoSligsWhoseMarkSaysTheyAreGone(reading);
    // AbeAndHisPowers: the powers and gifts Abe has now
    GameView::ReadAeEvilFart(reading);
    GameView::ReadAbesPowers(reading);
    // AoBatsAndBalls: AO: the bats and the balls that fly or roll
    GameView::ReadAoBats(reading);
    GameView::ReadTheRoundEachAoBatFlies(reading);
    GameView::ReadAoZBalls(reading);
    // AeCreaturesAndMachines: AE: the Glukkons, brew machines, security orbs and crawling Sligs
    GameView::ForgetWhatTheLastReadHadOfTheCreatures(reading);
    GameView::ReadAoSecurityClaws(reading);
    // AoCreatures: AO: the Scrabs and Paramites
    GameView::ReadAoScrabs(reading);
    GameView::ReadAoParamites(reading);
    // PortalsAndFlyingSligs: the bird portals, and AE's flying Sligs, mine cars and Greeters
    GameView::ReadTheBirdPortals(reading);
    GameView::ReadTheFlyingSligAbeFlies(reading);
    // ThingsThatCanBeThrownOrFall: the rocks, bones and grenades, and the things that fall
    GameView::ReadWhereAbeIsAndWhatHeCanThrow(reading);
    GameView::ReadAoLooseRocks(reading);
    GameView::ReadFallingItemsAndThrownThings(reading);
    // MinesAndLasers: the mines, locks, lasers, flying mines and drills
    GameView::ReadTheUxbs(reading);
    GameView::ForgetWhatTheSligLocksWereDoing(reading);
    GameView::ReadAoSligLocks(reading);
    GameView::ReadTheFlyingMinesThatGo(reading);
    GameView::ReadAoMeatSaws(reading);
    GameView::ReadAoTrapDoorsThatTakeTurns(reading);
    // SlogsSentriesAndTheAoBeasts: the Slogs, AO's sentries and honey sacks, bees and Elum
    GameView::ReadTheSlogsAndWhatWakesThem(reading);
    GameView::ReadAoKennels(reading);
    GameView::ReadAoSentries(reading);
    GameView::ReadAoHoneySacks(reading);
    GameView::ReadAoBeesAfterAbe(reading);
    GameView::ReadAoElum(reading);
    GameView::ReadTheBellThatBringsElum(reading);
    // MovingBombsRingsAndBells: the moving bombs, the ring and the bells
    GameView::ReadAoMovingBombs(reading);
    GameView::ReadAeMovingBombs(reading);
    GameView::ReadAoRingMudokonsAndTheRingsPower(reading);
    GameView::ReadAoChimeLocks(reading);
    // TheMudokons: the Mudokons that are about
    GameView::ReadTheMudokons(reading);
}

} // namespace Bot
