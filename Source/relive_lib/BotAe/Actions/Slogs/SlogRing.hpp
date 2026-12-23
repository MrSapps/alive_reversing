#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// A Slig dropped through a trap door: at the door's lever until the Slig is on the door, then the lever.
// The Slogs of the floor under a pull ring, dropped through the trap doors it opens: from a floor over them, away
// from the ring, until they have come out after him and are shut away from it (a slam door between); then at the
// ring, pulled as one of them runs back over a trap door. (Zulag 5: "Get the Sloggies to chase you past the right
// barrier. When they're caught behind it, run to the ring, then pull it when the Sloggies are running towards you
// to drop them through the trapdoor.")
class SlogRingTask final : public Task
{
public:
    SlogRingTask(u32 ring, s32 at, bool byBone = false)
        : mRing(ring)
        , mAt(at)
        , mByBone(byBone)
    {
    }
    ~SlogRingTask() override;
    // Whether the Slog at slogX is penned in behind the barrier f (a door of a switch): on the floor of Abe's cell (underX,underY),
    // between them, the floor shut (not open under it), and the door not turning over (cycles) for `since` frames, 600 or more
    static bool PennedBehind(const NavInput& in, const World& world, const NavFeature& f, s32 slogX, s32 underX, s32 underY, bool underHalf, bool cycles, s32 since);
    std::string Name() const override
    {
        return "Drop the Slogs under PullRing#" + std::to_string(mRing);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mRing;
    s32 mAt;
    // With a bone tossed over the far trap door (the far Slog's), not by shutting them away
    bool mByBone;
    s32 mPhase = 0;
    s32 mFrames = 0;
    s32 mGone = 0;
    s32 mAfter = 0;
    s32 mPulls = 0;
    // The frames from setting off for the ring until its trap doors are open: a jump up to it and the pull down
    s32 mDelay = 24;
    s32 mLastFrame = 0;
    std::vector<s32> mLastX;
    s32 mGoal = -1;
    s32 mOver = -1;
    std::set<u32> mSeenIds;
    bool mSeenAny = false;
    bool mBoneInHand = false;
    s32 mBoneTries = 0;
    // The side of the slam door that shuts them away that faces the ring
    s32 mDoorX = 0;
    std::unique_ptr<GoToTask> mGo;
    // The cell mGo goes to, where that changes (the cell a bone is tossed from)
    s32 mGoTo = -1;
    // Tossed (mPhase 4): which way, and when
    bool mTossRight = false;
    s32 mTossFrame = 0;
    // The frame the nearest Slog was first seen eating, as it is now (0: it is not)
    s32 mEatFrom = 0;
    // The quickest pace a Slog has been seen to run at in this, tenths of a pixel a frame
    s32 mTopPace10 = 0;
    std::unique_ptr<Task> mUse;
};

} // namespace BotAe
