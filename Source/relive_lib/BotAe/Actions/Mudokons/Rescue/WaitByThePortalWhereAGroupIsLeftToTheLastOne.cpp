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

#include "Chanting.hpp"

namespace BotAe {

// AO, saving them, a Shrykull portal's group: one led to its floor only is told to wait there, not chanted for: the
// chant for the last one takes it in too.
std::optional<TaskStep> RescueTask::WaitByThePortalWhereAGroupIsLeftToTheLastOne(Rescuing& r, Chanting& chanting)
{
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;
    const World& world = *r.mWorld;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;

    {
        // (AO, saving them, a Shrykull portal's group (Domain's ShrykullGroups): one led to the portal's floor only is told to
        // wait there, not chanted for: the chant for the last one takes it in too (Mudokon::FindBirdPortal))
        if (mDownOnly && !mud->mBlind && !bot.IsAe())
        {
            if (mWaitSaid > 0 && ++mWaitSince < 30)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (!mud->mFollowing)
            {
                bot.Log("Mudokon#" + std::to_string(mMud) + " waits by its portal at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY));
                return TaskStep::Done();
            }
            if (++mWaitSaid > 3)
            {
                return TaskStep::Failed("the Mudokon would not wait by its portal");
            }
            mWaitSince = 0;
            bot.Log("wait, said to Mudokon#" + std::to_string(mMud) + " by its portal at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY));
            return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
        }
        // (AE, saving them: an open trap door on the portal's floor right by it, that a lever on its screen shuts, is
        // shut first: the Mudokon going round to the portal's side to go in falls through it. Bonewerkz' path 3, the
        // Shrykull portal of 1980..1993,380 and trap door #10005 of 2006..2030 (sw231, lever #10003): #12015 went for
        // the portal at the chant and fell through, to the floor of 429. "Lever 231 shuts the trap door".)
        if (mShut)
        {
            const TaskStep shut = mShut->Next(bot, lastFailed);
            if (shut.mKind == TaskStep::Kind::ePrim)
            {
                return shut;
            }
            bot.Log(std::string("(the trap door by the portal: ") + (shut.mKind == TaskStep::Kind::eDone ? "shut)" : "not shut: " + shut.mWhy + ")"));
            mShut.reset();
        }
        // (only with its doves there: with them flown off he goes off the screen and back first, and the way back may be
        // under the trap door, as by the well of 2032,429 there)
        bool dovesThere = false;
        for (const RockAt& doves : world.mPortalsIdle)
        {
            dovesThere = dovesThere || (std::abs(doves.mX - portal->CentreX()) <= 40 && std::abs(doves.mY - portal->mY2) <= 30);
        }
        if (bot.IsAe() && bot.SavesMudokons() && !mShutTried && dovesThere)
        {
            mShutTried = true;
            const NavGraph& g = bot.Nav();
            const s32 cam = g.CameraOf(portal->CentreX(), portal->mY2 - 5);
            for (const NavFeature& f : g.Input().mFeatures)
            {
                const bool open = f.mStartClosed ? world.Switch(f.mSwitch) != 0 : world.Switch(f.mSwitch) == 0;
                if (f.mKind != FeatureKind::eTrapDoor || f.mSwitch <= 1 || !open || f.mHalf != portal->mHalf || std::abs(f.mY1 - portal->mY2) > 10 || f.mX2 < portal->mX1 - 50 || f.mX1 > portal->mX2 + 50 ||
                    Domain::ZoneCycled(g, f.mSwitch, (f.mX1 + f.mX2) / 2, f.mY1))
                {
                    continue;
                }
                for (const Entity& lever : world.mEntities)
                {
                    if (lever.mKind == EntityKind::eLever && lever.mSwitch == f.mSwitch && g.CameraOf(lever.CentreX(), lever.mY2 - 5) == cam && !mShut)
                    {
                        bot.Log("the trap door of " + std::to_string(f.mX1) + ".." + std::to_string(f.mX2) + " by the portal is open: shut with Lever#" + std::to_string(lever.mId) + " before the chant");
                        mShut = std::make_unique<UseTask>(lever.mId, f.mStartClosed ? 0 : 1);
                    }
                }
            }
            if (mShut)
            {
                return Next(bot, "");
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
