#include <cmath>
#include "../TaskBase.hpp"
#include "ClearSlig.hpp"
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
#include "../../../GameType.hpp"

namespace BotAe {

bool ClearSligTask::ShotReaches(const NavGraph& nav, const SligAt& me, s32 targetX)
{
    return nav.CameraOf(me.mX, me.mY - 5) == nav.CameraOf(targetX, me.mY - 5);
}

ClearSligTask::~ClearSligTask()
{
    if (mHeld)
    {
        mHeld->HoldInvis(false);
    }
}

const SligAt* ClearSligTask::Watcher(const NavGraph& nav, const World& world, s32 x, s32 y, bool half)
{
    for (const SligAt& slig : world.mSligs)
    {
        // On the same floor and within a screen: its beat takes it past
        // (one that waits before it shoots gives time for a pull: it is run from, not got rid of)
        // (on the background a floor is half as far from the next: 41 under a Slig's is not that Slig's)
        // (nor one with a wall between it and the thing: it sees nothing through that, Slig::IsWallBetween. Monsaic
        // Lines' path 6, the lever of 198 under the ledge of mines at 3427..3453, its Sligs the other side of it)
        // (as far as it walks: AO's floors go on over the screens' edges, 624 nearer a screen than their x, NavGraph::AlongX.
        // The Rupture Farms return's path 14: the Slig of 490..1414 at 603, coming, was 936 from the lever of 1539 and 312
        // along its floor; on the lever's screen 5 frames later.)
        if (!slig.mAsleep && slig.mHalf == half && std::abs(slig.mY - y) <= (half ? 25 : 45) && std::abs(nav.AlongX(slig.mX, half) - nav.AlongX(x, half)) < 450 && slig.mSightDelay < World::kOutrunDelay &&
            !Domain::WallBetween(nav, slig.mX, x, y, half))
        {
            return &slig;
        }
    }
    return nullptr;
}

bool ClearSligTask::AlarmLetsOut(const World& world, const Entity& claw)
{
    // (one read without its alarm's switch (AE's orb): as before, kept clear of; one whose alarm sets no switch: nothing)
    if (claw.mInputs[1] != 1)
    {
        return true;
    }
    const s32 sw = claw.mInputs[0];
    if (sw <= 1)
    {
        return false;
    }
    for (const Entity& e : world.mEntities)
    {
        if (&e == &claw)
        {
            continue;
        }
        bool uses = e.mSwitch == sw;
        for (const s32 input : e.mInputs)
        {
            uses = uses || input == sw;
        }
        if (uses)
        {
            return true;
        }
    }
    return false;
}

bool ClearSligTask::Target(const World& world, const SligAt& me, const Entity* mud, s32& x, bool slogs, const NavGraph* nav)
{
    for (const SligAt& other : world.mSligs)
    {
        // (AO: not one under a claw, whose alarm the shots set off and more Sligs come: Zulag 3's path 9, the Slig of
        // 1503 under the claw of 1348, gone after from the Sligs of 355 and 403)
        // (only a claw whose alarm switch lets something out: the Rupture Farms return's path 12, the claw of 1352,146 over
        // the floor the lever's trap door drops Sligs onto sets nothing that comes, and the one dropped there walked up and
        // down under the Slig at the lever for 2000 frames unshot. "Shoot them as they land.")
        bool claw = false;
        for (const Entity& e : GetGameType() == GameType::eAo ? world.mEntities : NoneOf<Entity>())
        {
            claw = claw || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && e.mHalf == other.mHalf && std::abs(e.mX1 - other.mX) < 400 && other.mY - e.mY1 >= 0 && other.mY - e.mY1 < 250 &&
                            AlarmLetsOut(world, e));
        }
        // (RuptureFarms return path 16: Slig#2001 taken over at 2538 held right at the wall of its screen for 1000 frames,
        // after the Slig at 3545 past it)
        const bool wall = nav && Domain::WallBetween(*nav, other.mX, me.mX, me.mY, me.mHalf);
        if (!other.mPossessed && !claw && !wall && other.mHalf == me.mHalf && std::abs(other.mY - me.mY) <= 45 && std::abs(other.mX - me.mX) < 1500)
        {
            x = other.mX;
            return true;
        }
    }
    if (mud && mud->mLive && !mud->mGone && mud->mHalf == me.mHalf && std::abs(mud->mLiveY - me.mY) <= 45 && std::abs(mud->mLiveX - me.mX) < 1500)
    {
        x = mud->mLiveX;
        return true;
    }
    // (and the Slogs on its level near it: Zulag 12, "go left and kill the Slogs", which the Slig lock's doors let
    // out onto its floor)
    for (const SlogAt& slog : slogs ? world.mSlogs : NoneOf<SlogAt>())
    {
        if (!me.mHalf && std::abs(slog.mY - me.mY) <= 45 && std::abs(slog.mX - me.mX) < 600)
        {
            x = slog.mX;
            return true;
        }
    }
    return false;
}

