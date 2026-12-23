#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
#include "../Recruit.hpp"
#include "../../../BeatWay.hpp"
#include "../../../FollowBelow.hpp"
#include "../../../FartFlight.hpp"
#include "../../../ZCrossing.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../../Planner/DomainHelpers.hpp"

namespace Bot {

// A feed that is only just done leaves the arrival not so: the rescue by the sack waits until it is over.
void Domain::Builder::WaitForTheFeedOfThePackToBeOver(Rescuing& rescuing)
{
    const World& world = mWorld;
    Domain& d = mD;
    bool& needArrival = rescuing.mNeedArrival;
    std::vector<Goap::Fact>& pre = rescuing.mPre;

    if (needArrival)
    {
        // (a feed that is only just done leaves it not so: until it is over, 400 frames, the rescue by the sack is not begun from the pack's floor, but
        // from a landing on it, out and in again; Bot::mPackFedFrame)
        d.mStart.Set(Key::kPackArrival, PackArrivalStart(world.mPackBusy));
        pre.push_back({Key::kPackArrival, 1});
    }
}

// AE, saving them: a Greeter on the portal's floor zaps any Mudokon that moves in its beam: dead first.
void Domain::Builder::WantAGreeterOnThePortalsFloorDead(Rescuing& rescuing)
{
    const Entity*& best = rescuing.mBest;
    std::vector<Goap::Fact>& pre = rescuing.mPre;

    // (AE, saving them: a Greeter on the portal's floor zaps any Mudokon that moves in its beam: dead first. Necrum's path
    // 5, secret 12: "prompting the Greeter to chase you and blow himself up. Go say Hello and Sorry to the Mudokons")
    for (const Entity& greeter : NoneOf<Entity>())
    {
        if (greeter.mKind == EntityKind::eGreeter && !greeter.mGone && greeter.mHalf == best->mHalf && std::abs(greeter.mY2 - best->mY2) <= 30 && std::abs(greeter.CentreX() - best->CentreX()) <= 300)
        {
            // (the Brewery's Zulag 4 (path 18): not one on another screen that isn't between him and the portal. Greeter#1008
            // at 662, kept on its screen by its bounds, is 300 from portal #3004 at 962, and with it the rescues of #4005 and
            // #4010 waited for a second Slig to be called, which shot one of them, wired, as it came down: lost every run.)
            
            pre.push_back({Key::Mud(greeter.mId), 2});
        }
    }
}

// AE, saving them: drills kept going by an angry worker's wheel: sorry to that one first.
void Domain::Builder::WantAnAngryWorkersWheelStoppedForTheDrillsOnTheFloor(Rescuing& rescuing)
{

    // (AE, saving them: drills at work on the portal's floor between the Mudokon and the portal that an angry worker's
    // wheel keeps going: "sorry" to that one first, and his wheel stops them. The Mudomo vault's path 15: the drills of
    // sw23 over the floor of 719 run while Mudokon#6002 turns wheel #6017, which goes off when it is let go.)
    
}

// AE, saving them: an upset one on a floor Sligs walk that electric walls can get: with them got first.
void Domain::Builder::WantTheSligsOnAnUpsetOnesFloorFriedFirst(Rescuing& rescuing)
{

    // (AE, saving them: an upset one on a floor Sligs walk that electric walls can get: with them got first. It stands and
    // sighs every so often of itself (Mudokon::Brain_2_CrouchScrub, sad), and a Slig of its floor facing it shoots it while
    // it is on Abe's screen (Slig::Brain_Walking, "Is a mud being noisy"). The Barracks' Trophy Room: the sad ones the ghost
    // lock of 551,460 drops to the floor of 460; the Slig walking it shot #2009 at 549 as Abe waited on the ledge of 412,360,
    // 41 killed in all. "Chant to become invisible ... pull the lever to fry the Sligs ... Now go back, say Sorry".)
    
}

// The chant is on the portal's screen, and a security orb there zaps him for it: each such orb blown up first.
void Domain::Builder::WantTheOrbsOnThePortalsScreenBlownUp(Rescuing& rescuing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const Entity*& best = rescuing.mBest;
    std::vector<Goap::Fact>& pre = rescuing.mPre;

    // (AE, saving them: the chant is on the portal's screen, and a security orb there zaps him for it (SecurityOrb, kEventAbeOhm):
    // with each such orb blown up first. The Barracks' Bombing Range, path 14: chanted for #6002/#6003 at portal #5002 of
    // 1212,1500 under orb #5001 at 1275, knocked back each time, "chanting didn't send the Mudokon through" for good.)
    // (AO, saving them: the same by AO's claw (SecurityClaw::VUpdate: 20 frames after kEventAbeOhm he is knocked out of the
    // chant and drops what he carries; the worker portal, not chanted at when it gets to ActivePortal_6, is dead).
    // RuptureFarms' path 15: chanted for the two of 6473 and 6573,1280 under the claw of 6448,1125, eight times, and
    // then the grenades were gone for and the chant for ever, a4.)
    if (mSaves)
    {
        const s32 portalCam = nav.CameraOf(best->CentreX(), best->mY2 - 5);
        for (const Entity& orb : world.mEntities)
        {
            const Goap::Fact blown{Key::Switch(World::HazardSwitch(orb.mId)), 1};
            if (orb.mKind == EntityKind::eSecurityOrb && !orb.mGone && nav.CameraOf(orb.mX1, orb.mY1) == portalCam)
            {
                Goap::AddOnce(pre, blown);
            }
        }
    }
}

// AE, saving them: every Mudokon on the portal's screen runs for it at the chant: a wall on between another one and
// the portal is off first.
void Domain::Builder::WantTheWallsBetweenTheOthersAndThePortalOff(Rescuing& rescuing)
{

    // (AE, saving them: every Mudokon on the portal's screen runs for it at the chant, through what is in the way: an electric
    // wall on between another one and the portal is off first. The Barracks' Suite B, path 15: chanted for #2018 at 587,200,
    // #2005 between the walls of switch 221 at 475 and 550 ran into the one at 550, 15 times. "Possess the Slig, then have
    // him open the Slig Voice Lock ... chant to save the pair".)
    
}

// The portal is not there until its switch is on.
void Domain::Builder::WantThePortalsSwitchOn(Rescuing& rescuing)
{
    const Entity*& best = rescuing.mBest;
    std::vector<Goap::Fact>& pre = rescuing.mPre;

    if (best->mInputs[0] > 1)
    {
        // The portal isn't there until its switch is on
        pre.push_back({Key::Switch(best->mInputs[0]), 1});
    }
}

// AO, saving them: the Sligs level with its way on a screen the way crosses, asleep or not: a word to it wakes them,
// one awake shoots along its floor.
void Domain::Builder::WantTheSligsLevelWithItsWayDeadOrAsleep(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const s32& node = rescuing.mNode;
    const Entity*& best = rescuing.mBest;
    std::vector<s32>& bestAcross = rescuing.mBestAcross;

    // (AO, saving them: the Sligs level with its way on a screen the way crosses, asleep or not: a word to it wakes one
    // asleep (AO Slig::Brain_Sleeping), one awake shoots along its floor. RuptureFarms' path 15: #4002 led by the Slig
    // asleep at 9781,316 to the lift, "hello" at 9606, awake 7 frames on, a5. Path 18: the six led to the portal of 8782
    // by the Slig of 8582, #7018 shot four times. "With the Sligs out of the way, Mudokons 6 & 7 are easy.")
    if (mSaves && !entity.mBlind)
    {
        std::vector<s32> on{node};
        for (s32 idx : bestAcross)
        {
            on.push_back(nav.Edges()[idx].mTo);
        }
        if (const s32 pnode = UseNode(nav, *best, nullptr); pnode >= 0)
        {
            on.push_back(pnode);
        }
        std::vector<u32>& met = mWaySligs[entity.mId];
        for (std::size_t i = 0; i < world.mEntities.size(); i++)
        {
            const Entity& slig = world.mEntities[i];
            // (and one a spawner lets out after him on a screen of the way: ArmedChaser; or one out already, made again as he
            // comes onto its screen, on the floor it drops onto: SpawnerOut)
            const bool out = SpawnerOut(nav.Input(), world, i);
            // (and a chaser out already and alive, its switch gone off again: it is after him all the same)
            const bool chasing = slig.mSwitch > 1 && slig.mLive && slig.mInputs[0] == 1;
            if (slig.mKind != EntityKind::eSlig || slig.mGone || (slig.mSwitch > 1 && !ArmedChaser(nav, world, i, -1) && !out && !chasing) || slig.mHalf != entity.mHalf || d.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                continue;
            }
            const s32 dropY = out && !slig.mLive ? SpawnerFloorY(nav.Input(), slig) : -1;
            const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
            const s32 sy = slig.mLive ? slig.mLiveY : dropY >= 0 ? dropY : slig.mY2;
            bool level = false;
            for (s32 n : on)
            {
                const NavNode& c = nav.Nodes()[n];
                level = level || (std::abs(c.mY - sy) <= 30 && nav.CameraOf(c.mX, c.mY - 5) == nav.CameraOf(sx, sy - 5) && !WallBetween(nav, c.mX, sx, c.mY, c.mHalf));
            }
            // (AO, saving them: nor a chaser a spawner lets out (it walks to him wherever he is, ArmedChaser) that drops from its own floor
            // onto the one the way is on, ChaserDropsOnto. The Stock Yards' path 3: the chasers of the zone of the landing come along
            // the top floor of 213 and fall onto the floor of 314 at 365, "a Slig that can't be taken over watches" 55 frames on.)
            if (!level && slig.mSwitch > 1 && slig.mInputs[0] == 1 && slig.mLive)
            {
                level = ChaserDropsOnto(nav, sx, sy, slig.mHalf, on);
                if (level)
                {
                    mDropChasers[entity.mId].push_back(slig.mId);
                }
            }
            if (level)
            {
                met.push_back(slig.mId);
            }
        }
    }
}

// AE, saving them, the Brewery: a trap door its way lands on shut and then drops through open wants it open.
void Domain::Builder::WantATrapDoorItsWayLandsOnOpenWhenItDropsThroughToo(Rescuing& rescuing)
{

    // (AE, saving them, the Brewery: a trap door its way lands on shut and then drops through open wants it open only:
    // open, the drop onto it goes on through, where the way goes next anyway. Zulag 9's shaft: #1005 and #2011 led down
    // "through the series of gaps in the floors", off the ledge of 612,880 onto trap door 194 and down through it to
    // 1140, planned as 194=0 and 194=1 at once, "can't be had from here" for good, s22/brew/z9h70.)
    
}

// AE, saving them: a sad one kept for good by a Slig under an orb: that Slig shot by a raid first.
void Domain::Builder::WantASadOnesKeeperShotFirst(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::vector<Goap::Fact>& pre = rescuing.mPre;

    // (AE, saving them: a sad one kept for good by a Slig under an orb: that Slig shot by a raid first, SligBursts)
    if (const Entity* keeper = SadKeeper(nav, world, entity))
    {
        if (!d.mStart.Has({Key::Mud(keeper->mId), 2}) && RaidCell(nav, world, d.mRegions, *keeper) >= 0)
        {
            pre.push_back({Key::Mud(keeper->mId), 2});
        }
    }
}

// AE, saving them, in FeeCo: a Slig on its floor and screen with an orb there, so that it can not be taken over, is
// rid of first.
void Domain::Builder::WantASligUnderAnOrbOnItsFloorRidOfFirst(Rescuing& rescuing)
{

    // (AE, saving them, in FeeCo: a Slig on its floor and screen, with an orb there so that it can't be taken over, and its
    // beat all on that screen, is rid of first (lured off it, SligBursts): RescueTask's ClearSlig gives up on it. The lobby's
    // Secret 26, Slig#23005 of 1962..2162,460 under the orb of 2166,300: planned without the lure, every rescue failed with
    // "a Slig that can't be taken over watches ... and never leaves its screen".)
    
}

// AO, saving them: a way to its portal through the zone of a Slog kennel wants the kennel's Slogs dealt with first.
void Domain::Builder::WantTheSlogKennelsOnItsWayEmptiedFirst(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity*& best = rescuing.mBest;
    std::vector<Goap::Fact>& pre = rescuing.mPre;

    // (AO, saving them: a way to its portal through the zone of a Slog kennel, which is shut to him until the kennel has let out all
    // its Slogs, wants that done first. The Rupture Farms return's path 10: planned as it was, Slig#5004 was grenaded for the
    // rescue and the kennel's floor stayed shut for good, "no route ... shut by 800000".)
    if (mSaves && !world.mSlogSpawners.empty())
    {
        for (const Goap::Fact& need : LeadWayKennels(nav, world, entity, *best))
        {
            if (!d.mStart.Has(need))
            {
                Goap::AddOnce(pre, need);
            }
        }
    }
}

// AO, saving them: one on a ledge with a Slog asleep on the floor under it, or one within 640: that Slog dead first.
void Domain::Builder::WantTheSlogsAsleepNearItDeadFirst(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::vector<Goap::Fact>& pre = rescuing.mPre;
    std::vector<Goap::Fact>& sleepersDead = rescuing.mSleepersDead;

    if (mSaves)
    {
        for (const u32 slog : AoSleepersUnder(world, entity.mLive ? entity.mLiveX : entity.CentreX(), entity.mLive ? entity.mLiveY : entity.mY2, entity.mHalf, nav.Input().mCamW))
        {
            const Goap::Fact dead{Key::Switch(World::HazardSwitch(slog)), 1};
            if (!d.mStart.Has(dead))
            {
                Goap::AddOnce(pre, dead);
            }
        }
        for (const u32 slog : AoSleepersNear(world, entity.mLive ? entity.mLiveX : entity.CentreX(), entity.mLive ? entity.mLiveY : entity.mY2, entity.mHalf, nav.Input().mCamW))
        {
            const Goap::Fact dead{Key::Switch(World::HazardSwitch(slog)), 1};
            if (!d.mStart.Has(dead) && Goap::AddOnce(pre, dead))
            {
                sleepersDead.push_back(dead);
            }
        }
    }
}

// AO, saving them: a lead through the sight of a Slig of the background that shoots into the foreground wants it gone
// first.
void Domain::Builder::WantTheSligsOfTheBackgroundThatShootGoneFirst(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity*& best = rescuing.mBest;
    std::vector<Goap::Fact>& pre = rescuing.mPre;

    // (AO, saving them: a lead through the sight of a Slig of the background that shoots into the foreground, with no state of it that lets the open
    // stretch pass unseen, wants it gone first: any bullet of a burst at Abe kills the Mudokon beside him, and the whole pair's time in the open is more
    // than any window. The Rupture Farms return's path 18, #10022 at 440: led from 390 under the Slig#10005 of 354..503, shot at 465 on every try;
    // the guide: "chant and explode that tiny Slig in the background" first.)
    if (mSaves)
    {
        for (const Goap::Fact& need : LeadWayShooters(nav, world, entity, *best))
        {
            if (!d.mStart.Has(need))
            {
                Goap::AddOnce(pre, need);
            }
        }
    }
}

// AO, saving them: with the ring's power the chant blows up the bombs of the screen: the rescue is without the ring.
void Domain::Builder::WantTheRingUsedUpWhereTheChantWouldBlowBombsUp(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const World& world = mWorld;
    const Entity*& best = rescuing.mBest;
    std::vector<Goap::Fact>& pre = rescuing.mPre;

    // (AO, saving them: with the ring's power the chant that opens its portal blows up the bombs of the screen, and the ones by
    // where he chants take him and the Mudokon with them: the rescue is without the ring, used up on those bombs from a place clear
    // of them first, or run out. The Rupture Farms return's path 18, #1005 of 1443 and the portal of 1303..1327, the mines right of
    // it: sent for the ring for another's rescue, he came back to this one with it, and 24 frames after "follow me" both were
    // dead, 14 times on two seeds, a32. From a fresh start of the path, with no ring, the same rescue works.)
    if (mSaves && BombsByTheChant(world, entity.mLive ? entity.mLiveX : entity.CentreX(), entity.mLive ? entity.mLiveY : entity.mY2, entity.mHalf, best->CentreX()))
    {
        pre.push_back({Key::kRing, 0});
    }
}

// AO, saving them: no portal is opened with a live mine or bomb on its floor: gone first.
void Domain::Builder::WantTheMinesOnThePortalsWayGoneFirst(Rescuing& rescuing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity*& best = rescuing.mBest;
    std::vector<Goap::Fact>& pre = rescuing.mPre;

    // (AO, saving them: no portal is opened, by a chant or a lead to it, with a live mine or bomb on its floor on the way of the Mudokons that run to it when
    // it opens: gone first. The Rupture Farms return's path 16, the room under the trap door: #10000, #10005 and #10006 all run for the portal of 3636
    // past Mine#10011 of 3513, and "Rescue #10000 by a chant from 3637,1174" with it live had two of them dead, five to seven deaths a case.)
    if (mSaves)
    {
        for (const u32 mine : MinesOnPortalsWay(nav, world, *best))
        {
            const Entity* m = world.Find(mine);
            if (m && !d.mStart.Has({Key::Switch(m->mSwitch), 1}))
            {
                Goap::AddOnce(pre, {Key::Switch(m->mSwitch), 1});
            }
        }
    }
}

} // namespace Bot
