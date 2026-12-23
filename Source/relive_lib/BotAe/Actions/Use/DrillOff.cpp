#include <cmath>
#include "../TaskBase.hpp"
#include "DrillOff.hpp"
#include "../../Moves/GoTo.hpp"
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

DrillOffTask::~DrillOffTask() = default;

// The Mudokons a drill will come down on, on Abe's screen, as DrillOffTask goes by
static std::vector<const Entity*> DrillTargets(const Bot& bot, const Entity& drill)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const s32 cam = nav.CameraOf(abe.mX, abe.mY - 5);
    std::vector<const Entity*> out;
    for (const Entity& mud : world.mEntities)
    {
        if (mud.mKind == EntityKind::eMudokon && mud.mLive && !mud.mGone && !mud.mFollowing && !mud.mBlind && mud.mMood == MudMood::eNormal && mud.mHalf == drill.mHalf &&
            nav.CameraOf(mud.mLiveX, mud.mLiveY - 5) == cam && Domain::UnderDrill(drill, mud, mud.mLiveX, mud.mLiveY))
        {
            out.push_back(&mud);
        }
    }
    return out;
}

u32 DrillOffTask::Wanted(const Bot& bot, s32 frames)
{
    if (!bot.IsAe() || !bot.SavesMudokons())
    {
        return 0;
    }
    const World& world = bot.GetWorld();
    for (const Entity& drill : world.mEntities)
    {
        if (drill.mKind != EntityKind::eDrill || drill.mGone || !world.SweepLive(drill))
        {
            continue;
        }
        for (const Entity* mud : DrillTargets(bot, drill))
        {
            if (DrilledSoon(world, mud->mLiveX, mud->mLiveY, mud->mHalf, frames))
            {
                return drill.mId;
            }
        }
    }
    return 0;
}

