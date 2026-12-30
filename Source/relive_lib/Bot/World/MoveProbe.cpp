#include "MoveProbe.hpp"
#include "GameView.hpp"
#include "../../BaseMap.hpp"
#include "../../BinaryPath.hpp"
#include "../../ResourceManager.hpp"
#include "../../Collisions.hpp"
#include "../../SwitchStates.hpp"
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
static const s32 kTurnsOfAKey = 8;   // search: up or down is held as long: enough to begin, too short to go on up from a ledge
static const s32 kFloorsForAGait = 2; // search: a gait is measured on as many floors
static const std::vector<s32> kCellsOfARun = {6, 10}; // search: the shortest way he runs (the pilot walks less), and one longer that is still on one screen
static const s32 kAtRest = 3;        // search: turns at rest that are the end of a move

MoveProbe::MoveProbe(std::unique_ptr<NavGraph> map) : mOwned(std::move(map)), mMap(*mOwned), mMoves(Moves()) {}

std::vector<MoveProbe::Move> MoveProbe::Moves() const
{
    std::vector<Move> moves;
    for (std::size_t i = 0; i < mMap.Nodes().size(); i++)
    {
        const NavNode& n = mMap.Nodes()[i];
        if (n.mRide)
        {
            continue;
        }
        const s32 cell = static_cast<s32>(i);
        for (const bool left : {false, true})
        {
            const s32 beside = mMap.NodeAt(n.mX + (left ? -1 : 1) * NavGraph::GridStep(n.mHalf), n.mY, n.mHalf);
            const bool endOfFloor = beside < 0 || mMap.Nodes()[static_cast<std::size_t>(beside)].mLine != n.mLine;
            endOfFloor ? AddRollsOff(moves, cell, left) : void();
            if (n.mLow) // (where he can not stand a roll is all there is)
            {
                continue;
            }
            moves.push_back({Kind::eHop, left, cell});
            // (up at a way out of the path is no climb: one well there leads to a screen that is none)
            const bool leadsOut = std::any_of(mMap.Exits().begin(), mMap.Exits().end(), [cell](const NavExit& exit) { return exit.mNode == cell; });
            if (!leadsOut)
            {
                moves.push_back({Kind::eUp, left, cell});
            }
            moves.push_back({Kind::eDown, left, cell});
            if (endOfFloor)
            {
                moves.push_back({Kind::eStepOff, left, cell});
            }
        }
    }
    AddGait(moves, Kind::eTurn, {0});
    AddGait(moves, Kind::eRun, kCellsOfARun);
    AddGait(moves, Kind::eWalk, {1, 2});
    AddGait(moves, Kind::eSneak, {1, 2});
    AddWells(moves);
    AddRunJumps(moves);
    // (screen by screen, so that few screens are loaded)
    std::stable_sort(moves.begin(), moves.end(), [this](const Move& a, const Move& b) {
        const auto screen = [this](const Move& m) { return mMap.CameraOf(mMap.Nodes()[static_cast<std::size_t>(m.mFrom)].mX, mMap.Nodes()[static_cast<std::size_t>(m.mFrom)].mY); };
        return screen(a) < screen(b);
    });
    return moves;
}

// Off that end of a floor by a roll, both ways a line plays it
// A roll off that begins where a roll has left him: in the cell before the floor's end, or where he can not stand
bool MoveProbe::IsPutCrouched(const Move& move) const
{
    return move.mKind == Kind::eRollOff && (move.mTakeOff != 0 || mMap.Nodes()[static_cast<std::size_t>(move.mFrom)].mLow);
}

void MoveProbe::AddRollsOff(std::vector<Move>& moves, s32 cell, bool left) const
{
    moves.push_back({Kind::eRollOff, left, cell});
    const s32 before = CellsBack(mMap, cell, left, 1);
    if (before >= 0 && !mMap.Nodes()[static_cast<std::size_t>(before)].mRide)
    {
        moves.push_back({Kind::eRollOff, left, before, mMap.Nodes()[static_cast<std::size_t>(cell)].mX});
    }
    const s32 runUp = CellsBack(mMap, cell, left, kRunUp);
    if (runUp >= 0 && !mMap.Nodes()[static_cast<std::size_t>(runUp)].mLow && !mMap.Nodes()[static_cast<std::size_t>(cell)].mLow)
    {
        moves.push_back({Kind::eRunOff, left, runUp, mMap.Nodes()[static_cast<std::size_t>(cell)].mX});
    }
}

static bool Stays(ReliveTypes type)
{
    return type == ReliveTypes::eLiftPoint || type == ReliveTypes::eTrapDoor || type == ReliveTypes::ePulley;
}

// Nothing of the path is made (again) when its screen comes but what is floor or carries him
void MoveProbe::NothingIsMade(BaseMap& map)
{
    for (auto& camera : map.GetPathResourceBlockPtr(static_cast<u32>(map.mCurrentPath))->GetCameras())
    {
        for (auto& tlv : camera->mTlvs.mTlvs)
        {
            // (destroyed alone: what is marked as made too is made again from a save, QuiksaveAttribute::eClearTlvFlags_1)
            if (!Stays(tlv->mTlvType))
            {
                tlv->mTlvFlags.Clear(relive::TlvFlags::eBit1_Created);
                tlv->mTlvFlags.Set(relive::TlvFlags::eBit2_Destroyed);
            }
        }
    }
}

// Every object of the path but what is floor or carries him goes
void MoveProbe::EmptyThePath(BaseMap& map) const
{
    NothingIsMade(map);
    for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        // (and every creature: a Slog that its spawner has made is not the path's data's, and it would hunt him through all the moves)
        const bool ofThePath = pObj && ((pObj->mBaseGameObjectTlvInfo.IsValid() && pObj->mBaseGameObjectTlvInfo.IsFirstOfTlv()) || pObj->GetIsBaseAliveGameObject());
        if (ofThePath && pObj != GameSide::Now().Abe() && !Stays(pObj->Type()))
        {
            pObj->SetDead(true); // (what the path's data made; the screen, the sound and the pad stay)
        }
    }
}

bool MoveProbe::PutHimThere(BaseMap& map, const NavNode& node, bool crouched) const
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
    crouched ? GameSide::Now().CrouchAbe() : GameSide::Now().StandAbeIdle();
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
                s32 stand = CellsBack(mMap, static_cast<s32>(i), left, cells);
                // (under a low ceiling he can not stand, and yet he runs through there on his feet: the run is begun before it. The Mudomo vault's ender: the jump up to the ledge
                // that every way through needs)
                while (stand >= 0 && mMap.Nodes()[static_cast<std::size_t>(stand)].mLow)
                {
                    stand = CellsBack(mMap, stand, left, 1);
                }
                if (stand >= 0 && !mMap.Nodes()[static_cast<std::size_t>(stand)].mLow) // (where he can not stand he begins no run)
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

// So many cells to the right by each gait (of a turn round: none), on the first floors of each scale that are long enough: nothing about it is of one cell
void MoveProbe::AddGait(std::vector<Move>& moves, Kind gait, const std::vector<s32>& cells) const
{
    s32 floors[2] = {0, 0};
    s32 lastLine = -1;
    for (std::size_t i = 0; i < mMap.Nodes().size(); i++)
    {
        const NavNode& n = mMap.Nodes()[i];
        const s32 cell = static_cast<s32>(i);
        const auto to = [&](s32 count) { return n.mX + count * NavGraph::GridStep(n.mHalf); };
        const s32 last = n.mRide || n.mLow || n.mLine == lastLine ? -1 : CellsBack(mMap, cell, true, cells.back());
        if (last < 0 || mMap.Nodes()[static_cast<std::size_t>(last)].mX != to(cells.back()) || floors[n.mHalf] == kFloorsForAGait)
        {
            continue;
        }
        floors[n.mHalf]++;
        lastLine = n.mLine;
        for (const s32 count : cells)
        {
            moves.push_back({gait, false, cell, to(count)});
        }
        if (gait == Kind::eTurn)
        {
            moves.push_back({gait, true, cell, to(0)});
        }
    }
}

// Into every well the map has a way through, both ways round where it hangs on a switch
void MoveProbe::AddWells(std::vector<Move>& moves) const
{
    for (const NavEdge& edge : mMap.Edges())
    {
        if (edge.mKind != EdgeKind::eWell || mMap.Nodes()[static_cast<std::size_t>(edge.mFrom)].mRide)
        {
            continue;
        }
        // (not where that is out of the path, nor where another of its switch leads out then, for it may throw him into that one: some name a screen the other level has not got)
        const NavFeature& well = mMap.Input().mFeatures[static_cast<std::size_t>(edge.mWell)];
        const std::vector<NavFeature>& all = mMap.Input().mFeatures;
        const auto leadsOut = [&](bool on) { return std::any_of(all.begin(), all.end(), [&](const NavFeature& f) { return f.mSwitch == well.mSwitch && NavGraph::WellLeadsOut(f, on); }) || NavGraph::WellLeadsOut(well, on); };
        if (!leadsOut(false))
        {
            moves.push_back({Kind::eWell, false, edge.mFrom});
        }
        if (well.mSwitch > 1 && !leadsOut(true))
        {
            moves.push_back({Kind::eWellOn, false, edge.mFrom});
        }
    }
}

// The well he is to go into leads where its switch says: it is turned before he goes, and back after the move
void MoveProbe::TurnTheWell(const Move& move)
{
    if (mTurnedSwitch > 1)
    {
        SwitchStates_Set(static_cast<u16>(mTurnedSwitch), static_cast<s8>(mSwitchWas));
    }
    mTurnedSwitch = 0;
    const auto its = std::find_if(mMap.Edges().begin(), mMap.Edges().end(), [&move](const NavEdge& edge) { return edge.mKind == EdgeKind::eWell && edge.mFrom == move.mFrom; });
    const bool well = (move.mKind == Kind::eWell || move.mKind == Kind::eWellOn) && its != mMap.Edges().end();
    const s32 switchId = well ? mMap.Input().mFeatures[static_cast<std::size_t>(its->mWell)].mSwitch : 0;
    if (switchId > 1)
    {
        mMovedThings = true;
        mTurnedSwitch = switchId;
        mSwitchWas = SwitchStates_Get(static_cast<u16>(switchId));
        SwitchStates_Set(static_cast<u16>(switchId), move.mKind == Kind::eWellOn ? 1 : 0);
    }
}

static LineStep StepOf(const Prim& prim)
{
    LineStep one;
    one.mPrim = prim;
    return one;
}

std::vector<LineStep> MoveProbe::LineOf(const Move& move) const
{
    switch (move.mKind)
    {
        case Kind::eHop:
        case Kind::eHopLetGo:
            return {StepOf(Prim::Face(move.mLeft)), StepOf(Prim::Press(Btn::eHop))};
        case Kind::eRollOff: // (their keys are RollsOff's)
        case Kind::eRunOff:
            return {StepOf(Prim::Face(move.mLeft))};
        case Kind::eStepOff:
            return {StepOf(Prim::Face(move.mLeft)), StepOf(Prim::WalkOff(move.mLeft))};
        case Kind::eRunJump:
            return {StepOf(Prim::RunJump(move.mTakeOff, move.mLeft))};
        case Kind::eUp:
        case Kind::eWell:
        case Kind::eWellOn:
            return {StepOf(Prim::Wait(kTurnsOfAKey, Btn::eUp))};
        case Kind::eDown:
            return {StepOf(Prim::Wait(kTurnsOfAKey, Btn::eDown))};
        case Kind::eTurn:
            return {StepOf(Prim::Face(move.mLeft))};
        case Kind::eRun:
        case Kind::eWalk:
        case Kind::eSneak:
            return {StepOf(Prim::MoveTo(move.mTakeOff, move.mKind == Kind::eRun ? Gait::eRun : move.mKind == Kind::eWalk ? Gait::eWalk : Gait::eSneak))};
    }
    return {};
}

