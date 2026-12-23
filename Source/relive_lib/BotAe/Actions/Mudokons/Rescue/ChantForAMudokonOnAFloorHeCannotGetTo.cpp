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

namespace BotAe {

// On a floor he cannot get to, on the portal's screen: chanted for from the cell given, and it makes for the portal
// by itself.
std::optional<TaskStep> RescueTask::ChantForAMudokonOnAFloorHeCannotGetTo(Rescuing& r)
{
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;
    const World& world = *r.mWorld;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;
    const AbeState& abe = *r.mAbe;

    // On a floor he can't get to, on the portal's screen: chanted for from the cell given, and it makes for the portal
    // by itself (one at a wheel too: Brain_3_TurnWheel). The Mines' path 7.
    if (mChantFrom >= 0)
    {
        TaskStep go;
        if (!RunGo(mGo, bot, lastFailed, go))
        {
            return go;
        }
        // (AO, saving them: back on its screen from bringing its doves back, chanted for from there when the way on to the cell
        // it is chanted for from goes within their reach again. RuptureFarms' path 15, Secret A: back at 1439,1174, down to 1489,1278
        // by the fall onto the trap door of 1514, 65 off the portal of 1579; the doves flew off each time and 20 chants opened nothing.)
        if (mChantBack && !bot.IsAe() && abe.Settled() && abe.mOnGround && bot.AbeNode() >= 0 &&
            bot.Nav().CameraOf(abe.mX, abe.mY - 5) == bot.Nav().CameraOf(portal->CentreX(), portal->mY2 - 5))
        {
            mChantBack = false;
            if (bot.AbeNode() != mChantFrom && ChantFromWhereBack(bot.Nav(), bot.EdgeCostFn(), bot.AbeNode(), mChantFrom, portal->mX1, portal->mY2, portal->mHalf))
            {
                bot.Log("the way back to where Mudokon#" + std::to_string(mMud) + " is chanted for from goes within reach of its portal's doves: chanted for from here, " + std::to_string(abe.mX) + "," + std::to_string(abe.mY));
                mChantFrom = bot.AbeNode();
            }
        }
        if (bot.AbeNode() != mChantFrom && abe.Settled())
        {
            if (++mChantGoes > 4)
            {
                return TaskStep::Failed("can't get to where the Mudokon is chanted for from");
            }
            mGo = GoToNode(mChantFrom);
            return Next(bot, "");
        }
        if (abe.mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        if (!abe.Settled())
        {
            // (AE, saving them: a Slig left taken over by a Slig lock given up on keeps him in his trance: burst, as the Slig
            // lock does once done. The Slig Barracks: Slig#2007 left at 287,99 by "no way to the lock", and Abe waited at
            // 337,99 to chant for Mudokon#1003 for 20,000 frames each go, the full run's end, s22/mk40.)
            if (bot.IsAe() && bot.SavesMudokons() && ++mTranceWaits > 60)
            {
                for (const SligAt& slig : world.mSligs)
                {
                    if (slig.mPossessed)
                    {
                        if (mTranceWaits == 61)
                        {
                            bot.Log("a Slig of his at " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + " keeps him from chanting: burst");
                        }
                        return TaskStep::Do(Prim::Wait(20, Btn::eChant));
                    }
                }
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        // (AO, saving them: its doves gone, off its screen and back first. RuptureFarms' path 15, Secret Area C: the grenade
        // that burst the claw over the ledge of 1174 scared them off, and 80 chants from 6684 opened nothing.)
        if (!bot.IsAe() && bot.SavesMudokons() && mChantOffs < 2 && ChantPortalGone(world, bot.Nav(), *portal, abe))
        {
            mChantOffs++;
            mChants = 0;
            mChantBack = true;
            bot.Log("the bird portal for Mudokon#" + std::to_string(mMud) + " has lost its doves: off its screen and back to bring them back");
            const NavGraph* g = &bot.Nav();
            const s32 cam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
            if (!StartHangTrip(bot, cam, false))
            {
                mGo = std::make_unique<GoToTask>("off the portal's screen", [g, cam](s32 n)
                                                 { return g->CameraOf(g->Nodes()[n].mX, g->Nodes()[n].mY - 5) != cam; });
            }
            return Next(bot, "");
        }
        if (++mChants > 20)
        {
            return TaskStep::Failed("chanting didn't send the Mudokon through");
        }
        if (mChants == 1)
        {
            bot.Log("chanting for Mudokon#" + std::to_string(mMud) + " at " + std::to_string(mud->mLiveX) + "," + std::to_string(mud->mLiveY) + " from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": it is on a floor he can't get to");
        }
        return TaskStep::Do(Prim::Wait(40, Btn::eChant));
    }
    return std::nullopt;
}

} // namespace BotAe
