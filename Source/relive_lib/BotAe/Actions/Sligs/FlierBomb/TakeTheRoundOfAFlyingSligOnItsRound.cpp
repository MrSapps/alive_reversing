#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
#include "../SligLock.hpp"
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

#include "Flying.hpp"

namespace BotAe {

// A flying Slig on its round: waited for where it never sees him, thrown at when it passes under the grenade.
std::optional<TaskStep> FlierBombTask::TakeTheRoundOfAFlyingSligOnItsRound(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& orb = fly.mOrb;
    const s32& nowFrame = fly.mNowFrame;

    // (AE, saving them: a flying Slig on its round, a patrol with no Slig bound near its track to pause at, laps its closed track like a
    // clock, 6 pixels a frame, and sees him only on his screen facing his side with nothing between. It throws only from a stand-off of
    // its track. So: wait where it has no stand-off and never sees him, and throw the frame a grenade is where it will be. The foe
    // is made when its screen has been shown once. Zulag 11: from the tunnel over its right shaft, left off the tunnel's wall and down
    // the shaft as it climbs it: the grenade and the foe gone together, ours alive, f1048675.)
    if (bot.IsAe() && bot.SavesMudokons() && flown.mLive && !flown.mHalf && RoundBlockApplies(orb != nullptr) && nowFrame >= mRoundNoneUntil)
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
        };
        static const Part kParts[] = {
            // The screen of a point.
            {"TakeTheScreenOfAPoint", &FlierBombTask::TakeTheScreenOfAPoint},
            // A Slig of the background on a screen near: the crossing owns the moves.
            {"NoteWhetherASligOfTheBackgroundIsNearHere", &FlierBombTask::NoteWhetherASligOfTheBackgroundIsNearHere},
            // The lines, the bounds of the Sligs, the Mudokons, the size of a screen.
            {"NoteTheLinesTheSligsBoundsAndTheMudokons", &FlierBombTask::NoteTheLinesTheSligsBoundsAndTheMudokons},
            // The other flying Slig on its round, on this screen or one next to it, and its track.
            {"FindTheFlyingSligOnItsRound", &FlierBombTask::FindTheFlyingSligOnItsRound},
            // The way to a place by the gates, a corner at a time.
            {"MakeTheWayToAPlaceOfTheRound", &FlierBombTask::MakeTheWayToAPlaceOfTheRound},
            // One the map has that is not made yet, for its screen has not been shown.
            {"FindARoundThatIsNotMadeYet", &FlierBombTask::FindARoundThatIsNotMadeYet},
            // None to be had: what was kept of it is reset.
            {"ForgetTheRoundWhenThereIsNone", &FlierBombTask::ForgetTheRoundWhenThereIsNone},
            // The frame it was first met; given up after 1500.
            {"GiveUpTheRoundAfter1500Frames", &FlierBombTask::GiveUpTheRoundAfter1500Frames},
            // To a place on the screen of one not made yet, out of its sight.
            {"GoToTheScreenOfARoundNotMadeYet", &FlierBombTask::GoToTheScreenOfARoundNotMadeYet},
            // Where it will be on its round: waited for where it never sees him, thrown at when it passes under the grenade.
            {"WaitForTheRoundAndThrowAtIt", &FlierBombTask::WaitForTheRoundAndThrowAtIt},
        };
        for (const Part& part : kParts)
        {
            if (const std::optional<TaskStep> done = (this->*part.mAsk)(fly))
            {
                return *done;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe

