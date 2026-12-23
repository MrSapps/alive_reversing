#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
#include "../SligLock.hpp"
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

#include "Flying.hpp"

namespace BotAe {

// The ways over the screen, what each costs in the open and in frames; the cheapest.
std::optional<TaskStep> FlierBombTask::WorkOutTheWayThroughTheAir(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const s32& goalX = fly.mGoalX;
    const s32& goalY = fly.mGoalY;

    // the way from here to the place, stop by stop (the stops: the covers' places aimed at the place, 8 inside)
    if (mCrossRouteGoal != goalX * 4096 + goalY || std::abs(mCrossRouteX - bx) > 20 || std::abs(mCrossRouteY - by) > 20)
    {
        mCrossRouteGoal = goalX * 4096 + goalY;
        mCrossRouteX = bx;
        mCrossRouteY = by;
        mCrossRoute.clear();
        std::vector<std::pair<s32, s32>> nodes{{bx, by}, {goalX, goalY}};
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind != FeatureKind::eZCover || f.mX2 < std::min(bx, goalX) - 300 || f.mX1 > std::max(bx, goalX) + 300 || f.mY2 < std::min(by, goalY) - 300 || f.mY1 > std::max(by, goalY) + 300)
            {
                continue;
            }
            const FlierFlight::CoverBox cb{f.mX1, f.mY1, f.mX2, f.mY2};
            // (not on the level of a Slig of the floors: a crate hides him from the ones of the background only; the place is
            // moved up or down out of its level where the cover is tall enough)
            const auto onLevelAt = [&](s32 px, s32 py)
            {
                bool on = false;
                for (const SligAt& sl : world.mSligs)
                {
                    on = on || (!sl.mAsleep && !sl.mPossessed && !sl.mZShoot && sl.mHalf == flown.mHalf && nav.CameraOf(sl.mX, sl.mY - 5) == nav.CameraOf(px, py) &&
                                py >= sl.mY - FlierFlight::kLevelOver - 4 && py <= sl.mY + FlierFlight::kLevelUnder + 4);
                }
                for (const Domain::FlierTarget& t : mTargets)
                {
                    on = on || (!t.mMine && nav.CameraOf(t.mX, t.mFloorY - 5) == nav.CameraOf(px, py) && py >= t.mFloorY - FlierFlight::kLevelOver - 4 && py <= t.mFloorY + FlierFlight::kLevelUnder + 4);
                }
                return on;
            };
            // (two places in a cover: the one aimed at the goal, and the one aimed at where he is, so that a leg into the cover is no longer
            // than it has to be and a hop inside it, in cover, takes him on)
            std::vector<std::pair<s32, s32>> placedHere;
            for (const std::pair<s32, s32>& aim : FlierFlight::ZAims(cb, goalX, goalY, bx, by))
            {
                const s32 ax = aim.first;
                const s32 ay = aim.second;
                bool placed = false;
                for (s32 d = 0; d <= 160 && !placed; d += 4)
                {
                    for (const s32 sign : {1, -1})
                    {
                        const s32 py = ay + sign * d;
                        if (!placed && !onLevelAt(ax, py) && FlierFlight::ZStopOkCell(cb, ax, py, nav.Input().mCamW, nav.Input().mCamH) && FlierFlight::ZStopClear(nav.Input().mLines, ax, py))
                        {
                            bool dup = false;
                            for (const auto& q : placedHere)
                            {
                                dup = dup || (std::abs(q.first - ax) <= 16 && std::abs(q.second - py) <= 16);
                            }
                            if (!dup)
                            {
                                nodes.push_back({ax, py});
                                placedHere.push_back({ax, py});
                            }
                            placed = true;
                        }
                    }
                }
            }
        }
        std::vector<NavLine> crossGates = Domain::FlierGates(nav.Input(), flown.mHalf, &world);
        crossGates.insert(crossGates.end(), mCrossBlocks.begin(), mCrossBlocks.end());
        std::map<s32, s32> legs;
        const auto legCost = [&](s32 a, s32 b)
        {
            if (a == b || b == 0)
            {
                return -1;
            }
            const s32 key = a * 64 + b;
            const auto it = legs.find(key);
            if (it != legs.end())
            {
                return it->second;
            }
            std::vector<std::pair<s32, s32>> corners;
            s32 cost = -1;
            const auto& na = nodes[static_cast<std::size_t>(a)];
            const auto& nb = nodes[static_cast<std::size_t>(b)];
            if (Domain::FlierWay(nav.Input(), flown.mHalf, na.first, na.second, nb.first, nb.second, &crossGates, corners, &world))
            {
                std::vector<std::pair<s32, s32>> pts{na};
                pts.insert(pts.end(), corners.begin(), corners.end());
                pts.push_back(nb);
                const LegInfo lc = LegInfoOf(fly, pts);
                // (in the open only on the screens of its two ends: else it is no leg)
                cost = FlierFlight::ZOpenOnlyOnEnds(lc.mOpenCams, lc.mStartCam, lc.mEndCam) ? FlierFlight::ZLegCost(lc.mLength, lc.mOpen) : -1;
            }
            legs[key] = cost;
            return cost;
        };
        {
            std::string dbg;
            for (s32 k = 2; k < static_cast<s32>(nodes.size()); k++)
            {
                dbg += " [" + std::to_string(nodes[static_cast<std::size_t>(k)].first) + "," + std::to_string(nodes[static_cast<std::size_t>(k)].second) + " from here " + std::to_string(legCost(0, k)) + " to goal " + std::to_string(legCost(k, 1)) + "]";
            }
            bot.Log("the crossing stops:" + dbg + " direct " + std::to_string(legCost(0, 1)));
        }
        const std::vector<s32> way = FlierFlight::ZRoute(static_cast<s32>(nodes.size()), 0, 1, legCost);
        for (std::size_t k = 1; k < way.size(); k++)
        {
            mCrossRoute.push_back(nodes[static_cast<std::size_t>(way[k])]);
        }
        {
            std::string text;
            for (const auto& r : mCrossRoute)
            {
                text += " " + std::to_string(r.first) + "," + std::to_string(r.second);
            }
            bot.Log("the crossing from " + std::to_string(bx) + "," + std::to_string(by) + " to " + std::to_string(goalX) + "," + std::to_string(goalY) + ": " + std::to_string(nodes.size() - 2) + " stops, by:" + text);
        }
    }
    return std::nullopt;
}

} // namespace BotAe
