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

#include "Stepping.hpp"

namespace BotAe {

// The graph of the floors.
std::optional<TaskStep> RescueTask::NoteTheGraphItStepsOffOn(Rescuing& r, Stepping& stepping)
{
    Bot& bot = r.mBot;

    stepping.mG = &bot.Nav();
    return std::nullopt;
}

// It has stepped off: he goes down after it, by his own way, and again by another when the first one doesn't bring
// him there.
std::optional<TaskStep> RescueTask::GoDownAfterItAgainWhenItHasStoodThere(Rescuing& r, Stepping& stepping)
{
    Bot& bot = r.mBot;
    const std::string& lastFailed = r.mLastFailed;

    if (mDropAfter)
    {
        TaskStep go;
        if (!RunGo(mDropGo, bot, lastFailed, go))
        {
            return go;
        }
        mDropAfter = false;
        mDropGo.reset();
        if (go.mKind == TaskStep::Kind::eFailed)
        {
            bot.Log("(down after Mudokon#" + std::to_string(mMud) + ": " + go.mWhy + ")");
            // (a way down of his given up as it was gone into, the fall banned: down another way of his own, up to 3 times (each
            // bans one). The
            // lead's way after is the follower's, and has none for him from up there: the Rupture Farms' path 16, the fall
            // of 3637,795 by the meat saw, and #9008 left at the bottom.)
            if (mDropAgain < 3 && mDropLand >= 0 && bot.AbeNode() != mDropLand)
            {
                mDropAgain++;
                mDropGo = GoToNode(mDropLand);
                mDropAfter = true;
                bot.Log("down after Mudokon#" + std::to_string(mMud) + " another way");
                return Next(bot, "");
            }
        }
    }
    return std::nullopt;
}

// Another Mudokon left on the floor it stepped off, that has no near way back up for him from below.
std::optional<TaskStep> RescueTask::FindAnotherLeftOnTheFloorItSteppedOff(Rescuing& r, Stepping& stepping)
{
    Bot& bot = r.mBot;
    const World& world = *r.mWorld;
    const Entity*& mud = r.mMud;
    const NavGraph& g = *stepping.mG;

    // (another left on the floor it stepped off, with no near way back up for him from below: that one sent off the same end
    // first, and both are had from below on one visit. In AO only one Mudokon listens to him at a time, so each is fetched in
    // turn; the first one, stood where it landed, gives up listening and is had again from below. The Stock Yards' path 2:
    // #9006 and #10007 on the ledge of 315, its one way back up past the Slig woken on the 800 floor each time: two trips,
    // deaths and a rescue lost at d251.)
    const Entity* portalAt = world.Find(mPortal);
    stepping.mLeft = mDropEdge >= 0 && mud->mLiveY >= g.Nodes()[g.Edges()[mDropEdge].mFrom].mY + 40 && mLeftSwaps < 2 && portalAt ?
                             AoLeftOnFloor(world, g, *mud, g.Edges()[mDropEdge].mFrom, Domain::UseNode(g, *portalAt, nullptr), bot.EdgeCostFn()) : nullptr;
    return std::nullopt;
}

// That one is sent off the same end first, and both are had from below on one visit.
std::optional<TaskStep> RescueTask::SendThatOneOffTheSameEndFirst(Rescuing& r, Stepping& stepping)
{
    Bot& bot = r.mBot;
    const NavGraph& g = *stepping.mG;
    const Entity*& left = stepping.mLeft;

    if (left)
    {
        mLeftSwaps++;
        bot.Log("Mudokon#" + std::to_string(mMud) + " went off the end of its floor at " + std::to_string(g.Nodes()[g.Edges()[mDropEdge].mFrom].mX) + " with Mudokon#" +
                std::to_string(left->mId) + " still up here at " + std::to_string(left->mLiveX) + "," + std::to_string(left->mLiveY) + ", and no near way back up: that one too before going down");
        SwapMud(left->mId);
        mDropEdge = -1;
        mDropGoes = 0;
        mDropCalls = 0;
        mPhase = RescuePhase::eLeadItToThePortal;
        mGo.reset();
        mRecruit.reset();
        mWaits = 0;
        mRecruits = 0;
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

} // namespace BotAe
