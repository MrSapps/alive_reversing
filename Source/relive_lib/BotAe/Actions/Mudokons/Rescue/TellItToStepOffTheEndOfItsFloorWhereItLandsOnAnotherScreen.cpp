#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
#include "../../Use/Use.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Rescuing.hpp"
#include "Stepping.hpp"

namespace BotAe {

// AO: its way down off the end of its floor lands on another screen: it steps off only when told so there, while it
// is on his screen (second table).
std::optional<TaskStep> RescueTask::TellItToStepOffTheEndOfItsFloorWhereItLandsOnAnotherScreen(Rescuing& r)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;

    // AO, saving them: its way down off the end of its floor lands on another screen. One that follows him stops at its floor's
    // end, and steps off only when told "Follow me" there, facing him, and it hears that only while it is on his screen (AO
    // Mudokon's Brain_10, sub-states 3 and 2, LastGameSpeak): once he is down on the screen below it never comes, and stood 150
    // frames it is back at its work. So from a cell of its screen past the end, the way it steps off, he says it, and leads on
    // once it is down. RuptureFarms' path 16, #9008 at the end of the floor of 795 over 1174 a screen down: "Have your friend
    // follow you down", led from below eight times, "the Mudokon keeps wandering off", aosa/a36.
    if (!bot.IsAe() && bot.SavesMudokons() && mud->mLive && !mud->mBlind && mPhase < RescuePhase::eChant && !mLeadByX && mDropGoes <= 3 && mDropCalls < 8)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (RescueTask::*mAsk)(Rescuing&, Stepping&);
        };
        static const Part kParts[] = {
            // The graph of the floors.
            {"NoteTheGraphItStepsOffOn", &RescueTask::NoteTheGraphItStepsOffOn},
            // It has stepped off: he goes down after it, by his own way, and again by another when the first one doesn't bring
            // him there.
            {"GoDownAfterItAgainWhenItHasStoodThere", &RescueTask::GoDownAfterItAgainWhenItHasStoodThere},
            // Another Mudokon left on the floor it stepped off, that has no near way back up for him from below.
            {"FindAnotherLeftOnTheFloorItSteppedOff", &RescueTask::FindAnotherLeftOnTheFloorItSteppedOff},
            // That one is sent off the same end first, and both are had from below on one visit.
            {"SendThatOneOffTheSameEndFirst", &RescueTask::SendThatOneOffTheSameEndFirst},
            // It went off the end of its floor: he goes down after it; else it is called, from below, to step off.
            {"StepItOffTheEndOrCallItDown", &RescueTask::StepItOffTheEndOrCallItDown},
        };
        Stepping stepping{r};
        for (const Part& part : kParts)
        {
            if (const std::optional<TaskStep> done = (this->*part.mAsk)(r, stepping))
            {
                return *done;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe

