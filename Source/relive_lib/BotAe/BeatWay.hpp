#pragma once

#include "Actions/TaskBase.hpp"
#include "Moves/GoTo.hpp"

#include <algorithm>
#include <vector>

namespace BotAe {

struct BeatTrack;

// AO: to a cell past Sligs whose beats take them from screen to screen, the walkthroughs' way: from shadow to shadow (or
// to where none of them looks), each stretch begun only when, by where each Slig will walk on its beat, none of them has
// him in front of it on its floor before he is at its end. Sneaked, or run where no Slig on that screen would hear. The
// Rupture Farms return's hub, from the door of path 4 to the exit to path 11: "wait for the Slig to leave the screen ...
// sneak to the left and hide in the shadows on the next screen ... wait for both Sligs to leave the screen together. Now
// take a few steps out and turn and pull up to the ledge and get in the shadows." Run past the Slig of 1364 instead, he
// was turned back by the reflex off its floor every 132 frames, for good.
// then: what is done once there (the exit), or none
class BeatWayTask final : public Task
{
public:
    BeatWayTask(std::string name, s32 goal, std::unique_ptr<Task> then = nullptr);
    ~BeatWayTask() override;
    // Cells besides the goal that end it too (where a portal lets him out and the next crossing starts)
    void AlsoDoneWhere(std::function<bool(s32)> also)
    {
        mAlso = std::move(also);
    }
    bool IsDoneAt(s32 cell) const
    {
        return cell == mGoal || (mAlso && mAlso(cell));
    }
    // Whether the way to the cell wants it: AO, a Slig of this path already run from (Bot::MakeFlee), and the way going in
    // sight of the floor of a Slig whose beat goes from one screen to another
    static bool Wanted(Bot& bot, s32 goal);
    // What its name starts with (Bot::MakeReflex leaves it be)
    static const char* Prefix()
    {
        return "Past the Sligs' beats";
    }
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // A stretch on toward the goal that ends where an earlier one began goes back the way he came: the way the path to the
    // goal takes changes with where the Sligs are, and the stretches went to and fro for good. Allowed kMaxBacks times.
    static bool GoesBack(const std::vector<s32>& legStarts, s32 end)
    {
        return std::find(legStarts.begin(), legStarts.end(), end) != legStarts.end();
    }
    static constexpr s32 kMaxBacks = 3;

    // Where Abe is on a frame of a stretch
    struct Pose final
    {
        s32 mX = 0;
        s32 mY = 0;
        bool mHidden = false;
        bool mNoisy = false;
    };
    // AO: the frames a Slig that has him in front of it within three cells, coming nearer, takes to shoot (Brain_SpottedEnemy's
    // VIsObj_GettingNear_On_X and VIsObjNearby: ToShoot, after the stop from its walk). Measured on the Stock Yards' path 2: seen
    // at 66 off running at it, the shot began 8 frames later, with him a pixel past it.
    static const s32 kShootReact = 6;
    // Whether Abe on those poses (from now, one a frame) gets past the awake Sligs of the world alive, each walking its beat. One that
    // waits before it shoots at what it sees (AO, mSightDelay: Brain_SpottedEnemy) may see him: it stands where it is, and
    // he has to be out of its line by the end of its wait (off its floor or screen, or in a shadow; behind it, by the end of
    // its turn too), and not run at it from within three cells for kShootReact frames on the way. One that would come after him
    // onto another screen (Entity mInputs[1]) must not see him go off its own before then. A Slig with no wait may not see him.
    static bool Unshot(const NavGraph& nav, const World& world, bool half, const std::vector<Pose>& poses);
    // AO: from cell cur, a hop over a gap that catches its far ledge (GoToTask::CatchesLedge) on which, by the Sligs' tracks, he is
    // not seen before he hangs there (and kHungFrames after), or -1. Hung there he is out of the line of the Slig of that floor until
    // it is gone. The Stock Yards' path 1, Secret B: stood at 4536,1278 on the beat of the Slig of the floor of 1276, shot as it came
    // back, every try: "hang from the pit's edges while the Sligs pass".
    // Only toward the way on to goal: the far ledge a cell of it.
    static s32 HangOffEdge(const NavGraph& nav, const World& world, bool half, s32 cur, s32 goal, bool facingLeft, const NavGraph::EdgeCost& cost);
    // AO: whether a stretch of the first count edges of path ends in a hop that catches the far ledge of a gap: it ends hung there,
    // out of the Sligs' line, and up once none sees him come up (UpUnseen). After the Slig, not back from it: the Stock Yards'
    // path 1, Secret B, behind Slig#8007 along 4536..5535 and over the pit to hang from 5635 as it turns at the end of its beat.
    static bool HungEnd(const NavGraph& nav, const std::vector<s32>& path, std::size_t count);
    // Where he is on each frame of a stretch of the first count edges of path, sneaked (and 12 frames at its end)
    static std::vector<Pose> LegPoses(const NavGraph& nav, const std::vector<s32>& path, std::size_t count, bool facingLeft);
    // AO: whether, by the Sligs' tracks, the Slig `target` stays on the screen cam for the next `need` frames and none of the `level` Sligs
    // is on it at any of them: a take-over from a rim he is hung under (Domain::HangRimWindow) is begun then, up, chanted and burst
    // before one of them is back on the screen, where it would see him (and the chant take it first, Abe::FindObjectToPossess). The Stock
    // Yards' path 1, Secret B: Slig#8006 over 4486..5609 on the floor of 1174 on his screen while Slig#8007 is off it at the far end of its beat.
    static bool WindowOpen(const NavGraph& nav, const std::vector<SligAt>& sligs, s32 cam, u32 target, const std::vector<u32>& level, s32 need);
    // AO: the frames from now, by the tracks (the horizon, kHorizon, when it never gets there), before the first of the awake Sligs that
    // `counts` says yes to is on the screen cam, a few early for their slack: how long a stay on that screen is unseen by them. The Stock
    // Yards' path 1, Secret B: Slig#8006 comes onto 5343,1173 at f=1452 and shoots him on the top floor, and with him three bullets at the
    // Mudokons between them.
    // The frames to stand before a dash that is open (0: now) when standing stops being clear at `exposed` and no unseen way on opens before it, else -1.
    // open(dash, lead): whether the way on is clear for that variant after standing lead frames
    static s32 DashBefore(s32 exposed, const std::function<bool(bool dash, s32 lead)>& open);
    static s32 AwayFrames(const NavGraph& nav, const std::vector<SligAt>& sligs, s32 cam, const std::function<bool(const SligAt&)>& counts);
    // AO: the frames from now, by its tracks, before the Slig walking (to the right if dir > 0) comes to x from short of it, the horizon
    // (kHorizon) when it does not within it: one already past x is not there until it has been to the end of its beat and back. The greeted Slig of the Stock Yards' path 1: 65 short of its stop.
    static s32 FramesToReach(const NavGraph& nav, const SligAt& slig, s32 x, s32 dir);
    // AO: the frames, whatever the two Sligs' phases, that `target` is on the screen cam while `level` is off it, from their beats and
    // pauses (0: none is promised). The rim take-over (Domain::HangRimWindow) is built only where this is at least kWindowFrames.
    static s32 GuaranteedOverlap(const NavGraph& nav, const SligAt& target, const SligAt& level, s32 cam);
    // The frames from hung to the Slig his: up, stood, the chant and the burst
    static constexpr s32 kWindowFrames = 150;
    // (and the frames at the end of that it is to be on the screen: the chant takes the first Slig on it then)
    static constexpr s32 kTakeFrames = 60;
    static constexpr s32 kHungFrames = 60;
    // Hung so, he comes up once he is not seen on the kUpFrames of the pull up and kStoodFrames stood at the top after it; kMaxHang at most
    static constexpr s32 kUpFrames = 29;
    static constexpr s32 kStoodFrames = 40;
    static constexpr s32 kMaxHang = 1500;
    // The frames a pull up and the way on to where he is next out of a Slig's line take (the plan measured 104 and 83 of them), and a reserve
    static constexpr s32 kPullUpWindow = 130;
    // and how far from the top's floor a Slig is counted (level with him)
    static constexpr s32 kPullUpLevel = 45;

