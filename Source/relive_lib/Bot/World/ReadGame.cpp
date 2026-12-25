#include <array>
#include "GameViewHelpers.hpp"
#include "GameSide.hpp"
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
Move GameView::ClassifyMotion(s16 motion)
{
    return GameSide::Now().ClassifyMotion(motion);
}

std::string GameView::LevelName(s32 level)
{
    return nlohmann::json(static_cast<EReliveLevelIds>(level)).get<std::string>();
}

bool GameView::ChantMotion(s16 motion)
{
    return GameSide::Now().ChantMotion(motion);
}

Word GameView::WordOf(s32 event)
{
    return GameSide::Now().WordOf(event);
}

MudDoing GameView::MudAct(s32 motion)
{
    return GameSide::Now().MudAct(motion);
}

bool GameView::GameEnds()
{
    return GameSide::Now().GameEnds();
}

AbeState GameView::ReadAbe(BaseMap& map)
{
    AbeState s;
    const GameSide& side = GameSide::Now();
    s.mGameEnds = side.GameEnds();
    BaseAliveGameObject* pAbe = side.Abe();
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
    s.mMove = ClassifyMotion(s.mMotion);
    s.mPullsUp = side.PullsUpMotion(s.mMotion);
    s.mLetsDown = side.LetsDownMotion(s.mMotion);
    s.mChanting = ChantMotion(s.mMotion);
    s.mThrough = ThroughOf(s.mMotion);
    s.mHealthFp = pAbe->mHealth.fpValue;
    if (!(pAbe->mHealth > FP_FromInteger(0)))
    {
        s.mMove = Move::eDead;
    }
    s.mOnGround = pAbe->BaseAliveGameObjectCollisionLine != nullptr;
    // (on Elum, it is what moves: his place is put to its own as it goes, Elum::VUpdate)
    BaseAliveGameObject* pMount = side.Mount();
    if (pMount)
    {
        s.mRiding = true;
        s.mVelXFp = pMount->mVelX.fpValue;
        s.mVelYFp = pMount->mVelY.fpValue;
        s.mOnGround = pMount->BaseAliveGameObjectCollisionLine != nullptr;
        // (and what is in the way of things is the two of them: Elum's box with his)
        const PSX_RECT elum = pMount->VGetBoundingRect();
        s.mTop = std::min<s32>(s.mTop, elum.y);
        s.mBoxX1 = std::min<s32>(s.mBoxX1, elum.x);
        s.mBoxX2 = std::max<s32>(s.mBoxX2, elum.w);
        s.mBoxBottom = std::max<s32>(s.mBoxBottom, elum.h);
    }
    s.mTransition = gNumCamSwappers != 0 || map.mCamState != BaseMap::CamChangeStates::eInactive_0 || map.GetActiveModal() != nullptr || pAbe->mCurrentLevel != map.mCurrentLevel || pAbe->mCurrentPath != map.mCurrentPath;
    // (ridden into a path the beast is put to its place there, and he to its own only as it goes on: until then he is still where he was in the last path)
    s.mTransition = s.mTransition || (s.mRiding && (pAbe->mXPos != pMount->mXPos || pAbe->mYPos != pMount->mYPos));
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

} // namespace Bot
