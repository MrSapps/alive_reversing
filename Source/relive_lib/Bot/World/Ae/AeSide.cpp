#include "AeSide.hpp"
#include "../../../../AliveLibAE/Abe.hpp"
#include "../../../../AliveLibAE/DDCheat.hpp"
#include "../../../../AliveLibAE/GameSpeak.hpp"
#include "../../../../AliveLibAE/Mudokon.hpp"
#include "../../../../AliveLibAE/Slig.hpp"

namespace Bot {

const GameSide& AeGameSide()
{
    static const AeSide side;
    return side;
}

BaseAliveGameObject* AeSide::Abe() const
{
    return ::gAbe;
}

void AeSide::StandAbeIdle() const
{
    ::gAbe->StandIdle();
    ::gAbe->mLandSoftly = false; // (as Oddysee's)
}

void AeSide::CrouchAbe() const
{
    StandAbeIdle();
    ::gAbe->mCurrentMotion = ::eAbeMotions::Motion_17_CrouchIdle_456BC0;
    ::gAbe->mbMotionChanged = true; // (his animation too)
}

const char* AeSide::DeathWithoutObject(s16 motion) const
{
    using M = ::eAbeMotions;
    switch (static_cast<M>(motion))
    {
        case M::Motion_56_DeathDropFall_4591F0: return "pit";
        case M::Motion_84_FallLandDie_45A420: return "fall";
        case M::Motion_129_PoisonGasDeath: return "gas";
        default: return "";
    }
}

bool AeSide::SligKnowsOfAbe(BaseAliveGameObject& slig) const
{
    return static_cast<::Slig&>(slig).KnowsOfAbe();
}

// NOT DONE: Exoddus' ending (the last path of the Brewery) is not read yet; nothing of the Mines ends the game
bool AeSide::GameEnds() const
{
    return false;
}

s32 AeSide::Rescued() const
{
    return ::gRescuedMudokons;
}

s32 AeSide::Killed() const
{
    return ::gKilledMudokons;
}

Word AeSide::WordOf(s32 event) const
{
    if (event < 0)
    {
        return Word::eNone;
    }
    switch (static_cast<::GameSpeakEvents>(event))
    {
        case ::GameSpeakEvents::eAbe_Fart: return Word::eFart;
        case ::GameSpeakEvents::eSlig_BS: return Word::eSligBS;
        case ::GameSpeakEvents::eSlig_LookOut: return Word::eSligLookOut;
        case ::GameSpeakEvents::eSlig_BS2: return Word::eSligBS2;
        case ::GameSpeakEvents::eSlig_Laugh: return Word::eSligLaugh;
        case ::GameSpeakEvents::eAbe_Hello: return Word::eHello;
        case ::GameSpeakEvents::eAbe_FollowMe: return Word::eFollowMe;
        case ::GameSpeakEvents::eAbe_Anger: return Word::eAnger;
        case ::GameSpeakEvents::eAbe_Wait: return Word::eWait;
        case ::GameSpeakEvents::eAbe_Work: return Word::eWork;
        case ::GameSpeakEvents::eAbe_StopIt: return Word::eStopIt;
        case ::GameSpeakEvents::eAbe_AllYa: return Word::eAllYa;
        case ::GameSpeakEvents::eAbe_Sorry: return Word::eSorry;
        case ::GameSpeakEvents::eSlig_Hi: return Word::eSligHi;
        case ::GameSpeakEvents::eSlig_HereBoy: return Word::eSligHereBoy;
        case ::GameSpeakEvents::eSlig_GetEm: return Word::eSligGetEm;
        case ::GameSpeakEvents::eSlig_Freeze: return Word::eSligFreeze;
        case ::GameSpeakEvents::eGlukkon_Hey: return Word::eGlukkonHey;
        case ::GameSpeakEvents::eGlukkon_DoIt: return Word::eGlukkonDoIt;
        case ::GameSpeakEvents::eGlukkon_StayHere: return Word::eGlukkonStayHere;
        case ::GameSpeakEvents::eGlukkon_Commere: return Word::eGlukkonCommere;
        case ::GameSpeakEvents::eGlukkon_AllOYa: return Word::eGlukkonAllOYa;
        case ::GameSpeakEvents::eGlukkon_Heh: return Word::eGlukkonHeh;
        case ::GameSpeakEvents::eGlukkon_Help: return Word::eGlukkonHelp;
        case ::GameSpeakEvents::eGlukkon_Laugh: return Word::eGlukkonLaugh;
        case ::GameSpeakEvents::eGlukkon_KillEm: return Word::eGlukkonKillEm;
        case ::GameSpeakEvents::eGlukkon_What: return Word::eGlukkonWhat;
        case ::GameSpeakEvents::eParamite_Howdy:
        case ::GameSpeakEvents::eParamite_Stay:
        case ::GameSpeakEvents::eParamite_CMon_or_Attack:
        case ::GameSpeakEvents::eParamite_DoIt:
        case ::GameSpeakEvents::eParamite_AllYa:
            return Word::eParamite;
        case ::GameSpeakEvents::eScrab_Howl:
        case ::GameSpeakEvents::eScrab_Shriek:
            return Word::eScrab;
        default: return Word::eOther;
    }
}

s32 AeSide::WordsSaid(Word (&events)[32]) const
{
    if (!::gEventSystem)
    {
        return -1;
    }
    for (s32 i = 0; i < 32; i++)
    {
        events[i] = WordOf(static_cast<s32>(::gEventSystem->EventAt(i)));
    }
    return ::gEventSystem->mLastEventIndex;
}

MudDoing AeSide::MudAct(s32 motion) const
{
    switch (static_cast<::eMudMotions>(motion))
    {
        case ::eMudMotions::M_Speak_3_472FA0:
        case ::eMudMotions::M_Speak_4_472FA0:
        case ::eMudMotions::M_Speak_5_472FA0:
        case ::eMudMotions::M_Speak_6_472FA0:
            return MudDoing::eSpeaking;
        case ::eMudMotions::Motion_52_ToDuck:
        case ::eMudMotions::Motion_53_Duck:
        case ::eMudMotions::Motion_54_DuckToCrouch:
        case ::eMudMotions::Motion_55_DuckKnockback:
            return MudDoing::eDucking;
        case ::eMudMotions::Motion_14_CrouchScrub:
        case ::eMudMotions::Motion_15_CrouchIdle:
        case ::eMudMotions::Motion_16_CrouchTurn:
        case ::eMudMotions::Motion_17_StandToCrouch:
            return MudDoing::eCrouched;
        case ::eMudMotions::Motion_45_KnockForward:
        case ::eMudMotions::Motion_46_Knockback:
        case ::eMudMotions::Motion_47_KnockbackGetUp:
            return MudDoing::eBeaten;
        default:
            return MudDoing::eOther;
    }
}

// Screens of 375 x 260 that touch (no void between them); the rest as the old bot had it for Exoddus, each to be measured with bot_moves before it is trusted
MapRules AeSide::Rules() const
{
    MapRules rules;
    rules.mCamW = 375;
    rules.mCamH = 260;
    // Exoddus' screens touch: the cells go on from one into the next (a full one every 25 from 12, a half one every 13 from 6 of
    // each screen), all of a screen is shown, and nothing is skipped between two
    rules.mGrid.mFirstCellX = 12;
    rules.mGrid.mLastCellX = 362;
    rules.mGrid.mFirstCellXHalf = 6;
    rules.mGrid.mLastCellXHalf = 370;
    rules.mGrid.mCellsAt = 12;
    rules.mGrid.mCellsAtHalf = 6;
    rules.mGrid.mShownFrom = 0;
    rules.mGrid.mShownTo = 375;
    rules.mGrid.mTopY = 0;
    rules.mGrid.mBottomY = 260;
    rules.mGrid.mW = 375;
    rules.mGrid.mH = 260;
    rules.mZBodyScale = 100;
    rules.mStandRoom = 45;
    rules.mThrownAtALedgeHeHangs = true;
    return rules;
}

// The order of the pieces is the behaviour: a later one may take what an earlier one made. The pieces of GameView here are the ones that cast to no class of a game.
void AeSide::ReadWorld(Reading& reading) const
{
    GameView::MakeTheEntitiesOfANewPath(reading);
    GameView::ReadTheSwitches(reading);
    GameView::ReadWhoThePadDrivesAndWhatWasSaid(reading);
    GameView::ReadWhatTheStoryHasDoneToTheDoorsAndWalls(reading);
    GameView::ReadHowManyAreSavedAndKilled(reading);
    GameView::ReadWhichSlogsAreGoneForGood(reading);
    GameView::ReadWhichPlacesOfThePathAreGone(reading);
    GameView::ReadTheLiftsThatAreAbout(reading);
    GameView::ReadTheLiftsThatAreNotAboutNow(reading);
    ReadTheSligs(reading);
    GameView::ForgetWhatTheLastReadHadOfTheCreatures(reading);
    GameView::ReadTheBirdPortals(reading);
    ReadWhereAbeIsAndWhatHeHas(reading);
    ReadTheUxbs(reading);
    GameView::ForgetWhatTheSligLocksWereDoing(reading);
    ReadTheSlogs(reading);
    GameView::ReadTheKennels(reading);
    ReadTheMudokons(reading);
    ReadTheMineCar(reading);
    ReadTheBeasts(reading);
    ReadTheSpiritLocks(reading);
    ReadTheBrewMachines(reading);
    ReadTheFliers(reading);
    ReadTheGlukkons(reading);
    ReadTheNaked(reading);
}

} // namespace Bot
