#include <cmath>
#include "../../TaskBase.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../ScrabWary.hpp"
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

namespace BotAe {

// The Scrab is far enough off: says so, notes when he set out and the place to be out of its sight again, and the
// edges of the way to keep.
std::optional<TaskStep> ScrabWaryTask::NoteThatTheScrabIsFarEnoughOff(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const AbeState& abe = bot.Abe();
    const std::vector<char>& hot = waiting.mHot;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;
    const s32& spare = waiting.mSpare;

    std::string note;
    Spare(bot, stint, hot, false, &note);
    bot.Log("the Scrab is far enough off: " + std::to_string(stint.mFrames) + " frames on its floor, " + std::to_string(spare) + " to spare" + note);
    mSaid = false;
    mWentAt = abe.mFrame;
    mRetreat = stint.mRetreat;
    waiting.mKeep = stint.mEdges;
    return std::nullopt;
}

// AO: down by the fall that lands further out instead of a hop that lands on the take-off of a running jump (which is
// then begun from a stand and falls short).
std::optional<TaskStep> ScrabWaryTask::PreferAFallToAHopThatLandsOnTheTakeOffOfARunningJump(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const std::vector<char>& hot = waiting.mHot;
    const Entity*& entity = waiting.mEntity;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;
    std::set<s32>& keep = waiting.mKeep;

    // (AO: down by a hop that lands on the take-off cell of a running jump: the jump is then begun from a stand, a cell from the edge, and
    // falls short into the gap. By the fall that lands further out instead, which leaves the run-up. Measured, the Scrabanian Temple's
    // path 8: hop 1564,694 -> 1464,795 then the jump over 1373..1453: dead at 1382,912; down to 1514 and run, across.)
    if (!bot.IsAe() && !entity && stint.mFirst == 0)
    {
        const s32 k = FallInsteadOfHop(nav, stint.mPath, hot);
        std::vector<s32> on;
        if (k >= 0 && nav.FindPath(nav.Edges()[k].mTo, stint.mTarget, bot.EdgeCostFn(true), on))
        {
            bot.Log("down by the fall to " + std::to_string(nav.Nodes()[nav.Edges()[k].mTo].mX) + " rather than the hop: the run-up for the jump after it");
            keep.erase(stint.mPath[0]);
            keep.insert(k);
            keep.insert(on.begin(), on.end());
        }
    }
    return std::nullopt;
}

// Keeps to the edges of the way; off the run-up of a hop the jump is made at once.
std::optional<TaskStep> ScrabWaryTask::KeepToTheWayAndJumpAtOnceOffTheRunUp(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const s32& cur = waiting.mCur;
    const Entity*& entity = waiting.mEntity;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;
    std::set<s32>& keep = waiting.mKeep;

    bot.KeepTo(keep);
    mKept = &bot;
    // (off the run-up: the jump at once. The walk to the stint's end below knows only the edges kept, and those begin at the take-off cell)
    if (stint.mRunUp >= 0 && stint.mFirst == 0 && !entity && cur == stint.mRunUp)
    {
        return SetOffAlongTheWay(waiting);
    }
    return std::nullopt;
}

} // namespace BotAe