u32 ClearSligTask::AsSlig(const SligAt& me, const s32* x)
{
    if (!x)
    {
        return 0;
    }
    const s32 dx = *x - me.mX;
    const u32 towards = dx < 0 ? Btn::eLeft : Btn::eRight;
    // Close enough to hit and not so close as to walk into it; a step towards it turns the Slig round too
    if (std::abs(dx) > 200 || me.mFacingLeft != (dx < 0))
    {
        return towards;
    }
    return Btn::eThrow;
}

bool ClearSligTask::LevelShotClear(const World& world, const SligAt& me, s32 targetX, u32 toDie)
{
    // The shot hits what stands in a thin band at the height of the gun: a Mudokon that is to live and is in the
    // way has to be down under it. Working ones duck when a Slig says "look out"
    const s32 gunBottom = me.mY - (me.mHalf ? 6 : 12) + 5;
    for (const Entity& e : world.mEntities)
    {
        const bool spare = e.mKind == EntityKind::eMudokon && e.mLive && !e.mGone && e.mHalf == me.mHalf && e.mId != toDie;
        if (spare && std::abs(e.mLiveY - me.mY) <= 45 && (e.mLiveX - me.mX) * (targetX - me.mX) > 0 && std::abs(e.mLiveX - me.mX) < std::abs(targetX - me.mX) + 25 && e.mLiveTop <= gunBottom + 3)
        {
            return false;
        }
    }
    return true;
}

bool ClearSligTask::LookOutHeld(s32 motion, s32 now, s32 lookOutAt)
{
    return motion == 18 && now >= lookOutAt && now - lookOutAt <= 20;
}

bool ClearSligTask::AoFireOverDuck(s32 now, s32 lookOutAt, s32 clearSince)
{
    if (clearSince < 0)
    {
        return false;
    }
    const s32 clearFor = now - clearSince;
    return clearSince > lookOutAt && clearFor >= kClearFrames && clearFor < kClearFrames + kDuckBurst;
}

bool ClearSligTask::AoLineDucking(const World& world, const SligAt& me, s32 targetX, u32 toDie, s32 aheadX)
{
    const s32 scale = me.mHalf ? 2 : 1;
    const s32 dir = targetX < me.mX ? -1 : 1;
    const s32 reach = (aheadX - me.mX) * dir > 0 ? std::max(std::abs(targetX - me.mX), std::abs(aheadX - me.mX)) : std::abs(targetX - me.mX);
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon || !e.mLive || e.mGone || e.mHalf != me.mHalf || e.mId == toDie || std::abs(e.mLiveY - me.mY) > 45)
        {
            continue;
        }
        const s32 off = (e.mLiveX - me.mX) * dir;
        if (off >= -12 / scale && off < reach + 25 / scale && e.mAct != MudDoing::eDucking && e.mAct != MudDoing::eBeaten && e.mAct != MudDoing::eDead)
        {
            return false;
        }
    }
    return true;
}

bool ClearSligTask::AoLevelShotClear(const World& world, const SligAt& me, s32 targetX, u32 toDie, s32 aheadX)
{
    const s32 scale = me.mHalf ? 2 : 1;
    const s32 bandBottom = me.mY - 19 / scale + 5;
    const s32 dir = targetX < me.mX ? -1 : 1;
    // (where it will be counts only on the same side: one coming past the Slig is shot at from where it is)
    const s32 reach = (aheadX - me.mX) * dir > 0 ? std::max(std::abs(targetX - me.mX), std::abs(aheadX - me.mX)) : std::abs(targetX - me.mX);
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon || !e.mLive || e.mGone || e.mHalf != me.mHalf || e.mId == toDie || std::abs(e.mLiveY - me.mY) > 45)
        {
            continue;
        }
        // (its box is some 12 either side of its x: one at the Slig's place meets the band too)
        const s32 off = (e.mLiveX - me.mX) * dir;
        if (off >= -12 / scale && off < reach + 25 / scale && e.mLiveTop <= bandBottom)
        {
            return false;
        }
    }
    return true;
}

