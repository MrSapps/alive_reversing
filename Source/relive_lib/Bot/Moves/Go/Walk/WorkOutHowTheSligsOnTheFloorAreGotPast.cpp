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

#include "Walking.hpp"
#include "OneThreat.hpp"

namespace Bot {

// Mixed (cut again): for each Slig on the floor how he gets past it, sneaking, running, waiting; the delays are WHEN,
// the cells WHERE, the gait HOW.
std::optional<TaskStep> GoToTask::WorkOutHowTheSligsOnTheFloorAreGotPast(Walking& walk)
{
    const Way& way = *walk.mWay;
    Bot& bot = *walk.mBot;

    for (const SligAt& slig : bot.GetWorld().Threats())
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<OneThreatVerdict> (GoToTask::*mAsk)(OneThreat&);
        };
        static const Part kParts[] = {
            // WHERE (AE): a sortie, and this one has walked off his screen: nothing of it to mind until it is back.
            {"SkipASligOnASortieThatIsOffHisScreen", &GoToTask::SkipASligOnASortieThatIsOffHisScreen},
            // HOW (AO): a sleeping one hears steps on any floor of its screen; one awake sees along its own floor.
            {"SneakPastASleepingSligOnAnotherFloorOfItsScreen", &GoToTask::SneakPastASleepingSligOnAnotherFloorOfItsScreen},
            // WHERE: a Slig possessed, or awake and on another floor or too far above or below, is not minded.
            {"SkipASligNotOnHisFloor", &GoToTask::SkipASligNotOnHisFloor},
            // The screen of the Slig; how far it reaches; which cells are close to it and which open to it.
            {"NoteTheSligsReachAndWhereItSeesHim", &GoToTask::NoteTheSligsReachAndWhereItSeesHim},
            // Whether he is near it now, and from which of the cells ahead.
            {"NoteWhetherHeIsNearAndWhichCellsAreInItsReach", &GoToTask::NoteWhetherHeIsNearAndWhichCellsAreInItsReach},
            // Not past it from its front to behind its back; nor past it from behind as it walks on, into its sight.
            {"NoteWhetherHeWouldBePastItFromFrontToBack", &GoToTask::NoteWhetherHeWouldBePastItFromFrontToBack},
            // Nor to a stop by it: the wait is cut short by one that he comes at from within three cells.
            {"NoteWhetherTheStopIsNearIt", &GoToTask::NoteWhetherTheStopIsNearIt},
            // WHEN: nor where he is in front of it, out in the open, for longer than it waits.
            {"NoteWhereHeIsInFrontOfItInTheOpen", &GoToTask::NoteWhereHeIsInFrontOfItInTheOpen},
            // The walk's flags: past it, near it.
            {"NoteWhatIsPastAndNearForTheLog", &GoToTask::NoteWhatIsPastAndNearForTheLog},
            // HOW: the Slig's sight delay is outrun: sneak.
            {"SneakWhenItWillOutrunTheDelay", &GoToTask::SneakWhenItWillOutrunTheDelay},
            // WHERE: a Slig asleep: as far as it does not wake.
            {"StopShortOfASleepingSligInTheOpen", &GoToTask::StopShortOfASleepingSligInTheOpen},
            // The cells ahead up to the first he could see Abe in.
            {"FindTheFirstCellHeCouldBeSeenIn", &GoToTask::FindTheFirstCellHeCouldBeSeenIn},
            // Out in the open next: only behind his back, as far as the next cover.
            {"FindTheLastOpenCellBehindItsBack", &GoToTask::FindTheLastOpenCellBehindItsBack},
            // Whether every open cell is behind its back for as long as he is there.
            {"FindIfHeIsBehindItsBackAllTheOpenWay", &GoToTask::FindIfHeIsBehindItsBackAllTheOpenWay},
            // WHEN (AO): behind its back is behind it as it walks away from him, and with the time for it.
            {"TimeTheOpenWayByTheSligsWalk", &GoToTask::TimeTheOpenWayByTheSligsWalk},
            // WHEN (AE): a Slig standing or turning.
            {"TimeTheOpenWayByItsStandingStill", &GoToTask::TimeTheOpenWayByItsStandingStill},
            // WHEN (AE): two more ways of being out of its sight for as long as the way to the next cover takes, by its beat.
            {"TimeTheOpenWayByItsBeatInAE", &GoToTask::TimeTheOpenWayByItsBeatInAE},
            // WHEN (AO): the same by its beat.
            {"TimeTheOpenWayByItsBeatInAO", &GoToTask::TimeTheOpenWayByItsBeatInAO},
            // WHEN: in cover, one not about yet can't be watched; waited for while it is seen, up to 4000 frames (AE) or 1500
            // (AO).
            {"WaitInCoverWhileItWatches", &GoToTask::WaitInCoverWhileItWatches},
            // WHERE: caught in the open with it coming: back into a shadow on the side away from it, if one is near.
            {"RetreatIntoAShadowWhenCaughtInTheOpen", &GoToTask::RetreatIntoAShadowWhenCaughtInTheOpen},
            // WHERE: no further than the cell after the open stretch.
            {"CutTheWalkShortAtTheOpenWay", &GoToTask::CutTheWalkShortAtTheOpenWay},
        };
        OneThreat threat{&walk, &slig};
        bool stop = false;
        for (const Part& part : kParts)
        {
            const std::optional<OneThreatVerdict> verdict = (this->*part.mAsk)(threat);
            if (verdict)
            {
                if (*verdict == OneThreatVerdict::eReturnedAStep)
                {
                    return *threat.mStep;
                }
                stop = *verdict == OneThreatVerdict::eStopTheSligs;
                break;
            }
        }
        if (stop)
        {
            break;
        }
    }
    return std::nullopt;
}

} // namespace Bot

