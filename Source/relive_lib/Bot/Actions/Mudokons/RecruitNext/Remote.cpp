#include <cmath>
#include "../../../World/WorldView.hpp"
#include "../../TaskBase.hpp"
#include "../../Items/Disarm.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Recruit.hpp"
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

namespace Bot {

// Said from afar (the hello, SetRemote): from a ledge over its floor a line is said at a time, in the quiet of the
// Sligs, up to four thousand frames; then the errand fails with its cause.
std::optional<TaskStep> RecruitTask::WaitForQuietForAWordFromALedge(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const bool& listening = talking.mListening;

    // (AE, saving them: from a ledge over its floor too, where HoldForSlig leaves him be, a line at a time: with its
    // answer some 25 frames on, 30 of quiet will do, and a hello is listened to for 540 frames, so the follow me can
    // wait for the next time the Slig is off the screen. A Slig shoots a Mudokon that speaks on Abe's screen with
    // it facing it, wherever it is on its floor (Slig::Brain_Walking). The Mines' path 5: talked to from the ledge
    // of 2312,620, #9000 at 2487 was shot by Slig 8000 from 2587 for its answer to the follow me.)
    if (mRemote && bot.IsAe() && bot.SavesMudokons())
    {
        if (WorldView(bot).NoQuietForAWordFromAnotherFloor(*mud, listening ? QuietNeeded::kForAWordFromALedgeListening : QuietNeeded::kForAWordFromALedge))
        {
            // (no count of frames ever opens this gate: the word is spoken in a window, or the errand fails with its cause. The Mines' path 5,
            // two Sligs awake: the 6,000 frames ran out with the Slig facing the Mudokon and it was shot for its answer.)
            if ((mHeld += 2) >= 4000)
            {
                return TaskStep::Failed("no quiet for a word to the Mudokon on its floor: the Sligs never away for " + std::to_string(mHeld) + " frames", FailWhy::eOther, FailFlag::kNoWindow);
            }
            return TaskStep::Do(Prim::Wait(2));
        }
    }
    return std::nullopt;
}

} // namespace Bot
