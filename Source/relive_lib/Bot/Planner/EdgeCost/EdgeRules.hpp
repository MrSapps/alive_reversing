#pragma once

#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "EdgeSpans.hpp"
#include <array>
#include <memory>
#include <optional>
#include <set>
#include <vector>

namespace Bot {

// What is true of the world, taken once when EdgeCostFn is called (by the pieces of Facts.cpp, in order): what every way is asked against
struct EdgeSituation final
{
    bool mPastScrabs = false;   // from the arguments of EdgeCostFn
    bool mInTheOpen = false;   // from the arguments of EdgeCostFn
    bool mPastFacing = false;   // from the arguments of EdgeCostFn
    const u32* mFrameNow = nullptr;   // the bot's frame, to see that a cost function is not asked in another frame than the one it was made in
    const PathKnowledge* mKnow = nullptr;   // taken by TakeThePlainFacts
    const World* mWorld = nullptr;   // taken by TakeThePlainFacts
    const std::set<s32>* mOnly = nullptr;   // taken by TakeThePlainFacts
    bool mTimedRun = false;   // taken by TakeThePlainFacts
    s32 mAbeX = 0;   // taken by TakeThePlainFacts
    s32 mDangerLet = 0;   // taken by TakeThePlainFacts
    std::set<s32> mCycling;   // taken by FindTheSwitchesThatKeepTurningOver
    s32 mFleeEdge = 0;   // taken by FindTheEdgeHeWasSentToFleeBy
    bool mCharged = false;   // taken by FindWhetherHeHasThePowerToGoUnseen
    bool mChanted = false;   // taken by FindWhetherHeHasThePowerToGoUnseen
    bool mUnseenRun = false;   // taken by FindWhetherHeHasThePowerToGoUnseen
    bool mPowerFirst = false;   // taken by FindWhetherThePowerToGoUnseenCanBeHadFirst
    std::vector<std::array<s32, 5>> mFlierBoxes;   // taken by FindWhereFlyingSligsFly
    s32* mRefused = nullptr;   // taken by FindWhereARefusalIsNoted
    std::vector<s32> mKeepLiftAt;   // taken by FindTheLiftsKeptForAGlukkon
    std::vector<s32> mKeepShafts;   // taken by FindTheLiftsThePlanNeeds
    std::vector<std::array<s32, 4>> mStayers;   // taken by FindTheSligsThatNeverLeaveTheirScreen
    s32 mMountX = 0;   // taken by FindTheBeastAndTheBackgroundSligs
    std::vector<Domain::ZSight> mSights;   // taken by FindTheBeastAndTheBackgroundSligs
    std::set<s32> mSligPairs;   // taken by FindTheSligsThatWalkInPairs
    std::vector<std::array<s32, 3>> mGuards;   // taken by FindTheScrabsThatWereStopped
    bool mCallLifts = false;   // taken by FindWhetherLiftsAreCalledBack
    bool mZSligs = false;   // taken by FindTheSligsThatShootFromTheBackground
};

// One way being asked about, and what the rules that look at it hand on to each other (filled in the order of the rules)
struct EdgeAsk final
{
    // One for all the ways asked: made once, with the situation, then Set to each way in turn
    explicit EdgeAsk(const EdgeSituation& situation);
    void Set(const NavEdge& e);

    const EdgeSituation& mSituation;
    const NavEdge* mEdge = nullptr;
    s32 mIndex = 0;   // which edge of the nav graph
    const NavNode* mFrom = nullptr;   // the node the way starts at
    const NavNode* mTo = nullptr;   // the node the way ends at
    s32 mCondSwitch = 0;   // the switch the way depends on (0: none), found by the rule that asks
    s32 mCondValue = 0;   // the value that switch must have
    bool mUnseenNow = false;   // he is unseen now, or the power to be so is on its way
    const EdgeSpans& mSpans;   // what each way passes over (the graph's, worked out once)
    // The things of the world that matter to the rules, picked out once when the cost function is made (the world does not change while it is held)
    std::vector<const Entity*> mDrills;   // the drills (World::SweepOver looks through all the things)
    // What the snapshots above were taken from: the frame, and the world's lists (EdgeAsk::Set asserts they are still so)
    u32 mMadeInFrame = 0;
    const void* mEntitiesThen = nullptr;
    std::size_t mEntityCountThen = 0;
    const void* mSligsThen = nullptr;
    std::size_t mSligCountThen = 0;
    std::vector<AwakeSlig> mAwakeSligs;   // the Sligs awake and in sight of what runs in the open, with the screen of each
};

// The reasons a way is refused or dear, as rules asked in order (Rules.cpp: AskTheRules)
struct EdgeRules final
{
    using Answer = std::optional<s32>;
    // The kinds of way (EdgeKind) a rule can have a word about, one bit each: the others skip it
    template <class... Kind>
    static constexpr u32 Kinds(Kind... kinds)
    {
        return ((1u << static_cast<u32>(kinds)) | ... | 0u);
    }

