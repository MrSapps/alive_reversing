#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// A way that leads over the floor of a Scrab that waits before it strikes (its attack delay), by a player's
// rule: from somewhere it can't see him (a ledge, a platform) he waits until it is so far off that he is down,
// done and out of its sight again before it could be at him, and only then goes. The floor is crossed a stint at
// a time, from one such place to the next. With an entity, that is used on the way and the nearest safe place
// made for.
class ScrabWaryTask final : public Task
{
    friend struct BotTestAccess;

public:
    // The word and the go of a floor that is not a short beat: the Scrabanian Temple's path 6's. Measured on two floors only: stints of under 100 frames, or a
    // best moment leaving less than twice the frames on the floor; the path 8's long floor (120 frames, best 612 or -75) is not it
    static bool LongFloorGo(bool tight, s32 frames, s32 atBest)
    {
        return !tight && (frames < 100 || (atBest >= 0 && atBest < 2 * frames));
    }
    static s32 FallInsteadOfHop(const NavGraph& nav, const std::vector<s32>& path, const std::vector<char>& hot);
    // Why it fails when a Scrab has given no moment for a long while and nothing else has been tried yet
    static constexpr const char* kNoMoment = "no moment the Scrab leaves for a while";
    ScrabWaryTask(std::string name, s32 goal, u32 entity, s32 value)
        : mName(std::move(name))
        , mGoal(goal)
        , mEntity(entity)
        , mValue(value)
    {
    }
    ~ScrabWaryTask() override;
    void SetSay(u32 mud)
    {
        mSayMud = mud;
    }
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Whether the way from where Abe is to a cell (or, with an entity, to where that is used from) is one for
    // this task: he is out of the Scrabs' sight now, the way leads over such a floor, and its first stint can be
    // done in the time the Scrab gives when it is at the far end of its beat
    // note: what was found, for the log
    // (chased: a crossing that is the only way on with something after him; Fleeches awake don't rule it out)
    // The cells a loose Scrab can get at him on. waitingOnly: only those of Scrabs that wait before they strike.
    static std::vector<char> Hot(const Bot& bot, bool waitingOnly = false);
    static bool BansPortalEdge(bool isAe, EdgeKind kind, s32 destX, s32 targetX);
    static bool BeatAllowsGoAnyway(bool beatDecides, s32 waits, s32 goAnywayAfter);
    static bool HurryOnTheFloor(bool isAe, bool going, s32 wentAt);
    static s32 FloorEnd(const NavGraph& nav, const NavNode& land, const std::vector<char>& hot, s32 dir);
    // (whether a chant can open this portal from where he stands: its doves are there (an idle portal seen) and he is out of their reach. Gone, no chant opens it
    // and he stands there for ever: Stock Yards 6's ledge, 600 frames of chant at the portal at 1341)
    static bool ChantOpens(const World& world, const NavGraph& nav, const NavFeature& portal, const AbeState& abe, bool half);
    // (the frames from the go to the stint's first place, the landing: the hoist down's turn and fall, measured 7)
    static const s32 kRaceDrop = 7;
    static const s32 kWordLead = 70;
    static s32 FramesToGo(s32 scrabX, bool scrabWalksLeft, bool abeRunsRight, bool moving, s32 beatEnd, s32 landingX, s32 framesToLand, s32 maxFrames);
    static bool RaceGo(s32 scrabX, bool scrabWalksLeft, bool abeRunsRight, bool moving, s32 beatEnd, s32 landingX, s32 framesToLand, s32* gapAtLanding = nullptr);
    // (the lure is offered when the stint is along a floor of several screens, a Scrab of it is known but not seen, and he stands on a ledge off that floor to come back to)
    static bool WantsLure(s32 screenChanges, s32 framesOnFloor, bool scrabSeen, bool scrabKnown, bool onALedge, s32 lureState);
    static bool Patrols(s32 motion);
    static bool StaysOnTheFloor(bool curOnIt, bool targetOnIt, bool endsInAPortalOnIt);
    static bool LeavesTheFloorOfATarget(bool targetOnItAndHeComesOntoIt, bool fromOnIt, bool toOnIt, bool byAPortal);
    // The floors the race and the lure are for: two gaps between screens at least and more frames on it than a Scrab's walk to its end and back is (Stock Yards 6's
    // lower floor: 311 to 600 frames over four screens), not a temple's floor of 46 to 108, which the walk rules time
    static constexpr s32 kLongFloorScreens = 2;
    static constexpr s32 kLongFloorFrames = 250;
    static bool UsesChase(s32 screenChanges, s32 framesOnFloor, bool scrabSeenOnHisScreen);
    static bool ShortBeat(s32 floorLength, s32 frames);
    // Where the way leads along the floor he lands on (the last place on it), not where the whole way ends: a portal's far side is another screen
    static s32 GoalOnFloor(const NavGraph& nav, const std::vector<s32>& path, const NavNode& land, s32 target);
    static bool GoMoment(const Bot& bot, const NavEdge& first, const std::vector<char>& hot, s32 goalX, std::string* note, s32 window = 22, s32 low = 0, bool turning = false);
    static bool Wanted(const Bot& bot, s32 goal, u32 entity, std::string* note = nullptr, bool chased = false);