    // Whether every awake Slig that could stand level with him at the top of the ledge he is hung from is off its screen for the frames of the
    // pull up and the way on along that floor (kPullUpWindow). Hung he waits for it for free; up with a Slig on the floor it only watches
    // for so long: the Stock Yards' path 1, up at 5635 by Slig#8006 at 5585 facing him, shot.
    static bool PullUpWindowOpen(const NavGraph& nav, const World& world, s32 top);
    // AO, saving them: the hang a greeting follows from (Bot::ErrandHangOf), or -1: hung at it, the crossing is done and `then` takes over
    void ErrandHang(s32 node)
    {
        mErrandHang = node;
    }
    // AO: whether an awake Slig's beat has the cell at (x, y) in its sight some time, out of the shadows: a job there is timed
    static bool Guarded(const NavGraph& nav, const World& world, bool half, s32 x, s32 y);
    // AO: for a job at a UXB at uxbX done from the cell stand: -2 when no beat sees the stand; else the shadow cell of its floor within
    // four cells of it that has no UXB between it and the stand (back over it is into the Slig's face), or -1 for none
    static s32 ShadowFor(const NavGraph& nav, const World& world, bool half, s32 stand, s32 uxbX);
    // Where Abe is each frame of a job at a UXB from the shadow cell wait: from fromX (hidden or not), to the cell stand, turned
    // to it, crouched, waiting for the light (greenWait frames), the slap, up again and back to wait. onlyBack: just the walk
    // from fromX to wait.
    static std::vector<Pose> SlapPoses(const NavGraph& nav, s32 fromX, bool fromHidden, s32 wait, s32 stand, s32 greenWait, bool onlyBack);
    static constexpr s32 kGreenWait = 20;

    // The way down off a ledge into a Slig's floor is timed here (by Unshot's poses), not waited for by the stretch's GoTo: it waits for
    // a Slig that faces the landing even where the landing is in a shadow (Scrabania's path 1, the hoist down at 1539 into the shadow
    // of 1490..1565 with Slig#7000 facing it from 1389, and it took the hop to 1439 in the open instead)
    void SetTimedDrops()
    {
        mTimedDrops = true;
    }

private:
    friend struct BotTestAccess;
    bool mTimedDrops = false;
    std::string mName;
    s32 mGoal = -1;
    std::function<bool(s32)> mAlso;
    std::unique_ptr<Task> mThen;
    bool mThere = false;
    s32 mErrandHang = -1;
    // The stretch under way and the cell it ends at
    std::unique_ptr<GoToTask> mGo;
    s32 mLegEnd = -1;
    bool mLegRun = false;
    // Frames held at a sneak toward a screen's edge on a sneaked stretch (GoToTask walks over one)
    s32 mEdgeHolds = 0;
    s32 mLegs = 0;
    s32 mFails = 0;
    // Frames waited in all, and since the last stretch (for the log)
    s32 mWaited = 0;
    s32 mWaitSince = 0;
    // Frames stood since the last stretch, waiting for a way (given up after a full beat cycle with none, or 1200)
    s32 mStoodFrames = 0;
    s32 mSteps = 0;
    // Resting crouched in a shadow that takes him crouched only (AO, saving them): going down, down, and getting up again
    bool mLowRest = false;
    bool mRising = false;
    s32 mCrouchTries = 0;
    // Where each stretch on began, and how many went back to one of those (GoesBack)
    std::vector<s32> mLegStarts;
    s32 mBacks = 0;
    // The top of the far ledge he hung from over a gap out of a Slig's sight (HangOffEdge), and the frames hung there
    s32 mHangTop = -1;
    s32 mHangFrames = 0;
    // Whether, from hung below cell top, he comes up and stands there a while unseen by the Sligs of those tracks
    static bool UpUnseen(const NavGraph& nav, const std::vector<BeatTrack>& tracks, s32 top);
};

} // namespace BotAe
