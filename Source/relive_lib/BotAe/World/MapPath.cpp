#include "../NavGraph.hpp"
#include "../BombCycle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "NavGraphHelpers.hpp"

namespace BotAe {

void NavGraph::LearnEdge(s32 edgeIdx, s32 actualTo)
{
    if (edgeIdx >= 0 && edgeIdx < static_cast<s32>(mEdges.size()) && actualTo >= 0)
    {
        mBuiltTo.insert({edgeIdx, mEdges[edgeIdx].mTo});
        mEdges[edgeIdx].mTo = actualTo;
        mLearnt[edgeIdx] = actualTo;
        // (a drop onto a trap door that went on down through it, open: it is a drop through it from now on, wanted open.
        // Zulag 9's shaft: off 612,880 onto the Glukkon's door 194 at 980, open, down to 1140; learnt with the "194 shut"
        // it was built with, #1005's only way down after #2011 was led through it wanted it shut again, and nothing at
        // hand shuts it: "can't be had from here", z9/)
        NavEdge& e = mEdges[edgeIdx];
        const s32 builtTo = mBuiltTo[edgeIdx];
        if (mThroughTraps && e.mKind == EdgeKind::eFall && e.mOnTrap >= 0 && e.mFeature < 0 && mNodes[actualTo].mHalf == mNodes[builtTo].mHalf && mNodes[actualTo].mY > mNodes[builtTo].mY)
        {
            mBuiltOnTrap[edgeIdx] = e.mOnTrap;
            e.mFeature = e.mOnTrap;
            e.mOnTrap = -1;
        }
    }
}

void NavGraph::PutLearnt(const std::map<s32, s32>& learnt)
{
    for (const auto& built : mBuiltTo)
    {
        mEdges[built.first].mTo = built.second;
    }
    for (const auto& built : mBuiltOnTrap)
    {
        mEdges[built.first].mOnTrap = built.second;
        mEdges[built.first].mFeature = -1;
    }
    mBuiltOnTrap.clear();
    mLearnt.clear();
    for (const auto& e : learnt)
    {
        LearnEdge(e.first, e.second);
    }
}

std::vector<s32> NavGraph::CostsFrom(s32 from, const EdgeCost& cost) const
{
    std::vector<s32> dist(mNodes.size(), -1);
    if (from < 0 || from >= static_cast<s32>(mNodes.size()))
    {
        return dist;
    }
    using Item = std::pair<s32, s32>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    dist[from] = 0;
    open.push({0, from});
    while (!open.empty())
    {
        const Item item = open.top();
        open.pop();
        if (item.first != dist[item.second])
        {
            continue;
        }
        const NavNode& n = mNodes[item.second];
        for (s32 e = n.mFirstEdge; e < n.mFirstEdge + n.mEdgeCount; e++)
        {
            const s32 c = cost ? cost(mEdges[e]) : mEdges[e].mCost;
            if (c < 0)
            {
                continue;
            }
            const s32 nd = item.first + c;
            const s32 to = mEdges[e].mTo;
            if (dist[to] < 0 || nd < dist[to])
            {
                dist[to] = nd;
                open.push({nd, to});
            }
        }
    }
    return dist;
}

bool NavGraph::FindPath(s32 from, const std::function<bool(s32)>& isGoal, const EdgeCost& cost, std::vector<s32>& path, s32* totalCost) const
{
    path.clear();
    if (from < 0 || from >= static_cast<s32>(mNodes.size()))
    {
        return false;
    }
    std::vector<s32> dist(mNodes.size(), -1);
    std::vector<s32> via(mNodes.size(), -1);
    using Item = std::pair<s32, s32>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    dist[from] = 0;
    open.push({0, from});
    while (!open.empty())
    {
        const Item item = open.top();
        open.pop();
        if (item.first != dist[item.second])
        {
            continue;
        }
        if (isGoal(item.second))
        {
            for (s32 at = item.second; via[at] >= 0; at = mEdges[via[at]].mFrom)
            {
                path.push_back(via[at]);
            }
            std::reverse(path.begin(), path.end());
            if (totalCost)
            {
                *totalCost = item.first;
            }
            return true;
        }
        const NavNode& n = mNodes[item.second];
        for (s32 e = n.mFirstEdge; e < n.mFirstEdge + n.mEdgeCount; e++)
        {
            const s32 c = cost ? cost(mEdges[e]) : mEdges[e].mCost;
            if (c < 0)
            {
                continue;
            }
            const s32 nd = item.first + c;
            const s32 to = mEdges[e].mTo;
            if (dist[to] < 0 || nd < dist[to])
            {
                dist[to] = nd;
                via[to] = e;
                open.push({nd, to});
            }
        }
    }
    return false;
}

bool NavGraph::FindPath(s32 from, s32 to, const EdgeCost& cost, std::vector<s32>& path, s32* totalCost) const
{
    return FindPath(from, [to](s32 node)
                    { return node == to; }, cost, path, totalCost);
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
        out += "floor" + std::to_string(i) + (a.mHalf ? " bg" : " fg") + " x " + std::to_string(a.mX) + ".." + std::to_string(b.mX) + " y " + std::to_string(a.mY) + (a.mY != b.mY ? ".." + std::to_string(b.mY) : "") + " cells " + std::to_string(mLineCount[i]);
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
        out += EdgeName(e) + " " + std::to_string(a.mX) + "," + std::to_string(a.mY) + " -> " + std::to_string(b.mX) + "," + std::to_string(b.mY) + (e.mFeature >= 0 ? " f" + std::to_string(e.mFeature) : "") + (e.mHung ? " hung" : "") + "\n";
    }
    for (const NavExit& x : mExits)
    {
        const NavFeature& f = mInput.mFeatures[x.mFeature];
        out += "exit " + (x.mNode < 0 ? "by switch " + std::to_string(f.mSwitch) : std::to_string(mNodes[x.mNode].mX) + "," + std::to_string(mNodes[x.mNode].mY)) + " f" + std::to_string(x.mFeature) + " -> level " + std::to_string(f.mDestLevel) + " path " + std::to_string(f.mDestPath) + " cam " + std::to_string(f.mDestCamera) + "\n";
    }
    return out;
}

} // namespace BotAe
