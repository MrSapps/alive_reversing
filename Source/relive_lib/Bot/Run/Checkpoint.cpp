#include "../Bot.hpp"
#include "../OpenPiece.hpp"
#include "../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../ThrowArc.hpp"
#include "../../BaseMap.hpp"
#include "../../GameType.hpp"
#include "../../logger.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../Actions/Use/DrillShelter.hpp"
#include "../Moves/GoTo.hpp"
#include "BotHelpers.hpp"
#include "../../data_conversion/relive_tlvs.hpp"

namespace Bot {

bool Bot::MineNearSave() const
{
    const s32 node = AbeNode();
    return node >= 0 && GoToTask::MinesClearFor(mKnow->mNav, mBombCycle, node, 0, kMineSaveClear) <= kMineSaveClear;
}

s32 Bot::AbeNode() const
{
    if (!mKnow || !mAbe.mValid)
    {
        return -1;
    }
    s32 foot = mKnow->mNav.NodeAt(mAbe.mX, mAbe.mY, mAbe.mHalfScale, 8);
    // (AO: stood on the ground past the end cell of a floor, by the screen's edge, where a way into the path puts him: the
    // nearest cell of that floor on his screen, within two cells. Scrabania's path 6, come back in from path 7 riding at
    // 6809,796, 50 past the cell of 6759: "Abe isn't on a floor the nav graph knows", stuck.)
    if (foot < 0 && !mIsAe && mAbe.mOnGround && mAbe.mMove == Move::eIdle)
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 step = NavGraph::GridStep(mAbe.mHalfScale);
        for (s32 d = step; foot < 0 && d <= 2 * step; d += step)
        {
            for (const s32 x : {mAbe.mX - d, mAbe.mX + d})
            {
                const s32 n = foot < 0 ? nav.NodeAt(x, mAbe.mY, mAbe.mHalfScale, 8) : -1;
                foot = n >= 0 && nav.CameraOf(nav.Nodes()[n].mX, nav.Nodes()[n].mY - 5) == nav.CameraOf(mAbe.mX, mAbe.mY - 5) ? n : foot;
            }
        }
    }
    // (riding, he is in the riding twin of the cell)
    return mAbe.mRiding && foot >= 0 ? mKnow->mNav.Nodes()[foot].mTwin : foot;
}

// (AO: a Slog that is awake, after him or waking, on the floor of the cell `to` and within eight cells of it: a danger at a bird portal's landing)
bool Bot::DangerAtLanding(const NavGraph& nav, const std::vector<SlogAt>& slogs, s32 to)
{
    const NavNode& dest = nav.Nodes()[static_cast<std::size_t>(to)];
    for (const SlogAt& slog : slogs)
    {
        if ((!slog.mAsleep || slog.mWaking || slog.mChasing) && slog.mHalf == (dest.mHalf != 0) && std::abs(slog.mY - dest.mY) <= 40 && std::abs(slog.mX - dest.mX) <= 8 * NavGraph::GridStep(dest.mHalf != 0))
        {
            return true;
        }
    }
    return false;
}

// (AO: through a bird portal, any cell within two of where it is built to let him out on that floor (the cell `to`))
bool Bot::NearPortalLanding(const NavGraph& nav, s32 to, s32 n)
{
    const NavNode& dest = nav.Nodes()[static_cast<std::size_t>(to)];
    const NavNode& c = nav.Nodes()[static_cast<std::size_t>(n)];
    return c.mLine == dest.mLine && std::abs(c.mX - dest.mX) <= 2 * NavGraph::GridStep(dest.mHalf != 0);
}

// (AO: a refuge run through a zone: the cell `from`, or any cell of its floor from there on to the take-off of the running jump `jump`)
bool Bot::ZoneRunStartCell(const NavGraph& nav, s32 from, s32 jump, s32 n)
{
    const s32 nodes = static_cast<s32>(nav.Nodes().size());
    const bool ok = from >= 0 && jump >= 0 && jump < static_cast<s32>(nav.Edges().size()) && from < nodes && n >= 0 && n < nodes;
    if (n == from)
    {
        return true;
    }
    if (!ok)
    {
        return false;
    }
    const NavNode& c = nav.Nodes()[static_cast<std::size_t>(n)];
    const s32 line = nav.Nodes()[static_cast<std::size_t>(from)].mLine;
    const s32 x0 = nav.Nodes()[static_cast<std::size_t>(from)].mX;
    const s32 x1 = nav.Nodes()[static_cast<std::size_t>(nav.Edges()[static_cast<std::size_t>(jump)].mFrom)].mX;
    const s32 dir = x1 - x0 >= 0 ? 1 : -1;
    return c.mLine == line && (c.mX - x0) * dir >= 0 && (c.mX - x1) * dir <= 0;
}

