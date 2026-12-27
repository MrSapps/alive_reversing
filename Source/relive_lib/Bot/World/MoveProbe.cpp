#include "MoveProbe.hpp"
#include "../GameView.hpp"
#include "../../BaseMap.hpp"
#include "../../BinaryPath.hpp"
#include "../../Collisions.hpp"
#include "../../data_conversion/relive_tlvs.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include "GameSide.hpp"
#include "../../GameObjects/BaseAliveGameObject.hpp"
#include <algorithm>
#include <tuple>

extern s16 gNumCamSwappers; // Engine.cpp

namespace Bot {

// A screen is still on its way: another change now would be a second one at once
static bool ScreenChanges(const BaseMap& map)
{
    return map.mCamState != BaseMap::CamChangeStates::eInactive_0 || gNumCamSwappers > 0;
}

static const s32 kRunUp = 3;         // search: cells before the take-off; a run is a run after two
static const s32 kTurnsToStand = 60; // search: turns for him to stand still where he was put
static const s32 kTurnsOfAMove = 400; // search: the longest fall out of a well is over by then
static const s32 kTurnsToComeUp = 4; // search: up is held as long: he comes up by himself then (Motion_64_LedgeAscend), and longer is the next hoist
static const s32 kAtRest = 3;        // search: turns at rest that are the end of a move

MoveProbe::MoveProbe(std::unique_ptr<NavGraph> map) : mOwned(std::move(map)), mMap(*mOwned), mMoves(Moves()) {}

std::vector<MoveProbe::Move> MoveProbe::Moves() const
{
    std::vector<Move> moves;
    for (std::size_t i = 0; i < mMap.Nodes().size(); i++)
    {
        const NavNode& n = mMap.Nodes()[i];
        if (n.mRide || n.mLow)
        {
            continue;
        }
        const s32 cell = static_cast<s32>(i);
        for (const bool left : {false, true})
        {
            const s32 beside = mMap.NodeAt(n.mX + (left ? -1 : 1) * NavGraph::GridStep(n.mHalf), n.mY, n.mHalf);
            const bool endOfFloor = beside < 0 || mMap.Nodes()[static_cast<std::size_t>(beside)].mLine != n.mLine;
            moves.push_back({Kind::eHop, left, cell});
            if (endOfFloor)
            {
                moves.push_back({Kind::eStepOff, left, cell});
            }
        }
        moves.push_back({Kind::eUp, false, cell});
        moves.push_back({Kind::eDown, false, cell});
    }
    AddRunJumps(moves);
    // (screen by screen, so that few screens are loaded)
    std::stable_sort(moves.begin(), moves.end(), [this](const Move& a, const Move& b) {
        const auto screen = [this](const Move& m) { return mMap.CameraOf(mMap.Nodes()[static_cast<std::size_t>(m.mFrom)].mX, mMap.Nodes()[static_cast<std::size_t>(m.mFrom)].mY); };
        return screen(a) < screen(b);
    });
    return moves;
}

// Every object of the path but what is floor or carries him, and nothing of it is made again
void MoveProbe::EmptyThePath(BaseMap& map) const
{
    const auto stays = [](ReliveTypes type) { return type == ReliveTypes::eLiftPoint || type == ReliveTypes::eTrapDoor || type == ReliveTypes::ePulley; };
    for (auto& camera : map.GetPathResourceBlockPtr(static_cast<u32>(map.mCurrentPath))->GetCameras())
    {
        for (auto& tlv : camera->mTlvs.mTlvs)
        {
            // (destroyed alone: what is marked as made too is made again from a save, QuiksaveAttribute::eClearTlvFlags_1)
            if (!stays(tlv->mTlvType))
            {
                tlv->mTlvFlags.Clear(relive::TlvFlags::eBit1_Created);
                tlv->mTlvFlags.Set(relive::TlvFlags::eBit2_Destroyed);
            }
        }
    }
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && pObj != GameSide::Now().Abe() && pObj->mBaseGameObjectTlvInfo.IsValid() && pObj->mBaseGameObjectTlvInfo.IsFirstOfTlv() && !stays(pObj->Type()))
        {
            pObj->SetDead(true); // (what the path's data made; the screen, the sound and the pad stay)
        }
    }
}

