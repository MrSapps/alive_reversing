#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/Throw.hpp"
#include "BlowMine.hpp"
#include "../../Moves/GoTo.hpp"
#include "RockBombs.hpp"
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

RockBombsTask::~RockBombsTask() = default;

s32 RockBombsTask::GoneCount(const World& world) const
{
    s32 gone = 0;
    for (const u32 id : mBombs)
    {
        const Entity* bomb = world.Find(id);
        gone += !bomb || world.Switch(bomb->mSwitch) != 0 ? 1 : 0;
    }
    return gone;
}

s32 RockBombsTask::ThrowNow(const Bot& bot, bool faceLeft, s32* hitX, s32* hitY)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const BombCycle& bombs = bot.GetBombCycle();
    const bool half = abe.mHalfScale;
    const s32 scale = half ? 2 : 1;
    for (const ThrowSpot::Kind kind : {ThrowSpot::eForward, ThrowSpot::eUp, ThrowSpot::eLob, ThrowSpot::eDown})
    {
        const ThrowArc::Flight flight = ThrowArc::Throw(nav, abe.mX, abe.mY, half, faceLeft, kind);
        for (std::size_t k = 0; k < flight.mPoints.size(); k++)
        {
            const ThrowArc::Point& rock = flight.mPoints[k];
            // (the frame the rock is there: out of the hand kRelease frames after the press, and at the end of each frame
            // after; met on two of the three frames about it, so that a frame out either way still hits)
            const s32 t = kRelease + 1 + static_cast<s32>(k);
            for (const BombCycle::Seen& seen : world.mBombs)
            {
                if (seen.mHalf != half || !bombs.Known(seen.mId))
                {
                    continue;
                }
                s32 meets = 0;
                BombCycle::Box at;
                for (s32 dt = -1; dt <= 1; dt++)
                {
                    if (bombs.At(seen.mId, t + dt, at) && rock.mX >= at.mX1 - 3 && rock.mX <= at.mX2 + 3 && rock.mY >= at.mY1 - 3 && rock.mY <= at.mY2 + 3)
                    {
                        meets++;
                    }
                }
                if (meets < 2 || !bombs.At(seen.mId, t, at))
                {
                    continue;
                }
                // (its blast, and that of each mine by it that goes up with it, well away from him)
                const s32 bx = (at.mX1 + at.mX2) / 2;
                const s32 by = (at.mY1 + at.mY2) / 2;
                // (and of each that goes up with it, one blast setting off the next (MovingBomb::VTakeDamage from an
                // AirExplosion): the lot of them, as far as the chain goes, not only those by the one hit. The Stock Yards'
                // way back, path 4: the four that circle by the way out, hit 190 off him, went up round the circle to the
                // one by him, and he died 40 frames after each throw)
                std::vector<std::pair<s32, s32>> chain{{bx, by}};
                std::vector<bool> taken(world.mBombs.size(), false);
                for (std::size_t c = 0; c < chain.size(); c++)
                {
                    for (std::size_t k = 0; k < world.mBombs.size(); k++)
                    {
                        const BombCycle::Seen& other = world.mBombs[k];
                        BombCycle::Box o;
                        if (taken[k] || other.mId == seen.mId || other.mHalf != half || !bombs.At(other.mId, t, o))
                        {
                            continue;
                        }
                        const s32 ox = (o.mX1 + o.mX2) / 2;
                        const s32 oy = (o.mY1 + o.mY2) / 2;
                        if (std::abs(ox - chain[c].first) <= 80 / scale && std::abs(oy - chain[c].second) <= 80 / scale)
                        {
                            taken[k] = true;
                            chain.push_back({ox, oy});
                        }
                    }
                }
                bool near = false;
                for (const std::pair<s32, s32>& blast : chain)
                {
                    near = near || std::abs(blast.first - abe.mX) + std::abs(blast.second - (abe.mY - 25 / scale)) < kBlastClear / scale;
                }
                if (near)
                {
                    continue;
                }
                if (hitX)
                {
                    *hitX = bx;
                }
                if (hitY)
                {
                    *hitY = by;
                }
                return static_cast<s32>(kind);
            }
        }
    }
    return -1;
}