void MoveProbe::Note(const Move& move, const char* how, s32 x, s32 y, bool half)
{
    static const char* const kNames[] = {"hop", "off", "runjump", "up", "down", "turn", "run", "walk", "sneak", "well", "wellon", "rolloff", "hoplet", "runoff"}; // (as Kind)
    const NavNode& n = mMap.Nodes()[static_cast<std::size_t>(move.mFrom)];
    mText += std::string(kNames[static_cast<std::size_t>(move.mKind)]) + (move.mLeft ? " left " : " right ") + std::to_string(n.mX) + "," + std::to_string(n.mY) + (n.mHalf ? " half" : " full") + " -> " + how + " " +
             std::to_string(x) + "," + std::to_string(y) + (half ? " half" : " full") + " turns " + std::to_string(mTurns - std::max(0, mStill - 1)) + " takes off " + std::to_string(move.mTakeOff != 0 ? move.mTakeOff : n.mX) +
             (mLandX != 0 ? " lands " + std::to_string(mLandX) + "," + std::to_string(mLandY) : "") + "\n"; // (the turns after the first at rest are the probe's own)
}

void MoveProbe::Next(bool whole)
{
    Input().mAutomationInput = 0;
    mAt++;
    mPhase = whole && !mMovedThings ? Phase::eStand : Phase::eStartAnew;
    mTurns = 0;
    mStill = 0;
    mMovedThings = false;
    mAgain = false;
}

// He was put in the cell: once he stands there and faces the side the move is to (of a turn: the other one) it begins
void MoveProbe::Stands(const AbeState& abe)
{
    const Move& move = mMoves[mAt];
    const NavNode& n = mMap.Nodes()[static_cast<std::size_t>(move.mFrom)];
    const bool left = move.mLeft != (move.mKind == Kind::eTurn);
    if (mPhase == Phase::eFaces)
    {
        u32 bits = 0;
        const bool faced = mPlayer.Turn(abe, bits) != PilotStatus::eRunning;
        Input().mAutomationInput = bits;
        mPhase = faced ? Phase::eStands : mPhase;
        return;
    }
    mStill = abe.mMove == (IsPutCrouched(move) ? ::Bot::Move::eCrouch : ::Bot::Move::eIdle) && std::abs(abe.mX - n.mX) <= NavGraph::GridStep(n.mHalf) / 2 && std::abs(abe.mY - n.mY) <= kTurnsToStand ? mStill + 1 : 0;
    if (mTurns > kTurnsToStand)
    {
        Note(move, n.mLow ? "cannot be put there" : "cannot stand there", abe.mX, abe.mY, abe.mHalfScale); // (under a low ceiling it is the probe that stands him up, not the game that refuses)
        Next(false);
    }
    else if (mStill >= kAtRest && !GameSide::Now().Abe()->GetResMan().IsLoading()) // (put back by a load he may have his pictures yet to come: a hop without them is over in a turn)
    {
        const bool faces = abe.mFacingLeft == left;
        mPlayer.Begin(faces ? LineOf(move) : std::vector<LineStep>{StepOf(Prim::Face(left))});
        mPhase = faces ? Phase::eMoves : Phase::eFaces;
        mTurns = faces ? 0 : mTurns;
        mLineOver = false;
        mHung = false;
        mIsDown = false;
        mRefused = false;
        mInTheAir = false;
        mLandX = 0;
        mLandY = 0;
        mStill = 0;
    }
}

// His hands are on a ledge: up is held until he comes up, as a line does it, and where that is is where the move leads. A climb down goes on down
void MoveProbe::Hangs(const AbeState& abe, u32& bits)
{
    const bool down = mMoves[mAt].mKind == Kind::eDown || mMoves[mAt].mKind == Kind::eHopLetGo;
    mHung = mHung || (abe.Hangs() && !down);
    bits = abe.Hangs() ? (down ? Btn::eDown : Btn::eUp) : bits;
}

