#include <cmath>
#include "../TaskBase.hpp"
#include "FleechLead.hpp"
#include "../Scrabs/ScrabHunt.hpp"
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

FleechLeadTask::~FleechLeadTask()
{
    if (mKept)
    {
        mKept->KeepTo({});
    }
}

void FleechLeadTask::Keep(Bot& bot, const std::set<s32>& edges)
{
    bot.KeepTo(edges);
    mKept = edges.empty() ? nullptr : &bot;
}

TaskStep FleechLeadTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const Entity* lever = world.Find(mLever);
    if (!lever)
    {
        return TaskStep::Failed("no such entity");
    }
    if (mHunt)
    {
        TaskStep step = mHunt->Next(bot, lastFailed);
        if (!LeadsAgain(step.mKind == TaskStep::Kind::eFailed, mHunt->Fled(), mReleads))
        {
            return step;
        }
        mHunt.reset();
        mReleads++;
        bot.Log("the Fleeches left the Scrab's floor before it got to them: led to where they drop again");
        Keep(bot, {});
        mAt = mLead.mWay.size();
        mPhase = 3;
        mWaits = 0;
        mClear = 0;
        mGo = GoToNode(mLead.mDrop);
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mPhase == 0 && !mUse)
    {
        mLead = Domain::LeadFleeches(nav, world, Domain::UseNode(nav, *lever, nullptr), lever->mSwitch);
        if (!mLead.mFound)
        {
            return TaskStep::Failed("no way to lead the Fleeches to a Scrab");
        }
        const NavNode& drop = nav.Nodes()[mLead.mDrop];
        const NavNode& land = nav.Nodes()[mLead.mLand];
        const NavNode& spot = nav.Nodes()[mLead.mSpot];
        bot.Log(std::to_string(mLead.mGroup.size()) + " Fleeches to be led to " + std::to_string(drop.mX) + "," + std::to_string(drop.mY) + ", where they drop to Scrab #" + std::to_string(mLead.mScrab) + " at " + std::to_string(land.mX) + "," + std::to_string(land.mY) + "; it is taken over from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY));
        mUse = std::make_unique<UseTask>(mLever, 1);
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
            return step;
        }
        mPhase = 1;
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
    const s32 cur = bot.AbeNode();
    if (cur < 0)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    const s32 scale = abe.mHalfScale ? 2 : 1;
    if (mPhase == 1)
    {
        // The next hoist they have to come up
        std::size_t h = mAt;
        while (h < mLead.mWay.size() && nav.Edges()[mLead.mWay[h]].mKind != EdgeKind::eHoistUp)
        {
            h++;
        }
        if (h >= mLead.mWay.size())
        {
            mPhase = 3;
            mWaits = 0;
        }
        else
        {
            const s32 theirs = mLead.mWay[h];
            const s32 top = nav.Edges()[theirs].mTo;
            if (cur == top)
            {
                Keep(bot, {});
                mAt = h + 1;
                mPhase = 2;
                mWaits = 0;
                bot.Log("on the top of the hoist they come up: here until the first of them starts up it");
            }
            else
            {
                // By another way than theirs if there is one that is not much longer: at the foot of it with them
                // a few cells behind, and hanging from its top, he is within their reach
                Keep(bot, {});
                const NavGraph::EdgeCost all = bot.EdgeCostFn(true);
                const auto frames = [&](bool other) -> s32
                {
                    std::vector<s32> way;
                    s32 total = 0;
                    return nav.FindPath(cur, top, [&](const NavEdge& e) -> s32
                                        { return all(e) < 0 || (other && static_cast<s32>(&e - nav.Edges().data()) == theirs) ? -1 : Domain::RunFrames(nav, e); }, way, &total) ? total : -1;
                };
                const s32 direct = frames(false);
                const s32 round = frames(true);
                if (round >= 0 && (direct < 0 || round <= direct + 120))
                {
                    std::set<s32> edges;
                    for (s32 i = 0; i < static_cast<s32>(nav.Edges().size()); i++)
                    {
                        if (i != theirs)
                        {
                            edges.insert(i);
                        }
                    }
                    Keep(bot, edges);
                }
                mGo = GoToNode(top);
                return TaskStep::Do(Prim::Wait(1));
            }
        }
    }
    if (mPhase == 2)
    {
        const NavEdge& up = nav.Edges()[mLead.mWay[mAt - 1]];
        const NavNode& foot = nav.Nodes()[up.mFrom];
        const NavNode& top = nav.Nodes()[up.mTo];
        bool coming = false;
        for (const RockAt& f : world.mFleechesAwake)
        {
            if (f.mHalf != top.mHalf)
            {
                continue;
            }
            const s32 dx = std::abs(f.mX - top.mX) * scale;
            const bool here = std::abs(f.mY - top.mY) * scale <= 12 && dx <= 150;
            const bool climbing = dx <= 30 && f.mY > top.mY && (f.mClimbing || f.mY < foot.mY - 8 / scale);
            coming = coming || here || climbing;
        }
        if (!coming && ++mWaits <= 450)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        bot.Log(coming ? "the first of them is on its way up: on" : "none of them came up: on all the same");
        mPhase = 1;
        mWaits = 0;
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mPhase == 3)
    {
        // A few cells ahead of the nearest of them on his floor (or on its way up to it): they are within reach of
        // him at three cells
        s32 dist = 100000;
        for (const RockAt& f : world.mFleechesAwake)
        {
            if (f.mHalf == abe.mHalfScale && (std::abs(f.mY - abe.mY) * scale <= 25 || f.mClimbing))
            {
                dist = std::min(dist, std::abs(f.mX - abe.mX) * scale);
            }
        }
        if (cur == mLead.mDrop)
        {
            s32 downNow = 0;
            const NavNode& landNow = nav.Nodes()[mLead.mLand];
            for (const RockAt& f : world.mFleechesAwake)
            {
                downNow += f.mHalf == abe.mHalfScale && std::abs(f.mY - landNow.mY) * scale <= 15 && std::abs(f.mX - landNow.mX) * scale <= 250 ? 1 : 0;
            }
            if (dist > 150 && !(mReleads > 0 && dist >= 100000 && downNow > 0) && ++mWaits <= 600)
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log("where they drop, the nearest of them " + std::to_string(dist) + " behind: over");
            Keep(bot, {mLead.mOver});
            mGo = GoToNode(nav.Edges()[mLead.mOver].mTo);
            mPhase = 5;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (dist <= 190 || mAt >= mLead.mWay.size())
        {
            mAt = std::min(mAt + (dist < 130 ? 6 : 3), mLead.mWay.size());
            Keep(bot, std::set<s32>(mLead.mWay.begin(), mLead.mWay.end()));
            mGo = GoToNode(nav.Edges()[mLead.mWay[mAt - 1]].mTo);
            mWaits = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (++mWaits > 900)
        {
            Keep(bot, {});
            return TaskStep::Failed("the Fleeches did not follow");
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mPhase == 5)
    {
        Keep(bot, {});
        if (cur != mLead.mSpot)
        {
            mGo = GoToNode(mLead.mSpot);
            return TaskStep::Do(Prim::Wait(1));
        }
        mPhase = 6;
        mWaits = 0;
        mClear = 0;
    }
    // Until none of them is left up here and they are down by the Scrab
    const NavNode& land = nav.Nodes()[mLead.mLand];
    bool up = false;
    s32 down = 0;
    s32 about = 0;
    for (const RockAt& f : world.mFleechesAwake)
    {
        if (f.mHalf != abe.mHalfScale)
        {
            continue;
        }
        about++;
        up = up || f.mClimbing || (std::abs(f.mY - abe.mY) * scale <= 25 && std::abs(f.mX - abe.mX) * scale <= 450);
        down += std::abs(f.mY - land.mY) * scale <= 15 && std::abs(f.mX - land.mX) * scale <= 250 ? 1 : 0;
    }
    mClear = up ? 0 : mClear + 1;
    if (down > 0 && mClear >= 30)
    {
        bot.Log(std::to_string(down) + " of them down by the Scrab and none up here: the Scrab");
        mHunt = std::make_unique<ScrabHuntTask>(mLead.mScrab, mLead.mSpot, mLead.mGroup);
        return mHunt->Next(bot, "");
    }
    if (about == 0 && mClear >= 60)
    {
        // (it has kicked them dead itself)
        for (u32 id : mLead.mGroup)
        {
            bot.FleechKilled(id);
        }
        bot.Log("none of them left");
        return TaskStep::Done();
    }
    if (++mWaits > 900)
    {
        return TaskStep::Failed("the Fleeches did not drop to the Scrab");
    }
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace BotAe
