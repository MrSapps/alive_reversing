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

namespace Bot {

std::vector<Domain::SlogMine> Domain::SlogMines(const World& world)
{
    std::vector<SlogMine> out;
    // (AO: and one asleep at the start, kept out of World::mEntities: woken by him, it runs onto a mine as well. The Stock
    // Yards' way back, path 2: the Slog asleep at 1407 and Mine#4013 at 514, "chant to wake the Slog ... the Slog comes
    // running in to dispose of the mine below you".)
    std::vector<const Entity*> slogs;
    for (const Entity& e : world.mEntities)
    {
        slogs.push_back(&e);
    }
    // (by the World's own list: not a copy of it, whose entries are gone after the loop)
    for (std::size_t i = 0; i < world.mAoSlogsAsleep.size(); i++)
    {
        slogs.push_back(&world.mAoSlogsAsleep[i]);
    }
    for (const Entity* slogAt : slogs)
    {
        const Entity& slog = *slogAt;
        // (one awake, of no stretch it keeps to with others: pens are SlogPens')
        if (slog.mKind != EntityKind::eSlog || slog.mGone || slog.mInputs[3] > slog.mInputs[2] || world.mFleechKilled.count(slog.mId) != 0)
        {
            continue;
        }
        const s32 scale = slog.mHalf ? 2 : 1;
        const s32 sx = slog.mLive ? slog.mLiveX : slog.CentreX();
        const s32 sy = slog.mLive ? slog.mLiveY : slog.mY2;
        const Entity* best = nullptr;
        for (const Entity& mine : world.mEntities)
        {
            // (AO: or just behind it, run past: SlogMine::mRunPast)
            const s32 off = std::abs(mine.CentreX() - sx) * scale;
            if (mine.mKind != EntityKind::eMine || mine.mGone || mine.mHalf != slog.mHalf || std::abs(mine.mY2 - sy) * scale > 15 || off > kSlogMineReach ||
                (off <= kSlogMineKeepOff && (slog.mState == 1 || off < 30)))
            {
                continue;
            }
            if (!best || std::abs(mine.CentreX() - sx) < std::abs(best->CentreX() - sx))
            {
                best = &mine;
            }
        }
        if (!best)
        {
            continue;
        }
        SlogMine at;
        at.mSlog = slog.mId;
        at.mMine = best->mId;
        at.mDir = best->CentreX() > sx ? 1 : -1;
        at.mFloorY = sy;
        at.mHalf = slog.mHalf;
        at.mRunPast = std::abs(best->CentreX() - sx) * scale <= kSlogMineKeepOff;
        // (its floor away from the mine, as far as it would come at him there, and a little of it towards the mine)
        const s32 keepOff = kSlogMineKeepOff / scale;
        const s32 away = 4 * kSlogMineKeepOff / scale;
        at.mX1 = at.mDir > 0 ? sx - away : sx - keepOff;
        at.mX2 = at.mDir > 0 ? sx + keepOff : sx + away;
        // (run past: it and the mine, and a cell either side)
        if (at.mRunPast)
        {
            const s32 cell = NavGraph::GridStep(slog.mHalf);
            at.mX1 = std::min(sx, best->CentreX()) - cell;
            at.mX2 = std::max(sx, best->CentreX()) + cell;
        }
        out.push_back(at);
    }
    return out;
}

} // namespace Bot
