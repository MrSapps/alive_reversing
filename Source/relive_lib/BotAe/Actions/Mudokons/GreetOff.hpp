#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AO: "hello" to a Slig that walks toward a drop past its beat's end (Domain::Builder::GreetOffs), from the cell mCell on another floor
// of that end's screen: pressed as it walks, 55..75 px short of where it stops, with no other Slig awake on the screen; it answers and
// walks on off its floor's end. A word it doesn't answer (it stops as always) waits for the next pass; three fail the task.
class GreetOffTask final : public Task
{
public:
    GreetOffTask(u32 slig, s32 cell, s32 dir)
        : mSlig(slig)
        , mCell(cell)
        , mDir(dir)
    {
    }
    ~GreetOffTask() override;
    std::string Name() const override
    {
        return "Greet Slig #" + std::to_string(mSlig) + " off its floor's end";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // Whether the word is said now: the Slig walks toward the drop (dir), faces it, on the screen cam, 55..75 px short of the end of
    // its beat, and no other Slig of the list is awake on that screen
    static bool PressNow(const NavGraph& nav, const SligAt& slig, bool moving, s32 dir, s32 end, s32 cam, const std::vector<SligAt>& all);
    static constexpr s32 kShortMin = 55;
    static constexpr s32 kShortMax = 75;
    static constexpr s32 kMaxWords = 3;
    // (AO) The frames he is on the cell's screen with no other Slig level with it there: up to it from a hang (hoist up, 83 and a few), from
    // the word to the Slig gone (43, measured), and down to the hang again (hoist down, 45 and a few). The word is said only with the
    // frames after it to leave in, and the climb begun only when the Sligs level with the cell are off its screen from the climb to the
    // word (it is said as the greeted Slig walks by 65 short of its stop) and the frames after it, and those level with the hang are off
    // theirs for the climb.
    static constexpr s32 kUpFrames = 95;
    static constexpr s32 kAnswerFrames = 50;
    static constexpr s32 kLeaveFrames = 55;
    static constexpr s32 kMaxWaits = 6000;
    // Whether the others level with the cell, by their tracks, leave him enough frames: the Sligs of the list but `except`, awake, on the
    // cell's floor (the same scale, within 30 up or down), are none of them on its screen for `need` frames
    static bool Room(const NavGraph& nav, const std::vector<SligAt>& sligs, u32 except, s32 cell, s32 need);
    // Whether he is out of the hang on the errand (from the climb to the way down, till he hangs again): timed by the tracks, and not to be
    // run from by the ambush flee, which turns the Slig and drops him off the platform. The Stock Yards' path 1: up at 5635 with Slig#8006
    // walking off 173 px away, the run from it ended the plan.
    static bool ExposedWhen(bool climbing, bool there, bool descending)
    {
        return climbing || there || descending;
    }
    bool Exposed() const
    {
        return ExposedWhen(mClimbing, mThere, mDescend);
    }

private:
    bool mClimbing = false;
    u32 mSlig;
    s32 mCell;
    s32 mDir;
    // Where the hoist down from the cell ends, hung under the floor it comes up from
    s32 mHome = -1;
    bool mDescend = false;
    s32 mWaits = 0;
    // Where each Slig was last seen and the frame it came there, for how long it has stood
    std::map<u32, std::pair<s32, s32>> mStoodAt;
    std::unique_ptr<GoToTask> mGo;
    bool mThere = false;
    s32 mLastX = -100000;
    s32 mWords = 0;
    // 0 watching for the pass, else the frame the word was said at
    u32 mSaidAt = 0;
    s32 mStartY = 0;
};

} // namespace BotAe
