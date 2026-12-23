#include "../../../Domain.hpp"
#include "../../../Actions/TaskBase.hpp"
#include "../../../BeatWay.hpp"
#include "../../../FollowBelow.hpp"
#include "../../../FartFlight.hpp"
#include "../../../ZCrossing.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../DomainHelpers.hpp"

#include "Ways.hpp"

namespace BotAe {

// Where a thing falls over and over onto such a floor, a bone thrown under it puts the Slog there for as long as it
// eats: an action for each such thing.
void Domain::Builder::ThrowABoneUnderAThingThatFallsOntoASlogsFloor(Ways& ways)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::set<s32>& looseLines = mLooseLines;

    for (const RockAt& faller : world.mFallers)
    {
        if (faller.mFallIn < 0 || looseLines.empty())
        {
            continue;
        }
        for (const s32 line : looseLines)
        {
            s32 under = -1;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (node.mLine == line && node.mHalf == faller.mHalf && std::abs(node.mX - faller.mX) <= 25 && node.mY > faller.mY && (under < 0 || std::abs(node.mX - faller.mX) < std::abs(nav.Nodes()[under].mX - faller.mX)))
                {
                    under = static_cast<s32>(n);
                }
            }
            if (under < 0)
            {
                continue;
            }
            const s32 floorY = nav.Nodes()[under].mY;
            s32 standAt = -1;
            s32 off = 0;
            u32 standAim = 0;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                if (node.mLine == line || node.mHalf != faller.mHalf || node.mHazard || node.mLow || node.mY > floorY - 50 || node.mY < floorY - 200 || std::abs(node.mX - faller.mX) > 200 || std::abs(node.mX - faller.mX) < kFallerClear)
                {
                    continue;
                }
                u32 aim = 0;
                s32 frames = 0;
                s32 downX = 0;
                const s32 fx = faller.mX;
                const auto near = [fx](s32 x)
                {
                    return std::abs(x - fx) <= 45;
                };
                if (BoneThrow(nav, static_cast<s32>(n), fx - 80, fx + 80, floorY, aim, frames, &downX, near) && (standAt < 0 || std::abs(downX - fx) < off))
                {
                    standAt = static_cast<s32>(n);
                    off = std::abs(downX - fx);
                    standAim = aim;
                }
            }
            if (standAt < 0)
            {
                continue;
            }
            DomainStep bait;
            bait.mKind = StepKind::eBaitSlog;
            bait.mEdge = standAt;
            bait.mOther = standAim | (static_cast<u32>(faller.mX) << 8);
            add("Throw a bone under the falling thing at " + std::to_string(faller.mX) + " for the Slog from " + std::to_string(nav.Nodes()[standAt].mX) + "," + std::to_string(nav.Nodes()[standAt].mY), {{Key::kRegion, d.mRegions[standAt] + 1}, {Key::kSlogLoose, 1}}, {{Key::kSlogLoose, 0}}, 300, bait);
            d.mActions.back().mSpend = {Key::kRocks, 1};
        }
    }
}

} // namespace BotAe