    // The Scrab a hang from the hoist should draw over (HangFromTheHoistWhenAScrabIsOnTheFloorAhead): 0 for none
    static u32 ScrabToTeaseOver(const NavGraph& nav, const World& world, const NavNode& land, s32 dir, const AbeState& abe);

private:
    static s32 GoAnywayAfter(const Bot& bot);
    // AO: a Scrab that walks its beat over the whole floor ahead of him gives no moment: it is teased over to his side first.
    // Hung from the ledge over its floor it sees him and runs at him; pulled up as it runs, it walks on under him and from then
    // on keeps to the floor behind him. The guide: "Drop and hang from the left edge to tease the Scrab then pull up as he
    // charges under you." (Scrabanian Temple's path 8, Secret C; the Stock Yards' path 6 is the same.) Read from the Scrab as
    // it is seen: where it is, whether it runs or is in the air.
    // 0 not begun, 1 down onto the hoist until hung, 2 hung until it runs, 3 pulling up, -1 not again (it did not work, or done)
    s32 mTease = 0;
    s32 mTeases = 0;
    bool mTeaseFace = false;
    s32 mTeaseTries = 0;
    u32 mTeaseFrom = 0;
    u32 mTeaseRunAt = 0;
    s32 mTeaseY = 0;
    u32 mTeaseId = 0;
    bool mTeaseHalf = false;
    // Whether the tease has a step to take now (out), and what is wanted of it
    bool TeaseStep(Bot& bot, TaskStep& out);
    // The Mudokon led over its floor: told "follow me" late, just before the go (see Next)
    u32 mSayMud = 0;
    bool mSaidFollow = false;
    s32 mSaidAt = 0;
    s32 mFollowSeenAt = -1;
    bool mBeatDecides = false;
    bool mChaseDecides = false;
    bool mWordNow = false;
    // AO: the lure of a Scrab that is not seen from the ledge (Stock Yards 6's lower floor of five screens, its Scrab loaded only on the camera it is on): not begun,
    // out along the floor to the first cell of its camera, back to the ledge at a run (the Scrab seen on his screen: it comes after him), back to the ledge by the
    // walk's way (the hoist up), done
    enum class Lure
    {
        eNotBegun,
        eOutAlongTheFloor,
        eBackAtARun,
        eBackToTheLedge,
        eDone
    };
    Lure mLure = Lure::eNotBegun;
    s32 mLureRefuge = -1;
    s32 mLureEntry = -1;
    u32 mLureScrab = 0;
    s32 mChaseLoggedAt = -1000;
    std::unique_ptr<Task> mSay;
    // AO: his own bird portal on a floor a Scrab may be drawn onto is chanted open first (a Scrab within 75 of an idle portal scares its
    // doves for good; one that is open stays open): from where he is, out of the doves' reach. True with a step to take.
    bool OpenPortalStep(Bot& bot, const std::vector<char>& hot, TaskStep& out);
    s32 mPortalChants = 0;
    // Whether the Scrab behind him is where it leaves him the head start to go (its place against the end of its floor), for the stint's first edge
    // (when a way over its floor was last found)
    s32 mFoundAt = -1;
    struct Stint final
    {
        // The edges of the way from where he is: mFirst is the first onto the Scrab's floor (-1: none on the way)
        std::vector<s32> mPath;
        s32 mFirst = -1;
        // The cell where he is out of its sight again, or -1 when the stint ends at the thing to use
        s32 mExit = -1;
        // Where he is on that floor and how many frames in, and the frames in all
        std::vector<std::pair<s32, s32>> mAt;
        s32 mFrames = 0;
        bool mFound = false;
        // After the thing is used: the place out of its sight to make for (the one that leaves most time)
        s32 mRetreat = -1;
        // The cell it ends at, and for a lock the side it is slapped from (0: as it comes)
        s32 mTarget = -1;
        s32 mSide = 0;
        s32 mSpare = 0;
        // The edges of the stint, on to where he is out of sight again: the way that was timed
        std::set<s32> mEdges;
        // The frames from setting out until it can see him: the turn, the jump, the drop
        s32 mLead = 0;
        // The thing is used from a trap door that it opens: the cell on the Scrab's floor he comes down on (-1: no)
        s32 mDrop = -1;
        // The first cell of the Scrab's floor he is on (or drops past, into a well in it)
        s32 mOnto = -1;
        // AO: a hop off a ledge's end with floor behind it for a run-up is a running jump with the run held through the landing (research/scrab_go_plan.md, section 6): the
        // cell it is begun from (the farthest of the ledge that gives the run-up), and the cell of the floor it comes down on, a cell past the hop's
        s32 mRunUp = -1;
        s32 mRunUpLand = -1;
    };
    // The run-up of a hop: from the take-off cell the cells of its ledge behind it, up to kRunUpCells; -1 when there is none, or where the running jump would come down in the mouth of a
    // well or on no cell of the floor. land gets the cell it comes down on
    static s32 RunUpOf(const NavGraph& nav, const NavEdge& hop, const std::vector<char>& hot, s32* land);
    static constexpr s32 kRunUpCells = 2;
    // The take-off cell of a hop that cell is the run-up of (cur itself when it is none)
    static s32 RunUpBase(const NavGraph& nav, s32 cur, const std::vector<char>& hot);
    // The cells the way goes on at a run past the landing of the running jump, and the least that takes (a run stops within three)
    static s32 RunOnAfter(const NavGraph& nav, const std::vector<s32>& path, s32 land, bool left);
    static constexpr s32 kRunOnCells = 4;

