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
#include "GameViewHelpers.hpp"
extern s16 gNumCamSwappers; // Engine.cpp

namespace Bot {

static_assert(Btn::eUp == static_cast<u32>(InputCommands::eUp), "Btn must match InputCommands");

static_assert(Btn::eRun == static_cast<u32>(InputCommands::eRun), "Btn must match InputCommands");

static_assert(Btn::eAction == static_cast<u32>(InputCommands::eDoAction), "Btn must match InputCommands");

static_assert(Btn::eHop == static_cast<u32>(InputCommands::eHop), "Btn must match InputCommands");

static_assert(Btn::eFartOrRoll == static_cast<u32>(InputCommands::eFartOrRoll), "Btn must match InputCommands");

static_assert(Btn::eSpeak1 == static_cast<u32>(InputCommands::eGameSpeak1), "Btn must match InputCommands");

static_assert(Btn::eSpeak8 == static_cast<u32>(InputCommands::eGameSpeak8), "Btn must match InputCommands");

static_assert(Btn::eChant == static_cast<u32>(InputCommands::eChant), "Btn must match InputCommands");

const char* MoveName(Move move)
{
    switch (move)
    {
        case Move::eIdle: return "idle";
        case Move::eCrouch: return "crouch";
        case Move::eHang: return "hang";
        case Move::eLiftIdle: return "lift";
        case Move::eTurn: return "turn";
        case Move::eWalk: return "walk";
        case Move::eRun: return "run";
        case Move::eSneak: return "sneak";
        case Move::eRoll: return "roll";
        case Move::eAir: return "air";
        case Move::eDead: return "dead";
        case Move::eBusy: return "busy";
    }
    return "?";
}

static Move ClassifyAE(s16 motion)
{
    using M = ::eAbeMotions;
    switch (static_cast<M>(motion))
    {
        case M::Motion_0_Idle_44EEB0:
            return Move::eIdle;
        case M::Motion_2_StandingTurn_451830:
            return Move::eTurn;
        case M::Motion_1_WalkLoop_44FBA0:
        case M::Motion_4_WalkToIdle_44FFC0:
        case M::Motion_5_MidWalkToIdle_450080:
        case M::Motion_6_WalkBegin_44FEE0:
            return Move::eWalk;
        case M::Motion_40_SneakLoop_450550:
        case M::Motion_41_WalkToSneak_450250:
        case M::Motion_42_SneakToWalk_4503D0:
        case M::Motion_43_MidWalkToSneak_450380:
        case M::Motion_44_MidSneakToWalk_450500:
        case M::Motion_45_SneakBegin_4507A0:
        case M::Motion_46_SneakToIdle_450870:
        case M::jMotion_47_MidSneakToIdle_4508C0:
            return Move::eSneak;
        case M::Motion_33_RunLoop_4508E0:
        case M::Motion_39_StandingToRun_450D40:
        case M::Motion_48_WalkToRun_4500A0:
        case M::Motion_49_MidWalkToRun_450200:
        case M::Motion_50_RunToWalk_450E20:
        case M::Motion_51_MidRunToWalk_450F50:
        case M::Motion_25_RunSlideStop_451330:
        case M::Motion_26_RunTurn_451500:
        case M::Motion_52_RunTurnToRun_451710:
        case M::Motion_53_RunTurnToWalk_451800:
        case M::Motion_54_RunJumpLandRun_4538F0:
        case M::Motion_55_RunJumpLandWalk_453970:
        case M::Motion_61_TurnToRun_456530:
            return Move::eRun;
        case M::Motion_3_Fall_459B60:
        case M::Motion_27_HopBegin_4521C0:
        case M::Motion_28_HopMid_451C50:
        case M::Motion_30_RunJumpBegin_4532E0:
        case M::Motion_31_RunJumpMid_452C10:
        case M::jMotion_85_Fall_455070:
        case M::Motion_91_FallingFromGrab:
        case M::Motion_93_WalkOffEdge:
        case M::Motion_94_RunOffEdge:
        case M::Motion_95_SneakOffEdge:
        case M::Motion_96_HopToFall:
        case M::Motion_97_RunJumpToFall:
        case M::Motion_98_RollOffEdge:
            return Move::eAir;
        case M::Motion_17_CrouchIdle_456BC0:
            return Move::eCrouch;
        case M::Motion_22_RollBegin_4539A0:
        case M::Motion_23_RollLoop_453A90:
        case M::Motion_24_453D00:
        case M::jMotion_38_RunToRoll_453A70:
            return Move::eRoll;
        case M::Motion_67_LedgeHang_454E20:
        case M::Motion_69_LedgeHangWobble_454EF0:
            return Move::eHang;
        case M::Motion_123_LiftGrabIdle:
            return Move::eLiftIdle;
        case M::Motion_56_DeathDropFall_4591F0:
        case M::Motion_57_Dead_4589A0:
        case M::Motion_58_DeadPre_4593E0:
        case M::Motion_84_FallLandDie_45A420:
        case M::Motion_109_ZShotRolling:
        case M::Motion_110_ZShot:
        case M::Motion_129_PoisonGasDeath:
            return Move::eDead;
        default:
            return Move::eBusy;
    }
}

static Move ClassifyAO(s16 motion)
{
    using M = AO::eAbeMotions;
    switch (static_cast<M>(motion))
    {
        case M::Motion_0_Idle:
        case M::Motion_159_Idle_RubEyes:
        case M::Motion_160_Idle_Stretch_Arms:
        case M::Motion_161_Idle_Yawn:
        // (stung by bees, flailing: it is the idle motion all the same, walked and run out of. Monsaic Lines' path 2:
        // taken for busy, nothing was pressed until he died.)
        case M::Motion_140_BeesStruggling:
        // (on Elum: his motions follow its own, Abe::SyncToElum)
        case M::Motion_103_ElumIdle:
            return Move::eIdle;
        case M::Motion_113_ElumTurn:
            return Move::eTurn;
        case M::Motion_102_ElumWalkLoop:
        case M::Motion_117_ElumWalkBegin:
        case M::Motion_124_ElumWalkEnd:
        case M::Motion_125_ElumMidWalkEnd:
        case M::Motion_120_ElumRunToWalk:
        case M::Motion_121_ElumMidRunToWalk:
        case M::Motion_123_ElumRunTurnToWalk:
            return Move::eWalk;
        case M::Motion_114_ElumRunLoop:
        case M::Motion_118_ElumRunBegin:
        case M::Motion_104_ElumRunSlideStop:
        case M::Motion_105_ElumRunTurn:
        case M::Motion_122_ElumRunTurnToRun:
        case M::Motion_112_ElumRunJumpLand:
            return Move::eRun;
        case M::Motion_107_ElumHopBegin:
        case M::Motion_108_ElumHopMid:
        case M::Motion_110_ElumRunJumpBegin:
        case M::Motion_111_ElumRunJumpMid:
        case M::Motion_152_ElumFallOffEdge:
        case M::Motion_153_ElumFall:
        case M::Motion_155_ElumJumpToFall:
            return Move::eAir;
        case M::Motion_2_StandingTurn:
            return Move::eTurn;
        case M::Motion_1_WalkLoop:
        case M::Motion_4_WalkToIdle:
        case M::Motion_5_MidWalkToIdle:
        case M::Motion_6_WalkBegin:
            return Move::eWalk;
        case M::Motion_42_SneakLoop:
        case M::Motion_43_WalkToSneak:
        case M::Motion_44_SneakToWalk:
        case M::Motion_45_MidWalkToSneak:
        case M::Motion_46_MidSneakToWalk:
        case M::Motion_47_SneakBegin:
        case M::Motion_48_SneakToIdle:
        case M::Motion_49_MidSneakToIdle:
            return Move::eSneak;
        case M::Motion_35_RunLoop:
        case M::Motion_41_StandingToRun:
        case M::Motion_50_WalkToRun:
        case M::Motion_51_MidWalkToRun:
        case M::Motion_52_RunToWalk:
        case M::Motion_53_MidRunToWalk:
        case M::Motion_27_RunSlideStop:
        case M::Motion_28_RunTurn:
        case M::Motion_54_RunTurnToRun:
        case M::Motion_55_RunTurnToWalk:
        case M::Motion_56_RunJumpLandRun:
        case M::Motion_57_RunJumpLand_Walk:
        case M::Motion_63_TurnToRun:
            return Move::eRun;
        case M::Motion_3_Fall:
        case M::Motion_29_HopBegin:
        case M::Motion_30_HopMid:
        case M::Motion_32_RunJumpBegin:
        case M::Motion_33_RunJumpMid:
        case M::Motion_87_ToFall:
        case M::Motion_91_FallingFromGrab:
        case M::Motion_93_WalkOffEdge:
        case M::Motion_94_RunOffEdge:
        case M::Motion_95_SneakOffEdge:
        case M::Motion_96_HopToFall:
        case M::Motion_97_RunJumpToFall:
        case M::Motion_100_RollOffLedge:
            return Move::eAir;
        case M::Motion_19_CrouchIdle:
            return Move::eCrouch;
        case M::Motion_24_RollBegin:
        case M::Motion_25_RollLoop:
        case M::Motion_26_RollEnd:
        case M::Motion_40_RunToRoll:
            return Move::eRoll;
        case M::Motion_66_LedgeHang:
        case M::Motion_68_LedgeHangWobble:
            return Move::eHang;
        case M::Motion_135_LiftGrabIdle:
            return Move::eLiftIdle;
        case M::Motion_59_DeathDropFall:
        case M::Motion_60_Dead:
        case M::Motion_86_FallLandDie:
        case M::Motion_147_ShotRolling:
        case M::Motion_148_Shot:
        case M::Motion_164_PoisonGasDeath:
            return Move::eDead;
        default:
            return Move::eBusy;
    }
}

Move GameView::ClassifyMotion(bool isAe, s16 motion)
{
    return isAe ? ClassifyAE(motion) : ClassifyAO(motion);
}

std::string GameView::LevelName(s32 level)
{
    return nlohmann::json(static_cast<EReliveLevelIds>(level)).get<std::string>();
}

bool GameView::ChantMotion(bool isAe, s16 motion)
{
    // (with the Shrykull's power the chant turns him into it: that is the chant's doing too)
    return isAe ? motion == static_cast<s16>(eAbeMotions::Motion_112_Chant) || motion == static_cast<s16>(eAbeMotions::Motion_113_ChantEnd) ||
                      motion == static_cast<s16>(eAbeMotions::Motion_119_ToShrykull) || motion == static_cast<s16>(eAbeMotions::Motion_120_EndShrykull) :
                  motion == static_cast<s16>(AO::eAbeMotions::Motion_150_Chant) || motion == static_cast<s16>(AO::eAbeMotions::Motion_151_ChantEnd) ||
                      motion == static_cast<s16>(AO::eAbeMotions::Motion_162_ToShrykull) || motion == static_cast<s16>(AO::eAbeMotions::Motion_163_ShrykullEnd);
}

Word GameView::WordOf(bool isAe, s32 event)
{
    if (event < 0)
    {
        return Word::eNone;
    }
    if (!isAe)
    {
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
    switch (static_cast<GameSpeakEvents>(event))
    {
        case GameSpeakEvents::eAbe_Fart: return Word::eFart;
        case GameSpeakEvents::eSlig_BS: return Word::eSligBS;
        case GameSpeakEvents::eSlig_LookOut: return Word::eSligLookOut;
        case GameSpeakEvents::eSlig_BS2: return Word::eSligBS2;
        case GameSpeakEvents::eSlig_Laugh: return Word::eSligLaugh;
        case GameSpeakEvents::eAbe_Hello: return Word::eHello;
        case GameSpeakEvents::eAbe_FollowMe: return Word::eFollowMe;
        case GameSpeakEvents::eAbe_Anger: return Word::eAnger;
        case GameSpeakEvents::eAbe_Wait: return Word::eWait;
        case GameSpeakEvents::eAbe_Work: return Word::eWork;
        case GameSpeakEvents::eAbe_StopIt: return Word::eStopIt;
        case GameSpeakEvents::eAbe_AllYa: return Word::eAllYa;
        case GameSpeakEvents::eAbe_Sorry: return Word::eSorry;
        case GameSpeakEvents::eSlig_Hi: return Word::eSligHi;
        case GameSpeakEvents::eSlig_HereBoy: return Word::eSligHereBoy;
        case GameSpeakEvents::eSlig_GetEm: return Word::eSligGetEm;
        case GameSpeakEvents::eSlig_Freeze: return Word::eSligFreeze;
        case GameSpeakEvents::eGlukkon_Hey: return Word::eGlukkonHey;
        case GameSpeakEvents::eGlukkon_DoIt: return Word::eGlukkonDoIt;
        case GameSpeakEvents::eGlukkon_StayHere: return Word::eGlukkonStayHere;
        case GameSpeakEvents::eGlukkon_Commere: return Word::eGlukkonCommere;
        case GameSpeakEvents::eGlukkon_AllOYa: return Word::eGlukkonAllOYa;
        case GameSpeakEvents::eGlukkon_Heh: return Word::eGlukkonHeh;
        case GameSpeakEvents::eGlukkon_Help: return Word::eGlukkonHelp;
        case GameSpeakEvents::eGlukkon_Laugh: return Word::eGlukkonLaugh;
        case GameSpeakEvents::eGlukkon_KillEm: return Word::eGlukkonKillEm;
        case GameSpeakEvents::eGlukkon_What: return Word::eGlukkonWhat;
        case GameSpeakEvents::eParamite_Howdy:
        case GameSpeakEvents::eParamite_Stay:
        case GameSpeakEvents::eParamite_CMon_or_Attack:
        case GameSpeakEvents::eParamite_DoIt:
        case GameSpeakEvents::eParamite_AllYa:
            return Word::eParamite;
        case GameSpeakEvents::eScrab_Howl:
        case GameSpeakEvents::eScrab_Shriek:
            return Word::eScrab;
        default: return Word::eOther;
    }
}

MudDoing GameView::MudAct(bool isAe, s32 motion)
{
    if (isAe)
    {
        switch (static_cast<eMudMotions>(motion))
        {
            case eMudMotions::M_Speak_3_472FA0:
            case eMudMotions::M_Speak_4_472FA0:
            case eMudMotions::M_Speak_5_472FA0:
            case eMudMotions::M_Speak_6_472FA0:
                return MudDoing::eSpeaking;
            case eMudMotions::Motion_52_ToDuck:
            case eMudMotions::Motion_53_Duck:
            case eMudMotions::Motion_54_DuckToCrouch:
            case eMudMotions::Motion_55_DuckKnockback:
                return MudDoing::eDucking;
            case eMudMotions::Motion_14_CrouchScrub:
            case eMudMotions::Motion_15_CrouchIdle:
            case eMudMotions::Motion_16_CrouchTurn:
            case eMudMotions::Motion_17_StandToCrouch:
                return MudDoing::eCrouched;
            case eMudMotions::Motion_45_KnockForward:
            case eMudMotions::Motion_46_Knockback:
            case eMudMotions::Motion_47_KnockbackGetUp:
                return MudDoing::eBeaten;
            default:
                return MudDoing::eOther;
        }
    }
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

AbeState GameView::ReadAbe(BaseMap& map)
{
    AbeState s;
    const bool isAe = GetGameType() == GameType::eAe;
    BaseAliveGameObject* pAbe = isAe ? static_cast<BaseAliveGameObject*>(gAbe) : static_cast<BaseAliveGameObject*>(AO::gAbe);
    s.mFrame = sGnFrame;
    s.mLevel = static_cast<s32>(map.mCurrentLevel);
    s.mPath = map.mCurrentPath;
    s.mCamera = map.mCurrentCamera;
    if (!pAbe)
    {
        return s;
    }

    s.mValid = true;
    s.mXFp = pAbe->mXPos.fpValue;
    s.mYFp = pAbe->mYPos.fpValue;
    s.mX = FP_GetExponent(pAbe->mXPos);
    s.mY = FP_GetExponent(pAbe->mYPos);
    s.mVelXFp = pAbe->mVelX.fpValue;
    s.mVelYFp = pAbe->mVelY.fpValue;
    s.mFacingLeft = pAbe->GetAnimation().GetFlipX();
    s.mHalfScale = pAbe->GetSpriteScale() != FP_FromInteger(1);
    s.mTop = pAbe->VGetBoundingRect().y;
    s.mBoxX1 = pAbe->VGetBoundingRect().x;
    s.mBoxX2 = pAbe->VGetBoundingRect().w;
    s.mBoxBottom = pAbe->VGetBoundingRect().h;
    s.mMotion = pAbe->VGetMotion(eMotionType::eCurrentMotion);
    s.mAnimFrame = static_cast<s16>(pAbe->GetAnimation().GetCurrentFrame());
    s.mMove = ClassifyMotion(isAe, s.mMotion);
    s.mChanting = ChantMotion(isAe, s.mMotion);
    s.mThrough = ThroughOf(isAe, s.mMotion);
    s.mHealthFp = pAbe->mHealth.fpValue;
    if (!(pAbe->mHealth > FP_FromInteger(0)))
    {
        s.mMove = Move::eDead;
    }
    s.mOnGround = pAbe->BaseAliveGameObjectCollisionLine != nullptr;
    // (on Elum, it is what moves: his place is put to its own as it goes, Elum::VUpdate)
    if (!isAe && AO::gElum && sControlledCharacter == AO::gElum)
    {
        s.mRiding = true;
        s.mVelXFp = AO::gElum->mVelX.fpValue;
        s.mVelYFp = AO::gElum->mVelY.fpValue;
        s.mOnGround = AO::gElum->BaseAliveGameObjectCollisionLine != nullptr;
        // (and what is in the way of things is the two of them: Elum's box with his)
        const PSX_RECT elum = AO::gElum->VGetBoundingRect();
        s.mTop = std::min<s32>(s.mTop, elum.y);
        s.mBoxX1 = std::min<s32>(s.mBoxX1, elum.x);
        s.mBoxX2 = std::max<s32>(s.mBoxX2, elum.w);
        s.mBoxBottom = std::max<s32>(s.mBoxBottom, elum.h);
    }
    s.mTransition = gNumCamSwappers != 0 || map.mCamState != BaseMap::CamChangeStates::eInactive_0 || map.GetActiveModal() != nullptr
                 || pAbe->mCurrentLevel != map.mCurrentLevel || pAbe->mCurrentPath != map.mCurrentPath;
    return s;
}

// Whether the track a flying mine is put on goes on to another screen than the one it starts on (BombCycle::Tracks)
bool TrackLeavesScreen(const NavInput& in, const NavFeature& mine)
{
    NavInput one;
    one.mLines = in.mLines;
    one.mFeatures.push_back(mine);
    one.mFeatures.back().mKind = FeatureKind::eFlyingMine;
    const std::vector<BombCycle::Track> tracks = BombCycle::Tracks(one);
    if (tracks.empty() || in.mCamW <= 0 || in.mCamH <= 0)
    {
        return false;
    }
    const BombCycle::Track& track = tracks[0];
    for (std::size_t i = 1; i < track.mXs.size(); i++)
    {
        if (track.mXs[i] / in.mCamW != track.mXs[0] / in.mCamW || track.mYs[i] / in.mCamH != track.mYs[0] / in.mCamH)
        {
            return true;
        }
    }
    return false;
}

s32 OpOf(relive::reliveSwitchOp op)
{
    switch (op)
    {
        case relive::reliveSwitchOp::eSetTrue: return 0;
        case relive::reliveSwitchOp::eSetFalse: return 1;
        default: return 2;
    }
}

s32 DirOf(s32 grabDirection)
{
    // eFacingLeft, eFacingRight, eFacingAnyDirection in both Path_Hoist and Path_Edge
    return grabDirection;
}

// A UXB whose object is not about: off, by what its TLV keeps of it (UXB.cpp: its state is kept there as "not as it
// starts")
bool UxbOff(const relive::Path_TLV& tlv)
{
    const auto& t = static_cast<const relive::Path_UXB&>(tlv);
    return (t.mStartState == relive::Path_UXB::StartState::eOn) == (tlv.mTlvSpecificMeaning != 0);
}

bool GameView::ReadPath(BaseMap& map, s32 pathId, NavInput& input, World& world)
{
    BinaryPath* pPath = map.GetPathResourceBlockPtr(static_cast<u32>(pathId));
    if (!pPath)
    {
        return false;
    }
    input = BuildNavInput(*pPath, static_cast<s32>(map.mCurrentLevel), pathId);
    BuildEntities(*pPath, world);
    MarkFliers(input, world);
    for (std::size_t i = 0; i < world.mEntities.size(); i++)
    {
        const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[i]);
        world.mEntities[i].mGone = pTlv->mTlvFlags.Get(relive::eBit2_Destroyed) && !pTlv->mTlvFlags.Get(relive::eBit1_Created);
        world.mEntities[i].mGone = world.mEntities[i].mGone || (world.mEntities[i].mKind == EntityKind::eUxb && UxbOff(*pTlv));
    }
    MarkFlierTargets(input, world);
    MarkRingSligs(input, world);
    MarkGrenadeTargets(input, world);
    MarkZoneSlogs(input, world);
    MarkPlateWebs(input, world);
    MarkSleeperMines(input, world);
    MarkSlogMines(input, world);
    MarkAoTunnelSligs(input, world);
    MarkAoSligPairs(input, world);
    MarkAoKennels(input, world);
    MarkSentries(input, world);
    MarkDrilledSlogs(input, world);
    MarkLockers(input, world);
    MarkSpawnTraps(input, world);
    MarkChaseSpawnEntries(input, world);
    MarkSlogPens(&input, world, GetGameType() == GameType::eAe && map.mThrowable == PathThrowable::eBone);
    MarkParamiteCorners(&input, world);
    MarkBeeHoles(input, world, map.mCurrentLevel == EReliveLevelIds::eForestTemple && pathId == 2);
    MarkBallTriggers(input, world);
    return true;
}

void GameView::ReadWorld(BaseMap& map, World& world)
{
    BinaryPath* pPath = map.GetPathResourceBlockPtr(static_cast<u32>(map.mCurrentPath));
    if (!pPath)
    {
        return;
    }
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

    const bool isAe = GetGameType() == GameType::eAe;
    for (s32 i = 0; i < 256; i++)
    {
        world.mSwitches[i] = gSwitchStates.mData[i];
    }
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
    world.mRescued = isAe ? gRescuedMudokons : AO::gRescuedMudokons;
    world.mGasClock = isAe && gDeathGasTimer != 0;
    world.mKilled = isAe ? gKilledMudokons : AO::gKilledMudokons;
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

    world.mLifts.clear();
    for (s32 i = 0; i < PlatformBase::Platforms().Size(); i++)
    {
        BaseGameObject* pObj = PlatformBase::Platforms().ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eLiftPoint)
        {
            const PathLine* pLine = static_cast<PlatformBase*>(pObj)->GetPlatformLine();
            if (pLine)
            {
                world.mLifts.push_back({pLine->mRect.x, pLine->mRect.w, pLine->mRect.y});
                bool had = false;
                for (LiftAt& seen : world.mLiftsSeen)
                {
                    if (seen.mX1 == pLine->mRect.x)
                    {
                        seen = world.mLifts.back();
                        had = true;
                    }
                }
                if (!had)
                {
                    world.mLiftsSeen.push_back(world.mLifts.back());
                }
            }
        }
    }
    // (AO: and a lift not about now where the map's TLVs say it stands: it is put there again when its screen is loaded. Its
    // memory, mLiftsSeen, is begun again with each path. The Rupture Farms return's path 4: back from path 8, the lift of 43
    // ridden down to 675 on the way in was taken to be at its start, 317, and the way up by it to want it brought down
    // first, which nothing does (only riding moves it): no way out.)
    for (const void* p : world.mLiftTlvs)
    {
        const auto* pLift = static_cast<const relive::Path_LiftPoint*>(p);
        if (!(pLift->mTlvSpecificMeaning & 2) || pLift->mLiftPointStopType == relive::Path_LiftPoint::LiftPointStopType::eStartPointOnly)
        {
            continue;
        }
        const LiftAt at{pLift->mTopLeftX, pLift->mBottomRightX, pLift->mTopLeftY};
        bool about = false;
        for (const LiftAt& lift : world.mLifts)
        {
            about = about || std::abs(lift.mX1 + lift.mX2 - at.mX1 - at.mX2) <= 24;
        }
        if (about)
        {
            continue;
        }
        bool had = false;
        for (LiftAt& seen : world.mLiftsSeen)
        {
            if (std::abs(seen.mX1 + seen.mX2 - at.mX1 - at.mX2) <= 24)
            {
                seen = at;
                had = true;
            }
        }
        if (!had)
        {
            world.mLiftsSeen.push_back(at);
        }
    }

    world.mSligs.clear();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        // (one there dead, its body not gone yet: the one of the map it is is gone for good, not one yet to be seen where
        // the map starts it. The Scrabanian Temple's path 3: crushed by the rock of 3014, it was taken for one at 1489
        // facing where the way down lands, and he waited at the lever for it until the Slig in the background shot him.)
        if (pObj && pObj->Type() == ReliveTypes::eSlig && (pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0)))
        {
            // (AO: its own TLV's, as for a live one below: field_134_tlvInfo is the bound marker's for one a SligBoundLeft/Right
            // made. RuptureFarms' path 16: Slig#9009, of bound 14, blown up by the grenade, was not taken for gone, and the grenade
            // "did not get" it: the throw failed, and the plan was thought out again without it)
            const AO::Slig* pDeadAo = isAe ? nullptr : static_cast<const AO::Slig*>(pObj);
            const Guid& deadId = isAe ? pObj->mBaseGameObjectTlvInfo : pDeadAo->field_174_tlv ? pDeadAo->field_174_tlv->mId : pDeadAo->field_134_tlvInfo;
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eSlig && deadId == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
                {
                    world.mEntities[k].mGone = true;
                }
            }
        }
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSlig && pObj->mHealth > FP_FromInteger(0))
        {
            SligAt slig;
            slig.mX = FP_GetExponent(pObj->mXPos);
            slig.mY = FP_GetExponent(pObj->mYPos);
            slig.mFacingLeft = pObj->GetAnimation().GetFlipX();
            slig.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            slig.mPossessed = pObj->GetPossessed();
            const s16 motion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            // Motion_32_Sleeping in AE, Motion_33_Sleeping in AO
            slig.mAsleep = motion == (isAe ? 32 : 33);
            slig.mMotion = motion;
            slig.mShooting = motion == 6 || motion == (isAe ? 42 : 43);
            bool disappears = false;
            if (isAe)
            {
                s32 wakeCells = 0;
                static_cast<::Slig*>(pObj)->Beat(slig.mBeatMin, slig.mBeatMax, wakeCells, slig.mSightDelay);
                slig.mBeatPause = static_cast<::Slig*>(pObj)->BeatPause();
                static_cast<::Slig*>(pObj)->BeatPauses(slig.mPauseLeft, slig.mPauseRight);
                static_cast<::Slig*>(pObj)->BeatPausesMax(slig.mPauseLeftMax, slig.mPauseRightMax);
                slig.mPanics = static_cast<::Slig*>(pObj)->PanicsAtAChant();
                // (Motion_6_Shoot; or Motion_7_Falling and Motion_40_LandingSoft under a spawner whose Slig starts
                // out after him: one a lever calls to be taken over drops in the same way and does not shoot)
                slig.mShootsNow = motion == 6;
                for (const Entity& spawner : world.mEntities)
                {
                    slig.mShootsNow = slig.mShootsNow || ((motion == 7 || motion == 40) && spawner.mKind == EntityKind::eSlig && spawner.mSwitch > 1 && spawner.mInputs[0] == 1 && std::abs(spawner.CentreX() - slig.mX) <= 40);
                }
                slig.mWake = wakeCells * (slig.mHalf ? 13 : 25);
                slig.mZShoot = slig.mHalf && static_cast<::Slig*>(pObj)->CanZShoot();
                slig.mZLooks = slig.mZShoot && static_cast<::Slig*>(pObj)->LooksToZShoot();
                slig.mPauseLeftNow = static_cast<::Slig*>(pObj)->PauseFramesLeft();
                slig.mIdleLeftNow = static_cast<::Slig*>(pObj)->IdleFramesLeft();
                slig.mWaitsForNoise = static_cast<::Slig*>(pObj)->WaitsForANoise();
                static_cast<::Slig*>(pObj)->ZShootTiming(slig.mZShootDelay, slig.mZShots);
            }
            else
            {
                static_cast<AO::Slig*>(pObj)->Beat(slig.mBeatMin, slig.mBeatMax, slig.mBeatPause, slig.mSightDelay);
                static_cast<AO::Slig*>(pObj)->BeatPauses(slig.mPauseLeft, slig.mPauseRight);
                static_cast<AO::Slig*>(pObj)->BeatPausesMax(slig.mPauseLeftMax, slig.mPauseRightMax);
                slig.mWake = static_cast<AO::Slig*>(pObj)->WakeCells() * (slig.mHalf ? 13 : 25);
                slig.mListening = static_cast<AO::Slig*>(pObj)->Listening();
                slig.mStandLeftNow = static_cast<AO::Slig*>(pObj)->StandFramesLeft();
                slig.mBrainCode = static_cast<AO::Slig*>(pObj)->BrainCode();
                slig.mBrainSub = static_cast<AO::Slig*>(pObj)->BrainSub();
                slig.mShootsPossessed = static_cast<AO::Slig*>(pObj)->ShootsPossessedSligs();
                slig.mBeatsMud = static_cast<AO::Slig*>(pObj)->BeatsMudokons();
                // (one in the background that shoots into the foreground: Scrabania's path 6, the one whose beat ends by
                // the lever of 16, in front of the cover of 1304..1413)
                disappears = static_cast<AO::Slig*>(pObj)->DisappearsAtOnce();
                slig.mZShoot = slig.mHalf && !disappears && static_cast<AO::Slig*>(pObj)->CanZShoot();
                slig.mZLooks = slig.mZShoot && static_cast<AO::Slig*>(pObj)->LooksToZShoot();
                slig.mSelfCover = slig.mZShoot && static_cast<AO::Slig*>(pObj)->BehindCover();
                static_cast<AO::Slig*>(pObj)->ZShootTiming(slig.mZShootDelay, slig.mZShots);
            }
            world.mSligs.push_back(slig);
            // (the one of the map it is, and where it is now: one a trap door has let down is off its floor)
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                Entity& e = world.mEntities[k];
                // (AO's Slig keeps the TLV it came from in a field of its own; field_134_tlvInfo is the bound marker's for
                // one a SligBoundLeft/Right made again (Slig.cpp's save notes it): field_174_tlv is its own. The Rupture
                // Farms return's path 18, the Slig of 3562 made again by its bound at 2305: unknown at 2612, walked into.)
                const AO::Slig* pAoSlig = isAe ? nullptr : static_cast<const AO::Slig*>(pObj);
                const Guid& tlvId = isAe ? pObj->mBaseGameObjectTlvInfo : pAoSlig->field_174_tlv ? pAoSlig->field_174_tlv->mId : pAoSlig->field_134_tlvInfo;
                if (e.mKind == EntityKind::eSlig && !e.mLive && tlvId == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
                {
                    // (about, so not gone, whatever its TLV says: AO's SligSpawner deletes its TLV as it lets its Slig out.
                    // Rupture Farms' path 15: spawner #2002's Slig, out on its beat under the ledge of 2563,214, was taken for
                    // dead as he came onto its screen, "the grenade got Slig#2002" with none thrown, and it shot him.)
                    e.mGone = false;
                    e.mLive = true;
                    e.mLiveX = slig.mX;
                    e.mLiveY = slig.mY;
                    world.mSligs.back().mId = e.mId;
                    break;
                }
            }
            // (the game's ender: it looks at nothing and shoots nothing, and is gone in a few frames: no Sligs of the world to be waited for or stopped by)
            if (disappears)
            {
                world.mSligs.pop_back();
            }
        }
    }
    // (AO: and one whose TLV is left marked made with no Slig of it about: dead, its destructor having marked the TLV of the
    // Slig next to it. The Rupture Farms return's path 16: the Sligs of 2402..2426 and 2426..2450 share the corner 2426,292;
    // #2001's death marked #2000's TLV, its own stayed "made", and it was taken to stand where the map starts it, facing the
    // way down off 2538,213: "Sligs that never turn: #2001", and its take-over planned again and again, "never his".)
    if (!isAe)
    {
        std::vector<Guid> about;
        for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
        {
            BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
            const AO::Slig* pAoSlig = pObj && pObj->Type() == ReliveTypes::eSlig ? static_cast<const AO::Slig*>(pObj) : nullptr;
            if (pAoSlig)
            {
                about.push_back(pAoSlig->field_174_tlv ? pAoSlig->field_174_tlv->mId : pAoSlig->field_134_tlvInfo);
            }
        }
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[k]);
            Entity& e = world.mEntities[k];
            if (e.mKind == EntityKind::eSlig && !e.mLive && pTlv->mTlvType == ReliveTypes::eSlig &&
                AoSligTlvSpent(pTlv->mTlvFlags.Get(relive::eBit1_Created), pTlv->mTlvFlags.Get(relive::eBit2_Destroyed),
                               std::find(about.begin(), about.end(), pTlv->mId) != about.end()))
            {
                e.mGone = true;
            }
        }
    }

    world.mBrew = isAe && gAbe && gAbe->HasEvilFart();
    world.mFart = {};
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eEvilFart)
        {
            const EvilFart* pFart = static_cast<const EvilFart*>(pObj);
            world.mFart.mLive = true;
            world.mFart.mX100 = static_cast<s32>(static_cast<s64>(pObj->mXPos.fpValue) * 100 / 65536);
            world.mFart.mY100 = static_cast<s32>(static_cast<s64>(pObj->mYPos.fpValue) * 100 / 65536);
            world.mFart.mVelX100 = static_cast<s32>(static_cast<s64>(pObj->mVelX.fpValue) * 100 / 65536);
            world.mFart.mVelY100 = static_cast<s32>(static_cast<s64>(pObj->mVelY.fpValue) * 100 / 65536);
            world.mFart.mFlown = sControlledCharacter == pObj;
            world.mFart.mExploded = pFart->Exploded();
            world.mFart.mFramesLeft = pFart->FramesLeft();
            world.mFart.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        }
    }
    world.mInvisCharge = isAe && gAbe && gAbe->mHaveInvisibility != 0;
    // (AO's too: given in Monsaic Lines once both temples are done, Abe.cpp's mGiveShrykullFromBigFace. "Chant to unleash
    // your awesome new powers ... blue death obliterates everything on the screen.")
    world.mShrykull = isAe ? (gAbe && gAbe->mRingPulseTimer != 0 && gAbe->mHaveShrykull != 0) : (AO::gAbe && AO::gAbe->mRingPulseTimer != 0 && AO::gAbe->mHaveShrykull != 0);
    world.mHealing = isAe && gAbe && gAbe->mHaveHealing;
    world.mInvisible = isAe && gAbe && gAbe->GetInvisible();
    {
        const s32 timer = world.mInvisible ? gAbe->InvisibilityTimer() - static_cast<s32>(sGnFrame) : 0;
        if (!world.mInvisible || timer > 0)
        {
            world.mInvisFadeAt = 0;
            world.mInvisLeft = world.mInvisible ? timer + 140 : 0;
        }
        else
        {
            if (world.mInvisFadeAt == 0)
            {
                world.mInvisFadeAt = sGnFrame;
            }
            world.mInvisLeft = std::max(0, 140 - static_cast<s32>(sGnFrame - world.mInvisFadeAt));
        }
    }
    world.mInvisEver = world.mInvisEver || world.mInvisCharge || world.mInvisible;
    world.mScrabs.clear();
    world.mBats.clear();
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eBat)
        {
            const AO::Bat* bat = static_cast<const AO::Bat*>(pObj);
            world.mBats.push_back({FP_GetExponent(bat->mXPos), FP_GetExponent(bat->mYPos), static_cast<s32>(bat->mBatState)});
        }
    }
    // (and the round each flies, World::BatLap: from what it did a round ago, where it will be)
    if (world.mBatLaps.size() != world.mBats.size())
    {
        world.mBatLaps.assign(world.mBats.size(), World::BatLap());
    }
    for (std::size_t i = 0; i < world.mBats.size(); i++)
    {
        World::BatLap& lap = world.mBatLaps[i];
        const std::array<s32, 3>& bat = world.mBats[i];
        const s32 now = static_cast<s32>(sGnFrame);
        // (a rewind: what came after it never happened)
        while (!lap.mSeen.empty() && lap.mSeen.back()[2] >= now)
        {
            lap.mSeen.pop_back();
        }
        // (off its track, or a jump: another bat, another path, or a gap in what was seen. Started over.)
        if (bat[2] != 3 || (!lap.mSeen.empty() && (std::abs(lap.mSeen.back()[0] - bat[0]) > 30 || std::abs(lap.mSeen.back()[1] - bat[1]) > 30 || now - lap.mSeen.back()[2] > 2)))
        {
            lap.mSeen.clear();
            lap.mPeriod = 0;
        }
        if (bat[2] != 3)
        {
            continue;
        }
        lap.mSeen.push_back({bat[0], bat[1], now});
        if (lap.mSeen.size() > 900)
        {
            lap.mSeen.erase(lap.mSeen.begin(), lap.mSeen.begin() + 300);
        }
        // (the round: the one that the last 30 frames repeat at best, to within 5. A round is not a whole number of frames:
        // a round on, a bat is up to a frame's flight (3 or 4) off where it was.)
        const s32 n = static_cast<s32>(lap.mSeen.size());
        if (lap.mPeriod == 0 && n >= 120)
        {
            s32 best = 0;
            s32 bestOff = 6;
            for (s32 period = 60; period + 30 <= n - 1; period++)
            {
                s32 off = 0;
                for (s32 k = 0; k < 30 && off < bestOff; k++)
                {
                    const std::array<s32, 3>& a = lap.mSeen[static_cast<std::size_t>(n - 1 - k)];
                    const std::array<s32, 3>& b = lap.mSeen[static_cast<std::size_t>(n - 1 - k - period)];
                    off = a[2] - b[2] != period ? 99 : std::max(off, std::max(std::abs(a[0] - b[0]), std::abs(a[1] - b[1])));
                }
                if (off < bestOff)
                {
                    best = period;
                    bestOff = off;
                }
            }
            lap.mPeriod = best;
            // (and kept for the path, unless one kept already has where it is now)
            bool known = false;
            for (const std::vector<std::array<s32, 2>>& track : world.mBatTracks)
            {
                for (const std::array<s32, 2>& p : track)
                {
                    known = known || (std::abs(p[0] - bat[0]) <= 2 && std::abs(p[1] - bat[1]) <= 2);
                }
            }
            if (best > 0 && !known)
            {
                std::vector<std::array<s32, 2>> track;
                for (s32 k = n - best; k < n; k++)
                {
                    track.push_back({lap.mSeen[static_cast<std::size_t>(k)][0], lap.mSeen[static_cast<std::size_t>(k)][1]});
                }
                world.mBatTracks.push_back(track);
            }
        }
        // (its round not known yet: on one known from before, by where it has been the last three frames)
        lap.mTrack = -1;
        if (lap.mPeriod == 0 && n >= 3)
        {
            for (std::size_t t = 0; t < world.mBatTracks.size() && lap.mTrack < 0; t++)
            {
                const std::vector<std::array<s32, 2>>& track = world.mBatTracks[t];
                const s32 size = static_cast<s32>(track.size());
                for (s32 j = 0; j < size && lap.mTrack < 0; j++)
                {
                    bool same = true;
                    for (s32 k = 0; k < 3 && same; k++)
                    {
                        const std::array<s32, 2>& p = track[static_cast<std::size_t>((j - k + size) % size)];
                        const std::array<s32, 3>& s = lap.mSeen[static_cast<std::size_t>(n - 1 - k)];
                        same = std::abs(p[0] - s[0]) <= 4 && std::abs(p[1] - s[1]) <= 4;
                    }
                    if (same)
                    {
                        lap.mTrack = static_cast<s32>(t);
                        lap.mTrackAt = j;
                    }
                }
            }
        }
    }
    world.mZBalls.clear();
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eZBall)
        {
            AO::ZBall* ball = static_cast<AO::ZBall*>(pObj);
            World::ZBallAt at;
            at.mX = FP_GetExponent(ball->mXPos);
            at.mY = FP_GetExponent(ball->mYPos);
            at.mFrame = ball->GetAnimation().GetCurrentFrame();
            at.mCounter = static_cast<s32>(ball->GetAnimation().GetFrameChangeCounter());
            at.mDelay = static_cast<s32>(ball->GetAnimation().GetFrameDelay());
            at.mFrames = static_cast<s32>(ball->GetAnimation().mAnimRes.mJsonPtr->mFrames.size());
            at.mHalf = ball->GetSpriteScale() != FP_FromInteger(1);
            world.mZBalls.push_back(at);
        }
    }
    world.mParamites.clear();
    const std::vector<SlurgAt> slurgsBefore = world.mSlurgs;
    world.mSlurgs.clear();
    world.mFleechesAwake.clear();
    world.mFleechesAsleep.clear();
    world.mLocksIntact.clear();
    world.mGlukkons.clear();
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eGlukkon && pObj->mHealth > FP_FromInteger(0))
        {
            GlukkonAt glukkon;
            glukkon.mX = FP_GetExponent(pObj->mXPos);
            glukkon.mY = FP_GetExponent(pObj->mYPos);
            glukkon.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            glukkon.mFacingLeft = pObj->GetAnimation().GetFlipX();
            glukkon.mPossessed = pObj == sControlledCharacter;
            glukkon.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            glukkon.mSpawnSwitch = static_cast<const ::Glukkon*>(pObj)->SpawnSwitchId();
            glukkon.mOut = pObj->GetCanBePossessed();
            world.mGlukkons.push_back(glukkon);
        }
    }
    // A Brew machine with none left is as good as gone (Terminal 5's has two)
    for (s32 i = 0; isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eBrewMachine)
        {
            const s32 left = static_cast<BrewMachine*>(pObj)->GetRemainingBrewCount();
            const s32 x = FP_GetExponent(static_cast<BrewMachine*>(pObj)->mXPos);
            const s32 y = FP_GetExponent(static_cast<BrewMachine*>(pObj)->mYPos);
            for (Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eBrew && std::abs(e.CentreX() - x) <= 60 && std::abs(e.mY2 - y) <= 80)
                {
                    e.mState = left;
                    e.mGone = e.mGone || left <= 0;
                }
            }
        }
    }
    world.mCrawlers.clear();
    world.mCrawlerMine = false;
    // (AO: the claw's box, as it swings, about where the map has it: what is thrown comes back off it as off AE's orb)
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSecurityClaw)
        {
            const AO::SecurityClaw* pClaw = static_cast<const AO::SecurityClaw*>(pObj);
            const PSX_RECT rect = pObj->VGetBoundingRect();
            const s32 scale = pObj->GetSpriteScale() != FP_FromInteger(1) ? 2 : 1;
            const s32 about[4] = {(rect.x - FP_GetExponent(pClaw->mClawX)) * scale, (rect.y - FP_GetExponent(pClaw->mClawY)) * scale, (rect.w - FP_GetExponent(pClaw->mClawX)) * scale, (rect.h - FP_GetExponent(pClaw->mClawY)) * scale};
            if (about[0] < world.mClawBox[0] || about[1] < world.mClawBox[1] || about[2] > world.mClawBox[2] || about[3] > world.mClawBox[3])
            {
                world.mClawBox[0] = std::min(world.mClawBox[0], about[0]);
                world.mClawBox[1] = std::min(world.mClawBox[1], about[1]);
                world.mClawBox[2] = std::max(world.mClawBox[2], about[2]);
                world.mClawBox[3] = std::max(world.mClawBox[3], about[3]);
                LOG_INFO("bot: a security claw's box is %d,%d to %d,%d about it", world.mClawBox[0], world.mClawBox[1], world.mClawBox[2], world.mClawBox[3]);
            }
        }
    }
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSecurityOrb && !world.mOrbBoxKnown)
        {
            const PSX_RECT rect = pObj->VGetBoundingRect();
            const s32 scale = pObj->GetSpriteScale() != FP_FromInteger(1) ? 2 : 1;
            world.mOrbBox[0] = (rect.x - FP_GetExponent(pObj->mXPos)) * scale;
            world.mOrbBox[1] = (rect.y - FP_GetExponent(pObj->mYPos)) * scale;
            world.mOrbBox[2] = (rect.w - FP_GetExponent(pObj->mXPos)) * scale;
            world.mOrbBox[3] = (rect.h - FP_GetExponent(pObj->mYPos)) * scale;
            world.mOrbBoxKnown = true;
            LOG_INFO("bot: a security orb's box is %d,%d to %d,%d about it", world.mOrbBox[0], world.mOrbBox[1], world.mOrbBox[2], world.mOrbBox[3]);
        }
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eCrawlingSlig && pObj->mHealth > FP_FromInteger(0))
        {
            if (pObj == sControlledCharacter)
            {
                world.mCrawlerMine = true;
                world.mCrawlerX = FP_GetExponent(pObj->mXPos);
                world.mCrawlerY = FP_GetExponent(pObj->mYPos);
                world.mCrawlerLeft = pObj->GetAnimation().GetFlipX();
                continue;
            }
            RockAt crawler;
            crawler.mX = FP_GetExponent(pObj->mXPos);
            crawler.mY = FP_GetExponent(pObj->mYPos);
            crawler.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            crawler.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            world.mCrawlers.push_back(crawler);
        }
    }
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSlapLock && static_cast<const SlapLock*>(pObj)->Intact())
        {
            // (which of the path's it is: by where it stands, in the middle of its TLV on its lower edge)
            for (const Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eSlapLock && std::abs(e.CentreX() - FP_GetExponent(pObj->mXPos)) <= 2 && std::abs(e.mY2 - FP_GetExponent(pObj->mYPos)) <= 2)
                {
                    world.mLocksIntact.insert(e.mId);
                }
            }
            continue;
        }
        // Which of the path's Scrabs it is: by its TLV, since one that is chased off its floor is no longer where
        // the map put it
        u32 scrabId = 0;
        if (pObj && pObj->Type() == ReliveTypes::eScrab)
        {
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eScrab && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pObj->mBaseGameObjectTlvInfo)
                {
                    scrabId = world.mEntities[k].mId;
                }
            }
            // (one that lost a fight lies there a while before its TLV says it is gone)
            if (scrabId != 0 && pObj->mHealth <= FP_FromInteger(0))
            {
                world.mScrabsKilled.insert(scrabId);
            }
        }
        if (!pObj || pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0))
        {
            continue;
        }
        RockAt at;
        at.mX = FP_GetExponent(pObj->mXPos);
        at.mY = FP_GetExponent(pObj->mYPos);
        at.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        if (pObj->Type() == ReliveTypes::eScrab)
        {
            ScrabAt scrab;
            scrab.mId = scrabId;
            scrab.mX = at.mX;
            scrab.mY = at.mY;
            scrab.mHalf = at.mHalf;
            scrab.mPossessed = pObj->GetPossessed();
            scrab.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            scrab.mFacesLeft = pObj->GetAnimation().GetFlipX();
            world.mScrabs.push_back(scrab);
        }
        else if (pObj->Type() == ReliveTypes::eParamite)
        {
            const ::Paramite* game = static_cast<const ::Paramite*>(pObj);
            ParamiteAt paramite;
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eParamite && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pObj->mBaseGameObjectTlvInfo)
                {
                    paramite.mId = world.mEntities[k].mId;
                }
            }
            paramite.mX = at.mX;
            paramite.mY = at.mY;
            paramite.mHalf = at.mHalf;
            paramite.mPossessed = pObj->GetPossessed();
            paramite.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            paramite.mFacesLeft = pObj->GetAnimation().GetFlipX();
            paramite.mBrain = game->BrainIndex();
            paramite.mSub = game->BrainSubState();
            world.mParamites.push_back(paramite);
        }
        else if (pObj->Type() == ReliveTypes::eSlurg)
        {
            SlurgAt slurg;
            slurg.mX = at.mX;
            slurg.mY = at.mY;
            slurg.mHalf = at.mHalf;
            const PSX_RECT box = pObj->VGetBoundingRect();
            slurg.mX1 = box.x;
            slurg.mX2 = box.w;
            // Which way it goes: from where it was the frame before (it moves a pixel every other frame)
            for (const SlurgAt& was : slurgsBefore)
            {
                if (was.mHalf == slurg.mHalf && was.mY == slurg.mY && std::abs(was.mX - slurg.mX) <= 2)
                {
                    slurg.mDir = slurg.mX > was.mX ? 1 : (slurg.mX < was.mX ? -1 : was.mDir);
                    break;
                }
            }
            world.mSlurgs.push_back(slurg);
        }
        else if (pObj->Type() == ReliveTypes::eFleech)
        {
            // (Fleech.hpp: motion 0 is asleep on the floor, 17 asleep hanging by its tongue)
            const s16 motion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            if (motion != 0 && motion != 17)
            {
                // (11 raises its head to the hoist, 12 climbs)
                at.mClimbing = motion == 11 || motion == 12;
                at.mChasing = isAe && static_cast<::Fleech*>(pObj)->IsChasingAbe();
                world.mFleechesAwake.push_back(at);
            }
            else
            {
                world.mFleechesAsleep.push_back(at);
            }
        }
    }
    // AO's Scrabs: where they are and which of the path's, as AE's above. mMotion is in AE's numbers for what is
    // asked of it (0 stands, 26 howls; AO's are 1 and 20), anything else 100 on from AO's own.
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->Type() != ReliveTypes::eScrab)
        {
            continue;
        }
        ScrabAt scrab;
        // (AO's Scrab keeps the TLV it came from in a field of its own)
        const Guid& tlvId = static_cast<const AO::Scrab*>(pObj)->field_134_tlvInfo;
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eScrab && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == tlvId)
            {
                scrab.mId = world.mEntities[k].mId;
            }
        }
        if (scrab.mId != 0 && pObj->mHealth <= FP_FromInteger(0))
        {
            world.mScrabsKilled.insert(scrab.mId);
        }
        if (pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0))
        {
            continue;
        }
        scrab.mX = FP_GetExponent(pObj->mXPos);
        scrab.mY = FP_GetExponent(pObj->mYPos);
        scrab.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        scrab.mPossessed = pObj->GetPossessed();
        const s32 motion = pObj->VGetMotion(eMotionType::eCurrentMotion);
        scrab.mMotion = motion == static_cast<s32>(AO::eScrabMotions::Motion_1_Stand) ? 0 : motion == static_cast<s32>(AO::eScrabMotions::Motion_20_HowlBegin) ? 26 : 100 + motion;
        scrab.mFacesLeft = pObj->GetAnimation().GetFlipX();
        scrab.mFighting = static_cast<const AO::Scrab*>(pObj)->Fighting();
        scrab.mChasing = static_cast<const AO::Scrab*>(pObj)->Chasing();
        world.mScrabs.push_back(scrab);
    }

    // AO's Paramites, as AE's above. AO's brains are put in AE's numbers (AO's 0 patrol, 1 up its web, 2 stung by
    // bees, 3 dead, 4 after him, 5 after meat): 0, 3, 1, 1, 2, 5. Its sub states and motions are AO's own.
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        // (one dead is gone, while it still lies there dying: its TLV is only marked when the object goes, a while after,
        // and till then it was taken for where the map puts it, at its floor's corner (World::ParamiteCornerSwitch).
        // paramonia_temple path 5: the Paramite of 465 crushed at 2477 by the rock of foot switch 8, and the plan was for
        // leading it off again.)
        if (pObj && pObj->Type() == ReliveTypes::eParamite && !pObj->GetDead() && pObj->mHealth <= FP_FromInteger(0))
        {
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eParamite && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == static_cast<const AO::Paramite*>(pObj)->field_12C_tlvInfo)
                {
                    world.mEntities[k].mGone = true;
                }
            }
        }
        if (!pObj || pObj->Type() != ReliveTypes::eParamite || pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0))
        {
            continue;
        }
        const AO::Paramite* game = static_cast<const AO::Paramite*>(pObj);
        ParamiteAt paramite;
        // (AO's Paramite keeps the TLV it came from in a field of its own)
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eParamite && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == game->field_12C_tlvInfo)
            {
                paramite.mId = world.mEntities[k].mId;
            }
        }
        paramite.mX = FP_GetExponent(pObj->mXPos);
        paramite.mY = FP_GetExponent(pObj->mYPos);
        paramite.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        paramite.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
        paramite.mFacesLeft = pObj->GetAnimation().GetFlipX();
        paramite.mBrain = game->mBrainState == &AO::Paramite::Brain_1_SurpriseWeb ? 3 : game->mBrainState == &AO::Paramite::Brain_2_Struggling || game->mBrainState == &AO::Paramite::Brain_3_Death ? 1 : game->mBrainState == &AO::Paramite::Brain_4_ChasingAbe ? 2 : game->mBrainState == &AO::Paramite::Brain_5_SpottedMeat ? 5 : 0;
        paramite.mSub = game->mBrainSubState;
        world.mParamites.push_back(paramite);
    }

    // Bird portals that are open: one can be gone into (both games' are an IBirdPortal)
    world.mPortalsOpen.clear();
    world.mPortalsIdle.clear();
    world.mAoPortalsIdle.clear();
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eBirdPortal)
        {
            IBirdPortal* pPortal = static_cast<IBirdPortal*>(pObj);
            // (and a Shrykull portal's, BirdPortal::IsScaredAway is the same for both: Bonewerkz' path 3, #12015 led to 1972,379
            // by the portal of 1980,380 for the chant, its doves flew off, and three hundred frames of chant opened nothing)
            if (isAe && pPortal->mState == PortalStates::IdlePortal_1 && (pPortal->mPortalType == relive::Path_BirdPortal::PortalType::eWorker || pPortal->mPortalType == relive::Path_BirdPortal::PortalType::eShrykull))
            {
                RockAt idle;
                idle.mX = FP_GetExponent(pPortal->mXPos);
                idle.mY = FP_GetExponent(pPortal->mHitY);
                // (its scale is the TLV's: IBirdPortal keeps its own out of reach)
                for (const Entity& e : world.mEntities)
                {
                    if (e.mKind == EntityKind::eBirdPortal && std::abs(e.CentreX() - idle.mX) <= 40 && std::abs(e.mY2 - idle.mY) <= 60)
                    {
                        idle.mHalf = e.mHalf;
                    }
                }
                world.mPortalsIdle.push_back(idle);
            }
            // (AO: every one there is that is not open, waiting or opening: one whose doves are scared away is dead and gone from
            // the list, BirdPortal::IdlePortal_1)
            if (!isAe && !pPortal->IsActivePortalState())
            {
                RockAt idle;
                idle.mX = FP_GetExponent(pPortal->mXPos);
                idle.mY = FP_GetExponent(pPortal->mHitY);
                world.mAoPortalsIdle.push_back(idle);
            }
            if (pPortal->IsActivePortalState())
            {
                RockAt at;
                at.mX = FP_GetExponent(pPortal->mXPos);
                at.mY = FP_GetExponent(pPortal->mYPos);
                world.mPortalsOpen.push_back(at);
            }
        }
    }

    world.mFlown = FlownAt();
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eFlyingSlig && pObj->mHealth > FP_FromInteger(0) && pObj->GetPossessed() && sControlledCharacter == pObj)
        {
            const auto* pFlier = static_cast<const FlyingSlig*>(pObj);
            world.mFlown.mLive = true;
            world.mFlown.mX100 = static_cast<s32>(static_cast<s64>(pFlier->field_294_nextXPos.fpValue) * 100 / 65536);
            world.mFlown.mY100 = static_cast<s32>(static_cast<s64>(pFlier->field_298_nextYPos.fpValue) * 100 / 65536);
            world.mFlown.mVelX100 = static_cast<s32>(static_cast<s64>(pObj->mVelX.fpValue) * 100 / 65536);
            world.mFlown.mVelY100 = static_cast<s32>(static_cast<s64>(pObj->mVelY.fpValue) * 100 / 65536);
            world.mFlown.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            world.mFlown.mFacingLeft = pObj->GetAnimation().GetFlipX();
            world.mFlown.mCanThrow = pFlier->GrenadeReady();
            world.mFlown.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            const PSX_RECT box = pObj->VGetBoundingRect();
            // (from the point the bot has for it, where it is going: it is drawn some 20 under that)
            const s32 px = world.mFlown.mX100 / 100;
            const s32 py = world.mFlown.mY100 / 100;
            world.mFlown.mBoxLeft = px - box.x;
            world.mFlown.mBoxRight = box.w - px;
            world.mFlown.mBoxOver = py - box.y;
            world.mFlown.mBoxUnder = box.h - py;
        }
    }

    world.mFliers.clear();
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eFlyingSlig && pObj->mHealth > FP_FromInteger(0) && !pObj->GetPossessed())
        {
            FlierAt flier;
            flier.mX = FP_GetExponent(pObj->mXPos);
            flier.mY = FP_GetExponent(pObj->mYPos);
            flier.mVelX = pObj->mVelX.fpValue / 256;
            flier.mVelY = pObj->mVelY.fpValue / 256;
            flier.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            flier.mFacingLeft = pObj->GetAnimation().GetFlipX();
            {
                auto* pFly = const_cast<FlyingSlig*>(static_cast<const FlyingSlig*>(pObj));
                flier.mBrain = static_cast<FlierBrain>(pFly->BrainKind());
                flier.mForward = pFly->GoesForward();
                flier.mTopSpeed = std::max<s32>(1, FP_GetExponent(pFly->field_2A8_max_x_speed));
                flier.mTimerLeft = std::max(0, pFly->TimerFrame() - static_cast<s32>(sGnFrame));
            }
            for (std::size_t k = 0; k < world.mEntities.size() && k < world.mTlvs.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eFlier && world.mTlvs[k] && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pObj->mBaseGameObjectTlvInfo)
                {
                    flier.mEntity = world.mEntities[k].mId;
                }
            }
            world.mFliers.push_back(flier);
        }
    }

    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eMineCar)
        {
            continue;
        }
        for (Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eMineCar)
            {
                e.mLive = true;
                e.mLiveX = FP_GetExponent(pObj->mXPos);
                e.mLiveY = FP_GetExponent(pObj->mYPos);
                e.mState = sControlledCharacter == pObj ? 1 : 0;
            }
        }
    }

    // (AE: where each Greeter is, which way it goes and whether it is after him: GoToTask::GreeterLanding)
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eGreeter)
        {
            continue;
        }
        for (std::size_t k = 0; k < world.mEntities.size() && k < world.mTlvs.size(); k++)
        {
            Entity& e = world.mEntities[k];
            const Greeter* greeter = static_cast<const Greeter*>(pObj);
            if (e.mKind == EntityKind::eGreeter && world.mTlvs[k] && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == greeter->TlvId())
            {
                e.mLive = true;
                e.mLiveX = FP_GetExponent(pObj->mXPos);
                e.mLiveY = FP_GetExponent(pObj->mYPos);
                // (it goes right with its picture flipped: Greeter::VUpdate's mVelX)
                e.mLiveFacingLeft = !pObj->GetAnimation().GetFlipX();
                e.mState = static_cast<s32>(greeter->mBrainState);
                e.mSpeakIn = std::max(0, greeter->SpeakTimer() - static_cast<s32>(sGnFrame));
            }
        }
    }

    world.mRocks = isAe ? (gAbe ? gAbe->mBaseThrowableCount : 0) : (AO::gAbe ? AO::gAbe->field_19C_throwable_count : 0);
    world.mAbeX = isAe ? (gAbe ? FP_GetExponent(gAbe->mXPos) : 0) : (AO::gAbe ? FP_GetExponent(AO::gAbe->mXPos) : 0);
    world.mAbeY = isAe ? (gAbe ? FP_GetExponent(gAbe->mYPos) : 0) : (AO::gAbe ? FP_GetExponent(AO::gAbe->mYPos) : 0);
    world.mRealRocks = map.mThrowable == PathThrowable::eRock;
    world.mThrowablesOut = !isAe && gThrowableArray ? std::max(0, gThrowableArray->mCount - world.mRocks) : 0;
    world.mAeThrowablesOut = isAe && gThrowableArray ? std::max(0, gThrowableArray->mCount - world.mRocks) : 0;
    // (from a frame none was out; a rewind back past it starts it again)
    if (world.mAeThrowablesOut == 0 || world.mAeOutSince < 0 || world.mAeOutSince > static_cast<s32>(sGnFrame))
    {
        world.mAeOutSince = static_cast<s32>(sGnFrame);
    }
    world.mAeOutFor = static_cast<s32>(sGnFrame) - world.mAeOutSince;
    world.mLooseRocks.clear();
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eRock && static_cast<const AO::Rock*>(pObj)->mState == AO::Rock::RockStates::eOnGround_3)
        {
            const AO::Rock* pRock = static_cast<const AO::Rock*>(pObj);
            RockAt rock;
            rock.mX = FP_GetExponent(pRock->mXPos);
            rock.mY = FP_GetExponent(pRock->mYPos);
            rock.mHalf = pRock->GetSpriteScale() != FP_FromInteger(1);
            world.mLooseRocks.push_back(rock);
        }
    }
    world.mRocksDown.clear();
    world.mRocksFlying.clear();
    world.mBones.clear();
    world.mFallers.clear();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eRockSpawner)
        {
            RockAt faller;
            faller.mX = FP_GetExponent(pObj->mXPos);
            faller.mY = FP_GetExponent(pObj->mYPos);
            faller.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            faller.mBoxX1 = pObj->VGetBoundingRect().x;
            faller.mBoxX2 = pObj->VGetBoundingRect().w;
            // (both games' FallingItem.cpp: it waits for its switch, then its interval, then falls, and starts over; AE's
            // switch 0 is none, AO's is read as any other)
            if (isAe)
            {
                FallerTiming(*static_cast<const ::FallingItem*>(pObj), false, faller);
            }
            else
            {
                FallerTiming(*static_cast<const AO::FallingItem*>(pObj), true, faller);
            }
            world.mFallers.push_back(faller);
        }
        if (pObj && !pObj->GetDead() && isAe && pObj->Type() == ReliveTypes::eBone && pObj->GetAnimation().GetRender())
        {
            RockAt bone;
            bone.mX = FP_GetExponent(pObj->mXPos);
            bone.mY = FP_GetExponent(pObj->mYPos);
            bone.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            bone.mShown = map.Is_Point_In_Current_Camera(pObj->mCurrentLevel, pObj->mCurrentPath, pObj->mXPos, pObj->mYPos, 0) != 0;
            world.mBones.push_back(bone);
        }
        if (pObj && !pObj->GetDead() && (pObj->Type() == ReliveTypes::eGrenade || pObj->Type() == ReliveTypes::eRock || pObj->Type() == ReliveTypes::eMeat || (isAe && pObj->Type() == ReliveTypes::eBone)))
        {
            RockAt rock;
            rock.mX = FP_GetExponent(pObj->mXPos);
            rock.mY = FP_GetExponent(pObj->mYPos);
            rock.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            // (one that has come to rest can be picked up)
            if (pObj->Type() == ReliveTypes::eGrenade && !world.mGrenadeBoxSeen && !pObj->GetInteractive() && pObj->GetAnimation().GetRender())
            {
                const PSX_RECT rect = pObj->VGetBoundingRect();
                world.mGrenadeBoxSeen = true;
                LOG_INFO("bot: a grenade's box is %d,%d to %d,%d about it", rect.x - rock.mX, rect.y - rock.mY, rect.w - rock.mX, rect.h - rock.mY);
            }
            if (pObj->GetInteractive())
            {
                world.mRocksDown.push_back(rock);
            }
            else if (pObj->GetAnimation().GetRender() && (pObj->mVelX != FP_FromInteger(0) || pObj->mVelY != FP_FromInteger(0)))
            {
                world.mRocksFlying.push_back(rock);
            }
        }
    }

    world.mUxbs.clear();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eUXB)
        {
            UxbAt uxb;
            uxb.mX = FP_GetExponent(pObj->mXPos);
            uxb.mY = FP_GetExponent(pObj->mYPos);
            uxb.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            uxb.mGreen = isAe ? static_cast<const ::UXB*>(pObj)->IsGreen() : static_cast<const AO::UXB*>(pObj)->IsGreen();
            uxb.mOff = isAe ? static_cast<const ::UXB*>(pObj)->IsOff() : static_cast<const AO::UXB*>(pObj)->IsOff();
            world.mUxbs.push_back(uxb);
            // (and the one of the map it is: as it is now, not as its TLV last had it)
            for (Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eUxb && e.mHalf == uxb.mHalf && uxb.mX >= e.mX1 - 6 && uxb.mX <= e.mX2 + 6 && uxb.mY >= e.mY1 - 10 && uxb.mY <= e.mY2 + 10)
                {
                    e.mGone = uxb.mOff;
                }
            }
        }
    }

    // Slig locks: what each that is about is doing
    for (Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSligLock)
        {
            e.mState = 0;
        }
    }
    for (s32 i = 0; isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        const ::SecurityDoor* pLock = pObj && !pObj->GetDead() ? dynamic_cast<const ::SecurityDoor*>(pObj) : nullptr;
        if (!pLock)
        {
            continue;
        }
        const s32 x = FP_GetExponent(pLock->mXPos);
        const s32 y = FP_GetExponent(pLock->mYPos);
        for (Entity& e : world.mEntities)
        {
            if (e.mKind != EntityKind::eSligLock || x < e.mX1 || x > e.mX2 || y < e.mY1 || y > e.mY2)
            {
                continue;
            }
            e.mLive = true;
            switch (pLock->State())
            {
                case SecurityDoorStates::eInactive_0: e.mState = 0; break;
                case SecurityDoorStates::eSayingHi_2:
                case SecurityDoorStates::eListeningForHi_3: e.mState = 1; break;
                case SecurityDoorStates::eWaitingToSayPassword_4:
                case SecurityDoorStates::ePreparingToSayPassword_5:
                case SecurityDoorStates::eSayingPassword_6:
                case SecurityDoorStates::ePausing_7: e.mState = 2; break;
                case SecurityDoorStates::eListeningForPassword_9:
                case SecurityDoorStates::eCheckingIfPasswordMatches_10: e.mState = 3; break;
                case SecurityDoorStates::eSuccess_11:
                case SecurityDoorStates::eSuccessChime_1: e.mState = 4; break;
                case SecurityDoorStates::eFailure_12:
                case SecurityDoorStates::eLaughAtFailure_13: e.mState = 5; break;
            }
        }
    }
    // (AO's, with fewer states: the success chime is its last, and no failure but the laugh. Zulag 2's start.)
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        // (its type is left eNone, AO's constructor: found by its class)
        const AO::SecurityDoor* pLock = pObj && !pObj->GetDead() ? dynamic_cast<const AO::SecurityDoor*>(pObj) : nullptr;
        if (!pLock)
        {
            continue;
        }
        // (by its TLV: it is drawn at the map's xpos/ypos, over its box, Zulag 2's at 448,764 for the box of 406..506,789)
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            Entity& e = world.mEntities[k];
            if (e.mKind != EntityKind::eSligLock || pLock->mTlvId != static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
            {
                continue;
            }
            e.mLive = true;
            switch (pLock->mState)
            {
                case AO::SecurityDoorStates::eInactive_0: e.mState = 0; break;
                case AO::SecurityDoorStates::eSayingHi_2:
                case AO::SecurityDoorStates::eListeningForHi_3: e.mState = 1; break;
                case AO::SecurityDoorStates::eWaitingToSayPassword_4:
                case AO::SecurityDoorStates::ePreparingToSayPassword_5:
                case AO::SecurityDoorStates::eSayingPassword_6:
                case AO::SecurityDoorStates::ePausing_7: e.mState = 2; break;
                case AO::SecurityDoorStates::eListeningForPassword_8:
                case AO::SecurityDoorStates::eCheckingIfPasswordMatches_9: e.mState = 3; break;
                case AO::SecurityDoorStates::eSuccessChime_1: e.mState = 4; break;
                case AO::SecurityDoorStates::eLaughAtFailure_10: e.mState = 5; break;
            }
        }
    }

    world.mBeams.clear();
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        ::MotionDetector* pDetector = isAe && pObj && !pObj->GetDead() ? dynamic_cast<::MotionDetector*>(pObj) : nullptr;
        AO::MotionDetector* pAoDetector = !isAe && pObj && !pObj->GetDead() ? dynamic_cast<AO::MotionDetector*>(pObj) : nullptr;
        PSX_RECT laser = {};
        BeamAt beam;
        // (AO's has no greeter to go along with)
        const bool on = pDetector ? pDetector->BeamNow(laser, beam.mMinX, beam.mMaxX, beam.mVel256, beam.mPause, beam.mDrift256) : pAoDetector && pAoDetector->BeamNow(laser, beam.mMinX, beam.mMaxX, beam.mVel256, beam.mPause);
        if (on)
        {
            const BaseAnimatedWithPhysicsGameObject* pBody = pDetector ? static_cast<const BaseAnimatedWithPhysicsGameObject*>(pDetector) : pAoDetector;
            beam.mX1 = laser.x;
            beam.mY1 = laser.y;
            beam.mX2 = laser.w;
            beam.mY2 = laser.h;
            beam.mHalf = pBody->GetSpriteScale() != FP_FromInteger(1);
            beam.mEndPause = (pDetector ? ::MotionDetector::kEndPause : AO::MotionDetector::kEndPause) + 1;
            world.mBeams.push_back(beam);
        }
    }

    world.mBombs.clear();
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        // (AO's is of the type eTimedMine, and only one that goes is a flying mine: the others wait for a switch)
        if (!pObj || pObj->GetDead() || pObj->mHealth <= FP_FromInteger(0) || pObj->Type() != (isAe ? ReliveTypes::eTimedMine_or_MovingBomb : ReliveTypes::eTimedMine))
        {
            continue;
        }
        // (a timed mine has the same type)
        const ::MovingBomb* pBomb = isAe ? dynamic_cast<::MovingBomb*>(pObj) : nullptr;
        const AO::MovingBomb* pAoBomb = isAe ? nullptr : dynamic_cast<AO::MovingBomb*>(pObj);
        // (AO: one that is there is not gone, whatever its TLV says: put back by a save from before a grenade got it, its
        // TLV stays deleted. Zulag 3's Door #2, path 5: back to f=18521 from after the mine of 533,699 was blown up, it was
        // taken for gone, and the run-jump past it planned and died at 18 times.)
        for (std::size_t k = 0; pAoBomb && pAoBomb->mState != AO::MovingBomb::States::eBlowingUp_6 && pAoBomb->mState != AO::MovingBomb::States::eKillMovingBomb_7 && k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eMovingBomb && k < world.mTlvs.size() && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pAoBomb->mTlvId)
            {
                world.mEntities[k].mGone = false;
            }
        }
        // (nor one that waits with no speed to start at: a hazard where it is, Domain. One with a speed to start at is a
        // flying mine that is still for now, there in the way of what goes past it: Scrabania's path 7, the one of 52 in
        // the gap at 5607,1740, which a running jump over the gap went into.)
        if (!pBomb && (!pAoBomb || (!SwitchStates_Get(pAoBomb->mStartMovingSwitchId) && pAoBomb->mVelX <= FP_FromInteger(0))))
        {
            continue;
        }
        BombCycle::Seen bomb;
        bomb.mId = pBomb ? pBomb->TlvId().GetTlvInfo().tlvOffset : pAoBomb->mTlvId.GetTlvInfo().tlvOffset;
        bomb.mX = pObj->mXPos.fpValue / 256;
        bomb.mY = pObj->mYPos.fpValue / 256;
        const PSX_RECT box = pObj->VGetBoundingRect();
        bomb.mLeft = box.x - FP_GetExponent(pObj->mXPos);
        bomb.mTop = box.y - FP_GetExponent(pObj->mYPos);
        bomb.mRight = box.w - FP_GetExponent(pObj->mXPos);
        bomb.mBottom = box.h - FP_GetExponent(pObj->mYPos);
        bomb.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        // (how long it waits yet at the stopper it is stopped at: Scrabania's path 9, the mine of the room of the ring
        // Mudokon, which goes from stopper to stopper and waits at each between 30 and 60 frames)
        if (pAoBomb && pAoBomb->mState == AO::MovingBomb::States::eWaitABit_4)
        {
            bomb.mWaitLeft = std::max(0, pAoBomb->mTimer - static_cast<s32>(sGnFrame));
        }
        world.mBombs.push_back(bomb);
    }

    world.mSweeps.clear();
    for (s32 i = 0; isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eDrill)
        {
            continue;
        }
        ::Drill* pDrill = static_cast<::Drill*>(pObj);
        SweepAt sweep;
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eDrill && pDrill->TlvId() == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
            {
                sweep.mId = world.mEntities[k].mId;
                world.mEntities[k].mLive = true;
            }
        }
        const PSX_RECT rect = pDrill->KillRect();
        sweep.mX1 = rect.x;
        sweep.mY1 = rect.y;
        sweep.mX2 = rect.w;
        sweep.mY2 = rect.h;
        sweep.mHalf = pDrill->GetSpriteScale() != FP_FromInteger(1);
        sweep.mVertical = pDrill->Direction() == relive::Path_Drill::DrillDirection::eDown;
        sweep.mSign = pDrill->Direction() == relive::Path_Drill::DrillDirection::eRight ? 1 : -1;
        sweep.mOffset = pDrill->Offset().fpValue / 256;
        sweep.mTravel = pDrill->Travel() * 256;
        sweep.mSpeed = pDrill->StrokeSpeed().fpValue / 256;
        sweep.mPhase = pDrill->GetStroke() == ::Drill::Stroke::eParked ? 0 : (pDrill->GetStroke() == ::Drill::Stroke::eOut ? 1 : 2);
        sweep.mPause = pDrill->PauseLeft();
        sweep.mRest = pDrill->RestAfter();
        sweep.mWillStart = pDrill->WillStart();
        world.mSweeps.push_back(sweep);
    }
    // AO's meat saws, as sweeps that go down and back up: those that go by themselves too, which the map's features
    // don't have. The Rupture Farms return's path 18, the two saws of 6479 and 6681 on the way to the lever of 8755:
    // walked into, six times.
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eMeatSaw)
        {
            continue;
        }
        AO::MeatSaw* pSaw = static_cast<AO::MeatSaw*>(pObj);
        const AO::MeatSaw::BotView v = pSaw->ForBot();
        SweepAt sweep;
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            if (world.mEntities[k].mKind == EntityKind::eDrill && v.mTlvId == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
            {
                sweep.mId = world.mEntities[k].mId;
                world.mEntities[k].mLive = true;
                // (the switch value it stops at, as the saw has it: BuildEntities' guess from its TLV)
                if (v.mStopValue >= 0 && world.mEntities[k].mInputs[0] == 1)
                {
                    world.mEntities[k].mInputs[1] = v.mStopValue;
                }
            }
        }
        sweep.mX1 = v.mRect.x;
        sweep.mY1 = v.mRect.y;
        sweep.mX2 = v.mRect.w;
        sweep.mY2 = v.mRect.h;
        sweep.mHalf = pSaw->GetSpriteScale() != FP_FromInteger(1);
        sweep.mVertical = true;
        // (the offset is how far it is from all the way down: it shrinks as it goes down, and the box goes down)
        sweep.mSign = -1;
        sweep.mTravel = v.mTravel * 256;
        sweep.mOffset = std::max(0, v.mTravel - v.mDown) * 256;
        sweep.mSpeed = v.mSpeed * 256;
        sweep.mPhase = v.mPhase;
        sweep.mPause = v.mPauseLeft;
        sweep.mRest = v.mRest;
        sweep.mWillStart = v.mWillStart;
        sweep.mNextSpeed = v.mNextSpeed * 256;
        sweep.mNextRest = v.mNextRest;
        sweep.mNextWillStart = v.mNextWillStart ? 1 : 0;
        sweep.mByMiddle = true;
        sweep.mFlipSwitch = v.mFlipSwitch;
        sweep.mFlipValue = v.mFlipValue;
        sweep.mFlipRest = v.mFlipRest;
        world.mSweeps.push_back(sweep);
    }
    // Trap doors that take turns for good (TrapCycle), as sweeps of the floor they are while open: the game's doors run on
    // ahead together, a switch at a time, with the zones that set that switch (as he is in them now or not)
    if (!isAe)
    {
        std::map<s32, std::vector<std::pair<std::size_t, ::TrapDoor::BotView>>> bySwitch;
        for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
        {
            BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
            if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eTrapDoor)
            {
                continue;
            }
            const ::TrapDoor::BotView v = static_cast<::TrapDoor*>(pObj)->ForBot();
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                if (world.mEntities[k].mKind == EntityKind::eDrill && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mTlvType == ReliveTypes::eTrapDoor &&
                    v.mTlvId == static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId)
                {
                    bySwitch[v.mSwitchId].push_back({k, v});
                }
            }
        }
        const FP abeX = sControlledCharacter ? sControlledCharacter->mXPos : FP_FromInteger(-100000);
        const FP abeY = sControlledCharacter ? sControlledCharacter->mYPos : FP_FromInteger(-100000);
        for (const auto& sw : bySwitch)
        {
            TrapCycle cycle;
            cycle.mSwitchValue = SwitchStates_Get(static_cast<s16>(sw.first)) != 0 ? 1 : 0;
            for (const auto& d : sw.second)
            {
                TrapCycle::Door door;
                door.mStartOpen = d.second.mOpensAt == 0;
                door.mSelfClosing = d.second.mSelfClosing;
                door.mState = d.second.mState == TrapDoorState::eClosed ? TrapCycle::State::eShut : d.second.mState == TrapDoorState::eOpening ? TrapCycle::State::eOpening : d.second.mState == TrapDoorState::eOpen ? TrapCycle::State::eOpen : TrapCycle::State::eShutting;
                door.mLeft = door.mState == TrapCycle::State::eOpen ? d.second.mOpenLeft : d.second.mAnimLeft;
                cycle.mDoors.push_back(door);
            }
            // (the zones that set it: he is in them or not, as he is now)
            bool in = false;
            for (auto& cam : pPath->GetCameras())
            {
                if (!cam)
                {
                    continue;
                }
                for (auto& upTlv : cam->mTlvs.mTlvs)
                {
                    const relive::Path_TLV& tlv = *upTlv;
                    if (tlv.mTlvType != ReliveTypes::eInvisibleSwitch || static_cast<const relive::Path_InvisibleSwitch&>(tlv).mSwitchId != sw.first ||
                        static_cast<const relive::Path_InvisibleSwitch&>(tlv).mAction != relive::reliveSwitchOp::eSetTrue)
                    {
                        continue;
                    }
                    TrapCycle::Zone zone;
                    zone.mDelay = static_cast<const relive::Path_InvisibleSwitch&>(tlv).mActivationDelay;
                    cycle.mZones.push_back(zone);
                    // (or a cell from it: on his way in. The Rupture Farms' path 20, the tunnel's zone from 1270, he waits at 1264.)
                    in = in || (abeX >= FP_FromInteger(tlv.mTopLeftX - 25) && abeX <= FP_FromInteger(tlv.mBottomRightX + 25) && abeY >= FP_FromInteger(tlv.mTopLeftY) && abeY <= FP_FromInteger(tlv.mBottomRightY));
                }
            }
            const std::vector<std::vector<u8>> shut = cycle.ShutAhead(TrapCycle::kAhead, in);
            for (std::size_t i = 0; i < sw.second.size(); i++)
            {
                Entity& e = world.mEntities[sw.second[i].first];
                e.mLive = true;
                SweepAt sweep;
                sweep.mId = e.mId;
                sweep.mX1 = e.mX1;
                sweep.mY1 = e.mY1;
                sweep.mX2 = e.mX2;
                sweep.mY2 = e.mY2;
                sweep.mHalf = e.mHalf;
                sweep.mVertical = true;
                sweep.mPhase = 1;
                sweep.mByMiddle = true;
                sweep.mShutAt = shut[i];
                world.mSweeps.push_back(sweep);
            }
        }
    }

    world.mSlogs.clear();
    // The switch that where Abe stands is about to set (an invisible switch sets its own a few frames after he
    // is in it): a Slog that this sets on him is as good as awake
    s32 soonOn = -1;
    if (isAe && gAbe)
    {
        const s16 ax = static_cast<s16>(FP_GetExponent(gAbe->mXPos));
        const s16 ay = static_cast<s16>(FP_GetExponent(gAbe->mYPos));
        if (relive::Path_TLV* pTlv = map.VTLV_Get_At_Of_Type(ax, ay, ax, ay, ReliveTypes::eInvisibleSwitch).GetTlv())
        {
            soonOn = static_cast<relive::Path_InvisibleSwitch*>(pTlv)->mSwitchId;
        }
    }
    world.mSoonOn = soonOn;
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eSlog && pObj->mHealth > FP_FromInteger(0))
        {
            SlogAt slog;
            slog.mX = FP_GetExponent(pObj->mXPos);
            slog.mY = FP_GetExponent(pObj->mYPos);
            // Motion_15_Sleeping in AE, Motion_16_Sleeping in AO
            slog.mAsleep = pObj->VGetMotion(eMotionType::eCurrentMotion) == (isAe ? 15 : 16);
            slog.mFacesLeft = pObj->GetAnimation().GetFlipX();
            slog.mMotion = pObj->VGetMotion(eMotionType::eCurrentMotion);
            slog.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            const s32 anger = isAe ? static_cast<::Slog*>(pObj)->AngerSwitchId() : 0;
            slog.mWaking = slog.mAsleep && anger > 1 && (SwitchStates_Get(anger) != 0 || anger == soonOn);
            slog.mChasing = isAe ? static_cast<::Slog*>(pObj)->ChasingAbe() : static_cast<AO::Slog*>(pObj)->ChasingAbe();
            world.mSlogs.push_back(slog);
            // (and its entity, the one of its TLV: there, and after him or not)
            for (std::size_t k = 0; k < world.mEntities.size(); k++)
            {
                Entity& e = world.mEntities[k];
                if (e.mKind == EntityKind::eSlog && static_cast<const relive::Path_TLV*>(world.mTlvs[k])->mId == pObj->mBaseGameObjectTlvInfo)
                {
                    e.mLive = true;
                    e.mState = slog.mChasing ? 1 : 0;
                }
            }
        }
    }

    // AO's sentries, and what to say to them (Abe.cpp: speak 6 a high whistle, 5 a low one, 7 a fart, 8 a laugh)
    world.mSentries.clear();
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::SlingMud)
        {
            continue;
        }
        const AO::SlingMudokon* pSentry = static_cast<const AO::SlingMudokon*>(pObj);
        World::SentryAt sentry;
        sentry.mX = FP_GetExponent(pObj->mXPos);
        sentry.mY = FP_GetExponent(pObj->mYPos);
        sentry.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        sentry.mListens = pSentry->ListensForCode();
        for (AO::GameSpeakEvents word : pSentry->Code())
        {
            sentry.mSay.push_back(word == AO::GameSpeakEvents::eAbe_WhistleHigh ? Btn::eSpeak6 : word == AO::GameSpeakEvents::eAbe_WhistleLow ? Btn::eSpeak5 : word == AO::GameSpeakEvents::eAbe_Fart ? Btn::eSpeak7 : Btn::eSpeak8);
        }
        world.mSentries.push_back(sentry);
    }

    // AO's honey sacks: one that lies well under where it hung has been knocked down (HoneySack's eFallOnGround_2 on)
    for (s32 i = 0; !isAe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eHoneySack)
        {
            continue;
        }
        const BaseAnimatedWithPhysicsGameObject* pSack = static_cast<const BaseAnimatedWithPhysicsGameObject*>(pObj);
        for (Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eHoneySack && std::abs(FP_GetExponent(pSack->mXPos) - e.mX1) <= 30 && FP_GetExponent(pSack->mYPos) > e.mY1 + 30)
            {
                e.mGone = true;
            }
        }
    }

    world.mBeesAfter.clear();
    for (s32 i = 0; !isAe && AO::gAbe && i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eBeeSwarm)
        {
            continue;
        }
        const AO::BeeSwarm* pSwarm = static_cast<const AO::BeeSwarm*>(pObj);
        if (pSwarm->mSwarmState == AO::BeeSwarm::BeeSwarmStates::eAttackChase_1 && pSwarm->mChaseTarget == AO::gAbe->mBaseGameObjectId)
        {
            RockAt bees;
            bees.mX = FP_GetExponent(pSwarm->mXPos);
            bees.mY = FP_GetExponent(pSwarm->mYPos);
            world.mBeesAfter.push_back(bees);
        }
    }

    // AO's Elum, or the bell that brings it
    world.mMount = World::MountAt();
    if (!isAe && AO::gElum && !AO::gElum->GetDead())
    {
        AO::Elum* pElum = AO::gElum;
        world.mMount.mLive = pElum->mHealth > FP_FromInteger(0);
        world.mMount.mX = FP_GetExponent(pElum->mXPos);
        world.mMount.mY = FP_GetExponent(pElum->mYPos);
        world.mMount.mLevel = static_cast<s32>(pElum->mCurrentLevel);
        world.mMount.mPath = pElum->mCurrentPath;
        world.mMount.mFacingLeft = pElum->GetAnimation().GetFlipX();
        world.mMount.mRidden = sControlledCharacter == pElum;
        // (Abe::TryMountElum: stood still, not after honey (brain 1), not fighting off bees)
        world.mMount.mReady = pElum->mCurrentMotion == AO::eElumMotions::Motion_1_Idle && pElum->mBrainIdx != 1 && !pElum->mStrugglingWithBees;
        world.mMount.mStaying = pElum->mDontFollowAbe == 1;
        world.mMount.mMotion = static_cast<s32>(pElum->mCurrentMotion);
        world.mMount.mEating = pElum->mBrainIdx == 1 && !pElum->mStrugglingWithBees;
    }
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eMountBell && e.mSwitch > 1 && e.mSwitch < 256)
        {
            // (with the beast here its bell has done what it is for: its switch, which the hammer puts back as it rings,
            // is taken for on. Scrabania's path 1: the pull ring of 10 was pulled again and again.)
            if (world.mMount.mLive)
            {
                world.mSwitches[e.mSwitch] = 1;
            }
            else
            {
                world.mMount.mSwitch = e.mSwitch;
            }
        }
    }

    // AO's moving bombs, where they are now
    world.mMovingBombs.clear();
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        // (AO's moving bomb is of the type eTimedMine: MovingBomb.cpp)
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eTimedMine)
        {
            RockAt bomb;
            bomb.mX = FP_GetExponent(pObj->mXPos);
            bomb.mY = FP_GetExponent(pObj->mYPos);
            bomb.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            world.mMovingBombs.push_back(bomb);
        }
    }

    // AE's, the same way (MovingBomb.cpp: eTimedMine_or_MovingBomb)
    world.mAeMovingBombs.clear();
    for (s32 i = 0; isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->Type() == ReliveTypes::eTimedMine_or_MovingBomb && pObj->mHealth > FP_FromInteger(0))
        {
            RockAt bomb;
            bomb.mX = FP_GetExponent(pObj->mXPos);
            bomb.mY = FP_GetExponent(pObj->mYPos);
            bomb.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
            world.mAeMovingBombs.push_back(bomb);
        }
    }

    // AO's ring Mudokons, and the ring's power
    world.mListeners.clear();
    world.mRing = !isAe && AO::gAbe && AO::gAbe->mRingPulseTimer > static_cast<s32>(sGnFrame) && AO::gAbe->mHaveShrykull == 0;
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eRingOrLiftMud)
        {
            continue;
        }
        const AO::Mudokon* pMud = static_cast<const AO::Mudokon*>(pObj);
        World::ListenerAt at;
        at.mX = FP_GetExponent(pObj->mXPos);
        at.mY = FP_GetExponent(pObj->mYPos);
        at.mHalf = pObj->GetSpriteScale() != FP_FromInteger(1);
        at.mFacingLeft = pObj->GetAnimation().GetFlipX();
        at.mWantsHello = pMud->WantsHello();
        at.mListens = pMud->ListensForCode();
        for (const AO::GameSpeakEvents word : pMud->Code())
        {
            at.mSay.push_back(word == AO::GameSpeakEvents::eAbe_WhistleHigh ? Btn::eSpeak6 : word == AO::GameSpeakEvents::eAbe_WhistleLow ? Btn::eSpeak5 : word == AO::GameSpeakEvents::eAbe_Fart ? Btn::eSpeak7 : Btn::eSpeak8);
        }
        world.mListeners.push_back(at);
    }

    // AO's bells, and the buttons that ring each note (ChimeLock.cpp, taken over: left the big bell, up the middle,
    // right the small one)
    world.mChimes.clear();
    for (s32 i = 0; !isAe && i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eChimeLock)
        {
            continue;
        }
        const AO::ChimeLock* pLock = static_cast<const AO::ChimeLock*>(pObj);
        World::ChimeAt chime;
        chime.mX = FP_GetExponent(pObj->mXPos);
        chime.mY = FP_GetExponent(pObj->mYPos);
        chime.mKnowsSong = pLock->KnowsSong();
        chime.mPossessed = sControlledCharacter == pObj;
        for (s32 note : pLock->Code())
        {
            chime.mRing.push_back(note == 1 ? Btn::eLeft : note == 2 ? Btn::eUp : Btn::eRight);
        }
        world.mChimes.push_back(chime);
    }

    // The Mudokons that are about, each given to its TLV's entity: by id, or failing that the nearest
    for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
        if (!pObj || pObj->GetDead() || pObj->Type() != ReliveTypes::eMudokon)
        {
            continue;
        }
        const s32 x = FP_GetExponent(pObj->mXPos);
        const s32 y = FP_GetExponent(pObj->mYPos);
        Entity* match = nullptr;
        s32 bestDist = 0;
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            Entity& e = world.mEntities[k];
            if (e.mKind != EntityKind::eMudokon || e.mLive)
            {
                continue;
            }
            const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[k]);
            // (AO's Mudokon keeps its TLV's id as its own mTlvId: matched by that, wherever it has gone since. Off past 600
            // the one following him onto the next screen of the Rupture Farms return was taken for none.)
            const Guid& tlvId = GetGameType() == GameType::eAe ? pObj->mBaseGameObjectTlvInfo : static_cast<AO::Mudokon*>(pObj)->mTlvId;
            if (tlvId == pTlv->mId)
            {
                match = &e;
                break;
            }
            const s32 dist = std::abs(e.CentreX() - x) + std::abs(e.mY2 - y);
            if (dist < 600 && (!match || dist < bestDist))
            {
                match = &e;
                bestDist = dist;
            }
        }
        if (!match)
        {
            continue;
        }
        match->mLive = true;
        match->mLiveX = x;
        match->mLiveY = y;
        match->mLiveTop = pObj->VGetBoundingRect().y;
        match->mLiveFacingLeft = pObj->GetAnimation().GetFlipX();
        match->mAct = pObj->mHealth > FP_FromInteger(0) ? MudAct(isAe, pObj->VGetMotion(eMotionType::eCurrentMotion)) : MudDoing::eDead;
        if (isAe)
        {
            match->mLiveMoving = pObj->mVelX != FP_FromInteger(0);
            match->mFollowing = World::FollowsAbe(static_cast<::Mudokon*>(pObj)->IsFollowingAbe(), static_cast<::Mudokon*>(pObj)->BrainState());
            match->mState = static_cast<::Mudokon*>(pObj)->BrainState() * 100 + static_cast<::Mudokon*>(pObj)->BrainSubState();
            switch (static_cast<::Mudokon*>(pObj)->Emotion())
            {
                case Mud_Emotion::eNormal_0:
                    match->mMood = MudMood::eNormal;
                    break;
                case Mud_Emotion::eHappy_5:
                case Mud_Emotion::eWired_6:
                    match->mMood = MudMood::eWired;
                    break;
                case Mud_Emotion::eSick_7:
                    match->mMood = MudMood::eSick;
                    break;
                default:
                    match->mMood = MudMood::eUpset;
                    break;
            }
        }
        else
        {
            // Brain_10_ListeningToAbe: its first states answer the hello (0, 1, 6); from then on it follows him (3: stood by
            // him, and after him once he is more than two cells off, for as long as it hasn't stood 150 frames; 2, 4, 5
            // walking or running after him). Answering it is told so, as AE's brain 4 is (RecruitTask: mState / 100 == 4).
            // Talked to and waited for in sub-state 3, the Rupture Farms return's first Mudokon went back to its work.
            const auto* pAoMud = static_cast<AO::Mudokon*>(pObj);
            const s16 sub = pAoMud->field_1BA_brain_sub_state;
            const bool listens = pAoMud->field_1B8_brain_state == 10 && (sub == 0 || sub == 1 || sub == 6);
            match->mFollowing = pAoMud->field_1B8_brain_state == 10 && !listens;
            match->mState = listens ? 400 + sub : 0;
            match->mAlerted = pAoMud->mAlerted;
        }
    }
}

