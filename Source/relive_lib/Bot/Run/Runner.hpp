#pragma once

#include "../World/Counts.hpp"
#include "../Ask/AskPort.hpp"
#include "../Planner/Plan.hpp"
#include "RunnerParts.hpp"
#include "LinesOnce.hpp"
#include <algorithm>
#include <set>
#include <string>

// Plays one plan, one action at a time, the same way for every action: ask the game for the first line of the action and the start at
// which it passes; play exactly that try; see Changes true in the game or fail. A never is kept under its stopper's key and asked again
// when the key changes; the action then needs Changed(stopper) and the search is run again from where the game is.
// Every ask, the tail included, watches every Mudokon (mWatchMudokons): "0 killed" is the Runner's, not an action's. A try passes when after
// its line he stands unhurt and none dies for W frames, W = the span of starts the next ask may use (Starts::mLast); the next ask is put in
// the turn the line ends. Changes already true before an ask: the action is skipped (one chant can take two). A never nothing offered can
// change: the action's other lines, the other way, the goal last; then eStuck with a sentence naming the stopper. Never wait-and-ask-again.
// May know: Action, AskPort, WorldView, Plan. About 330 lines (Runner.cpp), the one place that has a state machine.
namespace BotCore {

enum class Turn : u8
{
    eAsking,  // the game is being asked: Abe stands
    ePlaying, // the passing try's buttons go in (the Ask plays them: AskPort)
    eDone,    // every goal fact is true in the game
    eStuck,   // no plan: Why() says which facts nothing makes true
};

class WayOn;
class Runner final
{
public:
    // Which of the nevers hold from where he stands
    static u64 KeyOf(AskPort& game, const Never::Stopper& stopper);
    static bool DiedInTheLastWait(const Action& action, const Bot::Answer& answer, const std::vector<Bot::LineStep>& line);
    static std::vector<Never> HoldingFrom(const WorldView& view, const std::vector<Never>& all);
    static Facts WhoIsToBeDealtWith(const WorldView& now, const std::vector<Never::Stopper>& stoppers);
    static bool BeginsInItsOwnPlace(const Action& action); // (its never holds from every screen: RunnerTried.cpp)
    // The nevers that one of these changes would end go on holding from this cell: he came here to do just that
    static void KeepWhatHeCameFor(std::vector<Never>& nevers, const Facts& toCome, Cell here);
    // find: what the level offers (FindAll); a test gives its own
    using Finder = std::function<void(const WorldView&, PossibleActions&)>;
    Runner(AskPort& ask, PossibleActions& offers, Finder find = FindAll);
    ~Runner();
    // The goal, from now. `saves`: whether a Mudokon killed ends the plan (it is a failure whatever else happens)
    void Begin(const WorldView& view, const Facts& goal);
    bool StandsForAWhile() const { return !mNearer.empty() && mGoal == Facts{In(Who::Abe(), {PlaceKind::eNearer, 0})}; }
    void GoAndStandIn(Cell cell); // the goal it has begun with is another: to stand there
    // The next goal of the same world goes on with what the last one learned: the nevers (each is over when its stopper has changed); who was turned away how often, in every world of the path
    void TakeLearnedFrom(const Runner& from, bool sameWorld = true, bool sameFrame = false);
    // One game turn: what the core is doing now (bits stay 0: the Ask plays the line itself)
    Turn Step(const WorldView& view);
    const Counts& Count() const { return mCount; }
    // The Sligs that must live through whatever is done (Dead(id) = 0): the order takes them over yet
    void SetSpared(const Facts& alive) { mSpared = alive; }
    // Not when only the way out is wanted: those left behind may die (the game kills some as he leaves)
    void SetMindsMudokons(bool minds) { mMindsMudokons = minds; }
    bool MindsMudokons() const { return mMindsMudokons; }
    // What is wanted after the goal in a world, the first first: a switch is not turned when there is no way on to it
    struct Wanted final
    {
        Fact mFact;
        Finder mFind;
    };
    void SetAfterwards(std::function<std::vector<Wanted>(const WorldView&)> afterwards) { mAfterwards = std::move(afterwards); }
    void SetPause(std::function<bool(const WorldView&)> pause) { mPause = std::move(pause); } // (yes at a boundary: the next action is not begun this turn, the owner looks at what the game holds)
    void SetRounds(class Rounds* rounds) { mRounds = rounds; } void SetOnlyAWish() { mOnlyAWish = true; } // (nothing depends on it: at the first never of its way it is let go, but for a lever that turns off what is in the way)
    // Nothing is asked or played: the line before has been done and verified, the next action not begun (where a goal may be put in its place)
    bool AtBoundary() const { return mTicket == 0 && !mVerify; }
    // The next step of the plan takes him out of the path
    bool NextLeaves() const;
    const std::vector<Never>& Nevers() const { return mNevers; }
    // What a way back left owed (WayBack): nevers that only another screen of their creature ends, or its death
    void Owe(const std::vector<Never>& owed) { mNevers.insert(mNevers.end(), owed.begin(), owed.end()); }
    std::string InHand() const; std::size_t WayInHand() const { return mVariant; } // the action of the plan's step in hand (none: empty), and the way and gait it is asked by
    void ForgetNeversOf(const std::string& action) { mNevers.erase(std::remove_if(mNevers.begin(), mNevers.end(), [&action](const Never& never) { return never.mAction == action; }), mNevers.end()); } void ForgetNevers() { mNevers.clear(); mSleeping.clear(); mDearEdges.clear(); }
    void ForgetNoLines() { mNoLine.clear(); } // (what the game was asked about meanwhile gives some of them a line)
    const std::string& Why() const { return mWhy; }
    // The reason without the view of the world (the part that names what is missing)
    const std::string& WhyShort() const { return mWhyShort.empty() ? mWhy : mWhyShort; }
    // A cell of a place where an action was asked and the game said no from there: out of the place for the search until that action is done
    struct Bar final
    {
        std::string mAction;
        Place mPlace;
        Cell mCell = -1;
        std::vector<Never::Stopper> mStoppers = {}; // (or one of these is gone for good)
        bool mGuess = false; // only another level is looked at first: over when that leaves no plan
    };
    const std::vector<Bar>& Barred() const { return mBarred; } JumpedThings WhatHeJumped() const; // (under the jumps of all its ways that failed)
private:
    bool BarThisCell(const Action& action, const WorldView& view);
    bool BarThisFloor(const Action& action, const WorldView& view, Cell from = -1, bool wholeLevel = false); // (wholeLevel: on every screen, not on his alone)
    bool BarWhereHeStood(const Action& action, const WorldView& view, const Bot::Answer& answer);
    void NoteAlike(const Bot::Answer& answer);
    void NoteDyingEdges(const Action& action, const WorldView& view, const Bot::Answer& answer);
    void NoteLandings(const Action& action, const WorldView& view, const Bot::Answer& answer);
    bool AnotherWay(const Action& action, const WorldView& view); bool TheWayRoundAfterAll(const Action& action, const WorldView& view);
    bool TheFirstWayLater(const Action& action, const WorldView& view, s32 from);
    std::vector<s32> DearEdges() const;
    static std::vector<Cell> WayOf(const Action& action, const WorldView& view);
    static std::vector<Cell> WithTheFloorsBefore(const WorldView& view, const std::vector<Cell>& way, std::size_t hit, std::vector<Cell> cells);
    static std::size_t FarthestHit(const WorldView& view, const std::vector<Cell>& way, const std::vector<Bot::Answer::Stop>& hits);
    bool ComeNearer(const Action& action, const WorldView& view, const Bot::Answer& answer);
    bool NoStopIsOfUse(const Action& action, const std::vector<Cell>& way, std::size_t hit) const;
    bool StopOnTheWay(const Action& action, const WorldView& view, const Bot::Answer& answer);
    void NeedStop(const Action& action, const WorldView& view, const Bot::Answer& answer, const std::vector<Cell>& cells, const std::string& why);
    bool DropStop(const Action& action, s32 stage); static bool StopsAreOfThisCell(const Bot::Answer& answer, s32 upFirst = 0);
    void Replan(const WorldView& view); void NeverSleeps(const Never& never); void WakeNevers(std::vector<Never>& kept); bool FailedTheOtherWay(const Never& never, bool forGood) const;
    void Put(const WorldView& view, const Action& action);
    Bot::Ask MakeAsk(const WorldView& view, const Action& action, s32 stage, std::size_t variant, bool then);
    void AddKeeps(Bot::Ask& ask, const WorldView& view, const Action& action, bool then);
    std::vector<std::function<bool()>> OwedBy(const Action& action) const;
    std::unique_ptr<WayOn> WayOnFromHere(bool playedOn = false, bool whenHunted = false);
    void WantWhoEndsHimDealtWith(const WorldView& now, std::vector<Wanted>& wanted) const;
    std::function<std::shared_ptr<Bot::Ask>(const Bot::Answer*)> WayOnFromTheEnd(bool always, bool playedOn, bool whenHunted = false);
    Bot::Starts LaterStarts() const;
    s32 NextMoment(s32 start);
    bool ThrowsBeforeHeTakes(const Action& action, const WorldView& view, const Bot::Answer& then); bool BodyHasNoWayOn(const Action& action, const WorldView& view, const Bot::Answer& then, bool harmed);
    void WayOnFailed(const Bot::Answer& then, const WorldView& view, s32 start); bool DoesItOtherwise(const Action& action, const WorldView& view);
    bool SomebodyIsAfterHim() const; static void WithoutTheWait(Bot::Ask& ask, const Action& action, const WorldView& view); bool AsksFromTheMoment(const Action& action, const WorldView& view); bool DropsHimRunning(const Action& action, const WorldView& view); bool FirstWhoHadHim(const Action& action, const Bot::Answer& then, const WorldView& view); s32 OneWayEdge(const Action& action, const WorldView& view); bool IsPastAWell(const WorldView& view) const; bool GoesAnotherWayFirst(const Action& action, const Bot::Answer& then, const WorldView& view);
    const Never* NeedOf(const Action& stop) const;
    static s32 CellsLeft(const Action& action, const WorldView& view, const std::vector<Bot::Answer::Stop>& hits);
    static bool IsPast(const Never& need, const Action& action, const WorldView& view, const std::vector<Bot::Answer::Stop>& hits);
    const Action* WaitedFor(const Never* need) const;
    void NoteNearestFromTheStop(const std::vector<Bot::Answer::Stop>& stops);
    std::function<std::shared_ptr<Bot::Ask>(const Bot::Answer*)> OnFromTheStop(const Action* wanted, s32 cellsLeft);
    void StopLedNowhere(const Action& stop, const WorldView& view, const Bot::Answer& then);
    std::shared_ptr<Bot::Ask> NextOfThePlan(const WorldView& view, const Action& action); std::function<std::shared_ptr<Bot::Ask>(const Bot::Answer*)> WhetherItHelps(const Action& action, const Action& next);
    static bool TurnsASwitch(const Action& action); bool TakesForGood(const Action& action) const; bool IsForGood(const Action& action) const; static bool OpensForAMoment(const Action& action, const WorldView& view); void OnlyWhileHeld(std::vector<Wanted>& wanted) const;
    static bool Leaves(const Action& action);
    void ChainFailed(const Bot::Answer& then, const WorldView& view, s32 start);
    void StrikeOutTheFirst(const Action& next, const Bot::Answer& then);
    void AskAgainWhereItIsDone(const Action& action);
    void WatchHimDown(Bot::Ask& ask, const WorldView& view, const Action& action, std::size_t variant);
    bool AnotherTurnsItFirst(const Action& action, const Bot::Answer& then, const WorldView& view);
    static const Bot::Answer* FailedLink(const Bot::Answer& answer);
    static bool ByAHunter(const WorldView& view, const Bot::Answer::Stop& stop);
    static bool ByOneOnItsOwnRound(const WorldView& view, const Bot::Answer& answer);
    bool NoLaterMoment();
    bool BarCell(const Action& action, const WorldView& view, Cell cell); bool IsGone(const Never::Stopper& s) const; std::vector<Never::Stopper> StoppersThere() const;
    void NoteTheRound(); void KeepTheRound(const WorldView& view); bool GoesToAndFro(const WorldView& view); void Absorb(const Bot::Answer& answer, const WorldView& view);
    void GiveUpLine(const WorldView& view, const Bot::Answer& answer);
    void GiveUpWidth(const Action& action, const WorldView& view, const Bot::Answer& answer);
    void NoLine(const Action& action, const WorldView& view);
    bool ThingsBarIt(const Action& action, const WorldView& view, const std::vector<s32>& things);
    bool AWallIsOnBeforeIt(const Action& action, const WorldView& view); void NoteWellsThatCanLeadElsewhere(const Action& action, const WorldView& view);
    bool IsAboutThoseAlone(const Action& action, const WorldView& view, const std::vector<s32>& things);
    bool RoundTheHuntersFloor(const Action& action, const WorldView& view, const Bot::Answer& answer);
    bool NoWayOnceHeLetsGo(const Action& action, const WorldView& view);
    bool ABellBringsIt(const Action& action, const WorldView& view, const std::vector<Cell>& cells);
    bool VerifyPassedLine(const WorldView& view, Turn& turn);
    void GiveWhatIsLearned(const WorldView& view) const;
    bool NoWayLeft(const Action& action, const WorldView& view, const Bot::Answer& answer);
    void SayNever(const Action& action, const Bot::Answer& answer, bool early);
    bool NextVariant(std::size_t from, std::size_t variants);
    // (RunnerSame.cpp: a variant that begins as one that has failed)
    std::string AskedHow() const; void NoteFailedLine(const Bot::Answer& answer);
    bool BeginsAsAFailedOne(const WorldView& view, const Action& action, std::size_t variant, const Lines& lines);
    std::vector<FailedLine> mFailedLines; // of this step of the plan
    void BeginStep();
    bool PutsItOff(const Action& action); // (RunnerLastResort.cpp)
    bool TakesTheLastResort(const Action& action); bool BeforeAnotherHelps(const Action& action, const WorldView& view); bool StopWhereHeIsSeen(const Action& action, const WorldView& view, const Bot::Answer& answer);
    void CheckBudget(const Bot::Answer& answer, const WorldView& view);
    bool OnlyKeepsStopped() const;
    bool ViewIsWhole(const WorldView& view);
    Turn VerifyFailed(const WorldView& view, const Action& done);
    std::string WhatIsNotDone(const WorldView& view, const Facts& changes);
    bool AnswerIsFault(const Bot::Answer& answer) const;
    void FreeTheBarsOf(const Action& done);
    Facts StillToCome() const; void NoteNearest(const Bot::Answer& answer);
    bool LooksCloser();
    bool AfterACloserLook(const Action& action, const WorldView& view, const Bot::Answer& answer);
    Bot::Starts CloseStarts() const;
    bool StandsTillItEnds(const Action& action, const Bot::Answer& answer);
    void NoteOfNoUse(const Action& done, const WorldView& view); void LiftNoUse(); // (RunnerNoUse.cpp)
    bool OnlyForWhatItMoves(const Facts& seen) const; const Action* WhatItIsDoneFor(const Action& action) const; void DoesNotHelp(const Action& action, const Bot::Answer& then, const WorldView& view); Facts WhatElseTheKillNeeds(const Action& refused, const Never& never) const; // (these: RunnerProof.cpp)
    std::map<std::string, std::vector<Never::Stopper>> mNoUse; std::map<std::string, s32> mDoneForNothing; // what was of no use, and whom it was to change; how often it was done for something that was as before after it
    std::string PlansText() const;
    std::vector<Bot::LineStep> AskLineOf(const WorldView& view, const Action& action, std::size_t variant, const Lines* made = nullptr);
    void LogAsk(const WorldView& view, const Action& action);
    void LogAnswer(const Bot::Answer& answer); static std::string LineText(const std::vector<Bot::LineStep>& line);
    void LogTrace(const std::vector<Bot::Answer::TraceRow>& trace, const std::string& what);
    void LogKindTraces(const Bot::Answer& answer, bool firstIsShown);
    Facts KeepsOf(const WorldView& view, const Action& action) const;
    Facts WishesOf(const WorldView& view, const Action& action) const;
    bool GiveUpTheWishes(const Action& action, const WorldView& view, bool calm); bool GoesInACircle(); bool ComesInTime(const Action& action, const Action& next) const; static bool SeenWhereHeStands(const Bot::Answer& answer); // a keep was broken in the first turn of every try
    bool AnotherScaresTheDoves(const Action& action) const;
    void NoteApart(const Action& action, const Facts& wishes);
    bool NoTimeToWait() const; // every start of this width comes after what kills him where he stands
    void MakePlan(const WorldView& view, bool spendsTheLast);
    bool TakeAnswer(const WorldView& view, Turn& turn);
    void SkipStep(const Action& action);
    void AskOrPlanAgain(const WorldView& view, const Action& action);
    bool LiftEarlyNevers(); std::vector<Guid> WhoseBitesHeMinds(const Action& action, const WorldView& view) const; // (the second: RunnerBitten.cpp)
    void NoteStoppers(const Bot::Answer& answer, const WorldView& view); void NoteTheScreenOfItsSlig(const Action& action, const WorldView& view); void NoteTheRow(const WorldView& view);
    void NoteWhatLiesBeyond(const WorldView& view); void NoteWhatHeJumps(const Action& action, const WorldView& view); void PlanWithoutWhatHeJumps(const WorldView& view);
    static std::vector<Guid> Beyond(const Never& never, const Action& action, const WorldView& view);
    void NoteBrokenWishes(const Bot::Answer& answer);
    u64 KeyOf(const Never::Stopper& stopper) const { return KeyOf(mAsk, stopper); }
    std::string KindsText() const;
    std::vector<u32> NewChangeableStoppers(const Action& action) const;
    void NoteTried(const Action& action); void NoteChangedOnce(const Never& never, const Never::Stopper& stopper);
    Never MakeNever(const Action& action, const Bot::Answer& answer) const;
    void AskFor(const WorldView& view, const Action& action);
    std::function<bool()> LiveOf(const WorldView& view, const Fact& fact);
    static u64 KeyOfLive(const WorldView& view, const Fact& fact);
    static std::string NeverText(const Never& never);
    static Facts Observable(const Facts& facts);
    // The one place Changed(id) is judged: a never is over when the stopper's state key is no longer the one it was said under (Never::mKey)
    bool NeverIsOver(const Never& never, const WorldView& view) const; bool HasChanged(const Never::Stopper& stopper, const WorldView& view) const;
    bool OwedIsDone(const Never& never, const Never::Stopper& stopper, const WorldView& now) const;
    AskPort& mAsk;
    PossibleActions& mOffers; LinesOnce mLines; // (the lines of its actions, made once a view)
    Finder mFind;
    std::function<bool(const WorldView&)> mPause;
    std::function<std::vector<Wanted>(const WorldView&)> mAfterwards;
    Facts mGoal;
    Bot::Goap::Plan mPlan;
    bool mHavePlan = false;
    std::size_t mAt = 0;
    std::size_t mVariant = 0;
    std::unique_ptr<Bot::Answer> mStood; // the stop in hand could not be stayed in on his feet (the answer that said so): its way is asked once more with a duck at its end
    s32 mSeenAt = -1;           // the start the step in hand was seen to pass at from the end of the line before (-1: it was not, or that is looked for no more)
    bool mFrameByFrame = false; // every start around it is asked
    bool mPlaysAll = false;     // the chain under way is played to its end when it passes, not only its first line
    std::map<Bot::StopKind, s32> mKinds;   // the kinds of stop of this step of the plan, with how often
    std::vector<Never::Stopper> mStoppers; // everything that stopped a try of this step of the plan, with how often
    std::set<std::string> mNothingToChange; // the actions whose early never left no plan, from where he stands
    std::set<std::string> mNoOtherLevel; // actions whose place has no way to a cell on another level (Bar::mGuess), until a line is played
    struct LastResort { std::size_t mVariant; s32 mStage; std::vector<s32> mDear; }; std::map<std::string, LastResort> mLastResorts; std::set<std::string> mBehindTheOthers; std::map<std::pair<Cell, Cell>, s32> mOneWay; // an action -> the way and the width of it that pass, and then every way on is the end of him: from where he stands
    // An action whose early never was let go: the width it goes on at, where its tries had ended on the way, and where he stood. Elsewhere it begins at the first width
    struct Resume { s32 mStage; std::vector<Bot::Answer::Stop> mHits; Cell mFrom; }; std::map<std::string, Resume> mResume;
    std::map<std::pair<std::string, u32>, u64> mLeverTried; // (action, stopper) -> the stopper's state key then: planned around once; tried for good only once changed since (and still stopping)
    std::map<u32, s32> mTurnedAway; // a creature (Action::TurnsAway) -> how often it was fed or drawn off on this path
    PossibleActions::Gates mGates;
    std::set<std::size_t> mBadVariants; // the variants of this step of the plan that failed by themselves, whatever the start
    bool mVaryingShown = false; bool mFault = false; // (the facts that made a search give up are in the log once) // an action that can not work whatever the starts: the run stops with the sentence in mWhy
    std::set<std::string> mTracesShown; // the traces of this step of the plan that are in the log: of its first failed try, and of the first of each kind of stop
    s32 mStepTries = 0;   // the tries and the microseconds of asking this step of the plan has cost (the budget)
    u64 mStepFrames = 0; // the frames the game played for the tries of this step of the plan (the budget: never the clock)
    std::vector<std::vector<Cell>> mNearer; // the places eNearer made so far (NeedStop)
    bool mAlikeLater = false; // the narrowest width was all one start: the next one says whether the hits are alike
    bool mAlike = true;                     // every ask of this step so far was hit the same time after each of its starts
    std::vector<Bot::Answer::Stop> mAlikeHits; // one of each such ask
    std::vector<Bot::Answer::Stop> mHits;      // every try of this step that something of the game ended on the way
    std::map<std::string, s32> mStopsMade;     // an action -> how often its way was cut (StopOnTheWay)
    std::map<std::string, bool> mSeenAtStops; std::map<std::string, s32> mNoStopAt;      // an action -> the cells of its way that were left where no stop was of use: another is looked for once a try gets farther
    std::vector<DearEdge> mDearEdges;
    std::vector<Bar> mBarred;        // the cells the game said no from (BarThisCell)
    std::vector<std::pair<Place, Place>> mApart; // going into the first no way ended in the second, though they share cells (GiveUpTheWishes)
    s32 mKilledAtBegin = 0; // the kills when the goal began: more in the played game is the end (like a death)
    std::vector<Fact> mKeepFacts; // the facts the last ask kept, by the number a stop names
    bool mNeedBroke = false; // a fact the next action needs broke in a try of this step of the plan
    bool mScaredThere = false; // it was a portal's doves, and somebody other than him scares them off (GamePort::WhoBreaks)
    bool mCalmWishes = true; // (the Slig wishes are given up on their own: mWishes is the next action's needs)
    s32 mWaitEnds = -1; // the frame something kills him in where he stands and waits to begin (-1: he can wait): no start after it is worth a try
    bool mCalmBroke = false; // a Slig that did not know of him noticed him in a try of this step of the plan
    std::vector<std::string> mNotDone; // the steps whose line passed and left a Changes fact false in the game: the same one twice is stuck
    std::vector<std::string> mPlans; // the last plans made, for the sentence when the search goes round in a circle
    bool mWishes = true; // this step of the plan keeps what the next one needs (a wish): the first round with it, then without
    bool mOverBudget = false; // an ask of this action ended because it ran out of tries, not because every start failed
    s32 mStage = 0; // the width of the starts (Widen)
    bool mMindsMudokons = true;
    Facts mSpared;
    s32 mLater = 0;   // the start from which on the line is asked: what comes after it failed from the end of the ones before
    s32 mMoments = 0; // how often that was
    std::vector<Bot::Answer::Stop> mWayOnEnds; // how the last question of the way on ended at the moment before
    std::vector<Bot::LineStep> mLastLine;
    std::vector<Bot::LineStep> mChainLine; // the line of the next action asked from the end of the one under way
    std::map<std::string, JumpedThings> mJumped; const Action* mChainAction = nullptr; // (an action -> what NoteWhatHeJumps found for it and for the ways on from its end) the next action asked from the end of the line under way (Put), and the cell that line ends in
    Cell mChainCell = -1; const Action* mDoneFor = nullptr; bool mProofAsked = false; bool mPastIt = false; bool mLineRefused = false; std::string mUnproven; // (what the line under way is only done for, asked from its end; that was asked at all; a way of it was stopped by others alone; what is done without that)
    std::unique_ptr<WayOn> mWayOn; // the search for a way on from the end of the line under way (a switch is turned)
    FromAStop mFromStop; // the look at what comes after a stop, while its ask is out
    class Rounds* mRounds = nullptr; std::pair<u64, std::string> mRound; bool mOnlyAWish = false; bool mNoWayOnAsked = false;    // of this step: it was looked for, none was found and none is needed
    bool mLandsRunning = false; bool mGoesOnWithoutAStay = false; bool mEndsBeforeTheWait = false; // (the first: AsksFromTheMoment) of this step: its line is asked without the wait at its end, and the way on from there is played on with it
    std::set<std::pair<std::string, Cell>> mSafeEnds; // (an action, a cell it is asked from): he comes to no harm there, so the line to it is played without asking first
    Who mChainWho;
    std::string mProven; // the next action, seen to pass from the end of the line that is played, and the start it passed at
    s32 mProvenAt = 0; std::size_t mProvenWay = 0; void NoteWhatWasProven(const Bot::Answer& answer); // (and by which way and gait)
    u32 mTicket = 0;
    bool mVerify = false;
    std::vector<Never> mNevers; std::vector<Never> mSleeping; // (the second: over by the turn of a switch, which may be turned back)
    Counts mCount;
    std::string mWhy;
    std::string mWhyShort;
    std::string mFaultyAction; // the last action that failed by its own fault: the reason of a run that ends for want of another
    std::string mSkipped; // the last action that was done before its turn
    s32 mReplans = 0, mPlansMade = 0, mFoundAtPlan = -1; std::vector<Near> mNearest; // (the second: of this step of the plan)
    s32 mCloseUp = -1;          // which of them is looked at frame by frame (-1: none yet)
    s32 mStandsFor = 0; // frames he stands and nothing is asked: what was asked about ends by itself then
    Cell mAtCell = -1;
    Fact mFirstWait; // of the line asked last: the first fact it waits for that did not hold then (key 0: none)
    std::set<std::string> mMattersWhen; // what a Slig stopped at every start from where he stood: it is asked together with the way there from then on (ComesInTime)
    std::map<std::string, std::pair<Place, std::vector<Cell>>> mNoWayTo; std::multimap<std::string, Cell> mNoLine; // action text -> the cell he stood in when it had no line (the last), or where it began and ended to no use (each)
};

} // namespace BotCore