std::vector<u32> Bot::AoFailedRescuesLeft(const World& world, const std::map<std::string, s32>& failed, const std::function<bool(u32)>& goable)
{
    std::vector<u32> left;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon || e.mGone || e.mRingGiver)
        {
            continue;
        }
        if (goable(e.mId))
        {
            continue;
        }
        const std::string tag = "Rescue Mudokon#" + std::to_string(e.mId) + " ";
        for (const auto& f : failed)
        {
            if (f.first.rfind(tag, 0) == 0)
            {
                left.push_back(e.mId);
                break;
            }
        }
    }
    return left;
}

Bot::NoWindowStops Bot::NoWindowStopsNow(const NavGraph& nav, const World& world, const NavEdge& e, s32 x, s32 y)
{
    NoWindowStops s;
    s.mSligs = OpenSligKey(world, nav.Nodes()[static_cast<std::size_t>(e.mTo)]);
    s.mSwitches.assign(world.mSwitches, world.mSwitches + 256);
    s.mItems = world.mRocks + world.mAeThrowablesOut;
    s.mAbeX = x;
    s.mAbeY = y;
    return s;
}

bool Bot::NoWindowMarkHolds(const std::map<std::pair<s32, s32>, NoWindowStops>& marks, const NavGraph& nav, const World& world, const NavEdge& e, s32 x, s32 y)
{
    const auto it = marks.find({e.mFrom, e.mTo});
    return it != marks.end() && it->second.Holds(NoWindowStopsNow(nav, world, e, x, y));
}

void Bot::MarkNoWindow(const NavEdge& e)
{
    mNoWindow[{e.mFrom, e.mTo}] = NoWindowStopsNow(mKnow->mNav, mWorld, e, mAbe.mX, mAbe.mY);
}

bool Bot::SaveWaitsForCover(bool ae, bool watched, bool doorSave, bool hidden, s32 abeY, bool half, const std::vector<const SligAt*>& awake)
{
    return ae && watched && !doorSave && !SaveInCover(hidden, abeY, half, awake);
}

bool Bot::SaveInCover(bool hidden, s32 abeY, bool half, const std::vector<const SligAt*>& awake)
{
    if (hidden)
    {
        return true;
    }
    // (off the height of every one of his scale: it sees what is on its own floor; a floor 100 over it is not)
    for (const SligAt* slig : awake)
    {
        if (slig->mHalf == half && std::abs(slig->mY - abeY) * (half ? 2 : 1) <= 60)
        {
            return false;
        }
    }
    return true;
}

// (AO and AE, saving them: every Mudokon who is saved is named in the log, the led ones and those who go into an open bird portal by themselves: the count
// alone made the rescue of a group read as one. The Mudokons of this path gone since the last pass, with none killed, are the ones saved when the
// count rises; the count and the leaving may come in either order, so each waits for the other for a few hundred frames.)
void Bot::NameRescued()
{
    const s32 path = mAbe.mLevel * 1000 + mAbe.mPath;
    if (mMudsAlivePath != path)
    {
        mMudsLeft.clear();
        mRescuePending = 0;
    }
    if (mWorld.mKilled == mLastKilled && mMudsAlivePath == path)
    {
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && e.mGone && mMudsAlive.count(e.mId) != 0)
            {
                mMudsLeft.push_back({e.mId, mAbe.mFrame});
            }
        }
    }
    // (not the count a save or a path comes in with: nothing of the path is known before the first pass has seen it)
    if (mWorld.mRescued > mLastRescued && mMudsAlivePath == path)
    {
        mRescuePending += mWorld.mRescued - mLastRescued;
        mRescuePendingSince = mAbe.mFrame;
    }
    while (mRescuePending > 0 && !mMudsLeft.empty())
    {
        Log("rescued: Mudokon#" + std::to_string(mMudsLeft.front().first));
        mMudsLeft.erase(mMudsLeft.begin());
        mRescuePending--;
    }
    // (one that left and was not counted, or counted and not seen leaving, is let go of after a while)
    mMudsLeft.erase(std::remove_if(mMudsLeft.begin(), mMudsLeft.end(), [this](const std::pair<u32, s32>& m)
                                   { return m.second > mAbe.mFrame || mAbe.mFrame - m.second > 400; }),
                    mMudsLeft.end());
    if (mRescuePending > 0 && (mRescuePendingSince > mAbe.mFrame || mAbe.mFrame - mRescuePendingSince > 400))
    {
        Log("rescued: " + std::to_string(mRescuePending) + " Mudokons not seen leaving");
        mRescuePending = 0;
    }
}