    // All the rules, in order, for one way (Rules.cpp)
    static Answer AskTheRules(EdgeAsk& ask);
    // What one way costs him (-1: refused)
    static s32 Cost(EdgeAsk& ask, const NavEdge& e);
    static NavGraph::EdgeCost AsCostFunction(const std::shared_ptr<const EdgeSituation>& situation);

    // WaysThatAreRuledOutAtOnce: Ways that are banned, or that a jump or a drop makes too risky, before anything else is asked.
    // A way that was banned (it killed him, or led nowhere) is refused.
    static inline Answer RefuseAWayThatIsBanned(EdgeAsk& ask);
    // AO: a running jump that catches a rim is taken only where the plain jump to that cell lands by a Slig.
    static inline Answer RefuseARunningJumpToACatchWhereThePlainJumpDoes(EdgeAsk& ask);
    // AE, saving Mudokons: up a hoist out of a shadow that a Slig walking its beat turns round near is dear (+6000).
    static inline Answer MakeAClimbOutOfAShadowDearWhereASligsBeatEnds(EdgeAsk& ask);
    // AE, saving Mudokons: a running jump up to a ledge whose run-up is in the open along a floor awake Sligs walk is
    // refused.
    static inline Answer RefuseARunningJumpUpOverTheOpenFloorOfAwakeSligs(EdgeAsk& ask);
    // A fall down to within three cells of a bird portal that is not open (it scares its doves) is refused.
    static inline Answer RefuseAFallThatScaresABirdPortalsDoves(EdgeAsk& ask);
    // AE, saving Mudokons: a hop over a scrap of floor is refused while there are Mudokons on the floor it lands on.
    static inline Answer RefuseAHopOverAScrapOfFloorBeforeItsMudokonsAreSaved(EdgeAsk& ask);
    // AO: a way the flying mines leave no time for, while they are about, is refused.
    static inline Answer RefuseAWayTheFlyingMinesLeaveNoTimeFor(EdgeAsk& ask);
    // OnTheBeastAndOnTheRun: Getting on the beast he rides; a run from Slogs; the ways the plan limits the search to.
    // Getting on the beast: refused where it is not to be had, else dearer the farther it has to be called over.
    static inline Answer PriceGettingOnTheBeast(EdgeAsk& ask);
    // At a run from Slogs: any running jump to where the jump he was sent to goes is cheap (20).
    static inline Answer TakeTheJumpToWhereTheFleeingJumpGoes(EdgeAsk& ask);
    // At a run from Slogs: down onto their floor right by one of them is dear (+5000).
    static inline Answer KeepOffTheFloorOfSlogsHeJustCameUpOff(EdgeAsk& ask);
    // At a run from Slogs: off the end of a floor a drill is on its way along, the running jump down is cheap (20).
    static inline Answer MakeTheRunningJumpDownOffAFloorsEndCheapAlongADrill(EdgeAsk& ask);
    // When the search is limited to some edges, any other way is refused.
    static inline Answer RefuseWaysTheSearchWasNotLimitedTo(EdgeAsk& ask);
    // UnderSecurityOrbs: Walks and drops onto a screen where a Slig is awake under a security orb.
    // AE: through an open gate on a floor Sligs walk under a security orb, to the side its lever is on, is dear
    // (+3000).
    static inline Answer MakeAWalkThroughAnOpenGateUnderAnOrbDear(EdgeAsk& ask);
    // AE: a jump or a drop onto a screen where a Slig is awake under a security orb is dear (+4000) where a quiet way
    // down is near.
    static Answer MakeAJumpOrDropOntoASligsScreenUnderAnOrbDear(EdgeAsk& ask);
    // JumpsThatWakeOrNeedAFlyingSlig: Running jumps with no stop between, and running jumps that wake a Fleech.
    // Running jumps with no stop between are refused unless a flying Slig is about to get him where he stops.
    static inline Answer RefuseRunningJumpsWithNoStopBetweenWithoutAFlyingSlig(EdgeAsk& ask);
    // A running jump that starts within nine cells of a Fleech asleep, with none awake to get away from, is refused.
    static inline Answer RefuseARunningJumpThatWakesAFleech(EdgeAsk& ask);
    // WaysThatAreShutNow: Ways that a switch, a mine or a trap door shuts for now.
    // A way whose switch is not as it needs to be is refused (dear, where Sligs walk it in pairs), unless it turns
    // over by itself or a lift is there.
    static inline Answer RefuseAWayThatIsShutNow(EdgeAsk& ask);
    // AO: a way into a mine that is still there, where the beam of an electric wall reaches its cell, is refused.
    static inline Answer RefuseAWayIntoAMineThatIsStillThere(EdgeAsk& ask);
    // AO: a running jump over several mines of different switches is refused while any of the others is still there.
    static inline Answer RefuseAJumpOverSeveralMinesWhileAnyIsThere(EdgeAsk& ask);
    // A walk past several barriers is refused while any of the others is shut (NavEdge::mMoreBarriers).
    static inline Answer RefuseAWalkPastSeveralBarriersWhileAnyIsShut(EdgeAsk& ask);
    // Off a trap door that keeps opening: rolled off to hang from the ledge beyond (cheap), and a hop dear.
    static inline Answer RollOffATrapDoorThatKeepsOpening(EdgeAsk& ask);
    // FloorsAScrabOrSligsWatch: Floors that a loose Scrab can get at him on, or that Sligs watch.
    // Onto a floor a loose Scrab can get at him on is refused (unless the stretch was timed against the Scrab).
    static inline Answer RefuseOntoAFloorALooseScrabCanGetAtHimOn(EdgeAsk& ask);
    // AO: onto the cells by a Scrab that was stopped, and the low cells by it, is refused.
    static inline Answer RefuseOntoACellByAScrabThatWasStopped(EdgeAsk& ask);
    // Onto a floor Sligs watch, with no shadow to go by, is refused where the power to go unseen can be had first.
    static inline Answer RefuseOntoAFloorSligsWatchUnlessUnseen(EdgeAsk& ask);
    // AO: over a gap to land stood by an awake Slig is dear (+400) where a jump from the same floor catches the ledge
    // instead.
    static inline Answer MakeALandingByASligDearWhereAJumpCatchesTheLedge(EdgeAsk& ask);
    // ClimbsAndJumpsUp: Climbs and jumps up to a ledge: dear near a flying Slig, cheap where something is after him.
    // A climb that ends within a flying Slig's track is very dear (+30000).
    static inline Answer MakeAClimbByAFlyingSligsTrackDear(EdgeAsk& ask);
    // AO: a running jump whose run-up starts on the first or last cell of a screen's floor is dear (+100).
    static inline Answer MakeAJumpFromTheLastCellOfAScreenDear(EdgeAsk& ask);
    // AE: under a thing that falls again before he is through is dear (+2000), so that the hop over where it lands is
    // taken.
    static inline Answer MakeAWayUnderThingsThatFallAgainDear(EdgeAsk& ask);
    // AO: the jump up to a ledge off a lift's platform is cheap (70) only for him on that lift.
    static inline Answer MakeTheJumpOffALiftUpToALedgeCheapOnlyFromTheLift(EdgeAsk& ask);
    // AO: a jump up a hoist from a stand, with a Scrab after him or over his floor, is cheap (20).
    static inline Answer TakeAJumpFromAStandUpAHoistWithAScrabAbout(EdgeAsk& ask);
    // A running jump up a hoist is cheap (20) when bats, a timed way, Slogs, a Scrab, a Slig, a Fleech or Paramites
    // would catch him in the stop and the climb.
    static Answer TakeARunningJumpUpAHoistWhereTheStopAndClimbWouldBeCaught(EdgeAsk& ask);
    // Lifts: Lifts: onto a platform only where the lift is, and not over a shaft while it is there.
    // Riding away from a lift that is kept at its floor (for a Glukkon, or for the plan) is refused.
    static inline Answer RefuseRidingAwayFromALiftThatIsKept(EdgeAsk& ask);
    // Onto a lift's platform from another shaft is refused where the lift is not at that stop.
    static inline Answer RefuseOntoALiftsPlatformWhereTheLiftIsNot(EdgeAsk& ask);
    // A jump over the shaft of a lift is refused while the lift is there.
    static inline Answer RefuseAJumpOverALiftShaftWhileTheLiftIsThere(EdgeAsk& ask);
    // Drills: Hops and jumps along a floor with a drill at work over it.
    // A running jump whose flight goes through where a drill travels is refused (it is timed a cell at a time).
    static inline Answer RefuseAJumpWhoseFlightGoesThroughADrill(EdgeAsk& ask);
    // A hop or running jump along a floor with a drill at work over a cell on the way is refused.
    static inline Answer RefuseAHopOverCellsADrillIsOver(EdgeAsk& ask);
    // FallsAndHopsDown: Falls and hops down: dear where something hears the landing or waits below.
    // AE: a walk off a ledge into a shadow on a floor Sligs are awake on is dear (+300) where a hoist down is.
    static inline Answer MakeAFallIntoAShadowDearWhereAHoistDownIs(EdgeAsk& ask);
    // A standing hop along a floor with a flying Slig about is dear (+30): a running jump is the way.
    static inline Answer MakeAStandingHopAlongAFloorWithAFlyingSligDear(EdgeAsk& ask);
    // A hop off the end of a floor, unseen where Sligs watch, is dear (+60): the run off the end is the way.
    static inline Answer MakeAHopOffTheEndOfAFloorDearWhenUnseen(EdgeAsk& ask);
    // AO: in a timed run through a trap door, the hop off the end is dear (+60): the run off the end is the way.
    static inline Answer MakeATimedHopDear(EdgeAsk& ask);
    // A hop down within 150 px of a pack of Paramites is dear (+400).
    static inline Answer MakeAHopDownAmongParamitesDear(EdgeAsk& ask);
    // Past a drill takes waiting for it, and nerve: dear (+150).
    static inline Answer MakeWaitingForADrillDear(EdgeAsk& ask);
    // Down onto a floor in front of an awake Slig that faces the landing is refused: it shoots before he is away.
    static inline Answer RefuseDownOntoAFloorInFrontOfASligThatFacesTheLanding(EdgeAsk& ask);
    // AE: down right by an awake Slig, out of the shadows, where there are Brews to fart it with, is refused.
    static inline Answer RefuseDownRightByASligWhereBrewsAre(EdgeAsk& ask);
    // AE: a fall or hop down that every Slig on that screen hears is dear (+400), where a hoist down is to be had.
    static inline Answer MakeALandingHeardByASligOnItsScreenDear(EdgeAsk& ask);
    // AE: down onto the beat of an awake Slig that never leaves its screen, in the open, is very dear where a hidden
    // cell of that floor is to be had.
    static inline Answer MakeALandingOnTheBeatOfASligThatStaysOnItsScreenDear(EdgeAsk& ask);
    // ThingsThatWakeOrHuntHim: Fleeches, Slogs, plates and bird portals near where he goes.
    // Up a hoist with a Fleech awake on the screen is dear (+2000): it is up after him in 25 frames.
    static inline Answer MakeAClimbWithAFleechAwakeOnTheScreenDear(EdgeAsk& ask);
    // A far hop down onto a floor a Slig walks is refused unless it lands in a shadow.
    static inline Answer RefuseAFarHopDownOntoAFloorASligWalks(EdgeAsk& ask);
    // AE: down onto a floor with Slogs up on it is dear (+3000).
    static inline Answer MakeDownOntoAFloorWithSlogsUpOnItDear(EdgeAsk& ask);
    // AE: walked or run onto a plate that turns on a barrier ahead is dear (+3000), so that it is hopped over.
    static inline Answer MakeWalkingOntoAPlateThatTurnsOnABarrierAheadDear(EdgeAsk& ask);
    // A landing close by a Fleech asleep is dear (+3000): it wakes at the thud.
    static inline Answer MakeAFallBesideAFleechAsleepDear(EdgeAsk& ask);
    // Close by a bird portal its birds fly off, and that is the end of it until the screen comes round again: dear
    // (+3000).
    static inline Answer MakeAWayCloseByABirdPortalDear(EdgeAsk& ask);
    // On foot into the open floor in front of a still background Slig, too wide to run across before it shoots, is
    // dear (+3000).
    static inline Answer MakeGoingOnFootIntoABackgroundSligsSightDear(EdgeAsk& ask);
    // GettingOffTheBeastAndPassingSligs: Getting off the beast, and passing an awake Slig along a floor.
    // Off the beast by a screen's edge is refused: it does not stop there.
    static inline Answer RefuseGettingOffTheBeastAtAScreensEdge(EdgeAsk& ask);
    // Off the beast on the screen of a Slig asleep at its level, or of a background Slig that shoots into the
    // foreground, is dear.
    static inline Answer MakeGettingOffTheBeastOnASligsScreenDear(EdgeAsk& ask);
    // AE: along a floor past an awake Slig that stands on it, or walks his way, is dear (+3000).
    static inline Answer MakePassingAnAwakeSligAlongAFloorDear(EdgeAsk& ask);
};

} // namespace Bot
