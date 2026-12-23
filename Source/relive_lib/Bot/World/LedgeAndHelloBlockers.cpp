#include <cmath>
#include "../Actions/TaskBase.hpp"
#include "../Actions/Mudokons/Recruit.hpp"
#include "../Moves/GoTo.hpp"
#include "../BeatWay.hpp"
#include "../ZWindow.hpp"
#include "../Bot.hpp"
#include "../Domain.hpp"
#include "../ThrowArc.hpp"
#include "../FartFlight.hpp"
#include "../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../Actions/TaskHelpers.hpp"

namespace Bot {

bool GoToTask::CatchesLedge(const NavGraph& nav, const NavEdge& e)
{
    return (e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump) && e.mFeature >= 0 &&
           e.mFeature < static_cast<s32>(nav.Input().mFeatures.size()) && nav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eEdge;
}

s32 RecruitTask::AoDistance(s32 x1, s32 y1, s32 x2, s32 y2)
{
    const s32 dx = std::abs(x1 - x2);
    const s32 dy = std::abs(y1 - y2);
    return dx <= dy ? dy + dx / 2 : dx + dy / 2;
}

u32 RecruitTask::AoHelloBlocker(const World& world, s32 x, s32 y, u32 mudId, bool* alerted)
{
    if (alerted)
    {
        *alerted = false;
    }
    const Entity* mud = world.Find(mudId);
    if (!mud || !mud->mLive)
    {
        return 0;
    }
    const s32 own = AoDistance(x, y, mud->mLiveX, mud->mLiveY);
    u32 nearer = 0;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon || !e.mLive || e.mGone || e.mId == mudId)
        {
            continue;
        }
        if (e.mAlerted)
        {
            if (alerted)
            {
                *alerted = true;
            }
            return e.mId;
        }
        // (as near counts: both pass the game's test then, and the first one updated answers)
        if (nearer == 0 && AoDistance(x, y, e.mLiveX, e.mLiveY) <= own)
        {
            nearer = e.mId;
        }
    }
    for (const World::ListenerAt& l : world.mListeners)
    {
        if (nearer == 0 && AoDistance(x, y, l.mX, l.mY) <= own)
        {
            nearer = kAoListener;
        }
    }
    return nearer;
}

} // namespace Bot