// AE, saving them: an awake Slog that can't get to him: nothing it walks (or hops, at its own height) along from where it is
// comes within a leap of where he stands. The Mudanchee trial's path 10: the Slogs left on the ledge at 598,359 and the
// floor under it, awake for good, kept every save off the whole of the path, and the deaths at its ghost locks went back
// to path 9, its Scrab and Fleeches crossed again each time (152 deaths in one run).
static bool SlogCantReach(const NavGraph& nav, const World& world, const SlogAt& slog, s32 x, s32 y, bool half)
{
    const s32 from = nav.NodeAt(slog.mX, slog.mY, half, 30);
    const s32 at = nav.NodeAt(x, y, half, 20);
    if (from < 0 || at < 0)
    {
        return false;
    }
    const std::vector<NavNode>& nodes = nav.Nodes();
    std::vector<std::vector<s32>> out(nodes.size());
    for (const NavEdge& e : nav.Edges())
    {
        const bool level = std::abs(nodes[e.mFrom].mY - nodes[e.mTo].mY) <= 30;
        if (!(e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll || (level && (e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump))))
        {
            continue;
        }
        s32 sw = 0;
        s32 open = 0;
        if (nav.Condition(e, &sw, &open) && world.Switch(sw) != open)
        {
            continue;
        }
        out[e.mFrom].push_back(e.mTo);
    }
    std::vector<char> seen(nodes.size(), 0);
    std::vector<s32> todo{from};
    seen[from] = 1;
    while (!todo.empty())
    {
        const s32 n = todo.back();
        todo.pop_back();
        if (n == at || (std::abs(nodes[n].mX - x) < 150 && std::abs(nodes[n].mY - y) < 200))
        {
            return false;
        }
        for (const s32 to : out[n])
        {
            if (!seen[to])
            {
                seen[to] = 1;
                todo.push_back(to);
            }
        }
    }
    return true;
}

bool Bot::NoWaitForFirstSave(const NavGraph& nav, const std::vector<SligAt>& sligs, const std::vector<SlogAt>& slogs, s32 x, s32 y, bool half)
{
    for (const SlogAt& slog : slogs)
    {
        if (SlogHoldsSaveOff(slog, x, y))
        {
            return true;
        }
    }
    const s32 cam = nav.CameraOf(x, y - 5);
    for (const SligAt& slig : sligs)
    {
        if (!slig.mAsleep && !slig.mPossessed && slig.mSeen && slig.mHalf == half && cam >= 0 && nav.CameraOf(slig.mX, slig.mY - 5) == cam)
        {
            return true;
        }
    }
    return false;
}

bool Bot::NoWaitForFirstSaveForWhatMoves(bool riding, const std::vector<BombCycle::Seen>& bombs, s32 x, s32 y, bool half)
{
    if (riding)
    {
        return true;
    }
    for (const BombCycle::Seen& bomb : bombs)
    {
        // (on his screen: within a screen's width and a floor's height of him, at his scale)
        if (bomb.mHalf == half && std::abs(bomb.mX / 256 - x) < 640 && std::abs(bomb.mY / 256 - y) < 260)
        {
            return true;
        }
    }
    return false;
}