void GameView::SummaryExits(const NavFeature& f, bool saves, PathSummary& summary)
{
    const bool well = f.mKind == FeatureKind::eWellExpress;
    if (f.mDestPath >= 0 && (f.mKind == FeatureKind::eDoor || well || f.mKind == FeatureKind::ePathExit || f.mKind == FeatureKind::eLevelLoader || f.mKind == FeatureKind::ePortal) && (!saves || !well || NavGraph::WellLeadsOut(f, false)))
    {
        summary.mExits.push_back({f.mDestLevel, f.mDestPath});
    }
    // (a well that a switch sends to another path: that way out too. Bonewerkz' path 2, whose only way on
    // to path 3 is the well at 1651,720 once switch 145 is set: without it no way to the level's end was
    // known from paths 1, 2 and 7, and from the first annex he had no reason to go back out.)
    if (well && f.mOnDestPath >= 0 && (!saves || NavGraph::WellLeadsOut(f, true)))
    {
        summary.mExits.push_back({f.mOnDestLevel, f.mOnDestPath});
        if (f.mSwitch > 1)
        {
            PathSummary::Want want;
            want.mLevel = f.mOnDestLevel;
            want.mPath = f.mOnDestPath;
            want.mSwitch = f.mSwitch;
            summary.mWants.push_back(want);
        }
    }
}

