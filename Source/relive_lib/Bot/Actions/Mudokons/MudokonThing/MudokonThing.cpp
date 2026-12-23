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

// Makes the offers for one Mudokon: sorry, kill, and the rescue through the nearest bird portal it can go to, with
// what stands in the way worked out first. What each piece is for: Actions/Mudokons/MudokonThing/TABLE.txt
void Domain::Builder::MudokonThing(const Entity& entity, const std::string& name, DomainStep& step)
{
    Rescuing rescuing{entity, name, step};
    const s32& home = rescuing.mHome;
    s32& led = rescuing.mLed;
    const Entity*& best = rescuing.mBest;
    s32& bestDist = rescuing.mBestDist;
    std::vector<Goap::Fact>& effects = rescuing.mEffects;
    s32& askFrom = rescuing.mAskFrom;
    const bool& aoAlone = rescuing.mAoAlone;

    const NavGraph& nav = mNav;
    const World& world = mWorld;
    bool& kills = mKills;
    Domain& d = mD;
    if (entity.mGone)
    {
        d.mStart.Set(Key::Mud(entity.mId), 1);
        return;
    }
    FindWhereItIsNow(rescuing);
    rescuing.mNode = led >= 0 ? led : home;
    const s32& node = rescuing.mNode;
    if (node < 0)
    {
        return;
    }
    // (AE save_all: a sick one, with no power yet to cure it: it hears nothing, works no wheel and can't be led. It waits
    // for the way back through after both trials. Necrum's path 3, the first time through: "the Mudokon stayed sick"
    // over and over, 60,000 frames.)
    if (SickForNow(nav, world, entity))
    {
        return;
    }
    OfferToSaySorryToAnAngryWorker(rescuing);
    OfferToKillIt(rescuing);
    StartFromTheCellItWalksFrom(rescuing);
    MarkEveryCellItCanWalkTo(rescuing);
    FindThePortalItIsLedTo(rescuing);
    if (!best)
    {
        return;
    }
    step.mKind = StepKind::eRescue;
    step.mOther = best->mId;
    WorkOutWhatTheRescueGives(rescuing);
    WorkOutWhereItIsToldFromOnALedgeInTheBarracksOrBrewery(rescuing);
    // (AO, saving them: on a floor he can never get onto, its portal along that floor on another screen: told from a cell of
    // its own screen he can get to (it hears him anywhere on its screen), and brought along its floor by his x onto the
    // portal's screen, where it runs to the portal alone at his chant (RescueTask's lead by x, AoLeadByX). The Paramonian
    // Temple's path 2, Secret A: "Get one of the Mudokons ready to follow you then ... do a running roll into the tube
    // returning to the left side where you can stand and chant to open two portals".)
    // (with Paramites that team up on the level he chants from (PackLevel): only with a piece of meat for them, spent by the
    // rescue: put down on the screen he tells it from, which draws them all off after it (AO Paramite::FindMeat looks for meat
    // on the screen shown, wherever the Paramite is), as he goes the other way. "Jump to knock some meat to the floor and
    // immediately jump down and do a running roll into the tube".)
    rescuing.mFeedPack = false;
    bool& feedPack = rescuing.mFeedPack;
    rescuing.mNeedArrival = false;
    // (and on a floor he has only a far way onto, from a cell of its screen: the same, as Domain::AoFarOnto has it. The Stock Yards'
    // path 2: #9006 sent off the ledge of 315 ahead of #10007 stands at 4636,675; the way onto that floor from the 796 floor under it
    // goes back over the Slig's floor of 800 and through the portal of 3537, where he died at d251.)
    rescuing.mReachesMud = AbeReaches(node);
    WorkOutWhereItIsToldFromInAo(rescuing);
    rescuing.mPre = std::vector<Goap::Fact>{regionFact(askFrom), {Key::Mud(entity.mId), 0}};
    std::vector<Goap::Fact>& pre = rescuing.mPre;
    WaitForTheFeedOfThePackToBeOver(rescuing);
    WantTheWayOfABlindOneOpen(rescuing);
    KeepASwitchItsWayWantsBothWaysOutOfThePlan(rescuing);
    WantTheDrillsOnThePortalsFloorOfABlindOneStopped(rescuing);
    WantAGreeterOnThePortalsFloorDead(rescuing);
    WantAnAngryWorkersWheelStoppedForTheDrillsOnTheFloor(rescuing);
    WantTheDrillsOnTheWayItIsLedStoppedByASwitch(rescuing);
    WantTheSligsOnAnUpsetOnesFloorFriedFirst(rescuing);
    WantTheOrbsOnThePortalsScreenBlownUp(rescuing);
    WantTheWallsBetweenTheOthersAndThePortalOff(rescuing);
    WantThePortalsSwitchOn(rescuing);
    WantWhatEachWayAcrossNeeds(rescuing);
    WantTheSligsLevelWithItsWayDeadOrAsleep(rescuing);
    WantATrapDoorItsWayLandsOnOpenWhenItDropsThroughToo(rescuing);
    // (AE, saving them: one penned in with a Slog by gates its own steps flip, FeeCo's Secret 21: worked from the floor
    // above by SlogPenTask, from the cell he calls it from. Led along its floor as above, it walked into the Slog.)
    Domain::SlogPen pen;
    if (entity.mBlind && mSaves && nav.Input().mIsAe && FindSlogPen(nav, world, entity, *best, pen))
    {
        DomainStep penStep = step;
        penStep.mKind = StepKind::eSlogPen;
        penStep.mEntity = entity.mId;
        penStep.mOther = best->mId;
        penStep.mEdge = pen.mCallCell;
        std::vector<Goap::Fact> penPre{regionFact(pen.mCallCell), {Key::Mud(entity.mId), 0}};
        if (best->mInputs[0] > 1)
        {
            penPre.push_back({Key::Switch(best->mInputs[0]), 1});
        }
        add("Lead " + name + " past the Slog of its pen to BirdPortal#" + std::to_string(best->mId), penPre, effects, 600, penStep);
        d.mRescuable.push_back(entity.mId);
        return;
    }
    WantASadOnesKeeperShotFirst(rescuing);
    WantASligUnderAnOrbOnItsFloorRidOfFirst(rescuing);
    // (AE, saving them, the Brewery's Zulag 10: with a Slig on its floor whose beat goes over more than one screen, the
    // rescue with that Slig dead first, by the Slig taken over that goes after it (the lever pulled with Slig#4003, then
    // kill ...): "use the teleporter to reach the top level, kill the Slig up there". Without, RescueTask's chant from the
    // floor under it gets it on some of its passes only, and #7001 and #8001 of the top floor were saved in some full runs
    // and not in others (c48, c51). That way stays, dearer, for when the other can't be had.)
    rescuing.mDearer = 0;
    s32& dearer = rescuing.mDearer;
    OfferToRescueWithTheSligOfItsFloorDeadFirst(rescuing);
    WantTheSlogKennelsOnItsWayEmptiedFirst(rescuing);
    // (AO, saving them: one on a ledge with a Slog asleep on the floor under it: that Slog dead first. Talked to, the Slog wakes
    // and leaps up at the ledge, he leaves it and the Mudokon goes back to its work. The Rupture Farms return's path 8, #2006 on
    // the ledge of 1314..1389,215 over the Slog asleep at 1405,315: "a Slog awake under this ledge: leaving as it leaps up" twelve
    // times, "the Mudokon keeps wandering off", and the grenade rolled at that Slog only after, a24s2.)
    // (and one with a Slog asleep on its screen within 640, up on a ledge or level: any word to it wakes the Slog, which comes for him on its
    // floor. Chanted for from a refuge instead, below. The Stock Yards' path 4, Secret E: #12001 at 3512,1276 and Slog#12002 asleep on the
    // ledge of 3651,1173: the hello woke it, 7 deaths of the first 8.)
    rescuing.mSleepersDead = {};
    WantTheSlogsAsleepNearItDeadFirst(rescuing);
    WantTheSligsOfTheBackgroundThatShootGoneFirst(rescuing);
    WantTheRingUsedUpWhereTheChantWouldBlowBombsUp(rescuing);
    WantTheMinesOnThePortalsWayGoneFirst(rescuing);
    add("Rescue " + name + " via BirdPortal#" + std::to_string(best->mId), pre, effects, 400 + bestDist / 4 + dearer, step);
    if (feedPack && d.mActions.back().mSpend.mKey == 0)
    {
        d.mActions.back().mSpend = {Key::kMeat, 1};
    }
    d.mRescuable.push_back(entity.mId);
    WorkOutWhetherItRunsToThePortalAloneOrIsOnASlogsFloor(rescuing);
    NoteTheRescueAnAoMudokonIsLedTo(rescuing);
    // (AO: on its portal's floor within reach of it, a Mudokon is rescued by a chant alone from a cell of the screen too, whether or not he can get
    // onto its floor: the cheaper way where he can, as it needs no hello, no lead and no word near its doves. The Scrabanian Temple's path 1, #8003
    // and #8007 on the ledge of portal 8000: the hello from the ledge was inside the doves' reach and scared them off, every time.)
    // (only where the hello can't be said from out of the doves' reach: a Mudokon that can be led from a free cell is led, as it was, Rupture Farms' path 15's
    // #16002 chanted for alone first took the order of the saves from #15016)
    rescuing.mHelloScares = aoAlone && node >= 0 && !AoHelloFree(nav, world, entity.mId, node, entity.mHalf, best->mX1, best->mY2);
    OfferToRescueByAChantFromAnotherPlace(rescuing);
}

} // namespace Bot
