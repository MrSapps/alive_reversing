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

// The Barracks' path 14 (AE, saving them): lever 70 pulled, the moving bomb let out: through the gap ahead of it, and
// a grenade at it head on.
std::optional<TaskStep> FlierBombTask::InterceptTheMovingBombInTheBarracksPathFourteen(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const Entity*& spawner = fly.mSpawner;
    const Entity*& lever = fly.mLever;

    if (lever && spawner->mKind == EntityKind::eFlier && bot.IsAe() && bot.SavesMudokons() && world.mBarracks && nav.Input().mPath == 14 &&
        world.Switch(70) != 0 && world.Switch(lever->mSwitch) == 0 && (mInterceptFrames < 400 || mPhase75 > 0))
    {
        // The parts of this, in the order they run (what each is for: over each part):
        struct Part final
        {
            const char* mName;
            std::optional<TaskStep> (FlierBombTask::*mAsk)(Flying&);
        };
        static const Part kParts[] = {
            // The moving bomb of lever 70 that is going fastest, and how fast.
            {"FindTheFastestMovingBomb", &FlierBombTask::FindTheFastestMovingBomb},
            // The moving bombs as they were; the frames since the lever was pulled.
            {"NoteTheMovingBombsAndCountTheFrames", &FlierBombTask::NoteTheMovingBombsAndCountTheFrames},
            // The moving bombs the invisible switches on the way to lever 61 set going: set going on purpose with the flying Slig
            // out of its way until it is past.
            {"KeepOutOfTheWayOfTheMovingBombsOfTheInvisibleSwitches", &FlierBombTask::KeepOutOfTheWayOfTheMovingBombsOfTheInvisibleSwitches},
            // After the throw: where it is until the bomb is gone, or past.
            {"HoldAfterTheThrowUntilTheMovingBombIsGoneOrPast", &FlierBombTask::HoldAfterTheThrowUntilTheMovingBombIsGoneOrPast},
            // The moving bomb on the floor going right, or up the column: a grenade at it head on.
            {"ThrowAtTheMovingBombWhereItComesAlongTheFloor", &FlierBombTask::ThrowAtTheMovingBombWhereItComesAlongTheFloor},
            // Through the gap ahead of it at its top speed, to 742,357.
            {"FlyThroughTheGapAheadOfTheMovingBomb", &FlierBombTask::FlyThroughTheGapAheadOfTheMovingBomb},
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

