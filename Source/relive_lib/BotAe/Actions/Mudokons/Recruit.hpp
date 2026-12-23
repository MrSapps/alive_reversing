#pragma once
#include "../TaskBase.hpp"
#include "../Items/Disarm.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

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
};

} // namespace BotAe
