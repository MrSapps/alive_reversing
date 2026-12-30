#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "NavGraphHelpers.hpp"

namespace Bot {

s32 NavGraph::SideOf(const NavEdge& edge) const
{
    const s32 dx = mNodes[static_cast<std::size_t>(edge.mTo)].mX - mNodes[static_cast<std::size_t>(edge.mFrom)].mX;
    switch (edge.mKind)
    {
        case EdgeKind::eWalk:
        case EdgeKind::eRoll:
            return dx == 0 ? -1 : dx < 0 ? 1 : 0;
        case EdgeKind::eFall:
        case EdgeKind::eHop:
        case EdgeKind::eRunJump:
            return edge.mLeft ? 1 : 0;
        case EdgeKind::eHoistUp:
        case EdgeKind::eHoistDown:
            return edge.mFeature < 0 || mInput.mFeatures[static_cast<std::size_t>(edge.mFeature)].mDir == 2 ? -1 : edge.mLeft ? 1 : 0;
        default:
            return -1;
    }
}

// The search goes over the cells, and where a turn round was measured over the cells and the side he faces there: he may begin facing either.
// The state it ended in, a cell the goal accepts (-1: there is none)
s32 NavGraph::Search(s32 from, const std::function<bool(s32)>& isGoal, const EdgeCost& cost, Searched& searched) const
{
    const s32 sides = searched.mSides = mTurnsRound[0] + mTurnsRound[1] > 0 ? 2 : 1;
    std::vector<s32>& dist = searched.mDist;
    dist.assign(mNodes.size() * static_cast<std::size_t>(sides), -1);
    searched.mVia.assign(dist.size(), -1);
    searched.mBefore.assign(dist.size(), -1);
    using Item = std::pair<s32, s32>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    for (s32 side = 0; side < sides; side++)
    {
        dist[from * sides + side] = 0;
        open.push({0, from * sides + side});
    }
    while (!open.empty())
    {
        const Item item = open.top();
        open.pop();
        if (item.first != dist[item.second])
        {
            continue;
        }
        const s32 cell = item.second / sides;
        if (isGoal(cell))
        {
            return item.second;
        }
        const NavNode& n = mNodes[cell];
        const auto learned = mLearned.find(cell);
        const s32 more = learned == mLearned.end() ? 0 : static_cast<s32>(learned->second.size());
        for (s32 i = 0; i < n.mEdgeCount + more; i++)
        {
            const s32 e = i < n.mEdgeCount ? n.mFirstEdge + i : learned->second[static_cast<std::size_t>(i - n.mEdgeCount)];
            const s32 c = cost ? cost(mEdges[e]) : mEdges[e].mCost;
            if (c < 0)
            {
                continue;
            }
            const s32 faces = item.second % sides;
            const s32 side = sides == 1 ? 0 : SideOf(mEdges[e]);
            const s32 to = mEdges[e].mTo * sides + (side < 0 ? faces : side);
            const s32 nd = item.first + c + (side < 0 || side == faces ? 0 : TurnsRound(n.mHalf));
            if (dist[to] < 0 || nd < dist[to])
            {
                dist[to] = nd;
                searched.mVia[to] = e;
                searched.mBefore[to] = item.second;
                open.push({nd, to});
            }
        }
    }
    return -1;
}

bool NavGraph::FindPath(s32 from, const std::function<bool(s32)>& isGoal, const EdgeCost& cost, std::vector<s32>& path, s32* totalCost) const
{
    path.clear();
    Searched searched;
    const s32 end = from < 0 || from >= static_cast<s32>(mNodes.size()) ? -1 : Search(from, isGoal, cost, searched);
    if (end < 0)
    {
        return false;
    }
    for (s32 at = end; searched.mVia[at] >= 0; at = searched.mBefore[at])
    {
        path.push_back(searched.mVia[at]);
    }
    std::reverse(path.begin(), path.end());
    if (totalCost)
    {
        *totalCost = searched.mDist[end];
    }
    return true;
}

std::vector<s32> NavGraph::CostsFrom(s32 from, const EdgeCost& cost) const
{
    Searched searched;
    Search(from, [](s32) { return false; }, cost, searched);
    std::vector<s32> costs(mNodes.size(), -1);
    for (std::size_t i = 0; i < searched.mDist.size(); i++)
    {
        s32& at = costs[i / static_cast<std::size_t>(searched.mSides)];
        at = searched.mDist[i] >= 0 && (at < 0 || searched.mDist[i] < at) ? searched.mDist[i] : at;
    }
    return costs;
}

bool NavGraph::Learn(const NavEdge& edge) const
{
    const auto known = std::find_if(mEdges.begin(), mEdges.end(), [&edge](const NavEdge& e) { return e.mFrom == edge.mFrom && e.mTo == edge.mTo && e.mKind == edge.mKind && e.mX == edge.mX; });
    mShown.resize(std::max(mShown.size(), mEdges.size() + 1), false);
    const std::size_t at = static_cast<std::size_t>(known - mEdges.begin());
    const bool isNews = !mShown[at];
    mShown[at] = true;
    if (known != mEdges.end())
    {
        return isNews;
    }
    mLearned[edge.mFrom].push_back(static_cast<s32>(mEdges.size()));
    mEdges.push_back(edge);
    mOnce.clear(); // (it was worked out without this way)
    return true;
}

bool NavGraph::FindPath(s32 from, s32 to, const EdgeCost& cost, std::vector<s32>& path, s32* totalCost) const
{
    return FindPath(from, [to](s32 node)
                    { return node == to; }, cost, path, totalCost);
}

// What a hop, a fall or a running jump hangs on, for whoever counts the reckoned ones: its side, its take-off, and the things of the path at either end
std::string NavGraph::WhyOf(const NavEdge& e) const
{
    if (e.mKind != EdgeKind::eHop && e.mKind != EdgeKind::eFall && e.mKind != EdgeKind::eRunJump)
    {
        return "";
    }
    const NavNode& a = mNodes[static_cast<std::size_t>(e.mFrom)];
    const NavNode& b = mNodes[static_cast<std::size_t>(e.mTo)];
    const FeatureKind by = e.mFeature >= 0 ? mInput.mFeatures[static_cast<std::size_t>(e.mFeature)].mKind : FeatureKind::eHoist;
    return std::string(e.mLeft ? " left" : " right") + (e.mKind == EdgeKind::eRunJump ? " off " + std::to_string(e.mX) : "") + (e.mX2 != 0 ? " joined" : "") + (e.mCrouched ? " crouched" : "") + (e.mWell >= 0 ? " well" : "") +
           (e.mOnTrap >= 0 ? " ontrap" : "") + (e.mShaft >= 0 ? " shaft" : "") + (a.mLiftStop >= 0 || b.mLiftStop >= 0 ? " lift" : "") + (a.mTrapDoor >= 0 || b.mTrapDoor >= 0 ? " trap" : "") + (a.mRide || b.mRide ? " ride" : "") +
           (a.mLow ? " low" : "") + (a.mHalf ? " half" : "") + (by == FeatureKind::eTrapDoor ? " bytrap" : by == FeatureKind::eLiftStop ? " bylift" : "") + (e.mLetsGo ? " letsgo" : "") + (e.mOnlyWalked ? " onlywalked" : "");
}

std::string NavGraph::Text() const
{
    std::string out;
    // (the lifts' stops: where, whether the lift may be there to start with, and the switch of the mover that brings it)
    for (const NavFeature& f : mInput.mFeatures)
    {
        if (f.mKind == FeatureKind::eLiftStop)
        {
            out += "liftstop " + std::to_string(f.mX1) + ".." + std::to_string(f.mX2) + " y " + std::to_string(f.mY1) + " id " + std::to_string(f.mB) + (f.mA ? " start" : "") + (f.mD ? " startonly" : "") + (f.mSwitch > 1 ? " mover " + std::to_string(f.mSwitch) : "") + "\n";
        }
        // (the hoists and the edges to catch)
        if (f.mKind == FeatureKind::eHoist || f.mKind == FeatureKind::eEdge)
        {
            out += std::string(f.mKind == FeatureKind::eHoist ? "hoistf " : "edgef ") + std::to_string(f.mX1) + ".." + std::to_string(f.mX2) + " y " + std::to_string(f.mY1) + ".." + std::to_string(f.mY2) + " dir " + std::to_string(f.mDir) + (f.mHalf ? " half" : "") + "\n";
        }
        // (the covers from the Sligs in the background)
        if (f.mKind == FeatureKind::eZCover)
        {
            out += "zcover " + std::to_string(f.mX1) + ".." + std::to_string(f.mX2) + " y " + std::to_string(f.mY1) + ".." + std::to_string(f.mY2) + "\n";
        }
        // (the drills and saws, the box they sweep)
        if (f.mKind == FeatureKind::eSweep)
        {
            out += "sweep " + std::to_string(f.mX1) + ".." + std::to_string(f.mX2) + " y " + std::to_string(f.mY1) + ".." + std::to_string(f.mY2) + (f.mHalf ? " half" : "") + "\n";
        }
        // (and the hazards that go once their switch says so)
        if (f.mKind == FeatureKind::eHazard && f.mSwitch > 0)
        {
            out += "hazard " + std::to_string(f.mX1) + ".." + std::to_string(f.mX2) + " y " + std::to_string(f.mY1) + ".." + std::to_string(f.mY2) + " switch " + std::to_string(f.mSwitch) + "\n";
        }
    }
    for (std::size_t i = 0; i < mInput.mLines.size(); i++)
    {
        if (mLineCount[i] == 0)
        {
            continue;
        }
        const NavNode& a = mNodes[mLineFirst[i]];
        const NavNode& b = mNodes[mLineFirst[i] + mLineCount[i] - 1];
        out += "floor" + std::to_string(i) + (a.mHalf ? " bg" : " fg") + " x " + std::to_string(a.mX) + ".." + std::to_string(b.mX) + " y " + std::to_string(a.mY) + (a.mY != b.mY ? ".." + std::to_string(b.mY) : "") + " cells " + std::to_string(mLineCount[i]) + (a.mTrapDoor >= 0 ? " trapdoor" : a.mLiftStop >= 0 ? " liftfloor" : "");
        // (and the cells of it in shadow)
        std::string hidden;
        for (s32 k = 0; k < mLineCount[i]; k++)
        {
            const NavNode& n = mNodes[mLineFirst[i] + k];
            hidden += n.mHidden ? " " + std::to_string(n.mX) : "";
        }
        out += (hidden.empty() ? "" : " hidden" + hidden) + "\n";
    }
    // (all of the path's lines, as the game has them: what is thrown or flown meets the ones that are no floor)
    for (const NavLine& line : mInput.mLines)
    {
        out += "line type " + std::to_string(line.mType) + " " + std::to_string(line.mX1) + "," + std::to_string(line.mY1) + " " + std::to_string(line.mX2) + "," + std::to_string(line.mY2) + "\n";
    }
    for (const NavEdge& e : mEdges)
    {
        const NavNode& a = mNodes[e.mFrom];
        const NavNode& b = mNodes[e.mTo];
        if (e.mKind == EdgeKind::eWalk && a.mLine == b.mLine)
        {
            continue;
        }
        out += EdgeName(e) + " " + std::to_string(a.mX) + "," + std::to_string(a.mY) + " -> " + std::to_string(b.mX) + "," + std::to_string(b.mY) + (e.mFeature >= 0 ? " f" + std::to_string(e.mFeature) : "") + (e.mHung ? " hung" : "") + " cost " + std::to_string(e.mCost) + (e.mMeasured ? " measured" : "") + WhyOf(e) + "\n";
    }
    for (const NavExit& x : mExits)
    {
        const NavFeature& f = mInput.mFeatures[x.mFeature];
        out += "exit " + (x.mNode < 0 ? "by switch " + std::to_string(f.mSwitch) : std::to_string(mNodes[x.mNode].mX) + "," + std::to_string(mNodes[x.mNode].mY)) + " f" + std::to_string(x.mFeature) + " -> level " + std::to_string(f.mDestLevel) + " path " + std::to_string(f.mDestPath) + " cam " + std::to_string(f.mDestCamera) + "\n";
    }
    return out;
}

} // namespace Bot
