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

#include "Talking.hpp"

namespace BotAe {

// AE, the Barracks, and AO: one on a ledge or floor he has no way onto, off his screen: onto its screen first, where
// it is told from.
std::optional<TaskStep> RescueTask::GoOntoItsScreenFirst(Rescuing& r, Talking& talking)
{
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;
    const World& world = *r.mWorld;
    const Entity*& mud = r.mMud;
    const AbeState& abe = *r.mAbe;
    s32& underX = talking.mUnderX;
    s32& underY = talking.mUnderY;
    std::set<s32>& farTell = talking.mFarTell;

    if (!mRecruit && bot.SavesMudokons() && (bot.IsAe() ? world.mBarracks || world.mBrewery : AoNoWayOnto(bot, *mud) || !farTell.empty() || mUnderFar) && (mud->mLive || !bot.IsAe()) && bot.AbeNode() >= 0 && mUnderGoes <= 3)
    {
        const NavGraph* g = &bot.Nav();
        const s32 mudNode = Domain::UseNode(*g, *mud, nullptr);
        const s32 mudCam = g->CameraOf(underX, underY - 5);
        std::vector<s32> way;
        if (!farTell.empty() && !mUnderGo && farTell.count(bot.AbeNode()) == 0)
        {
            mUnderGoes++;
            mUnderFar = true;
            bot.Log("Mudokon#" + std::to_string(mMud) + " is on a floor he has only a far way onto: to a cell of its screen under it to tell it from there");
            mUnderGo = std::make_unique<GoToTask>("onto the screen of the Mudokon's floor, off it", [farTell](s32 n)
                                                  { return farTell.count(n) != 0; });
        }
        if (mUnderGo || (mudNode >= 0 && g->CameraOf(abe.mX, abe.mY - 5) != mudCam && !g->FindPath(bot.AbeNode(), mudNode, bot.EdgeCostFn(), way)))
        {
            // (AO: the way there leads over a Scrab's floor: a timed stint to a cell of the Mudokon's screen out of any Scrab's reach, a ledge
            // above its floor, and told from there. The way back of the Scrabanian Temple's path 8, to the right ledge.)
            if (!mUnderGo && !mWary && !bot.IsAe())
            {
                const NavGraph& ng = bot.Nav();
                const s32 safe = SafeLedge(bot, mud->mHalf, mudCam, underX, mud->mLiveY);
                if (safe >= 0)
                {
                    bot.Log("Mudokon#" + std::to_string(mMud) + " is on another screen, over a Scrab's floor: onto a ledge of its screen at " + std::to_string(ng.Nodes()[static_cast<std::size_t>(safe)].mX) + "," +
                            std::to_string(ng.Nodes()[static_cast<std::size_t>(safe)].mY) + " to tell it from there");
                    mUnderGoes++;
                    mWary = std::make_unique<ScrabWaryTask>("to tell from, over a Scrab's floor", safe, 0, 0);
                }
            }
            if (mWary)
            {
                const TaskStep wstep = mWary->Next(bot, lastFailed);
                if (wstep.mKind == TaskStep::Kind::ePrim)
                {
                    return wstep;
                }
                mWary.reset();
                if (wstep.mKind == TaskStep::Kind::eFailed)
                {
                    return wstep;
                }
                return Next(bot, "");
            }
            if (!mUnderGo)
            {
                mUnderGoes++;
                const bool half = mud->mHalf;
                const s32 mudX = underX;
                bot.Log("Mudokon#" + std::to_string(mMud) + " is on a ledge with no way up onto it, on another screen: onto its screen to tell it from there");
                // (AO: not under a low ceiling, where he can't speak: Domain's askFrom)
                const bool ao = !bot.IsAe();
                // (AO, saving them: with no meat in hand and a pack up and about on the Mudokon's floor, from the cell under the meat sack that hangs
                // over them, where it is told and the sack knocked down after: PackSackStep)
                s32 knockUnder = -1;
                if (ao && world.mRocks <= 0)
                {
                    Domain::KnockSack(*g, world, &knockUnder, bot.AbeNode(), nullptr, true);
                    bot.Log("(a meat sack over the pack for him to knock down: " + (knockUnder >= 0 ? "from " + std::to_string(g->Nodes()[static_cast<std::size_t>(knockUnder)].mX) : std::string("none")) + ")");
                }
                mUnderGo = std::make_unique<GoToTask>("onto the screen of the Mudokon's ledge", [g, mudCam, half, mudX, ao, knockUnder](s32 n)
                                                      {
                                                          const NavNode& node = g->Nodes()[n];
                                                          if (knockUnder >= 0)
                                                          {
                                                              return n == knockUnder;
                                                          }
                                                          return node.mHalf == half && g->CameraOf(node.mX, node.mY - 5) == mudCam && std::abs(node.mX - mudX) <= 150 && !(ao && (node.mLow || node.mHazard));
                                                      });
            }
            // (AO, saving them: not out onto the pack's floor while it is at a meal, the one he fed or the arrival's: the sack's cell is by where they
            // eat. He waits for them to be done, by what he sees of them (brain 5), and goes then. The Paramonian Temple's path 2, on from the
            // rescue of #15000 with them at the meat of the sack: walked out to the cell under it, dead at 8543.)
            {
                bool meal = false;
                s32 under = -1;
                if (Domain::KnockSack(*g, world, &under, bot.AbeNode(), &meal, true) && SackMealWaits(bot.IsAe(), world.mRocks, mSackPhase, mSackWaited, meal))
                {
                    mSackWaited++;
                    return TaskStep::Do(Prim::Wait(1));
                }
            }
            TaskStep underStep;
            if (!RunGo(mUnderGo, bot, lastFailed, underStep))
            {
                return underStep;
            }
            mUnderGo.reset();
            if (underStep.mKind == TaskStep::Kind::eFailed)
            {
                return underStep;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