TaskStep RockBombsTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const BombCycle& bombs = bot.GetBombCycle();
    if (GoneCount(world) >= static_cast<s32>(mBombs.size()))
    {
        // (the blasts die down before he goes on)
        if (mSettle++ < 4)
        {
            return TaskStep::Do(Prim::Wait(10));
        }
        return TaskStep::Done();
    }
    if (mPhase == 2)
    {
        // (down on his knees once the throw is out of his hands, as the way past them waits: the mines go on round him.
        // Stood there to see, he was got some 40 frames after each throw.)
        if (++mWait < 60)
        {
            if (mWait > kRelease + 8 && abe.Settled() && abe.mMove != Move::eCrouch)
            {
                return TaskStep::Do(Prim::Press(Btn::eDown));
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        mPhase = 0;
        if (GoneCount(world) > mGoneBefore)
        {
            bot.Log("the rock set off a flying mine: " + std::to_string(mBombs.size() - static_cast<std::size_t>(GoneCount(world))) + " left");
            mMisses = 0;
        }
        else
        {
            bot.Log("the rock missed the flying mines");
            if (++mMisses >= 4)
            {
                return TaskStep::Failed("the rocks keep missing the flying mines");
            }
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (world.mRocks <= 0 && mPhase == 0)
    {
        return TaskStep::Failed("out of rocks");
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
    const s32 cur = bot.AbeNode();
    if (cur != mNode && mPhase == 0)
    {
        if (++mGoes > 6)
        {
            return TaskStep::Failed("can't get to the cell to throw from");
        }
        mGo = GoToNode(mNode);
        return Next(bot, "");
    }
    // (facing the mines: where they are on the whole, on his screen)
    s32 sum = 0;
    s32 count = 0;
    for (const BombCycle::Seen& seen : world.mBombs)
    {
        if (seen.mHalf == abe.mHalfScale && nav.CameraOf(seen.mX / 256, seen.mY / 256) == nav.CameraOf(abe.mX, abe.mY - 5))
        {
            sum += seen.mX / 256;
            count++;
        }
    }
    if (count == 0)
    {
        if (++mWait > 300)
        {
            return TaskStep::Failed("no flying mine about to throw at");
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    const bool faceLeft = sum / count < abe.mX;
    // (none comes at him while he holds the rock: down on his knees until then, as the way past them waits)
    const s32 clear = GoToTask::MinesClearFor(nav, bombs, mNode, 0, 90);
    if (mPhase == 0)
    {
        if (abe.mFacingLeft != faceLeft)
        {
            return TaskStep::Do(Prim::Face(faceLeft));
        }
        if (clear <= 90)
        {
            if (abe.mMove != Move::eCrouch)
            {
                return TaskStep::Do(Prim::Press(Btn::eDown));
            }
            return TaskStep::Do(Prim::Wait(2));
        }
        if (abe.mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        if (!abe.Settled())
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        // The rock comes to hand over a few frames, and is held there until a mine comes to where it goes
        mPhase = 1;
        mWait = 0;
        return TaskStep::Do(Prim::Wait(8, Btn::eThrow));
    }
    // (phase 1: the rock in his hand. Let go, it is no throw: TrapGrenadeTask)
    s32 hitX = 0;
    s32 hitY = 0;
    // (not with a mine at him before the throw is over: in his box as he throws, which is much wider than as he stands,
    // some 34 behind him and 44 in front, measured at the four that circle by the Stock Yards' way back's exit at 4711, where
    // one came into it 10 frames into the throw, 21 frames clear by his box as he stands)
    GoToTask::Body arm;
    arm.mX = abe.mX;
    arm.mY = abe.mY;
    arm.mHalf = abe.mHalfScale;
    arm.mLeft = abe.mFacingLeft;
    arm.mBack = 36 / (abe.mHalfScale ? 2 : 1);
    arm.mFront = 46 / (abe.mHalfScale ? 2 : 1);
    arm.mUp = 56 / (abe.mHalfScale ? 2 : 1);
    bool armClear = !bombs.Watching(arm.mHalf, GoToTask::BombBody(arm));
    for (s32 t = 0; t <= kRelease + 24 && armClear; t++)
    {
        armClear = !bombs.HitsAnyWait(arm.mHalf, t, GoToTask::BombBody(arm));
    }
    const s32 kind = clear > kRelease + 15 && armClear ? ThrowNow(bot, abe.mFacingLeft, &hitX, &hitY) : -1;
    if (kind < 0)
    {
        if (++mWait > 200 || clear <= 30)
        {
            bot.Log(clear <= 30 ? "a flying mine comes at him with the rock in his hand: down" : "no flying mine came to where a rock goes");
            // (AO: not for ever: three times with no throw that meets one, and it is no place to throw from)
            if (clear > 30 && ++mNoChance >= 3)
            {
                return TaskStep::Failed("no flying mine comes to where a rock goes from here");
            }
            mPhase = 0;
            mWait = 0;
            return TaskStep::Do(Prim::Wait(1));
        }
        return TaskStep::Do(Prim::Wait(1, Btn::eThrow));
    }
    mPhase = 2;
    mWait = 0;
    mKind = kind;
    mGoneBefore = GoneCount(world);
    bot.Log("a rock at the flying mines from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ", throw " + std::to_string(kind) + ", to meet one at " + std::to_string(hitX) + "," + std::to_string(hitY));
    return TaskStep::Do(Prim::Wait(kRelease, Btn::eThrow | Throw::AimBits(static_cast<ThrowSpot::Kind>(kind), abe.mFacingLeft)));
}

} // namespace BotAe