TaskStep DrillOffTask::Next(Bot& bot, const std::string& lastFailed)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const Entity* drill = world.Find(mDrill);
    if (!drill)
    {
        return TaskStep::Done();
    }
    const std::vector<const Entity*> targets = DrillTargets(bot, *drill);
    if (mSaid == 0 && mRounds == 0 && targets.empty())
    {
        return TaskStep::Done();
    }
    TaskStep step;
    if (!RunGo(mGo, bot, lastFailed, step))
    {
        return step;
    }
    if (step.mKind == TaskStep::Kind::eFailed)
    {
        return step;
    }
    const s32 cell = NavGraph::GridStep(drill->mHalf);
    const s32 cam = nav.CameraOf(abe.mX, abe.mY - 5);
    // Where he speaks from: a side of the drill they can walk to with nothing on the way (they come towards him and stop
    // some cells short: two cells past its edge are walked), one to six cells off its edge, on their floor or over it
    s32 mudY = 0;
    for (const Entity* mud : targets)
    {
        mudY = std::max(mudY, mud->mLiveY);
    }
    // How far past its edge the cells they walk along go on with nothing on them, for all of them (they stop about under him,
    // measured: told from 2037,1640 they stopped at 2037 and 2062, from 2012 they walked onto the UXB there)
    const auto reach = [&](s32 side)
    {
        const s32 edge = side > 0 ? drill->mX2 + 20 : drill->mX1 - 20;
        s32 most = 6 * cell;
        for (const Entity* mud : targets)
        {
            const s32 start = nav.NodeAt(mud->mLiveX, mud->mLiveY, mud->mHalf, 10);
            if (start < 0)
            {
                return -1;
            }
            s32 last = -1;
            for (s32 x = nav.Nodes()[start].mX; (x - edge) * side <= 6 * cell; x += side * cell)
            {
                const s32 on = nav.NodeAt(x, nav.Nodes()[start].mY, drill->mHalf, 4);
                if (on < 0 || nav.Nodes()[on].mLine != nav.Nodes()[start].mLine || std::abs(nav.Nodes()[on].mX - x) > cell / 2 || nav.Nodes()[on].mHazard)
                {
                    break;
                }
                last = (x - edge) * side;
            }
            most = std::min(most, last);
        }
        return most;
    };
    const auto zone = [&](s32 side, s32 n)
    {
        const NavNode& at = nav.Nodes()[n];
        const s32 edge = side > 0 ? drill->mX2 + 20 : drill->mX1 - 20;
        const s32 off = (at.mX - edge) * side;
        return at.mHalf == drill->mHalf && !at.mHazard && at.mTrapDoor < 0 && nav.CameraOf(at.mX, at.mY - 5) == cam && off >= cell && off <= std::min(6 * cell, side == mSide ? mReach : reach(side)) && at.mY <= mudY + 10 && at.mY >= mudY - 160;
    };
    if (mSide == 0)
    {
        if (targets.empty())
        {
            return TaskStep::Done();
        }
        const s32 middle = (drill->mX1 + drill->mX2) / 2;
        const s32 first = abe.mX >= middle ? 1 : -1;
        for (s32 side : {first, -first})
        {
            const bool clear = reach(side) >= cell;
            bool place = false;
            for (std::size_t n = 0; clear && !place && n < nav.Nodes().size(); n++)
            {
                place = zone(side, static_cast<s32>(n));
            }
            if (clear && place)
            {
                mSide = side;
                mReach = reach(side);
                break;
            }
        }
        if (mSide == 0)
        {
            return TaskStep::Failed("no side of the drill to call the Mudokons out to");
        }
        bot.Log("Drill#" + std::to_string(mDrill) + " comes down on " + std::to_string(targets.size()) + " Mudokon(s): calling them out to its " + (mSide > 0 ? "right" : "left"));
    }
    const s32 here = bot.AbeNode();
    if (mSaid == 0 && mRounds == 0 && (here < 0 || !zone(mSide, here)))
    {
        if (++mGoes > 3)
        {
            return TaskStep::Failed("couldn't get beside the drill");
        }
        const NavGraph* g = &nav;
        const s32 side = mSide;
        const s32 x1 = drill->mX1;
        const s32 x2 = drill->mX2;
        const bool half = drill->mHalf;
        const s32 y = mudY;
        const s32 most = std::min(6 * cell, mReach);
        mGo = std::make_unique<GoToTask>("beside the drill", [g, side, x1, x2, half, cam, cell, y, most](s32 n)
                                         {
                                             const NavNode& at = g->Nodes()[n];
                                             const s32 edge = side > 0 ? x2 + 20 : x1 - 20;
                                             const s32 off = (at.mX - edge) * side;
                                             return at.mHalf == half && !at.mHazard && at.mTrapDoor < 0 && g->CameraOf(at.mX, at.mY - 5) == cam && off >= cell && off <= most && at.mY <= y + 10 && at.mY >= y - 160;
                                         });
        return Next(bot, "");
    }
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    // All o' ya, follow me, until none is under it; then all o' ya, wait
    if (!targets.empty() && mSaid < 10)
    {
        if (mRounds >= 4)
        {
            return TaskStep::Failed("the Mudokons didn't come out from under the drill");
        }
        switch (mSaid)
        {
            case 0:
                mSaid = 1;
                return TaskStep::Do(Prim::Press(bot.SpeakAll(), 6));
            case 1:
                mSaid = 2;
                return TaskStep::Do(Prim::Wait(15));
            case 2:
                mSaid = 3;
                mFollowed = true;
                return TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
            default:
                mSaid = 0;
                mRounds++;
                return TaskStep::Do(Prim::Wait(40));
        }
    }
    if (!mFollowed)
    {
        return TaskStep::Done();
    }
    if (mSaid < 10)
    {
        mSaid = 10;
    }
    switch (mSaid)
    {
        case 10:
            mSaid = 11;
            return TaskStep::Do(Prim::Press(bot.SpeakAll(), 6));
        case 11:
            mSaid = 12;
            return TaskStep::Do(Prim::Wait(15));
        case 12:
            mSaid = 13;
            return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
        default:
            bot.Log("the Mudokons are out from under Drill#" + std::to_string(mDrill) + ", waiting");
            return TaskStep::Done();
    }
}

} // namespace BotAe