bool MoveProbe::IsShown(BinaryPath& path, const BinaryPath::CamEntry* camera) const
{
    return camera && !camera->mName.empty() && std::find(mNoPicture.begin(), mNoPicture.end(), static_cast<s32>(path.CameraNameAsInteger(camera->mName.c_str()))) == mNoPicture.end();
}

// He goes out of the path, or off its screens: the move is over before the game has the next path in (a door asks there for the one it leads to)
MoveProbe::Gone MoveProbe::GoesOut(BaseMap& map, const AbeState& abe) const
{
    const bool anotherPath = abe.mLevel != mLevel || abe.mPath != mPath || map.mCurrentPath != mPath || static_cast<s32>(map.mCurrentLevel) != mLevel || map.mNextPath != mPath
                          || static_cast<s32>(map.mNextLevel) != mLevel;
    if (anotherPath || abe.mThrough == Through::eDoor)
    {
        return Gone::eLeaves;
    }
    // (out of a well he flies over the top of the screen, where the path may have none, and comes down again)
    if (mMoves[mAt].mKind == Kind::eWell || mMoves[mAt].mKind == Kind::eWellOn)
    {
        return Gone::eNo;
    }
    BinaryPath& path = *map.GetPathResourceBlockPtr(static_cast<u32>(mPath));
    const BinaryPath::CamEntry* camera = abe.mX < 0 || abe.mY < 0 ? nullptr : path.CameraAt(abe.mX / path.Geometry()->mGridWidth, abe.mY / path.Geometry()->mGridHeight);
    return IsShown(path, camera) ? Gone::eNo : Gone::eOffTheScreens;
}

// The keys of a roll off: from a stand down until he is crouched, then (and from the crouch he was put in) the way, until he is off the floor or his hands are on a
// ledge; of a run off: the way and the run key until then. True: they are over
bool MoveProbe::RollsOff(const AbeState& abe, u32& bits)
{
    const Move& move = mMoves[mAt];
    const NavNode& from = mMap.Nodes()[static_cast<std::size_t>(move.mFrom)];
    const s32 end = move.mTakeOff != 0 ? move.mTakeOff : from.mX;
    const bool runs = move.mKind == Kind::eRunOff;
    if (!mIsDown && !runs && !IsPutCrouched(move))
    {
        mIsDown = abe.mMove == ::Bot::Move::eCrouch;
        mRefused = !mIsDown && mTurns > kTurnsToStand / 2; // (down has him crouched long before, where it crouches him at all)
        bits = mIsDown ? 0 : Btn::eDown;
        return mRefused;
    }
    const bool off = abe.mMove == ::Bot::Move::eAir || !abe.mOnGround || abe.Hangs() || mInTheAir;
    // (still on the floor some cells past its end cell, or after turns enough for thrice the way: it is no way off that floor)
    mRefused = !off && ((abe.mX - end) * (move.mLeft ? -1 : 1) > kRunUp * NavGraph::GridStep(from.mHalf) || mTurns > kTurnsToStand);
    bits = off || mRefused ? 0 : (move.mLeft ? Btn::eLeft : Btn::eRight) | (runs ? Btn::eRun : 0);
    return off || mRefused;
}

// The move is over: what came of it, and the same hop once more with his hands let go where they caught a ledge
void MoveProbe::Ends(const AbeState& abe)
{
    const Move move = mMoves[mAt];
    const bool dead = abe.mMove == ::Bot::Move::eDead;
    // (still falling when the longest fall there is would be over: he is out of the world, where the path has nothing)
    const char* how = dead ? "dies" : mRefused ? "does not begin" : mStill < kAtRest ? (abe.mMove == ::Bot::Move::eAir ? "off the screens" : "never rests") : abe.mMove == ::Bot::Move::eHang ? "hangs" : abe.mMove == ::Bot::Move::eIdle ? (mHung ? "pulls up" : "stands") : "is at";
    Note(move, how, abe.mX, abe.mY, abe.mHalfScale);
    if (move.mKind == Kind::eHop && mHung && !dead)
    {
        mMoves.insert(mMoves.begin() + static_cast<std::ptrdiff_t>(mAt) + 1, {Kind::eHopLetGo, move.mLeft, move.mFrom});
    }
    Next(mStill >= kAtRest && !mRefused);
}

