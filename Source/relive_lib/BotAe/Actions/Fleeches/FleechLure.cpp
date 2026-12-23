#include <cmath>
#include "../TaskBase.hpp"
#include "FleechLure.hpp"
#include "../Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"

namespace BotAe {

FleechLureTask::~FleechLureTask()
{
    if (mKept)
    {
        mKept->KeepTo({});
    }
}

void FleechLureTask::Keep(Bot& bot, const std::set<s32>& edges)
{
    bot.KeepTo(edges);
    mKept = edges.empty() ? nullptr : &bot;
}

// The cell a Fleech is on, or the nearest under it while it climbs or falls
static s32 FleechNode(const NavGraph& nav, const RockAt& f)
{
    const s32 at = nav.NodeAt(f.mX, f.mY, f.mHalf, 30);
    if (at >= 0)
    {
        return at;
    }
    s32 best = -1;
    s32 bestOff = 100000;
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        const s32 off = std::abs(n.mX - f.mX) * 3 + std::abs(n.mY - f.mY);
        if (n.mHalf == f.mHalf && std::abs(n.mX - f.mX) <= NavGraph::GridStep(f.mHalf) && off < bestOff)
        {
            bestOff = off;
            best = static_cast<s32>(i);
        }
    }
    return best;
}

// What an edge costs him as the switches stand (own: a switch taken to be on, the one the thing used sets)
static NavGraph::EdgeCost LureCost(const Bot& bot, s32 own)
{
    const NavGraph* nav = &bot.Nav();
    const World* world = &bot.GetWorld();
    return [nav, world, own](const NavEdge& e) -> s32
    {
        s32 condSwitch = 0;
        s32 condValue = 0;
        if (nav->Condition(e, &condSwitch, &condValue) && (condSwitch == own ? 1 : world->Switch(condSwitch)) != condValue)
        {
            return -1;
        }
        return std::max(1, e.mCost);
    };
}