s32 ClearSligTask::AoStandPastMud(const World& world, const SligAt& me, s32 targetX, u32 toDie)
{
    const s32 scale = me.mHalf ? 2 : 1;
    const s32 dir = targetX < me.mX ? -1 : 1;
    s32 past = 0;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon || !e.mLive || e.mGone || e.mHalf != me.mHalf || e.mId == toDie || std::abs(e.mLiveY - me.mY) > 45)
        {
            continue;
        }
        // (stood: its top more than 40 over its feet; crouched it is some 32, ducked some 10)
        const s32 off = (e.mLiveX - me.mX) * dir;
        if (off >= -12 / scale && off < std::abs(targetX - me.mX) && (me.mY - e.mLiveTop) * scale > 40)
        {
            past = std::max(past, off + 30 / scale);
        }
    }
    if (past <= 0)
    {
        return me.mX;
    }
    // (not close to the target. Another Slig of its floor on the way is no matter: Sligs walk through each other, and the shot takes
    // the nearest. The Rupture Farms return's path 15: Slig#4003 walking 5610..5660 between it and #4010.)
    const s32 room = std::abs(targetX - me.mX) - 60 / scale;
    return past <= room ? me.mX + dir * past : me.mX;
}

bool ClearSligTask::AoLanding(const SligAt& me, s32 floorY)
{
    return me.mMotion != 0 && std::abs(me.mY - floorY) > 12;
}

bool ClearSligTask::AoMudInLine(const World& world, const SligAt& me, s32 targetX, u32 toDie)
{
    const s32 dir = targetX < me.mX ? -1 : 1;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon || !e.mLive || e.mGone || e.mHalf != me.mHalf || e.mId == toDie || std::abs(e.mLiveY - me.mY) > 45)
        {
            continue;
        }
        const s32 off = (e.mLiveX - me.mX) * dir;
        if (off >= 0 && off <= std::abs(targetX - me.mX))
        {
            return true;
        }
    }
    return false;
}

bool ClearSligTask::BehindShotClear(const World& world, const SligAt& me, s32 targetX, s32 aheadX)
{
    // The shot goes off some frames after the keys, and takes whatever is nearest to the Slig's place on the
    // whole screen, on any floor of it: so the target has to be the nearest now and where it will be by then
    const s32 reach = std::max(std::abs(targetX - me.mX), std::abs(aheadX - me.mX));
    if (reach > 30)
    {
        return false;
    }
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && e.mLive && !e.mGone && !e.mHalf && std::abs(e.mLiveY - me.mY) < 260 && std::abs(e.mLiveX - me.mX) < reach + 15)
        {
            return false;
        }
    }
    return true;
}

u32 ClearSligTask::ShootLevel(const World& world, const SligAt& me, s32 targetX, s32 frames)
{
    u32 hold = AsSlig(me, &targetX);
    if (hold != Btn::eThrow)
    {
        return hold;
    }
    const bool inWay = !LevelShotClear(world, me, targetX, mShootIt ? mEntity : 0);
    if (!inWay)
    {
        mLookOutWait = 0;
        return Btn::eThrow;
    }
    if (mLookOutWait > 0)
    {
        mLookOutWait -= frames;
        return 0;
    }
    if (mLookOuts < 4 && me.mMotion == 0)
    {
        mLookOuts++;
        mLookOutWait = 50;
        return Btn::eSpeak7;
    }
    if (mLookOuts < 4)
    {
        return 0;
    }
    // It won't duck: walk on past it
    return targetX < me.mX ? Btn::eLeft : Btn::eRight;
}

s32 ClearSligTask::SligAbout(const NavGraph& nav, const SligAt& slig, s32 x, s32 y, bool half)
{
    if (slig.mAsleep || slig.mPossessed || slig.mHalf != half || std::abs(slig.mY - y) > 45)
    {
        return 0;
    }
    if (nav.CameraOf(slig.mX, slig.mY - 5) == nav.CameraOf(x, y - 5))
    {
        return 1;
    }
    // (Slig.hpp: Motion_2_Walking. One that stands off the screen is about to turn, for all that can be told.)
    const bool away = slig.mX > x ? !slig.mFacingLeft : slig.mFacingLeft;
    return away && slig.mMotion == 2 ? 3 : 2;
}