    // best: as it would be with the Scrabs at the ends of their beats that suit best
    // face: the way he has to face to use the thing (-1 left, 1 right, 0 any)
    // drop: the cell he falls to when the thing is used (-1: he stays where he uses it)
    static Stint Plan(const Bot& bot, s32 cur, s32 target, bool use, s32 face, s32 drop, const std::vector<char>& hot, bool best, const NavGraph::EdgeCost* all = nullptr);
    // One way, with some edges left out. Plan tries again without the stint of a way whose first stint can't be done
    // in time even at the best moment: the way with the least of the Scrab's floor may lead through its beat.
    static Stint PlanOnce(const Bot& bot, s32 cur, s32 target, bool use, s32 face, s32 drop, const std::vector<char>& hot, bool best, const std::set<s32>& banned, const NavGraph::EdgeCost* allCost = nullptr);
    // The same for a cell or for an entity, which may have two sides to use it from: the one that leaves most time
    static Stint PlanFor(const Bot& bot, s32 cur, s32 goal, const Entity* entity, const std::vector<char>& hot, bool best);
    static std::vector<Domain::LooseScrab> Scrabs(const World& world, bool waitingOnly = false);
    // The frames to spare with the Scrabs where they are (negative: not enough), or with each put at the end
    // of its beat that suits best
    // note: where the Scrab is and where it is taken to be by then, for the log
    // beatKnown: whether every Scrab that counts has been seen to walk its beat from end to end
    static s32 Spare(const Bot& bot, const Stint& stint, const std::vector<char>& hot, bool best, std::string* note = nullptr, bool* beatKnown = nullptr);