TaskStep FleechLureTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const Entity* entity = world.Find(mEntity);
    if (!entity)
    {
        return TaskStep::Failed("no such entity");
    }
    if (mUse)
    {
        TaskStep step = mUse->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mUse.reset();
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            Keep(bot, {});
            return step;
        }
        mPhase = 6;
        std::set<s32> edges(mLure.mAway.begin(), mLure.mAway.end());
        if (mLure.mAway.empty())
        {
            Keep(bot, {});
            return TaskStep::Done();
        }
        Keep(bot, edges);
        mGo = GoToNode(nav.Edges()[mLure.mAway.back()].mTo);
    }
    const s32 cur = bot.AbeNode();
    // The Fleeches that are about, and how long the nearest needs to the cells in zone
    const auto nearest = [&](const std::vector<s32>& zone) -> s32
    {
        const std::vector<s32> times = Domain::FleechTimes(nav, world, zone);
        s32 least = 100000;
        for (const RockAt& f : world.mFleechesAwake)
        {
            // (one on its way up a hoist gets to the top of it first, whatever he does: measured, 40 frames from
            // the foot)
            s32 up = -1;
            s32 left = 0;
            for (const NavEdge& e : nav.Edges())
            {
                const NavNode& from = nav.Nodes()[e.mFrom];
                const NavNode& to = nav.Nodes()[e.mTo];
                if (f.mClimbing && e.mKind == EdgeKind::eHoistUp && from.mHalf == f.mHalf && std::abs(from.mX - f.mX) <= NavGraph::GridStep(f.mHalf) && f.mY <= from.mY + 5 && f.mY >= to.mY - 5 && (up < 0 || from.mY - to.mY < left))
                {
                    up = static_cast<s32>(&e - nav.Edges().data());
                    left = from.mY - to.mY;
                }
            }
            if (up >= 0)
            {
                const NavNode& to = nav.Nodes()[nav.Edges()[up].mTo];
                least = std::min(least, times[nav.Edges()[up].mTo] + 40 * std::max(0, std::min(left, f.mY - to.mY)) / std::max(1, left));
                continue;
            }
            const s32 at = FleechNode(nav, f);
            if (at >= 0)
            {
                least = std::min(least, times[at]);
            }
        }
        return least;
    };
    if (mPhase == 2 && mGo && cur >= 0 && nearest(Domain::FleechReach(nav, cur)) <= kFleechDrawn)
    {
        // They come: no further
        mGo.reset();
    }
    {
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            Keep(bot, {});
            return step;
        }
    }
    if (cur < 0)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mPhase == 0)
    {
        mTarget = -1;
        std::vector<s32> homes;
        for (const RockAt& f : world.mFleechesAwake)
        {
            const s32 at = FleechNode(nav, f);
            if (at >= 0 && f.mHalf == entity->mHalf)
            {
                homes.push_back(at);
            }
        }
        if (homes.empty())
        {
            for (const Entity& f : world.mEntities)
            {
                const s32 at = f.mKind == EntityKind::eFleech && !f.mGone && !world.mFleechKilled.count(f.mId) && f.mHalf == entity->mHalf ? nav.NodeAt(f.CentreX(), f.mY2, f.mHalf, 30) : -1;
                if (at >= 0)
                {
                    homes.push_back(at);
                }
            }
        }
        // From the side of it that the way back comes down on (the Mudanchee vault's path 2: used from the well's
        // side he walked there, turned and was 36 frames longer about it)
        mLure = Domain::FleechLure();
        s32 quickest = 0;
        for (s32 side = -1; side <= 1; side += 2)
        {
            const s32 node = Domain::UseNode(nav, *entity, nullptr, side);
            if (node < 0 || (side == 1 && node == mTarget))
            {
                continue;
            }
            // (the nearest to the thing first: the way they come is taken from that one)
            const std::vector<s32> times = Domain::FleechTimes(nav, world, Domain::FleechReach(nav, node));
            std::sort(homes.begin(), homes.end(), [&](s32 a, s32 b)
                      { return times[a] < times[b]; });
            const Domain::FleechLure lure = Domain::LureFleeches(nav, world, homes, node, LureCost(bot, -1), LureCost(bot, entity->mInputs[1] > 1 ? entity->mInputs[1] : -1), -1, cur);
            s32 frames = 0;
            for (s32 edge : lure.mBack)
            {
                frames += Domain::RunFrames(nav, nav.Edges()[edge]);
            }
            if (lure.mFound && (!mLure.mFound || frames < quickest))
            {
                mLure = lure;
                quickest = frames;
                mTarget = node;
                mSide = side;
            }
        }
        if (!mLure.mFound)
        {
            // (a lever just pulled to let them out has not set its switch yet)
            if (++mWaits <= 20)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            return TaskStep::Failed("no way to lead the Fleeches off");
        }
        mWaits = 0;
        const NavNode& bait = nav.Nodes()[mLure.mBait];
        const NavNode& commit = nav.Nodes()[mLure.mCommit];
        bot.Log("the Fleeches are led to " + std::to_string(bait.mX) + "," + std::to_string(bait.mY) + " and the way back is by " + std::to_string(commit.mX) + "," + std::to_string(commit.mY) + ": " + std::to_string(mLure.mLead) + " frames gained on them");
        mPhase = 1;
        mOutAt = 0;
        if (cur != mLure.mBait)
        {
            mGo = GoToNode(mLure.mBait);
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    if (mPhase == 1)
    {
        if (cur != mLure.mBait)
        {
            mGo = GoToNode(mLure.mBait);
            return TaskStep::Do(Prim::Wait(1));
        }
        mPhase = 2;
    }
    if (mPhase == 2)
    {
        if (nearest(Domain::FleechReach(nav, cur)) <= kFleechDrawn)
        {
            mPhase = 3;
            mLedAt = abe.mFrame;
            bot.Log("the Fleeches come: back the other way");
        }
        else if (mOutAt < mLure.mOut.size())
        {
            // Towards them a cell or two at a time, so as to stop when they come
            mOutAt = std::min(mOutAt + 2, mLure.mOut.size());
            Keep(bot, std::set<s32>(mLure.mOut.begin(), mLure.mOut.end()));
            mGo = GoToNode(nav.Edges()[mLure.mOut[mOutAt - 1]].mTo);
            return TaskStep::Do(Prim::Wait(1));
        }
        else if (++mWaits > 600)
        {
            Keep(bot, {});
            return TaskStep::Failed("the Fleeches did not come");
        }
        else
        {
            return TaskStep::Do(Prim::Wait(2));
        }
    }
    if (mPhase == 3)
    {
        Keep(bot, {});
        if (cur != mLure.mBait)
        {
            mGo = GoToNode(mLure.mBait);
            return TaskStep::Do(Prim::Wait(1));
        }
        mPhase = 4;
        if (cur != mLure.mCommit)
        {
            Keep(bot, std::set<s32>(mLure.mBack.begin(), mLure.mBack.end()));
            mGo = GoToNode(mLure.mCommit);
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    if (mPhase == 4)
    {
        if (cur != mLure.mCommit)
        {
            Keep(bot, std::set<s32>(mLure.mBack.begin(), mLure.mBack.end()));
            mGo = GoToNode(mLure.mCommit);
            return TaskStep::Do(Prim::Wait(1));
        }
        // What is left to do, and where they are: the rest of the way, the thing, and into the way out
        s32 need = kFleechUse;
        s32 way = 0;
        s32 out = 0;
        std::vector<s32> zone = Domain::FleechReach(nav, mTarget);
        bool rest = false;
        for (s32 edge : mLure.mBack)
        {
            const NavEdge& e = nav.Edges()[edge];
            rest = rest || e.mFrom == mLure.mCommit;
            if (rest)
            {
                way += Domain::RunFrames(nav, e);
                if (nav.Nodes()[e.mTo].mLine == nav.Nodes()[mTarget].mLine)
                {
                    const std::vector<s32> more = Domain::FleechReach(nav, e.mTo);
                    zone.insert(zone.end(), more.begin(), more.end());
                }
            }
        }
        for (s32 edge : mLure.mAway)
        {
            const NavEdge& e = nav.Edges()[edge];
            if (Domain::FleechFrames(nav, world, e) < 0)
            {
                // (in a well nothing gets at him)
                out += 8;
                break;
            }
            out += Domain::RunFrames(nav, e);
            const std::vector<s32> more = Domain::FleechReach(nav, e.mTo);
            zone.insert(zone.end(), more.begin(), more.end());
        }
        need += way + out;
        const s32 theirs = nearest(zone);
        if (theirs < need + kFleechMargin)
        {
            // Not yet: here until they are further off (on their way up a hoist they are), as long as they are
            // not near him here
            const s32 toHim = nearest(Domain::FleechReach(nav, cur));
            if (toHim > 45 && ++mWaits < 900)
            {
                if (mWaits == 1 || mWaits % 150 == 0)
                {
                    bot.Log("waiting for the Fleeches to be further off: they need " + std::to_string(theirs) + " frames to where he will be, he needs " + std::to_string(need) + " there (" + std::to_string(way) + " the way, " + std::to_string(out) + " out), " + std::to_string(toHim) + " to him here");
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            Keep(bot, {});
            return TaskStep::Failed("the Fleeches were not far enough behind");
        }
        bot.Log("the Fleeches need " + std::to_string(theirs) + " frames to where he will be, he needs " + std::to_string(need) + " there (" + std::to_string(way) + " the way, " + std::to_string(out) + " out)");
        mPhase = 5;
        Keep(bot, std::set<s32>(mLure.mBack.begin(), mLure.mBack.end()));
        mUse = std::make_unique<UseTask>(mEntity, mValue);
        mUse->FixSide(mSide);
        return TaskStep::Do(Prim::Wait(1));
    }
    Keep(bot, {});
    bot.Log("out of the Fleeches' reach " + std::to_string(abe.mFrame - mLedAt) + " frames after they came");
    return TaskStep::Done();
}

} // namespace BotAe
