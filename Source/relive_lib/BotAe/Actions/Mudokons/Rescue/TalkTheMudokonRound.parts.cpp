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

// Not with Abe (yet, or any more): where the Mudokon stands, to talk it round.
std::optional<TaskStep> RescueTask::FindWhereItStands(Rescuing& r, Talking& talking)
{
    const Entity*& mud = r.mMud;

    // Not with Abe (yet, or any more): talk it round
    // (AE, saving them, the Barracks: one on a ledge he has no way onto, off his screen: onto its screen first, where it
    // is told from (below). Block 1's lone #4018 on the ledge of 1237..1262,340, the portal two screens left.)
    // (AO, saving them: the same, for one on a floor he has no way onto at all, brought along it by his x (Domain's askFrom):
    // onto its screen, from where it was last seen or its TLV (AoNoWayOnto). The Paramonian Temple's path 2, Secret A.)
    talking.mUnderX = 0;
    s32& underX = talking.mUnderX;
    talking.mUnderY = 0;
    s32& underY = talking.mUnderY;
    Domain::MudAt(*mud, underX, underY);
    return std::nullopt;
}

// AO: one on a floor he has only a far way onto, told from a cell of its screen off its floor (AoFarTellCells).
std::optional<TaskStep> RescueTask::FindTheCellsToTellItFromInAo(Rescuing& r, Talking& talking)
{
    Bot& bot = r.mBot;
    const World& world = *r.mWorld;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;
    s32& underX = talking.mUnderX;
    s32& underY = talking.mUnderY;

    // (AO: and one on a floor he has only a far way onto, told from a cell of its screen off its floor (AoFarTellCells), as
    // Domain's askFrom has it. The Stock Yards' path 2: #9006 sent off the ledge of 315 ahead of #10007, at 4636,675, told
    // from the 796 floor under it.)
    std::set<s32>& farTell = talking.mFarTell;
    if (!mRecruit && !mUnderGo && !bot.IsAe() && bot.SavesMudokons() && !mud->mBlind && bot.AbeNode() >= 0 && mUnderGoes <= 3 && !AoNoWayOnto(bot, *mud))
    {
        const s32 mudAt = bot.Nav().NodeAt(underX, underY, mud->mHalf, 30);
        if (mudAt >= 0 && Domain::AoFarOnto(bot.Nav(), bot.AbeNode(), mudAt))
        {
            farTell = AoFarTellCells(bot.Nav(), mudAt, mud->mHalf, portal->CentreX(), &world);
            std::vector<s32> toTell;
            bool reach = false;
            for (const s32 c : farTell)
            {
                reach = reach || c == bot.AbeNode() || bot.Nav().FindPath(bot.AbeNode(), c, bot.EdgeCostFn(), toTell);
            }
            farTell = reach ? farTell : std::set<s32>();
            NoteFarTell(farTell);
        }
    }
    return std::nullopt;
}

// Says it, and what comes of it.
std::optional<TaskStep> RescueTask::TellItAndSeeWhatItDoes(Rescuing& r, Talking& talking)
{
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;

    const TaskStep step = mRecruit->Next(bot, lastFailed);
    if (step.mKind != TaskStep::Kind::eDone)
    {
        return step;
    }
    return std::nullopt;
}

} // namespace BotAe