    std::string mName;
    s32 mGoal;
    u32 mEntity;
    s32 mValue;
    bool mUsed = false;
    s32 mWaits = 0;
    // (the most to spare seen while waiting: gone for anyway only at a moment that near it)
    s32 mBestSpare = -100000;
    bool mSaidAnyway = false;
    bool mSaid = false;
    u32 mWentAt = 0;
    s32 mRetreat = -1;
    // AO: the Scrab under the ledge he waits on, as last looked at (its id, the frame, its motion), and the frame it was
    // first seen in its turn at the end of its beat there (0: not seen from its start)
    u32 mTurnScrab = 0;
    u32 mTurnLook = 0;
    s32 mTurnMotion = -1;
    u32 mTurnFrom = 0;
    // The bot it has told to keep to the stint's edges
    Bot* mKept = nullptr;
    // On the way to where a stint starts from, kept to the edges that are out of the Scrabs' sight
    bool mPrefix = false;
    s32 mPrefixFails = 0;
    s32 mDepth = 0;
    // The teleporter by the landing was gone for once (see Next)
    bool mTeleTried = false;
    s32 mTeleDrop = -1;
    s32 mTeleHeld = 0;
    s32 mTeleLand = -1;
    s32 mTeleOut = -1;
    std::set<s32> mTeleFirst;
    std::set<s32> mTeleOn;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<Task> mUse;

    // What the pieces of Next share: where Abe is, the Scrab-free places, the thing he goes for, the way over the Scrab's floor that was found, and what is worked out about the moment to go
    struct Waiting final
    {
        Bot& mBot;
        const std::string& mLastFailed;
        // the place Abe stands at
        s32 mCur{};
        // which places the Scrabs can see (the Scrab's floor)
        std::vector<char> mHot{};
        // the thing he goes to use (a trap door, a lever), or none when he goes to a place
        const Entity* mEntity{};
        // whether a Fleech is awake and chasing him within reach
        bool mChased{};
        // the way to the teleporter that was found
        std::vector<s32> mBest{};
        // the place the way over the Scrab's floor is planned from
        s32 mPlanCur{};
        // the way over the Scrab's floor that was found
        Stint mPlanned{};
        // where the way ends
        s32 mTarget{};
        // the frames the way leaves to spare
        s32 mSpare{};
        // whether the Scrab saw him lately and is still after him
        bool mAfter{};
        // whether the beat of the Scrab is known
        bool mBeatKnown{};
        // the frames to spare at the best the way could do
        s32 mAtBest{};
        // whether the frames to spare are enough
        bool mEnough{};
        // whether the way down past the Scrab as it turns is being waited for
        bool mGuideArmed{};
        // the near end of the floor he would come down on
        s32 mLo{};
        // the far end of the floor he would come down on
        s32 mHi{};
        // the end of that floor in the way he goes
        s32 mEnd{};
        // the running jump off that floor, or none
        s32 mOut{};
        // the one Scrab on that floor
        const ScrabAt* mUnder{};
        // how many Scrabs are on that floor
        s32 mCount{};
        // the edges of the way down past the Scrab and up across
        std::vector<s32> mOn{};
        // the way on from the ledge across
        std::vector<s32> mRest{};
        // whether a Fleech is at him where he waits
        bool mBitten{};
        // whether he goes with no moment, after a long wait
        bool mGoAnyway{};
        // the hoist down off his ledge onto the Scrab's floor
        const NavEdge* mHoist{};
        // whether the Scrab is walking away, so that the go comes now
        bool mMoment{};
        // whether only the moment counts
        bool mMomentOnly{};
        // what is said with the moment
        std::string mMomentNote{};
        // whether the first edge is a drop onto the Scrab's floor
        bool mDrops{};
        // where the way leads along the floor he lands on
        s32 mGoalOnFloor{};
        // whether the floor is a short beat
        bool mTight{};
        // whether it is a long floor with a poor best (the Scrabanian Temple's path 8 rules)
        bool mT6x{};
        // whether the race along the floor decides
        bool mChase{};
        // how many screens the way changes
        s32 mScreenChanges{};
        // whether a Scrab is seen on the floor he lands on
        bool mSeenAny{};
        // the Scrab known to be on the long floor, not seen from the ledge
        const Entity* mKnown{};
        // where on the long floor its screen begins
        s32 mEntryX{};
        // the edges the way keeps to
        std::set<s32> mKeep{};
    };

