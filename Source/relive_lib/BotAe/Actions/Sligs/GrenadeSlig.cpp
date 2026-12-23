#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/Throw.hpp"
#include "../Items/BlowMine.hpp"
#include "GrenadeSlig.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"

namespace BotAe {

GrenadeSligTask::~GrenadeSligTask() = default;

// (a crouch there is the climb down: AO's crouched throw is not from the top of a hoist, GrenadeTargets)
bool GrenadeSligTask::HoistTop(const NavGraph& nav, s32 node)
{
    if (node < 0)
    {
        return false;
    }
    const NavNode& n = nav.Nodes()[static_cast<std::size_t>(node)];
    for (s32 e = n.mFirstEdge; e < n.mFirstEdge + n.mEdgeCount; e++)
    {
        if (nav.Edges()[static_cast<std::size_t>(e)].mKind == EdgeKind::eHoistDown)
        {
            return true;
        }
    }
    return false;
}

bool GrenadeSligTask::HeldToGoOffAsItLands(bool ae, bool locker, bool asleep, s32 offAtLanding)
{
    return !ae && (asleep || (!locker && offAtLanding > Domain::kGrenadeSure));
}

// The throw from a cell at a Slig that goes off nearest to where it will be, within the grenade's reach. A kind of throw that missed
// this Slig from the cell (bad) is left out while the cell has a kind that has not; when all of them have missed, none is, for a
// Slig that moves may be got by the same throw the next time. -1: none to throw now (wait for the Slig to come to a landing).
bool GrenadeSligTask::NotesMiss(s32 shotNode)
{
    return shotNode >= 0;
}

s32 GrenadeSligTask::PickShot(const std::vector<ShotChoice>& choices, const std::vector<ThrowSpot::Kind>& bad)
{
    bool allBad = !choices.empty();
    for (const ShotChoice& c : choices)
    {
        allBad = allBad && std::find(bad.begin(), bad.end(), c.mKind) != bad.end();
    }
    s32 best = -1;
    for (std::size_t i = 0; i < choices.size(); i++)
    {
        const ShotChoice& c = choices[i];
        if ((!allBad && std::find(bad.begin(), bad.end(), c.mKind) != bad.end()) || std::abs(c.mAt - c.mLandX) > Domain::kGrenadeSure - 15)
        {
            continue;
        }
        if (best < 0 || std::abs(c.mAt - c.mLandX) < std::abs(choices[static_cast<std::size_t>(best)].mAt - choices[static_cast<std::size_t>(best)].mLandX))
        {
            best = static_cast<s32>(i);
        }
    }
    return best;
}

bool GrenadeSligTask::StandsAboutPastItsBeat(bool ae, bool locker, const SligAt& slig)
{
    return !ae && !locker && !slig.mAsleep && (slig.mMotion == 0 || slig.mMotion == 5) && slig.mBeatMax > slig.mBeatMin &&
           (slig.mX < slig.mBeatMin - 30 || slig.mX > slig.mBeatMax + 30);
}

bool GrenadeSligTask::MayTurnBeforeTheBlast(bool ae, bool locker, const SligAt& slig, s32 beatMin, s32 beatMax, s32 frames)
{
    if (ae || locker || slig.mAsleep || beatMax <= beatMin)
    {
        return false;
    }
    // (only one walking, or stood past its beat's end where it turns: one stood in its beat stays where it is, StaysPut or not. The
    // Rupture Farms return's path 14, Slig#4003 stood at 665 in its beat of 478..1428: the grenade waited for it 1,000 frames a try,
    // deaths 8 to 18.)
    if (slig.mMotion != 1 && slig.mMotion != 2 && slig.mX >= beatMin && slig.mX <= beatMax)
    {
        return false;
    }
    // (it stops from two cells short of the bound to a stride past it: measured, 2538 for the bound of 2503)
    const s32 grid = slig.mHalf ? 13 : 25;
    const s32 reach = frames * AoWalkPace(slig.mHalf) / 100 + 2 * grid;
    if (beatMax - beatMin < 2 * reach)
    {
        return false;
    }
    const s32 toEnd = slig.mFacingLeft ? slig.mX - beatMin : beatMax - slig.mX;
    return toEnd < reach;
}

s32 GrenadeSligTask::CookToMeet(s32 sligX, bool left, s32 landX, s32 landFrames, bool half)
{
    const s32 ahead = left ? sligX - landX : landX - sligX;
    if (ahead <= 0)
    {
        return -1;
    }
    const s32 frames = ahead * 100 / AoWalkPace(half);
    const s32 cook = frames - 6 - landFrames;
    // (landed by the earliest blast, 90 - 15 from the press)
    if (cook < 8 || cook + 6 + landFrames > 90 - 15)
    {
        return -1;
    }
    return cook;
}

bool GrenadeSligTask::MayStopByMudokon(s32 x, bool left, s32 mudX, s32 frames, bool half)
{
    // (it looks two grid cells ahead, FindBeatTarget(2), for a Mudokon's box; walked at up to some 2.75 a frame, measured)
    const s32 grid = half ? 13 : 25;
    const s32 dir = left ? -1 : 1;
    // (and one it stands at, as close as its own x: it stopped by it)
    const s32 near = frames > 0 ? x + dir * 2 * grid : x;
    const s32 far = x + dir * (2 * grid + frames * 275 / 100);
    const s32 lo = std::min(near, far) - 30;
    const s32 hi = std::max(near, far) + 30;
    return mudX >= lo && mudX <= hi;
}

s32 GrenadeSligTask::SligIn(s32 x, bool left, s32 beatMin, s32 beatMax, s32 frames)
{
    if (beatMax <= beatMin)
    {
        return x;
    }
    // Along its beat and back: where it is on the way there and back again
    const s32 length = beatMax - beatMin;
    x = std::max(beatMin, std::min(beatMax, x));
    s32 at = left ? 2 * length - (x - beatMin) : x - beatMin;
    at = (at + frames * kPace / 100) % (2 * length);
    return beatMin + (at <= length ? at : 2 * length - at);
}

s32 GrenadeSligTask::LiveFloorY(const NavInput& in, const World& world, const Entity& slig)
{
    // (AO: a spawner's Slig is made at the top of its TLV and drops onto the floor under it, a screen's height or so down. RuptureFarms
    // return's path 20: spawner #1005 at 1556,1056..1080, its Slig walking 1528..1601 on the floor of 1172 by the lever, was "not
    // about" to a grenade from 1464,1274 for 2000 frames)
    const std::size_t i = static_cast<std::size_t>(&slig - world.mEntities.data());
    if (i < world.mEntities.size() && slig.mKind == EntityKind::eSlig && slig.mSwitch > 1 && Domain::SpawnerOut(in, world, i))
    {
        const s32 y = Domain::SpawnerFloorY(in, slig);
        return y >= 0 ? y : slig.mY2;
    }
    return slig.mY2;
}

TaskStep GrenadeSligTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const Entity* slig = world.Find(mSlig);
    if (!slig)
    {
        return TaskStep::Failed("no such entity");
    }
    // (a locker for guns stands for the Sligs that came by theirs at it: one fewer of them is this grenade's work)
    const bool locker = slig->mKind == EntityKind::ePantsLocker;
    const SligAt* live = nullptr;
    s32 about = 0;
    const s32 liveY = LiveFloorY(nav.Input(), world, *slig);
    for (const SligAt& s : world.mSligs)
    {
        if (s.mSeen && !s.mPossessed && s.mHalf == slig->mHalf && std::abs(s.mY - liveY) <= 40 && std::abs(s.mX - slig->CentreX()) <= (locker ? 600 : 300))
        {
            about++;
            // (a spawner's: its own, where the game says which it is: AO's spawner's Slig keeps its spawner's TLV, GameView; several
            // spawners' drop side by side)
            const bool own = s.mId == mSlig && mSlig != 0 && slig->mSwitch > 1 && !locker;
            if (!live || own || (live->mId != mSlig && std::abs(s.mX - slig->CentreX()) < std::abs(live->mX - slig->CentreX())))
            {
                live = &s;
            }
        }
    }
    if (locker && mAbout < 0)
    {
        mAbout = about;
    }
    // (AO, saving them: one of those a zone let out that stay on their floor, Domain::GrenadeTarget::mStays: which spawner's each is
    // can't be told, so one fewer of them about after the throw is this grenade's work, as with a locker's)
    const bool oneFewer = GotOneLetOut(mStays, mPhase == 2, about, mAboutThrown);
    if (locker ? (about < mAbout && mPhase == 2) || about == 0 : slig->mGone || oneFewer)
    {
        // Let the blast die down, and up off his knees
        // (AO: and until the grenade is gone from the game's throwables, which keeps a boom machine from giving (World::
        // mThrowablesOut, Domain's RockSackThing): done at once, the stock-up before leaving was not offered and he went
        // into the Rupture Farms return's path 8 with none, for the Slog its door's zone wakes)
        if (mSettle++ < 4 || (!nav.Input().mIsAe && world.mThrowablesOut > 0 && mSettle < 20))
        {
            return TaskStep::Do(Prim::Wait(10));
        }
        if (abe.mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        bot.Log(locker ? "the grenade got a Slig by Locker#" + std::to_string(mSlig) + ": " + std::to_string(about) + " left"
                       : !slig->mGone ? "the grenade got a Slig let out with Slig#" + std::to_string(mSlig) + ": " + std::to_string(about) + " left about"
                                      : "the grenade got Slig#" + std::to_string(mSlig));
        return TaskStep::Done();
    }
    if (mPhase == 2)
    {
        // Down before it goes off
        mWait += 5;
        for (const RockAt& r : world.mRocksFlying)
        {
            mSeenX = r.mX;
            mSeenY = r.mY;
        }
        // (AO, thrown from the screen before: in onto the Slig's screen at a sneak (a walk is heard, and it turns at once)
        // as soon as the throw is done, and stood there until it goes off; it is there to be got only while he is. Proven:
        // sneaked in from 3687 to 4386 after the throw, in 44 frames before the blast, which knocked him down and nothing
        // more.)
        if (mOffScreen && nav.CameraOf(abe.mX, abe.mY - 5) != nav.CameraOf(slig->CentreX(), slig->mY2 - 5))
        {
            // (the throw played out first; the wait for the blast is counted from when he is in)
            mWait = 0;
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            // (in late: the Slig is loaded as he comes on, turns to him and shoots some 42 frames after. The fuse is 90 frames
            // less up to 15 (Grenade.cpp), so in at 40 after the throw he is on some 20 frames later, 15 to 30 before it goes
            // off. The Rupture Farms return's path 9: in at 38 after the throw for Slig#5004 of 3637, 50 before the blast, the
            // Slig fired at him and Mudokon#5000 at 3537 between them was shot.)
            if (abe.mFrame - mThrownAt < 40)
            {
                return TaskStep::Do(Prim::Wait(2));
            }
            const s32 cur = bot.AbeNode();
            const s32 sligCam = nav.CameraOf(slig->CentreX(), slig->mY2 - 5);
            // (from the cell before the last too: along to the last first. The Rupture Farms return's path 7: thrown at Slig#8003
            // from 2313,1275, with the way across from 2288 only, "no way in after the grenade", twice, two grenades gone, and
            // he came into path 5 with one for its three)
            // (straight on over the edge to the cell in, not to the last cell first: that one, by the screen's edge, he can't
            // stand in, and a move to it from the one before is taken as done there (Pilot's StepMoveTo); stood still, the
            // grenade went off on a screen with no Slig loaded)
            const s32 way = Domain::WayOntoScreen(nav, cur, sligCam, slig->mHalf, mLandX);
            const s32 in = way >= 0 ? nav.Edges()[static_cast<std::size_t>(way)].mTo : -1;
            if (in < 0 || ++mLost > 200)
            {
                bot.Log("no way in onto the screen of Slig#" + std::to_string(mSlig) + " from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " after the grenade");
                return TaskStep::Failed("no way in after the grenade");
            }
            // (from the screen over it: run off the end of his floor, the quickest way down; the walk off is a stop at the edge
            // first, and the grenade's fuse is running)
            // (and not at once: in, the Slig is put back where the map has it, and one that walks its beat turns at its end and
            // sees him. Rupture Farms' path 15: in 50 frames after the throw, the Slig of 6511 turned at its bound 31 frames
            // later and shot him as the grenade went off, 92 frames after the throw. Down 20 frames later he is in some 22
            // before it goes off.)
            if (nav.Edges()[static_cast<std::size_t>(way)].mKind == EdgeKind::eFall && mDownWait < 20)
            {
                mDownWait += 2;
                return TaskStep::Do(Prim::Wait(2));
            }
            if (nav.Edges()[static_cast<std::size_t>(way)].mKind == EdgeKind::eFall)
            {
                Prim off = Prim::WalkOff(nav.Nodes()[in].mX < abe.mX);
                off.mRunOff = 1;
                return TaskStep::Do(off);
            }
            const s32 dir = slig->CentreX() > abe.mX ? 1 : -1;
            return TaskStep::Do(Prim::MoveTo(nav.Nodes()[in].mX + dir * NavGraph::GridStep(slig->mHalf), Gait::eSneak));
        }
        if (mOffScreen)
        {
            // (in, his back to the blast where facing it would get him: TurnsFromBlast)
            if (abe.Settled() && abe.mMove == Move::eIdle && TurnsFromBlast(abe.mX, abe.mFacingLeft, mLandX, slig->mHalf))
            {
                return TaskStep::Do(Prim::Face(!abe.mFacingLeft));
            }
            if (mWait < 130)
            {
                return TaskStep::Do(Prim::Wait(5));
            }
            bot.Log("the grenade thrown in from the screen before did not get Slig#" + std::to_string(mSlig));
            return TaskStep::Failed("the grenade missed");
        }
        // (not where down is the way down off the end of a ledge: he would hang there in sight. The Barracks'
        // path 7, at 537,100: shot on his way down it by the Slig the grenade was for.)
        bool edge = false;
        for (const NavEdge& e : nav.Edges())
        {
            edge = edge || (e.mFrom == bot.AbeNode() && e.mKind == EdgeKind::eHoistDown);
        }
        if (abe.mMove == Move::eIdle && !edge)
        {
            return TaskStep::Do(Prim::Press(Btn::eDown));
        }
        if (mWait < 130)
        {
            return TaskStep::Do(Prim::Wait(5));
        }
        // (kept, with where from and how, across a rewind: not thrown again from there while another kind of throw is to be had)
        if (NotesMiss(mShotNode))
        {
            bot.NoteSligThrowMissed(mSlig, mShotNode, mKind);
        }
        bot.Log("the grenade that was to go off at " + std::to_string(mLandX) + " did not get Slig#" + std::to_string(mSlig) + " (it was last seen on its way at " + std::to_string(mSeenX) + "," + std::to_string(mSeenY) + ")" + (live ? " (it is at " + std::to_string(live->mX) + ")" : ""));
        return TaskStep::Failed("the grenade missed");
    }
    if (world.mRocks <= 0 && mPhase == 0)
    {
        return TaskStep::Failed("no grenade");
    }
    if (mPhase == 1)
    {
        mPhase = 2;
        mWait = 0;
        mThrownAt = abe.mFrame;
        return TaskStep::Do(Prim::Wait(6, Btn::eThrow | Throw::AimBits(mKind, abe.mFacingLeft)));
    }
    TaskStep step;
    if (!RunGo(mGo, bot, lastFailed, step))
    {
        return step;
    }
    if (step.mKind == TaskStep::Kind::eFailed)
    {
        mNoWay.push_back(mGoNode);
    }
    const s32 cur = bot.AbeNode();
    if (cur < 0 || abe.mMove == Move::eHang)
    {
        if (++mLost > 60)
        {
            return TaskStep::Failed("off the nav graph");
        }
        return TaskStep::Do(abe.mMove == Move::eHang ? Prim::Press(Btn::eUp) : Prim::Wait(4));
    }
    mLost = 0;
    const Domain::GrenadeTarget* target = nullptr;
    const std::vector<Domain::GrenadeTarget> targets = Domain::GrenadeTargets(nav.Input(), world, &nav);
    for (const Domain::GrenadeTarget& t : targets)
    {
        if (t.mSlig == mSlig)
        {
            target = &t;
        }
    }
    if (!target)
    {
        return TaskStep::Failed("nowhere to throw a grenade at the Slig from");
    }
    // The cell to throw from: on the stretch of floor planned, where he isn't seen first, the nearest of those
    const std::vector<s32> regions = nav.Regions();
    const s32 want = mFrom >= 0 && mFrom < static_cast<s32>(regions.size()) ? regions[mFrom] : -1;
    s32 node = -1;
    s32 best = 0;
    // (one that stands: from where a grenade goes off by where it stands, if there is such a place; a wait
    // anywhere else is for nothing)
    // (AO: and one asleep never walks to where a grenade goes off: from nowhere else. The Rupture Farms return's path 5, with
    // the throw under the claw that turns it back ruled out: from 1364,693 for Slig#2006 asleep at 1364 below, "goes off at
    // 1448 ... waiting" for 800 frames, then woke it going on and was shot 6 times)
    const s32 passes = live && !WaitsForItToCome(nav.Input().mIsAe, live->mAsleep) ? 1 : 2;
    for (s32 pass = live && (live->mMotion == 0 || live->mAsleep) ? 0 : 1; pass < passes && node < 0; pass++)
    {
        for (const Domain::GrenadeShot& shot : target->mShots)
        {
            const s32 n = nav.NodeAt(shot.mX, shot.mY, slig->mHalf, 12);
            if (n < 0 || (want >= 0 && regions[n] != want) || std::find(mNoWay.begin(), mNoWay.end(), n) != mNoWay.end() || (pass == 0 && std::abs(live->mX - shot.mLandX) > Domain::kGrenadeSure - 15) ||
                (shot.mKind == ThrowSpot::eCrouched && HoistTop(nav, n)))
            {
                continue;
            }
            // (AO: one asleep wakes as the grenade lands and shoots him before it goes off, if he is on its floor: from
            // a floor above it, if there is one. Zulag 2's path 3: the Slig asleep at 3462, the grenade from the ledge
            // of 215, not the lift's floor.)
            const s32 sligY = live ? live->mY : slig->mY2;
            const bool sameFloor = !nav.Input().mIsAe && slig->mState == 1 && std::abs(shot.mY - sligY) <= 40;
            const s32 score = (shot.mHidden ? 0 : 100000) + (sameFloor ? 50000 : 0) + std::abs(shot.mX - abe.mX) + std::abs(shot.mY - abe.mY);
            if (node < 0 || score < best)
            {
                node = n;
                best = score;
            }
        }
    }
    if (node < 0)
    {
        return TaskStep::Failed("no place left to throw a grenade at the Slig from");
    }
    if (cur != node)
    {
        mGoNode = node;
        mGo = GoToNode(node);
        return Next(bot, "");
    }
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(2));
    }
    // (crouched for a crouched throw (GrenadeTargets), stood up for any other)
    bool crouchedShot = false;
    for (const Domain::GrenadeShot& s : target->mShots)
    {
        crouchedShot = crouchedShot || (nav.NodeAt(s.mX, s.mY, slig->mHalf, 12) == node && s.mKind == ThrowSpot::eCrouched);
    }
    if (abe.mMove == Move::eCrouch && !crouchedShot)
    {
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    // The throw from here that goes off where the Slig will be by then
    const Domain::GrenadeShot* shot = nullptr;
    // (its beat as the game gives it, if it is in it: two Sligs of a path with the same number for their bounds
    // are each given the other's. The Barracks' path 7: the one that stands at 462 was said to walk 1000..1275.)
    const bool beat = live && live->mBeatMax > live->mBeatMin && live->mX >= live->mBeatMin - 30 && live->mX <= live->mBeatMax + 30;
    const s32 beatMin = beat ? live->mBeatMin : target->mX1;
    const s32 beatMax = beat ? live->mBeatMax : target->mX2;
    // (AO: one that stops by a Mudokon it walks up to, to beat it, does so by a roll each frame, and stood by one it stays there
    // for a time no one knows: where it is when the grenade goes off is left to those, and the grenade waits until it walks on
    // from it. RuptureFarms' path 16: Slig#9009 walked up to Mudokon#9008; the grenade for it walking on and back went off 84
    // from where it had stopped in one try, 134 off where the roll let it walk on to 9008 in another, seeds 3 and 4; taken to
    // stay where it stood, the grenade for it there rolled off into the shaft of 3637.)
    bool mudNear = false;
    const bool walks = live && (live->mMotion == 1 || live->mMotion == 2);
    for (const Entity& e : !nav.Input().mIsAe && live && live->mBeatsMud && !live->mAsleep && !locker ? world.mEntities : NoneOf<Entity>())
    {
        const s32 ey = e.mLive ? e.mLiveY : e.mY2;
        if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mHalf == live->mHalf && std::abs(ey - live->mY) <= 20)
        {
            // (stood by one: only one seen walking up to it in this task; one found stood there is gone for as ever, Slig#10009 of
            // path 16's floor of 1174, waited for by its Mudokon, shot him or 10012)
            mudNear = mudNear || ((walks || mMudWait) && MayStopByMudokon(live->mX, live->mFacingLeft, e.mLive ? e.mLiveX : e.CentreX(), walks ? kAhead : 0, live->mHalf));
        }
    }
    // (AO: one stood turning about past its beat, where it ran after him: it walks off from there when no one knows. RuptureFarms'
    // path 15, the spawner's Slig under the ledge of 2563: thrown for as if it walked on, it turned there 180 frames more.)
    if (live && StandsAboutPastItsBeat(nav.Input().mIsAe, locker, *live))
    {
        if (mHeld++ == 0)
        {
            bot.Log("Slig#" + std::to_string(mSlig) + " stands about at " + std::to_string(live->mX) + ", past its beat of " + std::to_string(live->mBeatMin) + ".." + std::to_string(live->mBeatMax) + ": the grenade waits until it walks");
        }
        if (mHeld > 600)
        {
            return TaskStep::Failed("the Slig never walked back into its beat");
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    if (mudNear)
    {
        mMudWait = true;
        if (mHeld++ == 0)
        {
            bot.Log("Slig#" + std::to_string(mSlig) + " at " + std::to_string(live->mX) + (walks ? " walks up to" : " stands by") + " a Mudokon it may stop by to beat: the grenade waits until it walks on from it");
        }
        if (mHeld > 400)
        {
            return TaskStep::Failed("the Slig never walked on from the Mudokon");
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    // (one seen standing at one place a good while, likewise: StaysPut)
    if (live && !live->mAsleep && live->mMotion != 1 && live->mMotion != 2 && live->mX == mStoodX)
    {
        mStood += static_cast<s32>(abe.mFrame - mStoodFrame);
    }
    else
    {
        mStood = 0;
    }
    mStoodX = live && live->mMotion != 1 && live->mMotion != 2 ? live->mX : -1;
    mStoodFrame = abe.mFrame;
    mStoodFrame = abe.mFrame;
    // (AO: nor for one that may turn at its beat's end before the blast: where and when is not known. RuptureFarms' path 15, the
    // spawner's Slig of 1304..2503: thrown for as it walked right at 2357, to turn at 2460, it walked on to 2538 and it missed. Not one
    // that stays put, StaysPut.)
    if (live && !StaysPut(mStood, std::max(live->mPauseLeftMax, live->mPauseRightMax)) && MayTurnBeforeTheBlast(nav.Input().mIsAe, locker, *live, beatMin, beatMax, kAhead))
    {
        if (mTurnHeld++ == 0)
        {
            bot.Log("Slig#" + std::to_string(mSlig) + " at " + std::to_string(live->mX) + " may turn at the end of its beat of " + std::to_string(beatMin) + ".." + std::to_string(beatMax) + " before the blast: the grenade waits until it walks away from it");
        }
        if (mTurnHeld > 1200)
        {
            return TaskStep::Failed("the Slig never walked away from the end of its beat");
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    mTurnHeld = 0;
    // (AO: one walking a long beat, no turn before the blast (MayTurnBeforeTheBlast): its stop at the landing's
    // noise is where the grenade is to go off, so it is held to land as the Slig comes there (CookToMeet), from a throw that lands
    // ahead of it. RuptureFarms' path 15, the spawner's Slig walking left from 2488 under the ledge of 2613: thrown for 2344 as
    // if it would be at 2299 after 86 frames at 2.2 a frame, it walks 2.78, stopped at the noise, and the blast was 60 off it.)
    if (!nav.Input().mIsAe && live && !locker && !live->mAsleep && (live->mMotion == 1 || live->mMotion == 2) &&
        beatMax - beatMin >= 2 * (kAhead * AoWalkPace(live->mHalf) / 100 + 2 * NavGraph::GridStep(live->mHalf)))
    {
        const Domain::GrenadeShot* meet = nullptr;
        s32 meetCook = -1;
        for (const Domain::GrenadeShot& s : target->mShots)
        {
            if (nav.NodeAt(s.mX, s.mY, slig->mHalf, 12) != node || s.mOffScreen || (s.mKind == ThrowSpot::eCrouched && HoistTop(nav, node)))
            {
                continue;
            }
            const ThrowArc::Flight f = ThrowArc::Grenade(nav.Input(), abe.mX, abe.mY, slig->mHalf, s.mFaceLeft, s.mKind);
            s32 land = -1;
            for (std::size_t k = 0; k < f.mPoints.size() && land < 0; k++)
            {
                land = f.mPoints[k].mY >= live->mY - 4 ? static_cast<s32>(k) : -1;
            }
            const s32 c = land < 0 ? -1 : CookToMeet(live->mX, live->mFacingLeft, s.mLandX, land, live->mHalf);
            // (the latest throw that will do: the nearest landing ahead)
            if (c >= 0 && (!meet || c < meetCook))
            {
                meet = &s;
                meetCook = c;
            }
        }
        if (!meet)
        {
            if (mHeld++ == 0)
            {
                bot.Log("Slig#" + std::to_string(mSlig) + " at " + std::to_string(live->mX) + " walks on: no grenade from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " lands ahead of it as it comes there: waiting");
            }
            if (mHeld > 1200)
            {
                return TaskStep::Failed("the Slig never came to where a grenade lands as it does");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        if (abe.mFacingLeft != meet->mFaceLeft)
        {
            return TaskStep::Do(abe.mMove == Move::eCrouch ? Prim::Press(Btn::eUp) : Prim::Face(meet->mFaceLeft));
        }
        if ((meet->mKind == ThrowSpot::eCrouched) != (abe.mMove == Move::eCrouch))
        {
            return TaskStep::Do(Prim::Press(meet->mKind == ThrowSpot::eCrouched ? Btn::eDown : Btn::eUp));
        }
        mPhase = 1;
        mShotNode = node;
        mKind = meet->mKind;
        mLandX = meet->mLandX;
        mOffScreen = false;
        mStays = target->mStays;
        mAboutThrown = about;
        bot.Log("a grenade for Slig#" + std::to_string(mSlig) + " (walking at " + std::to_string(live->mX) + "): from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ", throw " + std::to_string(static_cast<s32>(mKind)) + ", held " + std::to_string(meetCook) + " frames to land at " + std::to_string(mLandX) + " as it comes there");
        return TaskStep::Do(Prim::Wait(meetCook, Btn::eThrow));
    }
    // (one that stands is taken to stay: the ones from a locker stand about)
    const s32 then = live && ((locker && live->mMotion == 0) || live->mAsleep || (!nav.Input().mIsAe && StaysPut(mStood, std::max(live->mPauseLeftMax, live->mPauseRightMax)))) ? live->mX : live ? SligIn(live->mX, live->mFacingLeft, beatMin, beatMax, kAhead) : slig->CentreX();
    for (const Domain::GrenadeShot& s : target->mShots)
    // (one that stands is taken to stay: the ones from a locker stand about)
    const s32 then = live && ((locker && live->mMotion == 0) || live->mAsleep || (!nav.Input().mIsAe && StaysPut(mStood, std::max(live->mPauseLeftMax, live->mPauseRightMax)))) ? live->mX : live ? SligIn(live->mX, live->mFacingLeft, beatMin, beatMax, kAhead) : slig->CentreX();
    {
        // (the throws from this cell, by where each goes off against where the Slig will be; a kind that missed this Slig from here
        // is left out while another kind is to be had: PickShot)
        std::vector<ShotChoice> choices;
        std::vector<const Domain::GrenadeShot*> from;
        std::vector<ThrowSpot::Kind> bad;
        for (const Domain::GrenadeShot& s : target->mShots)
        {
            // (AO, from off its screen: it is put back where the map has it as he comes in, and is there for the blast)
            if (nav.NodeAt(s.mX, s.mY, slig->mHalf, 12) == node && (live || s.mOffScreen) && (s.mKind != ThrowSpot::eCrouched || !HoistTop(nav, node)))
            {
                choices.push_back({s.mKind, s.mLandX, s.mOffScreen ? slig->CentreX() : then});
                from.push_back(&s);
                if (bot.SligThrowIsBad(mSlig, node, s.mKind))
                {
                    bad.push_back(s.mKind);
                }
            }
        }
        const s32 picked = PickShot(choices, bad);
        shot = picked >= 0 ? from[static_cast<std::size_t>(picked)] : nullptr;
    }
    if (!shot)
    {
        if (mHeld == 0)
        {
            std::string lands;
            for (const Domain::GrenadeShot& g : target->mShots)
            {
                if (nav.NodeAt(g.mX, g.mY, slig->mHalf, 12) == node)
                {
                    lands += " " + std::to_string(g.mLandX);
                }
            }
            bot.Log("a grenade from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " goes off at" + lands + "; Slig#" + std::to_string(mSlig) + (live ? " will be at " + std::to_string(then) + " (it walks " + std::to_string(beatMin) + ".." + std::to_string(beatMax) + "; its own " + std::to_string(live->mBeatMin) + ".." + std::to_string(live->mBeatMax) + " m" + std::to_string(live->mMotion) + ")" : " is not about") + ": waiting");
        }
        if (++mHeld > 400 || (live && !WaitsForItToCome(nav.Input().mIsAe, live->mAsleep)))
        {
            bot.Log("Slig#" + std::to_string(mSlig) + (live && live->mAsleep ? ", asleep," : "") + " never comes to where a grenade from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " goes off");
            mNoWay.push_back(node);
            mHeld = 0;
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    // (AO, from off its screen: not thrown with no way in after it from here, which wastes it; grenades are few, a boom
    // machine giving only to one with none)
    if (!nav.Input().mIsAe && shot->mOffScreen && Domain::WayOntoScreen(nav, cur, nav.CameraOf(slig->CentreX(), slig->mY2 - 5), slig->mHalf, shot->mLandX) < 0)
    {
        bot.Log("no way in onto the screen of Slig#" + std::to_string(mSlig) + " from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": not thrown");
        return TaskStep::Failed("no way in onto its screen from here");
    }
    if (abe.mFacingLeft != shot->mFaceLeft)
    {
        if (abe.mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        return TaskStep::Do(Prim::Face(shot->mFaceLeft));
    }
    if ((shot->mKind == ThrowSpot::eCrouched) != (abe.mMove == Move::eCrouch))
    {
        return TaskStep::Do(Prim::Press(shot->mKind == ThrowSpot::eCrouched ? Btn::eDown : Btn::eUp));
    }
    mPhase = 1;
    mShotNode = node;
    mKind = shot->mKind;
    mLandX = shot->mLandX;
    mOffScreen = shot->mOffScreen;
    mStays = target->mStays;
    mAboutThrown = about;
    // (AO: one asleep wakes as it lands and shoots him before the fuse is out: held, the grenade's fuse runs in his hand
    // from the press (Abe.cpp: Make_Throwable, 90 frames), so that it goes off a frame or two after it lands, whatever
    // the 0..15 taken off as it leaves the hand. It leaves the hand some 6 frames after the second press.)
    s32 cook = 8;
    // (and one awake still well off where it lands as it lands: that is a noise it turns to, and it walks off another way before
    // the fuse is out. RuptureFarms' path 16: the grenade for Slig#9009 landed at 3376 with it at 3473 on its way there, it turned
    // at 3462 and walked the other way, off the end of its floor down to 1275, where it shot him over and over. Not one walking away
    // from where it lands then: held, the grenade for Slig#5004 of the Rupture Farms return's path 3 went off rolling on past it, as
    // it came back.)
    if (!nav.Input().mIsAe && live)
    {
        const ThrowArc::Flight f = ThrowArc::Grenade(nav.Input(), abe.mX, abe.mY, slig->mHalf, shot->mFaceLeft, shot->mKind);
        s32 land = static_cast<s32>(f.mPoints.size());
        for (std::size_t k = 0; k < f.mPoints.size(); k++)
        {
            if (f.mPoints[k].mY >= live->mY - 4)
            {
                land = static_cast<s32>(k);
                break;
            }
        }
        // (where it is as it lands, and whether it is on its way there then)
        const s32 atLanding = live->mAsleep ? live->mX : SligIn(live->mX, live->mFacingLeft, beatMin, beatMax, cook + 6 + land);
        const s32 after = live->mAsleep ? live->mX : SligIn(live->mX, live->mFacingLeft, beatMin, beatMax, cook + 6 + land + 5);
        // (and not where its flight is not seen coming down to its floor: when it lands is not known then. The Rupture Farms
        // return's path 3, Slig#5004: the grenade comes down on the floor above it)
        // (and only one with him behind it then: the noise turns one round to face him (Slig::Brain_Walking, kEventSuspiciousNoise
        // not facing the player), which turns it from the grenade; facing him it stands where it is and listens. Slig#5004 of
        // the Rupture Farms return's path 3 comes on towards him and the grenade, and walks into the blast as it rolls.)
        const bool abeBehind = after > atLanding ? abe.mX < atLanding : abe.mX > atLanding;
        const bool towards = land < static_cast<s32>(f.mPoints.size()) && abeBehind && (shot->mLandX - atLanding) * (after - atLanding) > 0;
        if (HeldToGoOffAsItLands(nav.Input().mIsAe, locker, live->mAsleep, towards ? std::abs(atLanding - shot->mLandX) : 0))
        {
            cook = std::clamp(90 - 15 - 6 - land - 2, 8, 60);
        }
    }
    bot.Log("a grenade for Slig#" + std::to_string(mSlig) + (mOffScreen ? " (on the next screen, at " + std::to_string(slig->CentreX()) + ")" : " (at " + std::to_string(live->mX) + ", to be at " + std::to_string(then) + ")") + ": from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ", throw " + std::to_string(static_cast<s32>(mKind)) + ", to go off at " + std::to_string(mLandX) + (cook > 8 ? ", held " + std::to_string(cook) + " frames" : ""));
    return TaskStep::Do(Prim::Wait(cook, Btn::eThrow));
}

} // namespace BotAe