bool MoveProbe::PutHimThere(BaseMap& map, const NavNode& node) const
{
    BaseAliveGameObject& abe = *GameSide::Now().Abe();
    abe.SetSpriteScale(FP_FromDouble(node.mHalf ? 0.5 : 1.0));
    abe.SetScale(node.mHalf ? Scale::Bg : Scale::Fg);
    abe.GetAnimation().SetRenderLayer(node.mHalf ? Layer::eLayer_AbeMenu_Half_13 : Layer::eLayer_AbeMenu_32);
    // (the map's floors are the path's lines, in their order)
    if (node.mLine < 0)
    {
        return false;
    }
    const FP x = FP_FromInteger(node.mX);
    const FP hitY = FP_FromInteger(node.mY);
    PathLine* pLine = &gCollisions->mCollisionArray[node.mLine];
    abe.mXPos = x;
    abe.mYPos = hitY;
    abe.BaseAliveGameObjectCollisionLine = pLine;
    abe.BaseAliveGameObjectLastLineYPos = hitY;
    abe.BaseAliveGameObject_PlatformId = Guid{};
    abe.mHealth = FP_FromInteger(1);
    abe.mCurrentLevel = map.mCurrentLevel;
    abe.mCurrentPath = map.mCurrentPath;
    GameSide::Now().StandAbeIdle();
    return true;
}

// The cell so many cells behind it on its floor, over the gap between two screens as he walks it (-1: the floor is shorter)
s32 MoveProbe::CellsBack(const NavGraph& map, s32 cell, bool left, s32 cells)
{
    for (; cells > 0 && cell >= 0; cells--)
    {
        const auto leadsThere = [cell, left, &map](const NavEdge& edge) {
            return edge.mKind == EdgeKind::eWalk && edge.mTo == cell && (map.Nodes()[static_cast<std::size_t>(edge.mFrom)].mX > map.Nodes()[static_cast<std::size_t>(cell)].mX) == left;
        };
        const NavNode& at = map.Nodes()[static_cast<std::size_t>(cell)];
        const s32 beside = map.NodeAt(at.mX - (left ? -1 : 1) * NavGraph::GridStep(at.mHalf), at.mY, at.mHalf);
        const bool onIt = beside >= 0 && map.Nodes()[static_cast<std::size_t>(beside)].mLine == at.mLine;
        const auto step = onIt ? map.Edges().end() : std::find_if(map.Edges().begin(), map.Edges().end(), leadsThere);
        cell = onIt ? beside : step == map.Edges().end() ? -1 : step->mFrom;
    }
    return cell;
}

// From every cell with the run-ups there are; and the ones the map's own reckoning would have him do: it may name them, the game says what comes of them
void MoveProbe::AddRunJumps(std::vector<Move>& moves) const
{
    for (std::size_t i = 0; i < mMap.Nodes().size(); i++)
    {
        const NavNode& n = mMap.Nodes()[i];
        for (const s32 cells : n.mRide || n.mLow ? std::vector<s32>() : std::vector<s32>{1, 2, kRunUp})
        {
            for (const bool left : {false, true})
            {
                const s32 stand = CellsBack(mMap, static_cast<s32>(i), left, cells);
                if (stand >= 0)
                {
                    moves.push_back({Kind::eRunJump, left, stand, n.mX});
                }
            }
        }
    }
    for (const NavEdge& edge : mMap.Edges())
    {
        if (edge.mKind == EdgeKind::eRunJump && !mMap.Nodes()[static_cast<std::size_t>(edge.mFrom)].mRide)
        {
            moves.push_back({Kind::eRunJump, edge.mLeft, edge.mFrom, edge.mX});
        }
    }
    const auto same = [](const Move& a, const Move& b) { return a.mKind == b.mKind && a.mLeft == b.mLeft && a.mFrom == b.mFrom && a.mTakeOff == b.mTakeOff; };
    std::stable_sort(moves.begin(), moves.end(), [](const Move& a, const Move& b) { return std::make_tuple(a.mFrom, a.mKind, a.mLeft, a.mTakeOff) < std::make_tuple(b.mFrom, b.mKind, b.mLeft, b.mTakeOff); });
    moves.erase(std::unique(moves.begin(), moves.end(), same), moves.end());
}