s32 ClearSligTask::Haven(const NavGraph& nav, const NavGraph::EdgeCost& cost, s32 use)
{
    const NavNode& at = nav.Nodes()[use];
    const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
    std::vector<s32> way;
    const auto unseen = [&](s32 n)
    {
        const NavNode& node = nav.Nodes()[n];
        return n != use && !node.mHazard && node.mHalf == at.mHalf && nav.CameraOf(node.mX, node.mY - 5) == cam && (node.mHidden || std::abs(node.mY - at.mY) > 45);
    };
    if (!nav.FindPath(use, unseen, cost, way) || way.empty() || way.size() > 3)
    {
        return -1;
    }
    const s32 haven = nav.Edges()[way.back()].mTo;
    // (and a way back down from it)
    std::vector<s32> back;
    // (as far as a dozen cells: the Barracks' path 9, from the ledge at 412,360 down and along to the lock at 663)
    return nav.FindPath(haven, use, cost, back) && back.size() <= 12 ? haven : -1;
}

bool ClearSligTask::ChantWhileOff(bool isAe)
{
    return !isAe;
}

s32 ClearSligTask::ChantWaitUnits(bool here, bool offScreenAsItIs)
{
    return here || !offScreenAsItIs ? 20 : 6;
}

// AO: the Slig he is in faced towards x's side (left) and fired, the turn pressed only while it stands and let go while it
// turns or ends what it was at: held on to the turn's end, the press is a step that way. The Rupture Farms return's path 11:
// turned from the lever of 114 to the Slogs with right held through the pull and the turn, it stepped towards them and the
// first got it.
Prim ClearSligTask::TurnOrShoot(const World& world, const SligAt& me, bool left)
{
    if (me.mFacingLeft == left)
    {
        return Fire(world, me);
    }
    mFireFrames = 0;
    return TurnPress(me, left);
}

// AO: the press for a turn of the Slig he is in: while it stands; and while it pulls a lever (State_46_PullLever), held so that
// it turns the frame the pull is done, let go once it turns. The Rupture Farms return's path 11, the lever of 113 from 1439: the
// pull takes 19 frames, the first Slog comes out of the kennel of 1231 at the 11th and leaps at it 24 later; turned after the
// pull, it fired as the Slog leapt.
Prim ClearSligTask::TurnPress(const SligAt& me, bool left)
{
    if (me.mMotion == 46)
    {
        return Prim::Wait(1, left ? Btn::eLeft : Btn::eRight);
    }
    // (and held from the shot on, through the shot (6) and the Slig's coming up from it (14), with no gap: it turns the frame it stands, not
    // two later when the press is seen. The Scrabanian Temple's path 1, between the kennels of 279 and 622: the host's turn for the second
    // kennel's Slog began 2 frames late and it was lost by one. The throw is not pressed with it: they together walk, not shoot.)
    if (me.mMotion == 6 || me.mMotion == 14)
    {
        return Prim::Wait(1, left ? Btn::eLeft : Btn::eRight);
    }
    return me.mMotion != 0 ? Prim::Wait(1) : Prim::Wait(2, left ? Btn::eLeft : Btn::eRight);
}

// AO: fire held in bursts, let go a moment every 40 frames: held on, the Slig is pushed back a step with each shot once it has
// fired for 60 frames (Slig::Motion_6_Shoot's recoil, its timer set when it starts to shoot). "Remember the 3 second burst rule
// or you will definitely get kicked off this screen": the Rupture Farms return's path 11, shooting the kennel of 114's Slogs,
// it was pushed back from the lever at 2388 off its screen to 1639.
// AO: a tap on the throw key while it stands, nothing held while it shoots or stands up again: one bullet per press
Prim ClearSligTask::TapShot(const SligAt& me)
{
    return me.mMotion == 0 ? Prim::Wait(1, Btn::eThrow) : Prim::Wait(1);
}

Prim ClearSligTask::Fire(const World& world, const SligAt& me)
{
    // (with Slog kennels either side, single shots: a tap while it stands, nothing held while it shoots or stands up again, so
    // that it is ready to turn the moment the Slog is hit. The guide: "shoot the Slog coming in from the left with a SINGLE
    // shot. Turn and shoot the Slog now coming from behind you", measured by hand at Domain::KennelsAround.)
    s32 leftX = 0;
    s32 rightX = 0;
    if (KennelGoing(world, me, &leftX, -1) && KennelOnSide(world, me, 1))
    {
        mFireFrames = 0;
        return me.mMotion == 0 ? Prim::Wait(1, Btn::eThrow) : Prim::Wait(1);
    }
    if (KennelGoing(world, me, &rightX, 1) && KennelOnSide(world, me, -1))
    {
        mFireFrames = 0;
        return me.mMotion == 0 ? Prim::Wait(1, Btn::eThrow) : Prim::Wait(1);
    }
    mFireFrames += 2;
    if (mFireFrames > 40)
    {
        mFireFrames = 0;
        return Prim::Wait(6);
    }
    return Prim::Wait(2, Btn::eThrow);
}

