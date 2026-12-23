#include <cmath>
#include "../TaskBase.hpp"
#include "BlowMine.hpp"
#include "../../Moves/GoTo.hpp"
#include "GrenadeOrb.hpp"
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

namespace Bot {

GrenadeOrbTask::~GrenadeOrbTask() = default;

TaskStep GrenadeOrbTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const Entity* orb = world.Find(mOrb);
    if (!orb)
    {
        return TaskStep::Failed("no such entity");
    }
    if (orb->mGone)
    {
        // Let the blast die down, and up off his knees
        if (mSettle++ < 4)
        {
            return TaskStep::Do(Prim::Wait(10));
        }
        if (abe.mMove == Move::eCrouch)
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        bot.Log("the grenade got SecurityOrb#" + std::to_string(mOrb));
        return TaskStep::Done();
    }
    if (mPhase == 2)
    {
        mWait += 5;
        // (not where down is the way down off the end of a ledge: he would hang there in sight. The Barracks'
        // path 7, at 537,100: shot on his way down it by the Slig the grenade was for.)
        bool edge = false;
        for (const NavEdge& e : nav.Edges())
        {
            edge = edge || (e.mFrom == bot.AbeNode() && e.mKind == EdgeKind::eHoistDown);
        }
        if (abe.mMove == Move::eIdle && !edge)
        {
            return TaskStep::Do(Prim::Press(Btn::eDown));
        }
        if (mWait < 130)
        {
            return TaskStep::Do(Prim::Wait(5));
        }
        bot.Log("the grenade did not get SecurityOrb#" + std::to_string(mOrb));
        return TaskStep::Failed("the grenade missed");
    }
    if (world.mRocks <= 0 && mPhase == 0)
    {
        return TaskStep::Failed("no grenade");
    }
    if (mPhase == 1)
    {
        mPhase = 2;
        mWait = 0;
        return TaskStep::Do(Prim::Wait(6, Btn::eThrow | BlowMineTask::AimBits(mKind, abe.mFacingLeft)));
    }
    TaskStep step;
    if (!RunGo(mGo, bot, lastFailed, step))
    {
        return step;
    }
    if (step.mKind == TaskStep::Kind::eFailed && mGoNode >= 0)
    {
        mNoWay.push_back(mGoNode);
    }
    const s32 cur = bot.AbeNode();
    if (cur < 0 || abe.mMove == Move::eHang)
    {
        if (++mLost > 60)
        {
            return TaskStep::Failed("off the nav graph");
        }
        return TaskStep::Do(abe.mMove == Move::eHang ? Prim::Press(Btn::eUp) : Prim::Wait(4));
    }
    mLost = 0;
    const Domain::OrbShot* shot = nullptr;
    const std::vector<Domain::OrbTarget> targets = Domain::OrbTargets(nav.Input(), world, &nav);
    const std::vector<s32> regions = nav.Regions();
    const s32 want = mFrom >= 0 && mFrom < static_cast<s32>(regions.size()) ? regions[mFrom] : -1;
    s32 node = -1;
    s32 best = 0;
    const Domain::OrbTarget* target = nullptr;
    for (const Domain::OrbTarget& t : targets)
    {
        if (t.mOrb != mOrb)
        {
            continue;
        }
        target = &t;
        // The cell to throw from: on the stretch of floor planned, where he isn't seen first, the nearest
        for (const Domain::OrbShot& s : t.mShots)
        {
            const s32 n = nav.NodeAt(s.mX, s.mY, orb->mHalf, 12);
            if (n < 0 || (want >= 0 && regions[n] != want) || std::find(mNoWay.begin(), mNoWay.end(), n) != mNoWay.end())
            {
                continue;
            }
            // (AO: not a cell at a screen's edge, where the next screen's camera takes him on over it if there is another
            // cell to throw from: Zulag 3's Door #3, path 7, SecurityOrb#2007 from 1262,317. Sent there from 1314, he walked
            // over the edge into 615 and back, to and fro for 2000 frames before the task was given up.)
            const s32 local = nav.Nodes()[n].mX - (nav.Nodes()[n].mX >= 0 ? nav.Nodes()[n].mX / 1024 : (nav.Nodes()[n].mX - 1023) / 1024) * 1024;
            const bool atEdge = !nav.Input().mIsAe && (local < 256 || local > 624);
            const s32 score = (s.mHidden ? 0 : 100000) + (atEdge ? 50000 : 0) + std::abs(s.mX - abe.mX) + std::abs(s.mY - abe.mY);
            if (node < 0 || score < best)
            {
                node = n;
                best = score;
                shot = &s;
            }
        }
    }
    if (!shot)
    {
        return TaskStep::Failed("nowhere to throw a grenade at the orb from");
    }
    if (cur != node)
    {
        mGoNode = node;
        mGo = GoToNode(node);
        return Next(bot, "");
    }
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(2));
    }
    if (abe.mMove == Move::eCrouch)
    {
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    if (abe.mFacingLeft != shot->mFaceLeft)
    {
        return TaskStep::Do(Prim::Face(shot->mFaceLeft));
    }
    // (AO: a moving bomb, waited for at its stopper: there, still, it waits 30 frames at least, and the grenade's flight is
    // timed to that)
    // (AO: and timed by where the mine is worked out to be: the grenade goes off some 90 frames from the first press of
    // throw (held, then thrown, then its flight), and a mine waits at its stopper 30 to 60. So the press is when it is to
    // come to the stopper and be 15 frames into its wait as the grenade goes off. Zulag 3's Door #2, path 5: pressed as
    // the mine of 533,699 sat there, it had gone on 40 frames later, and the grenade went off where it had been.)
    if (target && target->mBomb && !nav.Input().mIsAe)
    {
        const BombCycle& bombs = bot.GetBombCycle();
        const s32 fuse = 8 + 6 + ThrowArc::kFuse;
        s32 arrive = -1;
        for (const BombCycle::Seen& b : world.mBombs)
        {
            bool wasThere = true;
            for (s32 t = 0; t <= 400 && arrive < 0; t++)
            {
                BombCycle::Box box;
                if (!bombs.At(b.mId, t, box))
                {
                    break;
                }
                const bool there = std::abs((box.mX1 + box.mX2) / 2 - target->mBombX) <= 10 && std::abs(box.mY2 - target->mBombY) <= 14;
                // (a coming to it, not the stay it is in now: that ends before the grenade can be there)
                if (there && !wasThere && t >= fuse - 15)
                {
                    arrive = t;
                }
                wasThere = there;
            }
        }
        // (and nothing comes to where he stands the while: his box as he throws reaches some 32 to a side)
        GoToTask::Body stance;
        stance.mX = abe.mX;
        stance.mY = abe.mY;
        stance.mHalf = abe.mHalfScale;
        stance.mBack = 32;
        stance.mFront = 32;
        stance.mUp = 55;
        bool safe = true;
        for (s32 t = 0; t <= fuse + 5 && safe; t++)
        {
            safe = !bombs.HitsAnyWait(stance.mHalf, t, GoToTask::BombBody(stance));
        }
        if (arrive < 0 || arrive + 15 - fuse > 0 || !safe)
        {
            if (++mBombWaits > 900)
            {
                return TaskStep::Failed("the moving bomb never came to its stopper with time for the grenade");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    else if (target && target->mBomb)
    {
        bool there = false;
        for (const BombCycle::Seen& b : world.mBombs)
        {
            const s32 bx = b.mX / 256;
            const s32 by = b.mY / 256;
            if (std::abs(bx - target->mBombX) <= 25 && std::abs(by - target->mBombY) <= 25)
            {
                there = bx == mBombLastX && by == mBombLastY;
                mBombLastX = bx;
                mBombLastY = by;
            }
        }
        if (!there)
        {
            if (++mBombWaits > 900)
            {
                return TaskStep::Failed("the moving bomb never stopped there");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    mPhase = 1;
    mKind = shot->mKind;
    bot.Log(std::string(target && target->mBomb ? "a grenade for the moving bomb #" : "a grenade for SecurityOrb#") + std::to_string(mOrb) + " (at " + std::to_string(orb->mX1) + "," + std::to_string(orb->mY1) + "): from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ", throw " + std::to_string(static_cast<s32>(mKind)) + " held " + std::to_string(shot->mHold) + " frames, to go off at " + std::to_string(shot->mAtX) + "," + std::to_string(shot->mAtY));
    return TaskStep::Do(Prim::Wait(8 + shot->mHold, Btn::eThrow));
}

} // namespace Bot
