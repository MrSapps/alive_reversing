#include "../../Domain.hpp"
#include "../../Actions/TaskBase.hpp"
#include "../../BeatWay.hpp"
#include "../../FollowBelow.hpp"
#include "../../FartFlight.hpp"
#include "../../ZCrossing.hpp"
#include "../../ThrowArc.hpp"
#include "../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../Planner/DomainHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace Bot {

std::vector<Domain::SleeperMine> Domain::SleeperMines(const World& world)
{
    std::vector<SleeperMine> out;
    for (const Entity& slig : world.mEntities)
    {
        // (a Slig of the map, that starts asleep: mInputs[2] its wake distance in cells, mInputs[3] its wait to shoot)
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState != 1 || slig.mInputs[2] <= 0 || slig.mInputs[3] >= World::kOutrunDelay)
        {
            continue;
        }
        const s32 scale = slig.mHalf ? 2 : 1;
        const s32 wake = slig.mInputs[2] * NavGraph::GridStep(slig.mHalf);
        for (const Entity& mine : world.mEntities)
        {
            if (mine.mKind != EntityKind::eMine || mine.mGone || mine.mHalf != slig.mHalf || std::abs(mine.mY2 - slig.mY2) * scale > 30 || std::abs(mine.CentreX() - slig.CentreX()) > wake)
            {
                continue;
            }
            SleeperMine at;
            at.mSlig = slig.mId;
            at.mMine = mine.mId;
            at.mBlastKills = std::abs(mine.CentreX() - slig.CentreX()) * scale <= ThrowArc::kBlastX;
            at.mFloorY = slig.mY2;
            at.mX1 = slig.CentreX() - wake;
            at.mX2 = slig.CentreX() + wake;
            at.mHalf = slig.mHalf;
            out.push_back(at);
        }
    }
    return out;
}

} // namespace Bot