void MoveProbe::Watch(BaseMap& map, const AbeState& abe)
{
    const Move& move = mMoves[mAt];
    const Gone gone = GoesOut(map, abe);
    if (gone != Gone::eNo)
    {
        Note(move, gone == Gone::eLeaves ? "leaves" : "off the screens", abe.mX, abe.mY, abe.mHalfScale);
        Next(false);
        return;
    }
    mMovedThings = mMovedThings || GameSide::Now().Abe()->BaseAliveGameObject_PlatformId.IsValid();
    // (put back by a load he now and then has no pictures of the hop yet: it is over in a turn, and short (he crouches for longer than a key is held before he is off his cell). That is no hop of the game's: once more, from the start)
    const bool hops = move.mKind == Kind::eHop || move.mKind == Kind::eHopLetGo;
    if (hops && abe.mX != mMap.Nodes()[static_cast<std::size_t>(move.mFrom)].mX && mTurns < kTurnsOfAKey && !mAgain)
    {
        mAgain = true;
        Input().mAutomationInput = 0;
        mPhase = Phase::eStartAnew;
        mTurns = 0;
        mStill = 0;
        return;
    }
    u32 bits = 0;
    if (!mLineOver)
    {
        // (what the pilot makes of it is no matter: he is watched until he comes to rest, wherever that is)
        mLineOver = GoesOffByItsOwnKeys(move.mKind) ? RollsOff(abe, bits) : mPlayer.Turn(abe, bits) != PilotStatus::eRunning;
    }
    Hangs(abe, bits);
    Input().mAutomationInput = bits;
    const bool lands = mInTheAir && abe.mMove != ::Bot::Move::eAir && abe.OnHisFeet();
    mLandX = lands ? abe.mX : mLandX;
    mLandY = lands ? abe.mY : mLandY;
    mInTheAir = abe.mMove == ::Bot::Move::eAir || (mInTheAir && !lands);
    const bool rests = abe.mMove == ::Bot::Move::eIdle || abe.mMove == ::Bot::Move::eHang || abe.mMove == ::Bot::Move::eCrouch || abe.mMove == ::Bot::Move::eLiftIdle;
    mStill = mLineOver && rests ? mStill + 1 : 0;
    if (abe.mMove == ::Bot::Move::eDead || mStill >= kAtRest || mTurns > kTurnsOfAMove || mRefused)
    {
        Ends(abe);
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
            for (auto& camera : map.GetPathResourceBlockPtr(static_cast<u32>(map.mCurrentPath))->GetCameras())
            {
                const s32 number = camera->mName.empty() ? -1 : static_cast<s32>(map.GetPathResourceBlockPtr(static_cast<u32>(map.mCurrentPath))->CameraNameAsInteger(camera->mName.c_str()));
                if (number >= 0 && !GameSide::Now().Abe()->GetResMan().HasCam(map.mCurrentLevel, static_cast<u32>(map.mCurrentPath), static_cast<u32>(number)))
                {
                    mNoPicture.push_back(number);
                }
            }
            mLevel = static_cast<s32>(map.mCurrentLevel);
            mPath = map.mCurrentPath;
            mPhase = Phase::eKeep;
            break;
        case Phase::eKeep:
            if (Checkpoint::CanSave(map) && Checkpoint::TheDeadAreGone())
            {
                NothingIsMade(map); // (a creature that is taken away unhurt has its place in the path's data ask for another: Path::TLV_Reset)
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
            // (nor one the data has no picture of: the game can not show it)
            if (!IsShown(path, camera))
            {
                mLandX = 0; // (no move was made: where the move before it landed is not this one's)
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
            TurnTheWell(move);
            if (PutHimThere(map, node, IsPutCrouched(move)))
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
        case Phase::eFaces:
            Stands(GameView::ReadAbe(map));
            break;
        case Phase::eMoves:
            Watch(map, GameView::ReadAbe(map));
            break;
    }
    return true;
}

} // namespace Bot