std::vector<PathSummary> GameView::ReadLevel(BaseMap& map, bool saves)
{
    std::vector<PathSummary> out;
    for (auto& path : map.GetLoadedPaths())
    {
        PathSummary summary;
        summary.mPath = static_cast<s32>(path->GetPathId());
        const NavInput in = BuildNavInput(*path, static_cast<s32>(map.mCurrentLevel), summary.mPath);
        for (const NavFeature& f : in.mFeatures)
        {
            SummaryExits(f, saves, summary);
            if (f.mDestPath >= 0 && in.mCamW > 0 && in.mCamH > 0)
            {
                summary.mExitScreens[f.mDestPath].insert((f.mX1 + f.mX2) / 2 / in.mCamW + 1000 * ((f.mY2 - 5) / in.mCamH));
                if (f.mDestCamera >= 0 && (f.mDestLevel < 0 || f.mDestLevel == static_cast<s32>(map.mCurrentLevel)))
                {
                    summary.mEntryCameras[f.mDestPath].insert(f.mDestCamera);
                }
            }
        }
        World things;
        BuildEntities(*path, things);
        const auto sets = [&summary](s32 sw)
        {
            if (sw > 1 && sw < 256 && std::find(summary.mSets.begin(), summary.mSets.end(), sw) == summary.mSets.end())
            {
                summary.mSets.push_back(sw);
            }
        };
        for (const Entity& e : things.mEntities)
        {
            const bool setter = e.mKind == EntityKind::eLever || e.mKind == EntityKind::ePullRing || e.mKind == EntityKind::eWorkWheel || e.mKind == EntityKind::eSwitchLogic || e.mKind == EntityKind::eHandStone || e.mKind == EntityKind::eFootSwitch || e.mKind == EntityKind::eSlapLock;
            if (setter)
            {
                sets(e.mSwitch);
            }
            summary.mMines += e.mKind == EntityKind::eMine ? 1 : 0;
            summary.mRingGivers += e.mKind == EntityKind::eRingMud && e.mInputs[0] == 1 ? 1 : 0;
            if (e.mKind == EntityKind::eRingMud && e.mInputs[0] == 1 && in.mCamW > 0 && in.mCamH > 0)
            {
                summary.mRingGiverScreens.insert(e.CentreX() / in.mCamW + 1000 * ((e.mY2 - 5) / in.mCamH));
            }
        }
        for (auto& cam : path->GetCameras())
        {
            if (!cam)
            {
                continue;
            }
            for (auto& tlv : cam->mTlvs.mTlvs)
            {
                summary.mMudokons += tlv->mTlvType == ReliveTypes::eMudokon ? 1 : 0;
                summary.mSick += tlv->mTlvType == ReliveTypes::eMudokon && static_cast<const relive::Path_Mudokon&>(*tlv).mEmotion == relive::Path_Mudokon::Mud_TLV_Emotion::eSick ? 1 : 0;
                // (AO's boom machines are rock sacks to the bot: by the TLV)
                summary.mRockSacks += tlv->mTlvType == ReliveTypes::eRockSack ? 1 : 0;
                summary.mBoomMachines += tlv->mTlvType == ReliveTypes::eBoomMachine && GetGameType() != GameType::eAe ? 1 : 0;
                // (a tasks door sets its own switch once all its hubs are on)
                if (tlv->mTlvType == ReliveTypes::eDoor && GetGameType() == GameType::eAe)
                {
                    const auto& t = static_cast<const relive::Path_Door&>(*tlv);
                    if (t.mDoorType == relive::Path_Door::eTasksDoor || t.mDoorType == relive::Path_Door::eTasksDoorWithSecretMusic)
                    {
                        sets(t.mSwitchId);
                    }
                }
            }
        }
        // What its shut doors want: their switch, or what the logic that sets it takes
        for (const NavFeature& f : in.mFeatures)
        {
            // (AO: and a hub door to elsewhere on this path, wanted for this path: Zulag 2's transport door of 306,317 on
            // path 1, to its own camera 5 and on to path 13, wants the levers 11, 12 and 13 of paths 2, 10 and 3. Without
            // it no errand was known, and each was gone into and straight out of again.)
            const bool aoHub = GetGameType() != GameType::eAe && f.mDestPath < 0 && f.mSwitch >= World::DoorSwitch(0);
            if (f.mKind != FeatureKind::eDoor || (f.mDestPath < 0 && !aoHub) || !f.mStartClosed || f.mSwitch <= 1)
            {
                continue;
            }
            std::vector<s32> todo{f.mSwitch};
            for (s32 depth = 0; depth < 12 && !todo.empty(); depth++)
            {
                const s32 sw = todo.back();
                todo.pop_back();
                bool logic = false;
                for (const Entity& e : things.mEntities)
                {
                    if (e.mKind == EntityKind::eSwitchLogic && e.mSwitch == sw && !e.mHoldOnly)
                    {
                        logic = true;
                        for (const s32 input : e.mInputs)
                        {
                            if (input > 1)
                            {
                                todo.push_back(input);
                            }
                        }
                    }
                }
                if (!logic && sw < 256)
                {
                    PathSummary::Want want;
                    want.mLevel = f.mDestLevel < 0 ? static_cast<s32>(map.mCurrentLevel) : f.mDestLevel;
                    want.mPath = f.mDestPath;
                    // (the hub door's own: the path of a way out on the camera it leads to, Zulag 2's path 13)
                    for (const NavFeature& on : aoHub ? in.mFeatures : NoneOf<NavFeature>())
                    {
                        if (on.mCamera == f.mDestCamera && on.mDestPath >= 0 && &on != &f)
                        {
                            want.mPath = on.mDestPath;
                            want.mLevel = on.mDestLevel < 0 ? static_cast<s32>(map.mCurrentLevel) : on.mDestLevel;
                        }
                    }
                    if (want.mPath < 0)
                    {
                        continue;
                    }
                    want.mSwitch = sw;
                    summary.mWants.push_back(want);
                }
            }
        }
        out.push_back(summary);
    }
    return out;
}

} // namespace Bot
