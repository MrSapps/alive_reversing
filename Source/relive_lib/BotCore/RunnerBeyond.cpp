#include "Runner.hpp"
#include "../Bot/World/GameSide.hpp"
#include <algorithm>

// What a never says of the things that lie on its ways: of a mine that was the end of him, how many are behind it; and what he jumps over, which kills nobody but costs him the jump.
namespace BotCore {

// A mine on the way was the end of him: the mines the way leads over after that one, those it would jump too (it did not get over the first). Not those before it, he
// got past them
std::vector<Guid> Runner::Beyond(const Never& never, const Action& action, const View& view)
{
    const std::vector<Cell> way = WayOf(action, view);
    const auto at = [&view](Cell cell) -> const Bot::NavNode& { return view.Map().Nodes()[static_cast<std::size_t>(cell)]; };
    std::vector<Guid> passed;
    for (std::size_t i = 1; i < way.size(); i++)
    {
        const Bot::NavNode& from = at(way[i - 1]);
        const Bot::NavNode& to = at(way[i]);
        std::vector<std::pair<s32, Guid>> under;
        for (const FloorMine& mine : view.FloorMines())
        {
            const s32 on = mine.mCell < 0 ? -1 : at(mine.mCell).mLine;
            const s32 x = mine.mCell < 0 ? 0 : at(mine.mCell).mX;
            if (mine.mCell >= 0 && (on == from.mLine || on == to.mLine) && x != from.mX && x >= std::min(from.mX, to.mX) && x <= std::max(from.mX, to.mX))
            {
                under.push_back({std::abs(x - from.mX), mine.mGuid});
            }
        }
        std::sort(under.begin(), under.end());
        std::transform(under.begin(), under.end(), std::back_inserter(passed), [](const auto& mine) { return mine.second; });
    }
    const auto first = std::find_if(passed.begin(), passed.end(), [&never](const Guid& mine) { return std::any_of(never.mStoppers.begin(), never.mStoppers.end(), [&mine](const Never::Stopper& s) { return s.mTlv == mine && s.mCount > 0; }); });
    return first == passed.end() ? std::vector<Guid>() : std::vector<Guid>(first + 1, passed.end());
}

void Runner::NoteWhatLiesBeyond(const View& view)
{
    for (Never& never : mNevers)
    {
        const auto of = std::find_if(mOffers.All().begin(), mOffers.All().end(), [&never](const auto& offer) { return offer->Text() == never.mAction; });
        if (!never.mLookedBeyond && of != mOffers.All().end() && Bot::GameSide::Now().CountsTheMinesBehind())
        {
            never.mLookedBeyond = true;
            never.mBeyond = Beyond(never, **of, view);
        }
    }
}

// The things that can be got rid of (mines, bombs) in the cells under the jumps of the way that has failed: the map is right that he gets over them, so no try dies on one
void Runner::NoteWhatHeJumps(const Action& action, const View& view)
{
    const Lines lines = action.Do(view);
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    JumpedThings& jumped = mJumped[action.Text()];
    for (const BotCore::Step& step : action.WhoDoes().mKind == Who::Kind::eAbe && mVariant < lines.size() ? lines[mVariant] : Line())
    {
        const Bot::NavEdge* edge = step.mKind == BotCore::Step::Kind::eEdge ? &view.Map().Edges()[static_cast<std::size_t>(step.mEdge)] : nullptr;
        if (!edge || (edge->mKind != Bot::EdgeKind::eRunJump && edge->mKind != Bot::EdgeKind::eHop))
        {
            continue;
        }
        const Bot::NavNode& from = nodes[static_cast<std::size_t>(edge->mFrom)];
        const Bot::NavNode& to = nodes[static_cast<std::size_t>(edge->mTo)];
        for (const Bot::NavNode& cell : nodes)
        {
            const bool under = (cell.mLine == from.mLine || cell.mLine == to.mLine) && std::min(from.mX, to.mX) < cell.mX && cell.mX < std::max(from.mX, to.mX);
            if (under && cell.mClear >= 0 && !view.IsGone(cell.mClear))
            {
                jumped.insert({cell.mClear, Never::OfThing(view.Map().Input().mFeatures[static_cast<std::size_t>(cell.mClear)])});
            }
        }
    }
}

JumpedThings Runner::WhatHeJumped() const
{
    JumpedThings all;
    std::for_each(mJumped.begin(), mJumped.end(), [&all](const auto& of) { all.insert(of.second.begin(), of.second.end()); });
    return all;
}

// No plan is left, and some never has ways over such things: with them gone he need not stop for the jump, and who is after him may not have him. They are what it is about
// as well from now on
void Runner::PlanWithoutWhatHeJumps(const View& view)
{
    const std::vector<Never> asSaid = mNevers;
    std::string of;
    for (std::size_t i = 0; !mPlan.mFound && !mAsk.OnlyLooks() && i < mNevers.size(); i++)
    {
        Never& never = mNevers[i];
        of += never.mJumped.empty() ? "" : " " + never.mAction + " (" + std::to_string(never.mJumped.size()) + ")";
        never.mStoppers.insert(never.mStoppers.end(), never.mJumped.begin(), never.mJumped.end());
        never.mJumped.clear();
        std::vector<Guid> guids;
        std::transform(never.mStoppers.begin(), never.mStoppers.end(), std::back_inserter(guids), [](const Never::Stopper& stopper) { return stopper.mTlv; });
        never.mStopperId = never.mStoppers.size() == asSaid[i].mStoppers.size() ? never.mStopperId : NumberOfGuids(guids);
    }
    if (of.empty())
    {
        return;
    }
    mAsk.Log("[core] nothing else leaves a plan: without the things the ways jump over:" + of);
    MakePlan(view, false);
    mNevers = mPlan.mFound ? mNevers : asSaid;
}

} // namespace BotCore
