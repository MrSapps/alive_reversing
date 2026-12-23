#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Sligs/TrapSlig.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../Actions/TaskHelpers.hpp"

#include "Helpers.hpp"
#include "../../../MapWrapper.hpp"

namespace BotAe {

// Leading onto a lift: wait until the followers stand on it.
std::optional<TaskStep> GoToTask::WaitForTheFollowersToStandOnTheLift(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    bool& led = going.mLed;

    if (led)
    {
        mLeadNoWay = 0;
    }
    if (led && nav.Edges()[path[0]].mKind == EdgeKind::eLift)
    {
        // A lift takes whoever stands on it: the ones that follow are waited for until they do
        bool off = false;
        // (AE, saving them, the Barracks: one that stops a cell off the end of the lift he waits in the middle of: he steps to the
        // far end, so that it comes on after him, and tells it again. Block 2's #5017, led to lift 122 at 4037,980, stood at
        // 4087 for 600 frames. "Make them all "Follow me" to the very middle of the lift (say it repeatedly once they're beside
        // you)".)
        // (and the Brewery: Zulag 10's #16005, led from 1587,1180 to lift 1925..2001 at 1962, stood at 1912 for 600 frames
        // and was left behind when the path was left.)
        s32 farX = 0;
        for (const LiftAt& lift : bot.GetWorld().mLifts)
        {
            if (abe.mX < lift.mX1 || abe.mX > lift.mX2 || std::abs(lift.mY - abe.mY) > 10)
            {
                continue;
            }
            for (const Entity& e : bot.GetWorld().mEntities)
            {
                const bool out = e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing && (e.mLiveX < lift.mX1 || e.mLiveX > lift.mX2 || std::abs(e.mLiveY - lift.mY) > 10) &&
                                 !ShutAwayFromHim(bot, nav, e, cur);
                off = off || out;
                const bool walksOnCounts = bot.GetWorld().mBarracks && bot.Abe().mLevel == static_cast<s32>(EReliveLevelIds::eBarracks) && bot.Abe().mPath == 10;
                const s32 end = out ? OffLiftFarEnd(e, lift, walksOnCounts) : 0;
                farX = end != 0 ? end : farX;
            }
        }
        // (AO, saving them, anywhere: its follower stops two cells from him. RuptureFarms' path 15, #5004 led to the lift of 9670..9744:
        // he stood at 9706, it at 9656, 180 frames, three times, "the Mudokon keeps wandering off".)
        if (off && farX != 0 && StepsToTheLiftsFarEnd(nav.Input().mIsAe, bot.SavesMudokons(), bot.GetWorld().mBarracks || bot.GetWorld().mBrewery) && mLeadWaits < 60 && mLeadWaits % 12 == 2)
        {
            mLeadWaits++;
            mSteps--;
            // (AO: with a Slig asleep on the screen, at a sneak and with no word, AoSleeperOnScreen: it follows him on at the
            // sneak. RuptureFarms' path 15, the lift of 9670..9744 by Slig#7004 asleep at 9781: walked to 9730 and told again,
            // it woke and shot him, and #5004 and #4002 were given up, "killed Abe 3 times".)
            const bool quiet = !nav.Input().mIsAe && AoSleeperOnScreen(nav, bot.GetWorld(), abe.mX, abe.mY);
            if (std::abs(abe.mX - farX) > 8)
            {
                bot.Log("the one he leads stops off the end of the lift: to its far end at " + std::to_string(farX) + (quiet ? " at a sneak, no word: a Slig asleep on the screen" : ", and follow me again"));
                return TaskStep::Do(Prim::MoveTo(farX, quiet ? Gait::eSneak : Gait::eWalk));
            }
            if (quiet)
            {
                return TaskStep::Do(Prim::Wait(10));
            }
            return TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
        }
        if (off && mLeadWaits < 60)
        {
            mLeadWaits++;
            mSteps--;
            return TaskStep::Do(Prim::Wait(10));
        }
        mLeadWaits = 0;
    }
    return std::nullopt;
}

} // namespace BotAe
