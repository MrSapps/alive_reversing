#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "SackHop.hpp"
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

SackHopTask::~SackHopTask() = default;

TaskStep SackHopTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (mEdge < 0 || mEdge >= static_cast<s32>(nav.Edges().size()))
    {
        return TaskStep::Failed("no such edge");
    }
    const NavEdge& e = nav.Edges()[mEdge];
    if (mThrowAway && mHopped)
    {
        // (the throw's second press, then until the rock is out of his hand)
        if (mFrames++ == 0)
        {
            // (up, the high arc that comes down a few cells off: into the drop below, by where the sack's rock lies, where it is
            // picked up with it. Thrown forward, it flew on past that floor and was lost.)
            return TaskStep::Do(Prim::Wait(6, Btn::eThrow | Btn::eUp));
        }
        if (bot.GetWorld().mRocks < mRocksBefore || mFrames > 40)
        {
            return TaskStep::Done();
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    if (mHopped)
    {
        // (down on the floor below: done, the rock is picked up from there)
        const s32 at = bot.AbeNode();
        if (abe.Settled() && at >= 0 && at != e.mFrom)
        {
            return TaskStep::Done();
        }
        if (++mFrames > 120)
        {
            return TaskStep::Failed("never came down from the hop into the sack");
        }
        return TaskStep::Do(Prim::Wait(2));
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
    // (AO: not into the way of a flying mine: the walk up to the floor's end and the hop and fall after it, all clear,
    // waited for at a cell back along the floor that no mine comes to. The Stock Yards' way back, path 4: the alarm's flying
    // mine comes round by the sack, 3538,320 on its lap; hopped into as it came, he died in the air at 3517,313, and waiting
    // at 3487 he was in its way himself.)
    // (the throw down for the sack timed too, from that cell back: the throw and the step back off the floor's end after it
    // clear of the mine, 70 frames at its end. Thrown untimed, he stood on at 3487 after it and the alarm's mine came round onto him,
    // six times, the stock-up was given up and he left for path 3 with one rock.)
    const BombCycle& bombs = bot.GetBombCycle();
    const bool timed = !bot.IsAe() && bombs.Any();
    const s32 dwell = mThrowAway ? 70 : 0;
    if (timed && mSafe == -2)
    {
        mSafe = -1;
        std::vector<s32> walks;
        s32 cur = e.mFrom;
        for (s32 k = 0; k < 8 && mSafe < 0; k++)
        {
            s32 edge = -1;
            for (s32 i = 0; i < static_cast<s32>(nav.Edges().size()) && edge < 0; i++)
            {
                const NavEdge& w = nav.Edges()[i];
                edge = w.mKind == EdgeKind::eWalk && w.mTo == cur && w.mLeft == e.mLeft ? i : -1;
            }
            if (edge < 0)
            {
                break;
            }
            walks.insert(walks.begin(), edge);
            cur = nav.Edges()[edge].mFrom;
            bool duck = false;
            if (GoToTask::BombStop(nav, bombs, cur, duck) && !duck)
            {
                mSafe = cur;
                mWay = walks;
                if (!mThrowAway)
                {
                    mWay.push_back(mEdge);
                }
            }
        }
    }
    const bool fromSafe = timed && mSafe >= 0 && !mCommitted;
    const s32 target = fromSafe ? mSafe : e.mFrom;
    if (bot.AbeNode() != target)
    {
        if (++mGoes > 6)
        {
            return TaskStep::Failed("can't get to where the hop into the sack sets off");
        }
        mGo = GoToNode(target);
        return Next(bot, "");
    }
    if (fromSafe)
    {
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        // (and the hop's flight over the sack's mouth, or the throw where he stands, clear of a mine whatever it waits at a
        // stopper on its way: the Stock Yards' way back, path 4, the alarm's mine waits by the sack at 3550,307 a random while.
        // Worked out to have gone on, he hopped from 3487 into it at 3558,315, and that death had the stock-up given up.)
        bool flightClear = true;
        {
            const NavNode& from = nav.Nodes()[e.mFrom];
            const s32 sc = from.mHalf ? 2 : 1;
            const s32 reach = mThrowAway ? 0 : (e.mLeft ? -100 : 100) / sc;
            const BombCycle::Box box{std::min(from.mX, from.mX + reach) - 20 / sc, from.mY - 70 / sc, std::max(from.mX, from.mX + reach) + 20 / sc, from.mY + 40 / sc};
            const s32 walks = static_cast<s32>(mWay.size()) - (mThrowAway ? 0 : 1);
            const s32 start = 2 + 17 + 9 * std::max(0, walks - 1);
            const s32 span = mThrowAway ? 70 : 45;
            for (s32 f = start; f <= start + span && flightClear; f++)
            {
                flightClear = !bombs.HitsAnyWait(from.mHalf, f, box);
            }
        }
        if ((!GoToTask::BombsClear(nav, bombs, mWay, mWay.size(), false, 0, 0, false, -1, dwell) || !flightClear) && ++mBombWaits < 1200)
        {
            if (mBombWaits == 1)
            {
                bot.Log("a flying mine comes by the rock sack: waiting at " + std::to_string(nav.Nodes()[mSafe].mX) + " till the way and the hop into it are clear");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        mCommitted = true;
        return TaskStep::Do(Prim::MoveTo(nav.Nodes()[e.mFrom].mX, Gait::eWalk));
    }
    if (abe.mFacingLeft != e.mLeft)
    {
        return TaskStep::Do(Prim::Face(e.mLeft));
    }
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(2));
    }
    // (no such cell: waited for where the hop sets off)
    if (timed && !mThrowAway && mSafe < 0 && !GoToTask::BombsClear(nav, bombs, std::vector<s32>{mEdge}, 1, false, 0) && ++mBombWaits < 600)
    {
        if (mBombWaits == 1)
        {
            bot.Log("a flying mine comes by the rock sack: waiting to hop into it");
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    mHopped = true;
    if (mThrowAway)
    {
        if (bot.GetWorld().mRocks <= 0)
        {
            return TaskStep::Done();
        }
        mRocksBefore = bot.GetWorld().mRocks;
        bot.Log("throwing a rock down off " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + " for the sack to give again");
        return TaskStep::Do(Prim::Wait(8, Btn::eThrow));
    }
    bot.Log("hopping into the rock sack off " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY));
    bot.NoteSackHop();
    if (e.mKind == EdgeKind::eRunJump)
    {
        return TaskStep::Do(Prim::Wait(12, Btn::eRun | Btn::eHop | (e.mLeft ? Btn::eLeft : Btn::eRight)));
    }
    return TaskStep::Do(Prim::Press(Btn::eHop));
}

} // namespace BotAe
