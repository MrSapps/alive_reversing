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

namespace BotAe {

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

} // namespace BotAe