std::string ClearSligTask::Undone(const World& world, bool shotToo) const
{
    const Entity* unpulled = mLever2 != 0 ? world.Find(mLever2 - 1) : mLever != 0 ? world.Find(mLever - 1) : nullptr;
    if (!mMine && unpulled && world.Switch(unpulled->mSwitch, true) == 0)
    {
        return "pulled the lever";
    }
    // (AO, walked into a kennels' zone: gone before they were empty, the Slogs still about or more to come, is not done. The
    // Scrabanian Temple's path 1: the Slig of 465 bitten by two Slogs that came at once, "done", and the way across the kennels'
    // floor lacked 801000=1 801001=1 for ever after.)
    for (const s32 k : mZoneKennels)
    {
        // (spent, as the game has it, or none of its Slogs about as seen: with him off its screen the Slogs there are not seen, and a
        // kennel is taken for empty with them alive. Switch() would say so.)
        const std::size_t i = static_cast<std::size_t>(k);
        if (!(i < world.mSlogSpawnersSpent.size() && world.mSlogSpawnersSpent[i]))
        {
            return "had the kennels let out and shot their Slogs";
        }
    }
    const Entity* mineLeft = mOnto != 0 ? world.Find(mOnto - 1) : nullptr;
    if (mineLeft && !mineLeft->mGone && world.Switch(mineLeft->mSwitch) == 0)
    {
        return "got onto the mine";
    }
    // (dead is the game's dead state only, the TLV destroyed or the body seen (Entity::mGone), or got rid of some other way
    // (World::mFleechKilled): one off the screen, not listed in World::mSligs, is still about)
    const Entity* target = shotToo && mShootSlig != 0 ? world.Find(mShootSlig - 1) : nullptr;
    if (target && !target->mGone && world.mFleechKilled.count(target->mId) == 0)
    {
        return "shot Slig#" + std::to_string(target->mId);
    }
    return {};
}

bool RaidShotClear(const NavGraph& nav, const World& world, const SligAt& me, s32 targetX, s32 aheadX)
{
    const s32 reach = std::max(std::abs(targetX - me.mX), std::abs(aheadX - me.mX));
    if (reach > 22)
    {
        return false;
    }
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon || !e.mLive || e.mGone || e.mHalf || std::abs(e.mLiveY - me.mY) >= 260)
        {
            continue;
        }
        if (nav.ZCovered(e.mLiveX, e.mLiveY, -12, 12, 55))
        {
            continue;
        }
        if (std::abs(e.mLiveX - me.mX) <= reach + 15)
        {
            return false;
        }
    }
    return true;
}

ClearSligTask::Away ClearSligTask::AwayCheck(const std::vector<SligAt>& sligs, bool seen, s32 seenX, s32 seenY, const SligAt& me, s32 x1, s32 x2, s32 waited)
{
    Away none;
    if (!seen || waited >= kAwayBudget)
    {
        return none;
    }
    for (const SligAt& s : sligs)
    {
        // (the Slig last seen: alive, not hit (Motion_37 shaking, Motion_44 falling to bits), not one taken over)
        if (s.mPossessed || s.mMotion == 37 || s.mMotion == 44 || std::abs(s.mX - seenX) > 250 || std::abs(s.mY - seenY) > 45)
        {
            continue;
        }
        // (in reach it is a target, not away; and well off the stretch it is no longer a Slig seen from here)
        if ((s.mX >= x1 - 25 && s.mX <= x2 + 25) || s.mX < x1 - 450 || s.mX > x2 + 450)
        {
            continue;
        }
        Away a;
        a.mLeft = s.mX < x1;
        a.mX = s.mX;
        a.mY = s.mY;
        const s32 endX = a.mLeft ? x1 : x2;
        const s32 grid = NavGraph::GridStep(me.mHalf);
        a.mKind = std::abs(me.mX - endX) > grid ? Away::Kind::eWalk : (me.mFacingLeft != a.mLeft ? Away::Kind::eTurn : Away::Kind::eWait);
        return a;
    }
    return none;
}

} // namespace BotAe