void Bot::MaybeCheckpoint(BaseMap& map)
{
    // (AE, saving them: in a path off the way gone into by an express well that a switch turns to it (ExitAllowed): a secret
    // as one gone into by a bird portal is (mSecretPortal), with its deaths counted over every time it is gone into. The
    // Mudomo vault's path 14, Secret 16: Abe lands in a pit that rocks fall into 420 frames on, and only the Paramite's ring
    // lets him out; a save in it, or after the plate of camera 9 that drops rocks on the Mudokons 300 frames on, was one he
    // could die from for good.)
    if (mIsAe && SavesMudokons() && mSecretPortal < 0 && mSideTripWellPath >= 0 && mAbe.mLevel * 1000 + mAbe.mPath == mSideTripWellPath)
    {
        const s32 path = mSideTripWellPath;
        mSideTripWellPath = -1;
        std::set<u32> muds;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && !e.mGone && mSecretsGivenUp.count({path, e.mId}) == 0)
            {
                muds.insert(e.mId);
            }
        }
        if (!muds.empty())
        {
            mSecretMuds = muds;
            mSecretPortal = kSecretByWell;
            mSecretPath = path;
            mSecretDeaths = mSecretPathDeaths[path];
            Log("into a path off the way by a well: no saves until its " + std::to_string(muds.size()) + " Mudokons are saved; given up on after 3 deaths in it (" + std::to_string(mSecretDeaths) + " so far)");
        }
    }
    // (AE, saving them: one at the door of a secret gone into by the wells, mSecretDoorSave, while he is still there)
    const bool doorSave = mSecretDoorSave && mSecretPortal >= 0 && mSecretByWells && mIsAe && SavesMudokons() && mAbe.mLevel * 1000 + mAbe.mPath == mSecretPath &&
                          std::abs(mAbe.mX - mSecretDoorX) <= 30 && std::abs(mAbe.mY - mSecretDoorY) <= 30 && mAbe.mFrame - mSecretDoorFrame < 60;
    if (!doorSave)
    {
        mSecretDoorSave = false;
    }
    // (AE, saving them: none in a secret gone into by a bird portal past a Scrab, mSecretPortal)
    if (mSecretPortal >= 0 && !doorSave)
    {
        bool left = false;
        for (const Entity& e : mWorld.mEntities)
        {
            left = left || (e.mKind == EntityKind::eMudokon && !e.mGone && mSecretMuds.count(e.mId) != 0);
        }
        // (AE, saving them: nor, its Mudokons saved, until he is out of it too, off its screens' column, when it was gone
        // into past a Scrab: a save on the way out was one he died from for good when Fleeches let out in it sat on that
        // way, the Mudanchee hub's Secret 13 (h4: two of them at 837,1240, the foot of the climb out; 22 deaths, then no
        // way out known). Died on the way out, it is gone back to before the secret, and given up after 3 such deaths.)
        const bool inArea = mIsAe && SavesMudokons() && mSecretDashPath == mSecretPath && mAbe.mX / 375 == mSecretOutX / 375 && mAbe.mY > mSecretOutY - 260;
        if ((left || inArea) && mAbe.mLevel * 1000 + mAbe.mPath == mSecretPath)
        {
            return;
        }
        Log("out of the secret, or its Mudokons saved: saves again");
        mSecretPortal = -1;
    }
    // Standing or crouched only: a save taken hanging from a ledge or holding a lift's rope didn't come back right
    // (looking ahead it is taken hanging too, and with Sligs about: a save nothing gets on from is found out by
    // the tries from it, and the one before it gone back to)
    // (AE, saving them: looking ahead given up in this path comes back, at a save somewhere new)
    if (mAuto && mIsAe && SavesMudokons() && TakeLookBack(mAbe.mLevel * 1000 + mAbe.mPath, mAbe.mX, mAbe.mY))
    {
        Log("a save somewhere new in this path: looking ahead again");
    }
    const bool look = mAuto && LookNow();
    const bool hung = look && mAbe.mMove == Move::eHang;
    // In a Glukkon it is the Glukkon that has to stand, with no Slog awake near it and no drill going over its
    // floor: those are clocks that run out on it. (The Executive Office of Bonewerkz: four levers, each with its
    // Slogs and drills, and Director Phleg lost at any of them is the whole office over again.)
    const GlukkonAt* in = nullptr;
    for (const GlukkonAt& g : mWorld.mGlukkons)
    {
        in = g.mPossessed ? &g : in;
    }
    // (AE, saving them, the Brewery's path 15, Secret 27: not in the open with an awake Slig of his floor within 450, on his screen
    // or not: gone back to from a death, the tries from 862 and 812 out of the shadows were shot again and again, 47 deaths in
    // 25,000 frames, b20 p15d)
    if (!in && mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 15 && mKnow)
    {
        const s32 node = AbeNode();
        bool near = false;
        for (const SligAt& slig : mWorld.mSligs)
        {
            near = near || (!slig.mAsleep && !slig.mPossessed && slig.mHalf == mAbe.mHalfScale && std::abs(slig.mY - mAbe.mY) <= 10 && std::abs(slig.mX - mAbe.mX) <= 450);
        }
        if (near && (node < 0 || !mKnow->mNav.Nodes()[node].mHidden || mAbe.mMove != Move::eIdle))
        {
            return;
        }
    }
    if (in)
    {
        if (in->mMotion != 0)
        {
            return;
        }
        for (const SlogAt& slog : mWorld.mSlogs)
        {
            if (!slog.mAsleep && std::abs(slog.mX - in->mX) < 400 && std::abs(slog.mY - in->mY) < 200)
            {
                return;
            }
        }
        for (const SweepAt& sweep : mWorld.mSweeps)
        {
            if (sweep.mPhase != 0 && sweep.mY2 <= in->mY && sweep.mY2 >= in->mY - 180 && (!sweep.mVertical || std::abs((sweep.mX1 + sweep.mX2) / 2 - in->mX) <= 40))
            {
                return;
            }
        }
        // (nor with a Slig at a lever for it, or Slogs still to come out at it)
        for (const SligAt& slig : mWorld.mSligs)
        {
            if (slig.mMotion == 45 && std::abs(slig.mY - in->mY) <= 30 && std::abs(slig.mX - in->mX) < 400)
            {
                return;
            }
        }
        for (std::size_t i = 0; i < mWorld.mSlogSpawners.size(); i++)
        {
            if (mWorld.Switch(mWorld.mSlogSpawners[i][2]) != 0 && !(i < mWorld.mSlogSpawnersSpent.size() && mWorld.mSlogSpawnersSpent[i]) && std::abs(mWorld.mSlogSpawners[i][1] - in->mY) <= 30)
            {
                return;
            }
        }
    }
    else if (!hung && ((mAbe.mMove != Move::eIdle && mAbe.mMove != Move::eCrouch) || !mAbe.mOnGround))
    {
        return;
    }
    if (mAbe.mTransition || mHold > 0 || !Checkpoint::CanSave(map))
    {
        return;
    }
    // (AO: nor where a moving bomb may come onto him before he can get out of its way: every try from such a save dies
    // there, and six deaths from it go back to the save before. Scrabania's path 9, the ring Mudokon's room, a save 47
    // frames before the mine came: five deaths from it, back to the path's first save, and the code to give all over again.)
    if (!mIsAe && mKnow && mBombCycle.Any() && MineNearSave())
    {
        return;
    }
    // (AE, saving them: nor while a task holds them: a death after a save made with Mudokons in tow, or as he stands for a Mudokon
    // with a Slig of the floor awake on his screen, goes back to where it is past mending. Brewery 6's blind lead, 15's ring, nec/f_m10, f_m11)
    if (mIsAe && SavesMudokons())
    {
        if (CheckpointsHeld(mAbe.mFrame, mHoldCheckpointsUntil))
        {
            return;
        }
        if (mGoalStandFrames > 0 && mKnow)
        {
            const s32 camW = mKnow->mNav.Input().mCamW;
            for (const SligAt& slig : mWorld.mSligs)
            {
                if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == mAbe.mHalfScale && std::abs(slig.mY - mAbe.mY) <= 10 && std::abs(slig.mX / camW - mAbe.mX / camW) <= 1)
                {
                    return;
                }
            }
        }
    }
    // (AO: nor on the floor of a loose Scrab near him: the tries from such a save are all lost the same way. The
    // Scrabanian Temple's path 6, saved standing on the floor at 797 on the way to the bells, the Scrab of 4436
    // coming: five tries from it, each dead at the ledge he jumped for.)
    // (one out of its reach is no matter: the Scrabanian Temple's door 8, saved in the alcove behind the stone wall
    // with the Scrab on the lift by it, gone back to when the first way from there failed)
    if (!IsAe() && mKnow)
    {
        for (const ScrabAt& scrab : mWorld.mScrabs)
        {
            if (!scrab.mPossessed && !scrab.mFighting && scrab.mHalf == mAbe.mHalfScale && std::abs(scrab.mY - mAbe.mY) <= 30 && std::abs(scrab.mX - mAbe.mX) < 640 &&
                Domain::ScrabReaches(mKnow->mNav, mWorld, mAbe.mX, mAbe.mY, mAbe.mHalfScale, true, nullptr, nullptr, nullptr, true))
            {
                return;
            }
            // (nor one on a ledge just over him, that comes down on him: the Scrabs' nest, saved at 1389 under the one of
            // 1316,2138, and every try from there went the same way, twelve deaths to the end of the run)
            const s32 over = (mAbe.mY - scrab.mY) * (mAbe.mHalfScale ? 2 : 1);
            if (!scrab.mPossessed && !scrab.mFighting && scrab.mHalf == mAbe.mHalfScale && over > 30 && over <= 150 && std::abs(scrab.mX - mAbe.mX) * (mAbe.mHalfScale ? 2 : 1) < 200)
            {
                return;
            }
        }
    }
    bool watched = false;
    std::vector<const SligAt*> awake;
    for (const SligAt& slig : mWorld.mSligs)
    {
        const bool on = look && !slig.mPossessed && !slig.mAsleep && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5);
        watched = watched || on;
        if (on)
        {
            awake.push_back(&slig);
        }
    }
    // (AE: with a Slig awake on his screen a save is made only in cover: the tries from one made in the open are all lost the same
    // way, and 8 of them kept 240 frames of it. The Barracks' path 1, the boom machine's room: every save in reach was taken 2 to
    // 107 frames before the same death. The newest save is then the shadow he left, and the tries from it move the moment he
    // leaves it.)
    {
        const s32 at = AbeNode();
        if (SaveWaitsForCover(IsAe(), watched, doorSave, at >= 0 && mKnow->mNav.Nodes()[at].mHidden, mAbe.mY, mAbe.mHalfScale, awake))
        {
            return;
        }
    }
    if (!mCheckpoints.empty() && mAbe.mFrame - mLastCheckpointFrame < (watched ? kCheckpointEveryFramesWatched : kCheckpointEveryFrames) && !doorSave)
    {
        return;
    }
    // (but not hurt, nor just after: what hurt him may not be done)
    if (look && !mTolerant && !mProfile.mHurtOk && (mAbe.mHealthFp < 0x10000 || (mLastHurtFrame != 0 && mAbe.mFrame - mLastHurtFrame < 60)))
    {
        return;
    }
    // (AE, every Mudokon to save: nor with a Fleech after him. A Fleech does not give him up within 750 px and
    // 260 px of it, so a save made with one after him is made in the middle of the race it is running: the Mudanchee
    // vault's path 2, saved on the way back to its second lock 9 frames before the last place to turn back, died,
    // and from there no way to lead them off was left, then or ever after: stuck.)
    if (IsAe() && SavesMudokons())
    {
        // (not those still shut in under a wall that flashes, Domain::WallFleeches, with him off their floor: neither its
        // foot switch's clocks nor the gate beyond them set going yet. Secret 14: the three behind its gates at 1240 had
        // no save made from the bird portal's landing at 862,1140 on, so every death went back to before the portal, and
        // after one such rewind he walked to and fro by it for good, never crossing)
        std::vector<Domain::WallFry> penned;
        for (const Entity& lever : mKnow ? mWorld.mEntities : NoneOf<Entity>())
        {
            Domain::WallFry fry;
            if (lever.mKind == EntityKind::eLever && lever.mOp == 2 && Domain::WallFleeches(mKnow->mNav, mWorld, lever, &fry) && !(fry.mPlate > 1 && mWorld.Switch(fry.mPlate, true) != 0) &&
                !(fry.mFarLever != 0 && mWorld.Switch(fry.mFarSwitch, true) != 0) && std::abs(mAbe.mY - fry.mFloorY) > 30)
            {
                penned.push_back(fry);
            }
        }
        for (const RockAt& f : mWorld.mFleechesAwake)
        {
            const s32 scale = f.mHalf ? 2 : 1;
            bool shutIn = false;
            for (const Domain::WallFry& fry : penned)
            {
                shutIn = shutIn || (std::abs(f.mY - fry.mFloorY) <= 30 && std::abs(f.mX - (fry.mBeamX1 + fry.mBeamX2) / 2) <= 500);
            }
            if (f.mChasing && !shutIn && f.mHalf == mAbe.mHalfScale && std::abs(f.mX - mAbe.mX) * scale < 750 && std::abs(f.mY - mAbe.mY) * scale < 260)
            {
                return;
            }
        }
    }
    // Nor with a Slog awake and near: it would be saved with its teeth in him
    // (unless a task asked for one now, Bot::SaveSoon, with it shut in under him)
    const bool saveSoon = mIsAe && SavesMudokons() && mAbe.mFrame <= mSaveSoonUntil;
    for (const SlogAt& slog : mWorld.mSlogs)
    {
        if (!saveSoon && SlogHoldsSaveOff(slog, mAbe.mX, mAbe.mY) &&
            !(mIsAe && SavesMudokons() && mKnow && SlogCantReach(mKnow->mNav, mWorld, slog, mAbe.mX, mAbe.mY, mAbe.mHalfScale)))
        {
            return;
        }
    }
    // Not with a Slig awake on the screen: the next moment may be Abe's last, and a checkpoint is a promise that
    // there's a way on from it
    // Nor with one asleep there (what wakes it may already be on its way), nor with a laughing Mudokon in tow
    for (const SligAt& slig : mWorld.mSligs)
    {
        // (in a Glukkon he is in his trance where the bot chose to be for it)
        // (nor where he stands hidden from one that walks its beat and has not seen him: a path of shadows under
        // an orb has no screen without a Slig, and a death at its end was all of it over again)
        const s32 at = AbeNode();
        const bool unseen = at >= 0 && mAbe.mMove == Move::eIdle && mKnow->mNav.Nodes()[at].mHidden && (slig.mMotion == 0 || slig.mMotion == 2 || slig.mMotion == 5);
        if (!saveSoon && !look && !in && !unseen && !slig.mPossessed && mKnow->mNav.CameraOf(slig.mX, slig.mY - 5) == mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5))
        {
            return;
        }
    }
    // (only where there are Sligs for the laughing to wake: Zulag 13's corridor has none, and with wired Mudokons
    // in tow the whole of it, no saves in it made every death all of it over again)
    bool sligs = false;
    for (const SligAt& slig : mWorld.mSligs)
    {
        sligs = sligs || !slig.mPossessed;
    }
    for (const Entity& e : mWorld.mEntities)
    {
        if (sligs && e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing && e.mMood == MudMood::eWired)
        {
            return;
        }
    }
    // AE, saving them: nor while he crouches in a corner under a drill for Fleeches (DrillShelterTask): the Fleeches come down at the
    // drills' phase of the moment they were set loose, so a save made inside the corner replays the same death every try. The Mudomo vault's
    // path 15: eight deaths at f=238515 from saves of 238225..238317. Deaths there go back to before they were set loose, and the retries
    // set them loose later each time (RetryDelay): another phase.
    if (NoSaveInShelter(IsAe(), SavesMudokons(), dynamic_cast<const DrillShelterTask*>(mTask.get()) != nullptr || dynamic_cast<const DrillShelterTask*>(mReflex.get()) != nullptr))
    {
        return;
    }
    // AE, saving them: nor with the Fleeches under a wall that flashes let loose (Domain::WallFleeches: its foot
    // switch's clocks going, or the gate beyond them open) and alive. The gates by the Mudokons open on their clocks,
    // and a save from then on was one a Mudokon always died from, gone back to for good (Secret 14, the fourth
    // Mudanchee vault). Deaths there go back to before them.
    if (IsAe() && SavesMudokons() && mKnow && !mCheckpoints.empty())
    {
        for (const Entity& lever : mWorld.mEntities)
        {
            Domain::WallFry fry;
            if (lever.mKind == EntityKind::eLever && lever.mOp == 2 && Domain::WallFleeches(mKnow->mNav, mWorld, lever, &fry) &&
                ((fry.mPlate > 1 && mWorld.Switch(fry.mPlate, true) != 0) || (fry.mFarLever != 0 && mWorld.Switch(fry.mFarSwitch, true) != 0)))
            {
                return;
            }
        }
    }
    if (static_cast<s32>(mCheckpoints.size()) >= kMaxCheckpoints)
    {
        // Thin them out rather than forget the oldest: the one whose neighbours are closest together goes, so
        // there's always something from well before whatever went wrong
        // (but not the first of a path: that is where a try of the path all over again goes back to, RewindStuck.
        // The brewery's path 3: thinned out, the first left was 15,000 frames in, with the Slog of the lever out.)
        const auto firstOfPath = [&](std::size_t i)
        {
            return mCheckpoints[i].mPathKey != mCheckpoints[i - 1].mPathKey;
        };
        // (nor, AE, saving them, Brewery path 20, Zulag 13: the first after a rescue there, which a stuck one goes back to,
        // RewindStuck. Thinned out, 3 saved were lost, p20/runs/base_sw.)
        // (and so on in path 15, Secret 27, gone into from there: with the last save of path 20 before it, which giving the
        // secret up goes back to. Thinned out while he waited in its shadows, the secret given up went back to the middle of
        // Zulag 13's portal rescues, and Mudokons died at the portal and the run was stuck in path 20, s27 builds 5 to 12.)
        const bool secret27 = mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 15;
        const bool z13 = mIsAe && SavesMudokons() && mWorld.mBrewery && (mAbe.mPath == 20 || secret27);
        const s32 z13Key = mAbe.mLevel * 1000 + 20;
        const auto rescueSave = [&](std::size_t i)
        {
            return mCheckpoints[i].mFloor || (z13 && mCheckpoints[i].mPathKey == z13Key &&
                   (mCheckpoints[i].mRescued > mCheckpoints[i - 1].mRescued || (secret27 && mCheckpoints[i + 1].mPathKey != z13Key)));
        };
        std::size_t drop = 0;
        for (std::size_t i = 1; i + 1 < mCheckpoints.size(); i++)
        {
            if (!firstOfPath(i) && !rescueSave(i) && (drop == 0 || mCheckpoints[i + 1].mCheckpoint.mFrame - mCheckpoints[i - 1].mCheckpoint.mFrame < mCheckpoints[drop + 1].mCheckpoint.mFrame - mCheckpoints[drop - 1].mCheckpoint.mFrame))
            {
                drop = i;
            }
        }
        mCheckpoints.erase(mCheckpoints.begin() + static_cast<std::ptrdiff_t>(drop == 0 ? 1 : drop));
    }
    Saved saved;
    saved.mCheckpoint.Save(map);
    if (mSaveSoonUntil != 0 && mAbe.mFrame <= mSaveSoonUntil)
    {
        Log("saved as asked, at " + std::to_string(mAbe.mX) + "," + std::to_string(mAbe.mY));
    }
    mSaveSoonUntil = 0;
    saved.mInputCount = mInputs.size();
    saved.mRng = mRng.State();
    saved.mGatesGone = mWorld.mGatesGone;
    saved.mLiftsSeen = mWorld.mLiftsSeen;
    // (the count of runs from a Slig that woke is of one stretch: kept for the whole run, the eight were used up
    // in the Barracks' first screens and there was none left for the Slig that stands at 1962,1400)
    mAmbushes = 0;
    // (and so is the count of runs from Slogs: kept for the whole run, the twelve were spent before the brewery's
    // path 3, where the Slog its lever lets out was not run from and had him every time)
    mSlogFlees = 0;
    mScrabFlees = 0;
    saved.mLocksSlapped = mWorld.mLocksSlapped;
    saved.mPathKey = mAbe.mLevel * 1000 + mAbe.mPath;
    saved.mScreenKey = ScreenKey();
    saved.mRescued = mWorld.mRescued;
    saved.mKilled = mWorld.mKilled;
    saved.mFloor = !mCheckpoints.empty() && RescueFloor(SavesMudokons(), mCheckpoints.back().mRescued, saved.mRescued);
    saved.mX = mAbe.mX;
    saved.mY = mAbe.mY;
    if (look)
    {
        saved.mMemory = *this;
        saved.mHasMemory = true;
        for (const auto& know : mKnowledge)
        {
            saved.mBanned[know.first] = know.second.mBannedEdges;
            saved.mLearnt[know.first] = know.second.mNav.Learnt();
        }
    }
    mCheckpoints.push_back(std::move(saved));
    mLastCheckpointFrame = mAbe.mFrame;
    if (doorSave)
    {
        mSecretDoorSave = false;
        Log("a save at the door of the secret, the last one being in another path");
    }
    mAttempt = 0;
    // (a save made on the screen swept for, later than this try's death would have come: he got there and lived, the
    // race is behind him. One made on it before then may be mid-race, with the thing after him already: the Scrabs'
    // nest, a save at 7558,798 with the Scrab at 7383 coming. Saves on the way in are dropped again at the next death,
    // SweepInstead.)
    if (mResort > 0 && ScreenKey() == mResortScreen &&
        mAbe.mFrame > mResortFrame + 2 * static_cast<u32>(mResort - 1) + mResortDeath + 30)
    {
        Log("past the race swept for (" + std::to_string(mResort) + " tries)");
        mResort = 0;
    }
    if (look)
    {
        // Somewhere no save of this run was taken yet: the tries have got him on. (Every place is kept: with only
        // the last few, ground gone over again from a save further back looked new, and the tries never ran out.
        // Nor is a long while with no try failed getting on: a tactic that waits out a Slig's beat before each
        // go at it waited 1,700 frames each time, and went at the Barracks' second screen for 50,000 frames.)
        const std::tuple<s32, s32, s32, s32> place(mAbe.mLevel * 1000 + mAbe.mPath, mAbe.mX / 25, mAbe.mY / 20, static_cast<s32>(mAbe.mMove));
        if (mSavePlaces.insert(place).second)
        {
            mTriesSince = 0;
            mTryFrames = 0;
            mTryBeganFrame = mAbe.mFrame;
            mPopFloor = 0;
            if (mTryingAgain && ++mVarySaves >= 2)
            {
                Log("that try got on" + std::string(mVary == Lookahead::Way::eAgain ? " (planned anew)" : mVary == Lookahead::Way::eQuiet ? " (sneaking)" : mVary == Lookahead::Way::eFast ? " (running)" : ""));
                mTryingAgain = false;
                mVary = Lookahead::Way::eSame;
            }
            if (mTolerant && ++mTolerantSaves >= 2)
            {
                mTolerant = false;
                Log("got on: being hurt is a failed try again");
            }
        }
    }
}

s32 Bot::ScreenKey() const
{
    // (by where he is on the nav graph's screens, not the map's camera: that changes some frames after he has crossed
    // into the next screen, and a save made in between was taken for one before the race)
    const s32 cam = mKnow ? mKnow->mNav.CameraOf(mAbe.mX, mAbe.mY - 5) : mAbe.mCamera;
    return (mAbe.mLevel * 1000 + mAbe.mPath) * 1000 + cam;
}

} // namespace Bot