    // pieces of Next (written by cut_task.py from scrab_table.py)
    // The trap door or lever he is using on the Scrab's floor: its steps are given until it is done (a failure of it
    // fails the task).
    std::optional<TaskStep> FinishWithTheThingHeUsedToGetThere(Waiting& waiting);
    // AO: the lure, by short presses so that he turns the frame the Scrab is on his screen: out along the floor, back
    // at a run the moment it is seen, then up the ledge.
    std::optional<TaskStep> RunTheLureOfAScrabThatIsNotOnHisScreen(Waiting& waiting);
    // Goes on with the walk he is on (in a hurry on the floor in AO); a walk that failed ends the call unless he is
    // safe now where the thing is used or a way to the start went wrong.
    std::optional<TaskStep> KeepWalkingTheWayAlreadyBegun(Waiting& waiting);
    // AO: hung from the ledge to draw the Scrab over to his side: its steps are given until it is done.
    std::optional<TaskStep> TeaseTheScrabOverFromTheLedge(Waiting& waiting);
    // What comes next is started in the same frame (a frame with nothing held stops a run); after more than six such
    // in a row, a frame's wait.
    TaskStep StartWhatComesNextInTheSameFrame(Waiting& waiting);
    // Abe is between places the way can start from: a frame's wait.
    std::optional<TaskStep> WaitWhenHeIsNotAtAnyPlace(Waiting& waiting);
    // AO: his own bird portal on a floor a Scrab may be drawn onto is chanted open first, from where the doves are
    // not scared.
    std::optional<TaskStep> ChantHisBirdPortalOpenFirst(Waiting& waiting);
    // He set out and is off the Scrab's floor now: the way kept is let go.
    std::optional<TaskStep> NoteThatHeIsOffTheScrabsFloor(Waiting& waiting);
    // The thing to use is not in the world any more.
    std::optional<TaskStep> FailWhenTheThingHeGoesForIsGone(Waiting& waiting);
    // The thing is used (or he is at the place): done when he is out of the Scrab's sight, else to the place picked
    // for it or the nearest way out of it.
    std::optional<TaskStep> FinishWhenHeHasGotThereAndIsOutOfItsSight(Waiting& waiting);
    // A Fleech awake and chasing him, on his side of the floor and within five hundred.
    std::optional<TaskStep> WorkOutWhetherAFleechIsAtHisHeels(Waiting& waiting);
    // A drop onto the Scrab's floor with a teleporter by the landing whose way out leads on to his goal, by the plain
    // edges.
    std::optional<TaskStep> FindADropToATeleporterThatLeadsOnAlongTheScrabsFloor(Waiting& waiting);
    // The way: to the end of the ledge first, the drop, onto the teleporter at a walk, on from where it puts him at a
    // run.
    std::optional<TaskStep> SetOutForTheTeleporter(Waiting& waiting);
    // With Fleeches awake and at his heels there is no waiting for the Scrab: a drop to a teleporter that leads on
    // along its floor is looked for, to come out behind the Scrab.
    std::optional<TaskStep> LookForATeleporterAwayFromFleechesAtHisHeels(Waiting& waiting);
    // At the end of the ledge: down, but not into the Scrab's teeth: held a moment while it is near the landing and
    // not on its way off, for as long as the Fleeches allow.
    std::optional<TaskStep> HoldAtTheLedgesEndWhileTheScrabIsAtTheLanding(Waiting& waiting);
    // Down: onto the teleporter at a walk, to stand in it.
    std::optional<TaskStep> WalkOntoTheTeleporterAfterTheDrop(Waiting& waiting);
    // Out of the teleporter: on at a run.
    std::optional<TaskStep> RunOnOutOfTheTeleporter(Waiting& waiting);
    // The way over its floor, planned from the take-off of a hop's run-up when he is not yet out, else from where he
    // stands.
    std::optional<TaskStep> PlanTheWayOverTheScrabsFloor(Waiting& waiting);
    // No way that leaves time: on to the end of it when he is still on its floor where the way was to end; AO, after
    // a long wait, anyway; else a short wait or the task fails.
    std::optional<TaskStep> WhenNoWayOverItsFloorIsFound(Waiting& waiting);
    // The run-up of a hop: to its start, the farthest cell of the ledge that gives it.
    std::optional<TaskStep> WalkToWhereTheRunUpOfAHopBegins(Waiting& waiting);
    // Turned the way of the jump before the wait: the turn is ten frames, and at the moment itself there is none to
    // spare.
    std::optional<TaskStep> TurnTheWayOfTheJumpBeforeTheWait(Waiting& waiting);
    // Sets off: the thing is used from where it is (a trap door by a drop, a lever), or the walk to the way's end
    // begun (AO, over the Scrab's floor: at a run).
    TaskStep SetOffAlongTheWay(Waiting& waiting);
    // None of the Scrab's floor on the way: no waiting.
    std::optional<TaskStep> SetOffAtOnceWhenNoneOfItsFloorIsOnTheWay(Waiting& waiting);
    // The thing is used from a place off the Scrab's floor: to it first.
    std::optional<TaskStep> WalkToTheTrapDoorItIsUsedFrom(Waiting& waiting);
    // AO: onto it by a running jump from a run along his floor, with a Scrab near: no stop at the take-off to wait,
    // from a run he slides on past it.
    std::optional<TaskStep> RunAndJumpAsOneOverItsFloorWithTheScrabNear(Waiting& waiting);
    // To where the stint starts from, by the way that was found: the quickest might lead over its floor.
    std::optional<TaskStep> WalkToWhereTheWayOverItsFloorStarts(Waiting& waiting);
    // The frames the way leaves to spare, whether the Scrab saw him lately, and whether that is enough against the
    // best the way could do.
    std::optional<TaskStep> WorkOutHowMuchTimeTheWayLeavesToSpare(Waiting& waiting);
    // Facing the way he will go, so that no turn is in the way when the moment comes.
    std::optional<TaskStep> FaceTheWayOfTheFirstDropOrHop(Waiting& waiting);
    // The ends of the stretch of floor he comes down on, walked along within the Scrab's reach: the one under him
    // behind the way he goes, and the one ahead.
    std::optional<TaskStep> FindTheEndsOfTheFloorHeComesDownOn(Waiting& waiting, const NavEdge& hop, const NavNode& land);
    // The running jump out from where he lands, on the way he goes, off its floor; and the Scrabs not possessed that
    // are on that stretch of floor (it is only done for one).
    std::optional<TaskStep> FindTheRunningJumpOffThatFloorAndTheScrabsOnIt(Waiting& waiting, const NavEdge& hop, const NavNode& land);
    // Whether the Scrab is in its turn at that end and since which frame, looked at every frame or two.
    std::optional<TaskStep> WatchTheScrabTurnAtTheEndOfItsFloor(Waiting& waiting);
    // Down past the Scrab as it turns and up across at once: the way kept, the walk to the goal begun in a hurry.
    std::optional<TaskStep> GoDownPastTheScrabAndUpAcrossAtOnce(Waiting& waiting, const NavNode& land);
    // AO: down past the Scrab as it turns at the end of its beat under his ledge, and on at once by a running jump to
    // the ledge across (the Stock Yards' path 6).
    std::optional<TaskStep> GoDownPastTheScrabAsItTurnsAtTheEndOfItsBeat(Waiting& waiting);
    // A Fleech at him where he waits: no waiting for the best moment, the first that will do it is.
    std::optional<TaskStep> WorkOutWhetherAFleechIsAtHim(Waiting& waiting);
    // AO: with no moment for a long while, one anyway, at the best of those seen; not while the Scrab is after him
    // for good, or a Fleech is at him.
    std::optional<TaskStep> WorkOutWhetherToGoAnywayWithNoMoment(Waiting& waiting);
    // Going anyway: the first time the action is given up on for now, to try what else there is first; after that it
    // says once that it goes anyway, with the frames to spare and the best seen.
    std::optional<TaskStep> WhenItGoesAnywayWithNoMoment(Waiting& waiting);
    // The hoist down off his ledge onto its floor, whichever way the stint itself goes down.
    std::optional<TaskStep> FindTheHoistDownOntoItsFloor(Waiting& waiting);
    // A Scrab on his screen on another line of the floor than the one under the hang that has to come over: facing
    // the hoist, hung from it, the tease begun.
    std::optional<TaskStep> HangFromTheHoistWhenAScrabIsOnTheFloorAhead(Waiting& waiting);
    // AO: no moment, with the Scrab on the floor ahead of him and a hoist down to it from where he waits: it is
    // teased over to his side first.
    std::optional<TaskStep> HangFromTheLedgeToTeaseTheScrabOver(Waiting& waiting);
    // Whether the first edge is a drop, and on a short floor (or a long one with a poor best) whether the Scrab is
    // walking away at the end of its floor now.
    std::optional<TaskStep> WorkOutWhetherTheScrabWalksAwayFromTheLandingNow(Waiting& waiting);
    // How many screens the way changes, whether a Scrab is seen on the floor he lands on, and the Scrab known to be
    // on it (not seen) with the place he would be on its screen.
    std::optional<TaskStep> WorkOutWhatThereIsToSeeOfTheScrabsOnTheLongFloor(Waiting& waiting);
    // The way out along the floor and back to the ledge is found by the plain edges: the lure begins, out along the
    // floor.
    std::optional<TaskStep> StartTheLureWhenItIsWanted(Waiting& waiting);
    // AO: the lure first, when the Scrab of a long floor of several screens is not seen from the ledge but is known
    // to be on it.
    std::optional<TaskStep> DrawAScrabOnToHisScreenByALure(Waiting& waiting);
    // AO: with one Scrab seen on a floor of several screens, the race along it decides: the go when the frames to the
    // landing leave him ahead of the Scrab; the word to a Mudokon by the race's clock.
    std::optional<TaskStep> FollowTheScrabAlongAFloorOfSeveralScreensByARace(Waiting& waiting);
    // Notes whether the race decides, and says so as the moment's note.
    std::optional<TaskStep> NoteWhenTheRaceDecides(Waiting& waiting);
    // With a Scrab on the line he comes down on, only its walk away decides: neither the sum of the frames to spare
    // nor going anyway, for a good while.
    std::optional<TaskStep> TrustOnlyTheScrabsWalkAwayWhenOneIsOnHisLine(Waiting& waiting);
    // Whether only the moment counts: while the race decides, or the wait for it has not run out.
    std::optional<TaskStep> DecideWhetherOnlyTheMomentCounts(Waiting& waiting);
    // Since when the Mudokon led over the floor is seen following: the 150 idle frames before it gives up run from
    // the last word.
    std::optional<TaskStep> NoteWhetherTheMudokonToldToFollowIsFollowing(Waiting& waiting);
    // The go has not come inside its limit: the Mudokon is told again with the next walk of the Scrab.
    std::optional<TaskStep> TellItAgainWhenTheGoDidNotComeInTime(Waiting& waiting);
    // Told again only when it is seen no longer following: a go between the hello and the follow me leaves it
    // listening, not following.
    std::optional<TaskStep> TellItAgainOnlyWhenItIsNoLongerFollowing(Waiting& waiting);
    // "Follow me" to the Mudokon, as the Scrab walks away and about 60 frames of its walk short of the go (it forgets
    // it after 150 idle frames); no moment is taken while it is said.
    std::optional<TaskStep> SayFollowMeToTheMudokonJustBeforeTheGo(Waiting& waiting);
    // AO: whether the Scrab is walking away at the end of its floor, so that the go can come now (a short floor, a
    // long floor, or the race along several screens).
    std::optional<TaskStep> WorkOutWhetherTheScrabWalksAwayAtTheMomentOfTheGo(Waiting& waiting);
    // Says that the Scrab behind him is walking away to the end of its floor.
    std::optional<TaskStep> NoteTheMoment(Waiting& waiting);
    // No moment and not enough time to spare (and no going anyway): a wait of two frames, with a word now and then;
    // very long waits give the action up.
    std::optional<TaskStep> WaitForABetterMoment(Waiting& waiting);
    // The Scrab is far enough off: says so, notes when he set out and the place to be out of its sight again, and the
    // edges of the way to keep.
    std::optional<TaskStep> NoteThatTheScrabIsFarEnoughOff(Waiting& waiting);
    // AO: down by the fall that lands further out instead of a hop that lands on the take-off of a running jump
    // (which is then begun from a stand and falls short).
    std::optional<TaskStep> PreferAFallToAHopThatLandsOnTheTakeOffOfARunningJump(Waiting& waiting);
    // Keeps to the edges of the way; off the run-up of a hop the jump is made at once.
    std::optional<TaskStep> KeepToTheWayAndJumpAtOnceOffTheRunUp(Waiting& waiting);
    // He is off its floor: waits for the moment the Scrab leaves him time enough, then sets out (what the moment is:
    // the pieces under it).
    std::optional<TaskStep> WaitForTheScrabToBeFarEnoughOffAndSetOut(Waiting& waiting);
    // The way goes on from its end with a running jump: to where that comes down, so that the run off the Scrab's
    // floor and the jump are one move; or down by the run-up's jump.
    std::optional<TaskStep> GoOnToWhereTheWayLeavesItsFloor(Waiting& waiting);
    // end of the pieces of Next

};

} // namespace Bot
