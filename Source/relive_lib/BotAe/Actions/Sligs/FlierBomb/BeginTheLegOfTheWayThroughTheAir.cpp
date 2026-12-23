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

// A way found: its first leg is begun, when it is time for it.
std::optional<TaskStep> FlierBombTask::BeginTheLegOfTheWayThroughTheAir(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const Entity*& orb = fly.mOrb;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const s32& goalX = fly.mGoalX;
    const s32& goalY = fly.mGoalY;
    const bool& hereCovered = fly.mHereCovered;

    if (!mCrossRoute.empty())
    {
        const s32 nextX = mCrossRoute.front().first;
        const s32 nextY = mCrossRoute.front().second;
        std::vector<NavLine> crossGatesNow = Domain::FlierGates(nav.Input(), flown.mHalf, &world);
        crossGatesNow.insert(crossGatesNow.end(), mCrossBlocks.begin(), mCrossBlocks.end());
        std::vector<std::pair<s32, s32>> legPts{{bx, by}};
        {
            std::vector<std::pair<s32, s32>> legCorners;
            Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, nextX, nextY, &crossGatesNow, legCorners, &world);
            legPts.insert(legPts.end(), legCorners.begin(), legCorners.end());
            legPts.push_back({nextX, nextY});
        }
        const LegInfo li = LegInfoOf(fly, legPts);
        FlierFlight::ZCrossIn in;
        in.mOpenFrames = li.mOpen / 3;
        in.mBack = li.mOpen > 0 ? BackFor(fly, li.mCams, li.mX1, li.mX2, bx, li.mEndX) : 100000;
        in.mUnseenAhead = li.mUnseen;
        in.mEdgeDist = li.mEdge;
        // (not in cover: nothing to wait in)
        in.mLegBegun = !hereCovered;
        // (to a lever, with the other flying Slig's round known: as it turns its back)
        if (lever && !orb && nextX == goalX && nextY == goalY && static_cast<s32>(bot.Abe().mFrame) - mFoeAt < 120 && !mFoePoses.empty())
        {
            const s32 shift = std::min<s32>(static_cast<s32>(bot.Abe().mFrame) - mFoeAt, static_cast<s32>(mFoePoses.size()) - 1);
            const std::vector<FlierFlight::FoePose> poses(mFoePoses.begin() + shift, mFoePoses.end());
            const s32 start = FlierFlight::FirstUnseenStart(nav.Input().mLines, poses, bx, by, goalX, goalY, 3, 25, std::max<s32>(1, mFoeLap), [&nav](s32 x, s32 y)
                                                             { return nav.CameraOf(x, y); });
            in.mFoeGo = start < 0 ? -1 : start == 0 ? 1 : 0;
        }
        const FlierFlight::ZMove move = FlierFlight::ZCross(in);
        if (move == FlierFlight::ZMove::eLook)
        {
            mCrossLooking = true;
            mCrossLookFrames = 0;
            mCrossLookCam = li.mEdgeCam;
            // (the point 3 px over the edge along the way)
            s32 left = li.mEdge + 3;
            mCrossLookX = nextX;
            mCrossLookY = nextY;
            for (std::size_t k = 1; k < legPts.size(); k++)
            {
                const s32 segLen = std::max<s32>(1, std::max(std::abs(legPts[k].first - legPts[k - 1].first), std::abs(legPts[k].second - legPts[k - 1].second)));
                if (left <= segLen)
                {
                    mCrossLookX = legPts[k - 1].first + (legPts[k].first - legPts[k - 1].first) * left / segLen;
                    mCrossLookY = legPts[k - 1].second + (legPts[k].second - legPts[k - 1].second) * left / segLen;
                    break;
                }
                left -= segLen;
            }
            // (back to the stop's aim, 8 inside its cover: not to the edge it was met at)
            mCrossBackX = bx;
            mCrossBackY = by;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                const FlierFlight::CoverBox cb{f.mX1, f.mY1, f.mX2, f.mY2};
                if (f.mKind == FeatureKind::eZCover && FlierFlight::ZStopOk(cb, bx, by))
                {
                    FlierFlight::ZAim(cb, bx, by, mCrossBackX, mCrossBackY);
                    break;
                }
            }
            bot.Log("in cover at " + std::to_string(bx) + "," + std::to_string(by) + ": look over the edge of the next screen at " + std::to_string(mCrossLookX) + "," + std::to_string(mCrossLookY) + " for its Slig of the background");
            return SteerTo(fly, mCrossLookX, mCrossLookY);
        }
        if (move == FlierFlight::ZMove::eFly)
        {
            mCrossCorners.clear();
            Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, nextX, nextY, &crossGatesNow, mCrossCorners, &world);
            mCrossLeg = true;
            mCrossX = nextX;
            mCrossY = nextY;
            mCrossFromX = bx;
            mCrossFromY = by;
            mCrossFrames = 0;
            mCrossSaid = 0;
            {
                std::string cs;
                for (const auto& c : mCrossCorners)
                {
                    cs += " " + std::to_string(c.first) + "," + std::to_string(c.second);
                }
                bot.Log("the way through the air:" + cs);
            }
            bot.Log(std::string(hereCovered ? "in cover" : "in the open") + " at " + std::to_string(bx) + "," + std::to_string(by) + ": over to " + std::to_string(nextX) + "," + std::to_string(nextY) + ", " + std::to_string(li.mOpen) + " in the open, " + std::to_string(in.mOpenFrames) +
                    " frames; the Sligs give " + std::to_string(in.mBack) + (in.mFoeGo >= 0 ? ", the other flying Slig has its back" : ""));
            return mCrossCorners.size() > 1 ? SteerTo(fly, mCrossCorners[1].first, mCrossCorners[1].second) : SteerTo(fly, nextX, nextY);
        }
        if (mCrossSaid++ % 600 == 0)
        {
            bot.Log("in cover at " + std::to_string(bx) + "," + std::to_string(by) + ": waiting for the Sligs of the background: " + std::to_string(li.mOpen) + " in the open to " + std::to_string(nextX) + "," + std::to_string(nextY) + ", " + std::to_string(in.mOpenFrames) + " frames, they give " + std::to_string(in.mBack) + (in.mFoeGo == 0 ? ", the other flying Slig sees the way" : ""));
        }
        return SteerTo(fly, bx, by);
    }
    return std::nullopt;
}

} // namespace BotAe
