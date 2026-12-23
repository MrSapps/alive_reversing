#pragma once

#include "../../GoTo.hpp"
#include <cmath>
#include "../../../Actions/TaskBase.hpp"
#include "../../../Actions/Sligs/ClearSlig.hpp"
#include "../../GoTo.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../Actions/TaskHelpers.hpp"
#include "Helpers.hpp"
#include "Walking.hpp"

namespace Bot {

// What a part of WorkOutHowTheSligsOnTheFloorAreGotPast says: nothing (the next part looks), or the end of this goal, or of all of them
enum class OneThreatVerdict
{
    eSkipThisSlig,   // what is left of this goal is not looked at (a `continue`)
    eStopTheSligs,   // no goal after this one is looked at (a `break`)
    eReturnedAStep,   // the step of the whole walk is in mStep (a `return`)
};

// One Slig on the floor being got past: what the parts of WorkOutHowTheSligsOnTheFloorAreGotPast find out about it, in turn.
struct GoToTask::OneThreat final
{
    Walking* mWalk;   // the walk
    const SligAt* mSlig;   // the Slig

    s32 mSligCam{};   // (of this Slig) (made by NoteTheSligsReachAndWhereItSeesHim)
    s32 mReach{};   // (of this Slig) (made by NoteTheSligsReachAndWhereItSeesHim)
    std::function<bool(s32)> mClose{};   // (of this Slig) (made by NoteTheSligsReachAndWhereItSeesHim)
    std::function<bool(const NavNode&)> mOpen{};   // (of this Slig) (made by NoteTheSligsReachAndWhereItSeesHim)
    bool mPastIt{};   // (of this Slig) (made by NoteWhetherHeWouldBePastItFromFrontToBack)
    bool mNearsIt{};   // (of this Slig) (made by NoteWhetherTheStopIsNearIt)
    std::size_t mLastOpen{};   // (of this Slig) (made by FindTheLastOpenCellBehindItsBack)
    bool mBehind{};   // (of this Slig) (made by FindIfHeIsBehindItsBackAllTheOpenWay)
    Stood* mStood{};   // (of this Slig) (made by TimeTheOpenWayByTheSligsWalk)
    bool mSafeHere{};   // (of this Slig) (made by WaitInCoverWhileItWatches)
    std::optional<TaskStep> mStep{};   // the step of the whole walk, when a part has given it
};

} // namespace Bot
