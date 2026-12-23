#include <cmath>
#include "../../../TaskBase.hpp"
#include "../../../../Moves/GoTo.hpp"
#include "../../Recruit.hpp"
#include "../../Rescue.hpp"
#include "../../../Use/Use.hpp"
#include "../../../../BeatWay.hpp"
#include "../../../../ZWindow.hpp"
#include "../../../../Bot.hpp"
#include "../../../../Domain.hpp"
#include "../../../../ThrowArc.hpp"
#include "../../../../FartFlight.hpp"
#include "../../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../TaskHelpers.hpp"

namespace BotAe {

// It stands at the lift it rides (or on another cell of it): any other blind one by the lift comes along too; Abe
// goes to the lift and takes it up.
std::optional<bool> RescueTask::TakeItAlongOnTheLift(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32& mudNode = leadingBlind.mMudNode;
    const bool& aeSaves = leadingBlind.mAeSaves;

    // (AE, saving them: or on another cell of that lift, where it stopped at the wait)
    const bool onLift = aeSaves && mBlindRide >= 0 && nav.Nodes()[mudNode].mLiftStop >= 0 && nav.Nodes()[mudNode].mLiftStop == nav.Nodes()[mBlindStop].mLiftStop && nav.Nodes()[mudNode].mY == nav.Nodes()[mBlindStop].mY;
    if ((mBlindStop == mudNode || onLift) && mBlindRide >= 0)
    {
        // (AE, saving them, the Brewery: any other blind one by the lift on its floor, on the lift too, or it isn't
        // ridden (led with it by the escort, or one at a time after it, z7Llift: "Lead 1 blind Mudokons" rode it again): one left behind on the floor below follows the next "follow me" off the edge and down the
        // shaft. Zulag 7's last lift, 1625..1701,1500: #3003 came 100 behind #1000, heard the wait at 1562, and was
        // left there; told on from 1737,1420, it fell to the Slogs of 1760, a death every way back, z7L34)
        if (aeSaves && nav.Nodes()[mBlindStop].mLiftStop >= 0)
        {
            const NavFeature& stop = nav.Input().mFeatures[nav.Nodes()[mBlindStop].mLiftStop];
            const s32 y = nav.Nodes()[mBlindStop].mY;
            const Entity* behind = nullptr;
            for (const Entity& e : world.mEntities)
            {
                // (one listening to him, as led with it (brain 4): not one left at its work to be fetched after, as
                // Zulag 7's #3003 at 912,380 while #1000 rides the lift of 950..1025, z7lift2)
                if (e.mKind == EntityKind::eMudokon && e.mBlind && !e.mGone && e.mLive && e.mId != mud.mId && e.mHalf == mud.mHalf && e.mState / 100 == 4 && std::abs(e.mLiveY - y) <= 10 &&
                    std::abs(e.mLiveX - (stop.mX1 + stop.mX2) / 2) <= 250 && (e.mLiveX < stop.mX1 || e.mLiveX > stop.mX2))
                {
                    behind = &e;
                }
            }
            if (behind && mBlindLiftWaits < 12)
            {
                mBlindLiftWaits++;
                // (Zulag 7: these waits aren't tries, the 8 of them were used up by the 12 waits)
                if (ZulagSevenGroupRide(bot))
                {
                    mBlindTries--;
                }
                step = TaskStep::Do(Prim::Wait(10));
                return false;
            }
            if (behind)
            {
                step = TaskStep::Failed("blind Mudokon#" + std::to_string(behind->mId) + " is at " + std::to_string(behind->mLiveX) + ", not on the lift at " + std::to_string(stop.mX1) + ".." +
                                        std::to_string(stop.mX2) + " with the other: not ridden without it");
                return false;
            }
        }
        mBlindLiftWaits = 0;
        bot.Log("taking the blind Mudokon along on the lift");
        mBlindPhase = eBlindOnTheLiftWithIt;
        mGo = GoToNode(mBlindRide);
        return LeadBlind(bot, mud, portal, lastFailed, step);
    }
    return std::nullopt;
}

} // namespace BotAe