static LineStep UpFor(s32 turns)
{
    LineStep one;
    one.mPrim = Prim::Wait(turns, Btn::eUp);
    return one;
}

std::vector<LineStep> MoveProbe::LineOf(const Move& move) const
{
    const auto step = [](const Prim& prim) {
        LineStep one;
        one.mPrim = prim;
        return one;
    };
    switch (move.mKind)
    {
        case Kind::eHop:
            return {step(Prim::Face(move.mLeft)), step(Prim::Press(Btn::eHop))};
        case Kind::eStepOff:
            return {step(Prim::Face(move.mLeft)), step(Prim::WalkOff(move.mLeft))};
        case Kind::eRunJump:
            return {step(Prim::RunJump(move.mTakeOff, move.mLeft))};
        case Kind::eUp:
            return {UpFor(8)}; // search: long enough to begin, too short to go on up from a ledge
        case Kind::eDown:
            return {step(Prim::Wait(8, Btn::eDown))}; // search: as above
    }
    return {};
}

void MoveProbe::Note(const Move& move, const char* how, s32 x, s32 y, bool half)
{
    static const char* const kNames[] = {"hop", "off", "runjump", "up", "down"}; // (as Kind)
    const NavNode& n = mMap.Nodes()[static_cast<std::size_t>(move.mFrom)];
    mText += std::string(kNames[static_cast<std::size_t>(move.mKind)]) + (move.mLeft ? " left " : " right ") + std::to_string(n.mX) + "," + std::to_string(n.mY) + (n.mHalf ? " half" : " full") + " -> " + how + " " +
             std::to_string(x) + "," + std::to_string(y) + (half ? " half" : " full") + " turns " + std::to_string(mTurns) + " takes off " + std::to_string(move.mKind == Kind::eRunJump ? move.mTakeOff : n.mX) + "\n";
}

void MoveProbe::Next(bool whole)
{
    Input().mAutomationInput = 0;
    mAt++;
    mPhase = whole ? Phase::eStand : Phase::eStartAnew;
    mTurns = 0;
    mStill = 0;
}

// He was put in the cell: once he stands there the move begins
void MoveProbe::Stands(const AbeState& abe)
{
    const Move& move = mMoves[mAt];
    const NavNode& n = mMap.Nodes()[static_cast<std::size_t>(move.mFrom)];
    mStill = abe.mMove == ::Bot::Move::eIdle && std::abs(abe.mX - n.mX) <= NavGraph::GridStep(n.mHalf) / 2 && std::abs(abe.mY - n.mY) <= kTurnsToStand ? mStill + 1 : 0;
    if (mStill >= kAtRest)
    {
        mPlayer.Begin(LineOf(move));
        mLineOver = false;
        mHung = false;
        mPhase = Phase::eMoves;
        mTurns = 0;
        mStill = 0;
    }
    else if (mTurns > kTurnsToStand)
    {
        Note(move, "cannot stand there", abe.mX, abe.mY, abe.mHalfScale);
        Next(false);
    }
}

void MoveProbe::Watch(const AbeState& abe)
{
    const Move& move = mMoves[mAt];
    if (abe.mLevel != mLevel || abe.mPath != mPath)
    {
        Note(move, "leaves", abe.mX, abe.mY, abe.mHalfScale);
        Next(false);
        return;
    }
    u32 bits = 0;
    if (!mLineOver)
    {
        // (what the pilot makes of it is no matter: he is watched until he comes to rest, wherever that is)
        mLineOver = mPlayer.Turn(abe, bits) != PilotStatus::eRunning;
    }
    Input().mAutomationInput = bits;
    const bool rests = abe.mMove == ::Bot::Move::eIdle || abe.mMove == ::Bot::Move::eHang || abe.mMove == ::Bot::Move::eCrouch || abe.mMove == ::Bot::Move::eLiftIdle;
    mStill = mLineOver && rests ? mStill + 1 : 0;
    if (abe.mMove == ::Bot::Move::eHang && mStill >= kAtRest && move.mKind != Kind::eDown && !mHung)
    {
        mHung = true; // (his hands are on a ledge: where he comes up is where the move leads)
        mPlayer.Begin({UpFor(kTurnsToComeUp)});
        mLineOver = false;
        mStill = 0;
        return;
    }
    if (abe.mMove == ::Bot::Move::eDead || mStill >= kAtRest || mTurns > kTurnsOfAMove)
    {
        Note(move, abe.mMove == ::Bot::Move::eDead ? "dies" : mStill < kAtRest ? "never rests" : abe.mMove == ::Bot::Move::eHang ? "hangs" : abe.mMove == ::Bot::Move::eIdle ? (mHung ? "pulls up" : "stands") : "is at", abe.mX, abe.mY, abe.mHalfScale);
        Next(mStill >= kAtRest);
    }
}

bool MoveProbe::Step(BaseMap& map, bool betweenFrames)
{
    if (mLoading)
    {
        mLoading = mClean.Loading(map, betweenFrames);
        return true;
    }
    if (map.GetActiveModal())
    {
        mSkipKey = !mSkipKey;
        Input().mAutomationInput = mSkipKey ? static_cast<u32>(InputCommands::eUnPause_OrConfirm) : 0;
        return true;
    }
    if (!betweenFrames)
    {
        return true;
    }
    if (mAt >= mMoves.size() || !GameSide::Now().Abe())
    {
        Input().mAutomationInput = 0;
        return false;
    }
    mTurns++;
    const Move& move = mMoves[mAt];
    const NavNode& node = mMap.Nodes()[static_cast<std::size_t>(move.mFrom)];
    switch (mPhase)
    {
        case Phase::eEmptyThePath:
            mText = "path " + GameView::LevelName(static_cast<s32>(map.mCurrentLevel)) + "/" + std::to_string(map.mCurrentPath) + " " + map.GetPathResourceBlockPtr(static_cast<u32>(map.mCurrentPath))->LayoutHash() + "\n";
            EmptyThePath(map);
            mLevel = static_cast<s32>(map.mCurrentLevel);
            mPath = map.mCurrentPath;
            mPhase = Phase::eKeep;
            break;
        case Phase::eKeep:
            if (Checkpoint::CanSave(map) && Checkpoint::TheDeadAreGone())
            {
                mClean.Save(map);
                mPhase = Phase::eStand;
            }
            break;
        case Phase::eStartAnew:
            mClean.Load(map);
            mLoading = true;
            mPhase = Phase::eStand;
            break;
        case Phase::eStand:
        {
            if (ScreenChanges(map))
            {
                break;
            }
            BinaryPath& path = *map.GetPathResourceBlockPtr(static_cast<u32>(map.mCurrentPath));
            const BinaryPath::CamEntry* camera = path.CameraAt(node.mX / path.Geometry()->mGridWidth, (node.mY - 5) / path.Geometry()->mGridHeight); // packing: on the floor, not under it
            if (!camera || camera->mName.empty())
            {
                Note(move, "no screen there", node.mX, node.mY, node.mHalf);
                Next(true);
                break;
            }
            mScreen = static_cast<s16>(path.CameraNameAsInteger(camera->mName.c_str()));
            if (mScreen != map.mCurrentCamera)
            {
                map.SetActiveCam(map.mCurrentLevel, map.mCurrentPath, mScreen, CameraSwapEffects::eInstantChange_0, {}, 0);
            }
            mPhase = Phase::eWaitForTheScreen;
            break;
        }
        case Phase::eWaitForTheScreen:
            if (ScreenChanges(map))
            {
                break;
            }
            if (mScreen != map.mCurrentCamera)
            {
                // (right after a load the change that was asked for is lost: he would jump on the first screen, and the game puts who leaves it beside THAT one)
                mPhase = Phase::eStand;
                break;
            }
            if (PutHimThere(map, node))
            {
                mPhase = Phase::eStands;
                mTurns = 0;
            }
            else
            {
                Note(move, "no floor there", node.mX, node.mY, node.mHalf);
                Next(true);
            }
            break;
        case Phase::eStands:
            Stands(GameView::ReadAbe(map));
            break;
        case Phase::eMoves:
            Watch(GameView::ReadAbe(map));
            break;
    }
    return true;
}

} // namespace Bot
