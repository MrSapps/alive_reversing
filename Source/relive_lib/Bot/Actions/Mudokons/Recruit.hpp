#pragma once
#include "../TaskBase.hpp"
#include "../Items/Disarm.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// Get a Mudokon to follow: go to it, hello, sorry or a slap if its mood needs it, follow me
class RecruitTask final : public Task
{
public:
    enum class SlapWhat : u8
    {
        eSlap,
        eStepApart,
        eSettle,
        eGiveUpShared,
        eGiveUpWired,
    };
    // AE: a sleeping Slig of the map or the game, on that floor, whose noise wake-up distance (and extraCells more: the way a follower stops in) takes in x:
    // where it is (sligX). The sleepers the map has count whether seen yet or not.
    static bool SleeperBy(const World& world, s32 x, s32 y, bool half, s32 extraCells, s32& sligX);
    // The cell to walk to when he or the Mudokon is inside the zone of a sleeping Slig (wake distance and the stopping way): the first cell outside it, on the
    // side he is on; -1 when neither is
    static s32 BackFromSleeper(const World& world, s32 abeX, s32 abeY, s32 mudX, bool half);
    static constexpr s32 kStoppingCells = 2;
    // How many half cells off the Mudokon he can talk from at most: the farthest cell of those he can get to where no drill at work comes down on him
    static s32 SweepFreeReach(const NavGraph& nav, const World& world, s32 mudNode, s32 minHalfCells, s32 maxHalfCells, s32 side, const std::vector<char>& got);
    // The next of the slaps for a wired Mudokon (see RecruitTask::SlapChoice)
    static SlapWhat SlapChoice(bool shared, bool& pressed, s32& slaps, s32& shareSteps);
    // Whether he stands up from a crouch by the Mudokon to talk to it (crouched there, a drill by him, the Mudokon within reach,
    // down in a cover on purpose, under a low ceiling, down on purpose to roll under a drill on the way)
    static bool StandsUpByMud(bool crouched, bool drillBy, bool byIt, bool zDown, bool low, bool ducked);
    // calm: also out of its laughing gas daze, which it follows Abe in but won't work in
    explicit RecruitTask(u32 mudId, bool calm = false)
        : mMud(mudId)
        , mCalm(calm)
    {
    }
    std::string Name() const override
    {
        return "Recruit Mudokon#" + std::to_string(mMud);
    }
    // (its way to the Mudokon pulls the levers of gates on it: GoToTask::SetPullGates)
    void SetPullGates(bool pull)
    {
        mPullGates = pull;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // (AE, saving them) The id of a blind Mudokon that listens (state 4xx) on Abe's screen, not the one talked to (mud) and
    // not level with him (> 10 in y), whose floor is not the one under Abe's x: it would walk off to the follow me. 0 for none.
    static u32 BlindListenerOffFloor(const NavGraph& nav, const World& world, u32 mud, s32 abeX, s32 abeY);
    // (AO) What keeps Mudokon mudId from answering a hello said by Abe at x,y: another Mudokon that is alerted (*alerted
    // set), or one as near to him or nearer (Mudokon::IAmNearestToAbe, by AoDistance; ring and lift Mudokons count).
    // Its id, kAoListener for a ring or lift Mudokon, 0 for none.
    static constexpr u32 kAoListener = 0xFFFFFFFFu;
    // The trap doors (with the switch of the lever by the Mudokon that is worked, through a timer) an angry worker at
    // mudX,mudY pulls a lever of: the lever (a switch above 1) within 60 in x and 40 in y of it, the doors of another switch
    // above 1 with their centre within 300 of the lever. Pairs of the lever's switch and the door's feature.
    static std::vector<std::pair<s32, const NavFeature*>> WorkerTrapDoors(const NavGraph& nav, const World& world, s32 mudX, s32 mudY);
    // Whether he can't speak at the nav node: it is under a ceiling too low to stand under (-1: none)
    static bool CantSpeakAt(const NavGraph& nav, s32 node)
    {
        return node >= 0 && nav.Nodes()[node].mLow;
    }
    // (got: the cells he can get to from where he is; one of the others is no cell to talk from)
    static s32 AoHelloCell(const NavGraph& nav, const World& world, s32 mudNode, u32 mudId, s32 mudX, s32 mudY, s32 mudHalf, s32 side, s32 halfCells, const std::vector<char>* got = nullptr);
    // AO, saving them: the same from a cell of another floor of its screen (the hello is heard wherever he stands, and only the nearest by
    // x and y answers): the one nearest it in x, or -1. The Scrabanian Temple's path 1, #8003 at 340 and #8007 at 390 on the ledge of 86..404
    // beside the bird portal whose doves a hello there scares: told from the floor under it.
    static bool AoScrabOnFloor(const World& world, s32 y, bool half);
    static s32 AoHelloCellOff(const NavGraph& nav, const World& world, s32 mudNode, u32 mudId, s32 mudX, s32 mudY, s32 mudHalf, const std::vector<char>* got = nullptr);
    // (AO) Whether a cell is in the gap past its screen's edge (outside 256..624 of its camera's 1024, Bot::PastScreenGap): he
    // can't stop there. Walked to from the screen before he comes out past it, and walked back to it he goes over the edge again.
    // Whether a wall down to the floor stands between the Slig and x on the floor at y: it can neither come at nor see what is
    // past it, and is no Slig to hide from there (HoldForSlig, SligSeesIn). The Rupture Farms return's path 15: the Slig at
    // 4393,315 past the wall of 5449, 1300 from #4005 at 5686,317; he went off its floor and back 12 times and gave the rescue up.
    static bool SligWalledOff(const NavGraph& nav, const SligAt& slig, s32 x, s32 y);
    static bool AoPastScreenEdge(const NavNode& node)
    {
        const s32 local = node.mX - (node.mX >= 0 ? node.mX / 1024 : (node.mX - 1023) / 1024) * 1024;
        return local < 256 || local > 624;
    }
    // Whether he scares a bird portal's doves off standing at the cell to talk: AE's that wait for the chant (World::mPortalsIdle),
    // AO's by the map (Domain::AoDovesScared), whether its doves are there yet or not (GoNearMud)
    static bool TalkScaresDoves(const NavInput& in, const World& world, const NavNode& node);
    // A mine or a UXB on a cell next to it that is still there (not blown up, not turned off): no cell to stand in and talk (GoNearMud)
    static bool BesideLiveHazard(const NavGraph& nav, const World& world, const NavNode& node);
    static u32 AoHelloBlocker(const World& world, s32 x, s32 y, u32 mudId, bool* alerted = nullptr);
    // AO's Math_Distance
    static s32 AoDistance(s32 x1, s32 y1, s32 x2, s32 y2);
    // The side of it to talk from (-1 left, 1 right, 0 either): a blind one walks that way
    void SetSide(s32 side)
    {
        mSide = side;
    }
    // Talked to from where Abe is, whatever floor that is: it hears him anywhere on its screen
    // Hello is said to all of them at once ("all o' ya")
    void SetAll(bool all)
    {
        mAll = all;
    }
    void SetRemote(bool remote)
    {
        mRemote = remote;
    }
    // Done once it listens: the follow me is said from elsewhere
    void SetHelloOnly(bool only)
    {
        mHelloOnly = only;
    }
    // Done once one that works a lever in anger has left it: no follow me
    void SetSorryOnly(bool only)
    {
        mSorryOnly = only;
    }
    // Its way to the Mudokon has him crouched (under a drill, in a tunnel): he stays down
    bool Ducked() const
    {
        return mGo && (mGo->Ducked() || mGo->Disarming() || mGo->ZDown());
    }
    // Turning off a UXB right by the Mudokon: crouched for it, he stays down
    bool Disarming() const
    {
        return mDisarm != nullptr;
    }

private:
    u32 mMud;
    bool mCalm;
    // (AE, saving them: presses in a row that came to nothing)
    s32 mPrimFails = 0;
    s32 mSide = 0;
    s32 mAoSide = 0;
    s32 mAoHalf = 0;
    s32 mAoNode = -1;
    s32 mAoReleaseWaits = 0;
    s32 mAoMoves = 0;
    bool mRemote = false;
    bool mSorryOnly = false;
    bool mHelloOnly = false;
    bool mAll = false;
    std::unique_ptr<GoToTask> mGo;
    std::unique_ptr<DisarmTask> mDisarm;
    s32 mDisarms = 0;
    bool mSaidHello = false;
    // "Sorry"s said to an upset one
    s32 mSorries = 0;
    s32 mSorryWalks = 0;
    bool mSaidFollow = false;
    s32 mSinceLine = 0;
    s32 mSlaps = 0;
    // (a slap pressed, to be counted as landed only by the target's own state; the steps made to let Mudokons stood in one cell settle apart)
    bool mSlapPressed = false;
    s32 mShareSteps = 0;
    s32 mBackSteps = 0;
    s32 mTalks = 0;
    s32 mHeld = 0;
    // (AE, saving them: talked to out in the open under Sligs in the background that shoot into the foreground, ZHoldForTalk:
    // the frames from and to which he is out with their backs turned, and how long he has waited in cover for that)
    u32 mZTalkFrom = 0;
    u32 mZTalkUntil = 0;
    s32 mZTalkHeld = 0;
    // (the frame of the last line said, with the Sligs of the background timed: the answer is waited for in the cover)
    u32 mZLineAt = 0;
    // (AE, saving them, Zulag 1: frames waited to talk to an angry worker until the trap doors its lever works are shut)
    s32 mDoorsShutWaits = 0;
    s32 mCloseIns = 0;
    // (the follow me timed for a thing that falls between it and him, AE saving them)
    s32 mFallerTop = -1;
    s32 mFallerTalkWaits = 0;
    s32 mFallerLearnWaits = 0;
    // (steps out from under a thing that falls, AE saving them)
    s32 mFallerSteps = 0;
    // (moves out from under a drill at work, AE saving them)
    s32 mSweepMoves = 0;
    // (frames waited for a drill to be out of the way of the Mudokon's walk to him, AE saving them)
    s32 mSweepHeld = 0;
    // (AO: frames waited for it to come onto a floor out of the gap between screens)
    s32 mOffFloor = 0;
    s32 mWaits = 0;
    bool mPullGates = false;

    // What the pieces of Next share: the Mudokon and where it is, the cells he can talk from, what is by it (things that fall, drills, doves), and whether it listens.
    struct Talking final
    {
        Bot& mBot;
        const std::string& mLastFailed;
        // the Mudokon he talks to, as the world has it
        const Entity* mMud{};
        // what a hold or a walk gave when it had a step
        TaskStep mStep{};
        // the width of a cell on the Mudokon's scale
        s32 mCell{};
        // the cell of the map the Mudokon is on
        s32 mMudNode{};
        // how far he is from it along the floor
        s32 mDx{};
        // the cell of the map he is on (-1: none)
        s32 mAbeNode{};
        // the floor level with it across a trap door that he talks from (-1: none)
        s32 mAltLine{};
        // he is on its floor (or on the one level with it across the trap door)
        bool mSameFloor{};
        // the word to it is a sorry or a slap: said from the next cell
        bool mClose{};
        // the least distance he talks from, in half cells
        s32 mMinHalf{};
        // the most distance he talks from, in half cells
        s32 mMaxHalf{};
        // the side of the Mudokon he talks from (0: either)
        s32 mSide{};
        // he is on the other side than the one that was cleared
        bool mWrongSide{};
        // it is on another screen than he is
        bool mOtherScreen{};
        // the cells he can get to from here (empty: not worked out)
        std::vector<char> mGot{};
        // a thing that falls over and over is by the Mudokon
        bool mFallerBy{};
        // he is past that thing already, on the Mudokon's side of it
        bool mPastFaller{};
        // he stands under the thing that falls
        bool mUnderFaller{};
        // a drill at work comes down on him where he stands
        bool mUnderSweep{};
        // he is within reach of the doves of a bird portal
        bool mByDoves{};
        // he is crouched in a tunnel, where he says nothing
        bool mInTunnel{};
        // he is out of cover from the Sligs in the background
        bool mZOpen{};
        // AO: a cell was found where this Mudokon is the nearest to answer, and he is to be at it
        bool mAoCell{};
        // he stands too near or too far from the Mudokon
        bool mOffDistance{};
        // the Mudokon has stood up and waits to be told what to do
        bool mListening{};
        // the Mudokon is a normal one (or a wired one not yet calm)
        bool mPlain{};
        // the Mudokon that would answer instead is alerted
        bool mAlerted{};
        // the Mudokon that would answer instead (0: none)
        u32 mBlocker{};
        // the cells he can get to from here (empty: not worked out)
        std::vector<char> mReach{};
        // where along the floor the Mudokon is
        s32 mMudX{};
    };

    // pieces of Next (written by cut_task.py from recruit_table.py)
    // The Mudokon is not in the world.
    std::optional<TaskStep> FailWhenThereIsNoSuchMudokon(Talking& talking);
    // A UXB by the Mudokon is being turned off: its steps are given until it is done, then the talk goes on.
    std::optional<TaskStep> GoOnWithTurningTheUxbOff(Talking& talking);
    // The Mudokon is gone.
    std::optional<TaskStep> FailWhenTheMudokonIsGone(Talking& talking);
    // AE, saving them: twenty presses in a row that came to nothing end the talk (not pressing on at what goes
    // nowhere).
    std::optional<TaskStep> FailAfterTwentyPressesThatCameToNothing(Talking& talking);
    // It follows him already (and is calm, where that was asked).
    std::optional<TaskStep> FinishWhenItFollowsHimAlready(Talking& talking);
    // AE, saving them: a wired Mudokon is slapped outside the zone of every sleeping Slig on his floor (it runs after
    // him, and a run wakes one): walked back to the first cell outside it.
    std::optional<TaskStep> WalkBackFromASleepingSligBeforeTheSlap(Talking& talking);
    // Only the hello was asked for, and it listens.
    std::optional<TaskStep> FinishWhenTheHelloIsListenedToAlready(Talking& talking);
    // Only the sorry was asked for, and it is not angry any more.
    std::optional<TaskStep> FinishWhenNoOneIsAngry(Talking& talking);
    // Crouched by the Mudokon with nothing to crouch for (no drill by him, no cover to time, no low ceiling): up is
    // pressed so that he can speak.
    std::optional<TaskStep> StandUpWhenHeIsCrouchedByTheMudokonForNoReason(Talking& talking);
    // Enough quiet for what is left to say (all of it before the first word, a line and its answer after) is asked
    // before going on towards it, so a walk out of the shadow is not begun at the wrong time.
    std::optional<TaskStep> HoldForTheSligBeforeTheFirstWord(Talking& talking);
    // A line and no more is coming (a sorry or a slap): its answer is waited for in the cover.
    std::optional<TaskStep> HoldInCoverForTheLineToBeSaid(Talking& talking);
    // Goes on with the walk to where he talks from; a walk that failed ends the call.
    std::optional<TaskStep> WalkTheWayAlreadyBegunToTheMudokon(Talking& talking);
    // It is on no floor (between two screens, or farted off its floor on its way down): a wait of five frames, up to
    // forty times.
    std::optional<TaskStep> WaitWhenTheMudokonIsOnNoFloor(Talking& talking);
    // Saving them, in the Barracks or in AO: where no cell of its own floor in reach of it can be got to, the next
    // floor level with it across a shut trap door's edge is the floor he talks from.
    std::optional<TaskStep> LookForTheFloorLevelWithItAcrossATrapDoor(Talking& talking);
    // Sorry is said with a pat on the back, from the cell next to it, and so is a slap; anything else from a cell or
    // two away (in half cells, a minimum and a maximum).
    std::optional<TaskStep> WorkOutHowNearToTheMudokonHeTalksFrom(Talking& talking);
    // Told from across the trap doors: a sad one from the next cell, where the sorry, a touch, is heard.
    std::optional<TaskStep> TellASadOneFromTheNextCellAcrossTheTrapDoors(Talking& talking);
    // From the next cell, or from its own, where no cell a cell or two away on its floor can be got to (a gate its
    // way in shuts, a trap door, a shaft's wall).
    std::optional<TaskStep> TalkFromFurtherOffWhereNoCellNearIsToBeGotTo(Talking& talking);
    // AO: the distance AoHelloBlocker found the Mudokon the nearest one from.
    std::optional<TaskStep> TalkFromTheCellTheHelloBlockerWasClearedFrom(Talking& talking);
    // Whether he is on the side of the Mudokon that was cleared, and whether it is on another screen than he is (it
    // does not hear him from the next, however near).
    std::optional<TaskStep> WorkOutWhetherHeIsOnTheWrongSideOrOnAnotherScreen(Talking& talking);
    // Saving them: the cells he can get to from here, and, so that no drill at work comes down on him while he talks
    // (an AO saw too), how far off the Mudokon he may stand. Said from afar: not worked out.
    std::optional<TaskStep> WorkOutWhichCellsHeCanGetToAndHowFarOffADrillAllowsHimToTalk(Talking& talking);
    // AE, saving them: a thing that falls over and over by it (Bonewerkz' crates): told from a cell clear of it,
    // further off if need be, and from where he is when he is past it already. Said from afar: not worked out.
    std::optional<TaskStep> WorkOutWhetherAThingThatFallsIsByTheMudokon(Talking& talking);
    // Whether he stands under the thing that falls, or where a drill at work comes down on him while he talks.
    std::optional<TaskStep> WorkOutWhetherAThingThatFallsOrADrillIsOverHim(Talking& talking);
    // AE, saving them: he is within reach of a bird portal's doves waiting for the chant. Said from afar: not worked
    // out.
    std::optional<TaskStep> WorkOutWhetherTheDovesOfABirdPortalAreNear(Talking& talking);
    // AE, saving them, the Brewery: crouched in a tunnel, where he says nothing. Said from afar: not worked out.
    std::optional<TaskStep> WorkOutWhetherHeIsCrouchedInATunnel(Talking& talking);
    // AE, saving them, the Barracks: out of cover from the Sligs in the background while a cell in it will do. Said
    // from afar: not worked out.
    std::optional<TaskStep> WorkOutWhetherHeIsOutOfCoverFromTheBackgroundSligs(Talking& talking);
    // AO, saving them: at the cell AoHelloBlocker found he is in place (its distance from the Mudokon is in whole
    // cells, not the half cells above); else whether he stands too near or too far.
    std::optional<TaskStep> WorkOutWhetherHeIsAtTheCellTheHelloBlockerWasClearedFrom(Talking& talking);
    // Not where he talks from: a UXB right by the Mudokon is turned off first; else a walk to the cell for the hello,
    // up to twelve times. Said from afar: not done.
    std::optional<TaskStep> GoNearTheMudokonWhereHeCanTalkToIt(Talking& talking);
    // Its camera is not loaded yet, or it has walked off: a wait, up to thirty times.
    std::optional<TaskStep> WaitForTheMudokonToComeIntoView(Talking& talking);
    // Not a word while he is still in a motion of his own.
    std::optional<TaskStep> WaitUntilHeIsStillInAMotionOfHisOwn(Talking& talking);
    // AE, saving them: not from under a thing that falls over and over: out from under it first, the way he came if
    // that is clear. Said from afar: not done.
    std::optional<TaskStep> GetOutFromUnderAThingThatFallsOverAndOver(Talking& talking);
    // Level with it, the other way to it: he faces it. Else he faces the way he does.
    std::optional<TaskStep> FaceTheMudokonForTheHello(Talking& talking);
    // A sick one hears nothing until it is cured: chanted at with the power he has in Necrum (the chant's rings cure
    // every sick one they reach).
    std::optional<TaskStep> ChantToCureASickMudokon(Talking& talking);
    // The hello was said: nothing more until it listens (that takes it a few seconds).
    std::optional<TaskStep> WaitForItToListenAfterTheHello(Talking& talking);
    // The follow me was said: a wait for it to move.
    std::optional<TaskStep> WaitForItToAnswerTheFollowMe(Talking& talking);
    // The Mudokon that answers a hello instead of this one, and whether it is alerted.
    std::optional<TaskStep> FindWhichMudokonWouldAnswerTheHelloInsteadOfIt(Talking& talking);
    // An alerted one is back at its work once it has stood 150 frames (Brain_10): he stands still for that, not a
    // word.
    std::optional<TaskStep> WaitForAnAlertedMudokonToBeBackAtItsWork(Talking& talking);
    // Saving them: the cells he can get to from here.
    std::optional<TaskStep> WorkOutTheCellsHeCanGetToFromHereForTheHello(Talking& talking);
    // Each side (the other side of it first) and each distance (four half cells, three, five) for a cell where this
    // Mudokon is the nearest: a walk there.
    std::optional<TaskStep> TryEachSideAndDistanceForACellWhereThisOneIsTheNearest(Talking& talking);
    // Or a cell on another floor, where it is the nearest: a walk there.
    std::optional<TaskStep> TryACellOffItsFloorForTheHello(Talking& talking);
    // No cell: the Mudokons that are about are logged and the errand fails (its hello goes to that other).
    std::optional<TaskStep> GiveUpWhereNoCellMakesItTheNearest(Talking& talking);
    // Another is the nearest to him: a cell is looked for, a side and a distance at a time, then one off its floor; a
    // walk there; else the errand fails.
    std::optional<TaskStep> LookForACellToSayHelloFromWhereItIsTheNearest(Talking& talking);
    // AO: one hello is answered by one Mudokon (the nearest to him, none while another is alerted): that one is
    // looked for, waited for, or a cell is found where this one is the nearest.
    std::optional<TaskStep> LeaveTheHelloToTheNearestMudokonInAo(Talking& talking);
    // At its work it hears a hello only between strokes (Brain_1_Chisle's first states): ducking from a Slig, or
    // getting up, it does not.
    std::optional<TaskStep> WaitForItToBeBetweenStrokesAtItsWork(Talking& talking);
    // Not a word until the Slig is off the screen with its back to them, for as long as the answer takes.
    std::optional<TaskStep> HoldForTheSligBeforeTheLine(Talking& talking);
    // AE, saving them: nor while a drill at work is to come down on its way to him in the time it takes (Necrum's
    // Secret 11). Said from afar: not done.
    std::optional<TaskStep> WaitForADrillAtWorkToBeUpOnTheMudokonsWayToHim(Talking& talking);
    // Said from afar (the hello, SetRemote): from a ledge over its floor a line is said at a time, in the quiet of
    // the Sligs, up to four thousand frames; then the errand fails with its cause.
    std::optional<TaskStep> WaitForQuietForAWordFromALedge(Talking& talking);
    // AE, saving them: the follow me when a thing that falls over and over is between it and him, timed for it to
    // come under that just after it lands (Bonewerkz' path 3). Said from afar: not done.
    std::optional<TaskStep> TimeTheFollowMeToPassAThingThatFalls(Talking& talking);
    // AE, saving them: another blind Mudokon that listens hears the follow me too and would walk the way of it on its
    // own floor, over the edge: not said.
    std::optional<TaskStep> LeaveTheFollowMeWhereABlindListenerWouldWalkOffItsFloor(Talking& talking);
    // The word itself: hello, or follow me when it listens; given up after forty (eight in AO).
    std::optional<TaskStep> SayTheLine(Talking& talking);
    // Hello, then nothing more until it listens, then follow me at once: the waits between, the Slig and drill and
    // falling things to hold for, the line itself.
    std::optional<TaskStep> TalkToAMudokonThatDoesNotFollowYet(Talking& talking);
    // Quiet is needed for a line and its answer before the sorry, the slap or the follow me of one that follows.
    std::optional<TaskStep> HoldForTheSligBeforeALineToAFollowerOrAnUpsetOne(Talking& talking);
    // Forty words to it and it does not follow: given up.
    std::optional<TaskStep> FailWhenItWillNotFollow(Talking& talking);
    // A word and its answer come in turn: after a line he waits forty frames for the answer, a line at a time in
    // cover.
    std::optional<TaskStep> WaitForTheAnswerOfTheLineJustSaid(Talking& talking);
    // AE, saving them: an angry worker is told sorry or slapped when the trap doors of its lever are shut and not
    // about to turn over (the Mudomo vault's Zulag 1: told as they opened, they were open for good).
    std::optional<TaskStep> WaitForTheTrapDoorsOfAnAngryWorkersLeverToBeShut(Talking& talking);
    // The first word to one that does not listen yet, follows no one and is not angry: hello.
    std::optional<TaskStep> SayHelloToAMudokonThatIsNotAngry(Talking& talking);
    // AE, saving them: a sad one is told sorry from a cell from it: a walk up to that cell, up to three times.
    std::optional<TaskStep> WalkUpToASadOneForTheSorry(Talking& talking);
    // The sorry to a sad one, up to three.
    std::optional<TaskStep> SaySorryToASadOne(Talking& talking);
    // A wired one that is calm: the slap, once it does not stand in one cell with another (it would land on that
    // one): two cells on to let them settle apart, a wait, or given up.
    std::optional<TaskStep> SlapAWiredOne(Talking& talking);
    // end of the pieces of Next

};

} // namespace Bot
