#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "LeadBelow.hpp"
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

bool LeadBelowTask::SideDone(const NavInput& in, s32 sw, s32 plateX, s32 abeX)
{
    for (const NavFeature& f : in.mFeatures)
    {
        if (f.mKind == FeatureKind::eBarrier && f.mBeam && f.mSwitch == sw && f.mX1 > plateX && abeX <= plateX + 12)
        {
            return false;
        }
    }
    return true;
}

TaskStep LeadBelowTask::Next(Bot& bot, const std::string& lastFailed)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    if (mGo)
    {
        const TaskStep step = mGo->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mGo.reset();
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            // (one cell out of reach now, say behind a wall the Mudokons turned on: the others)
            bot.Log("no way to " + std::to_string(mGoX) + " over the plate: " + step.mWhy);
            mNoWay.insert(mGoX);
            mThere = false;
        }
    }
    else if (!lastFailed.empty())
    {
        return TaskStep::Failed(lastFailed);
    }
    const FollowBelow::Result below = FollowBelow::Find(nav, world, bot.AbeNode());
    const FollowBelow::Plate* plate = nullptr;
    for (const FollowBelow::Plate& p : below.mPlates)
    {
        plate = p.mId == mPlate ? &p : plate;
    }
    if (!plate)
    {
        return TaskStep::Failed("no Mudokons under him that can get to the plate");
    }
    if (mThere)
    {
        // until they have stopped
        std::vector<s32> xs;
        for (const u32 id : below.mMuds)
        {
            const Entity* mud = world.Find(id);
            xs.push_back(mud ? mud->mLiveX : 0);
        }
        mStill = xs == mLastX ? mStill + 1 : 0;
        mLastX = xs;
        if (mStill < 30 && ++mWaited < 400)
        {
            return TaskStep::Do(Prim::Wait(1));
        }
        mThere = false;
        std::sort(xs.begin(), xs.end());
        std::string at;
        for (const s32 x : xs)
        {
            at += " " + std::to_string(x);
        }
        bot.Log("at " + std::to_string(abe.mX) + ": Mudokons at" + at + ", switch " + std::to_string(plate->mSwitch) + " is " + std::to_string(world.Switch(plate->mSwitch)));
    }
    // Done once its switch is right with each of them that can get to it on his side of it: one left the other side
    // goes over as he goes on, and turns it again. (Zulag 13: the one at 2037 by the plate at 2049, which works the
    // wall at 2125 that he was going through.) Those far off are shut away behind a gate.
    bool across = false;
    for (const u32 id : below.mMuds)
    {
        const Entity* mud = world.Find(id);
        across = across || (mud && mud->mLive && std::abs(mud->mLiveX - abe.mX) < 150 && (mud->mLiveX < plate->mX) != (abe.mX < plate->mX));
    }
    // (AE, saving them, the Brewery's Zulag 13, where the way on is up in x: with the Mudokons and him short of the plate of
    // 1937 for the wall at 2012 he went on through it, they went over the plate after him and he died in the wall five
    // times, p20/runs/r8_sv. Past it, as when it went through, with them on it or past it.)
    const bool sideDone = !(bot.IsAe() && bot.SavesMudokons() && world.mBrewery && abe.mPath == 20) || SideDone(nav.Input(), plate->mSwitch, plate->mX, abe.mX);
    if (world.Switch(plate->mSwitch) == mValue && (!across || mTries >= 2 * static_cast<s32>(plate->mFrom.size()) + 8) && sideDone)
    {
        return TaskStep::Done();
    }
    // The cells over it (he gets there the way GoTo finds: over his own plates by a hop where they would shut his way)
    std::vector<s32> cells;
    for (const s32 cell : plate->mFrom)
    {
        // (not one with a plate of his own: stood on, it is set too. Zulag 13: the one at 1550,1120 shut the
        // door at 1700 ahead of him and the one at 1600 under him, which the Mudokons go through.)
        const NavNode& node = nav.Nodes()[cell];
        bool own = false;
        for (const Entity& e : world.mEntities)
        {
            own = own || (e.mKind == EntityKind::eFootSwitch && !e.mGone && e.mHalf == node.mHalf && std::abs(e.mY2 - node.mY) <= 30 && std::abs(e.CentreX() - node.mX) <= 12);
        }
        // (nor one in a barrier or, an electric wall, next to it: the cell by it is in its reach, and the Mudokons
        // turn it on. Zulag 13: five deaths at 2112 by the wall at 2125. Nor one there was no way to.)
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            const s32 reach = f.mBeam ? 12 + NavGraph::GridStep(node.mHalf) : 12;
            own = own || (f.mKind == FeatureKind::eBarrier && f.mHalf == node.mHalf && std::abs(f.mY2 - node.mY) <= 40 && node.mX >= f.mX1 - reach && node.mX <= f.mX2 + reach);
        }
        if (!own && mNoWay.count(node.mX) == 0)
        {
            cells.push_back(node.mX);
        }
    }
    const s32 n = static_cast<s32>(cells.size());
    if (cells.empty() || mTries >= 2 * n + 16)
    {
        return TaskStep::Failed("the Mudokons under him didn't leave switch " + std::to_string(plate->mSwitch) + " at " + std::to_string(mValue));
    }
    // To and fro over the cells there are, a cell at a time. Then, where they stand bunched up short of it (they stop
    // where the first does), off the way they are and back to the far side of it, for them to come at a run and
    // slide on over. (Zulag 13: all five at 1537 with him at 1587, two cells off the plate at 1550 and the door at
    // 1600 in his way.)
    s32 x = 0;
    if (mTries < 2 * n)
    {
        const s32 k = mTries % (2 * n);
        x = cells[k < n ? k : 2 * n - 1 - k];
    }
    else
    {
        std::vector<s32> xs;
        for (const u32 id : below.mMuds)
        {
            const Entity* mud = world.Find(id);
            if (mud && mud->mLive)
            {
                xs.push_back(mud->mLiveX);
            }
        }
        std::sort(xs.begin(), xs.end());
        s32 side = xs.empty() || xs[xs.size() / 2] < plate->mX ? 1 : -1;
        // (AE, saving them, the Brewery's Zulag 13: most of them stood on it, one holding it down for the rest (a foot switch
        // works for the first on it only): off it the way that is open, not into the electric wall it works. Four at
        // 1937 on the plate of 119 for the wall at 2012, he went 1887..1962 for 2,000 frames and gave up, p20/runs/r6_sv.)
        if (!xs.empty() && bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && abe.mPath == 20 && std::abs(xs[xs.size() / 2] - plate->mX) <= 12)
        {
            s32 open = 0;
            for (const s32 dir : {1, -1})
            {
                const s32 from = dir > 0 ? cells.front() : cells.back();
                const s32 nx = from - dir * NavGraph::GridStep(abe.mHalfScale);
                bool stop = nav.NodeAt(nx, abe.mY, abe.mHalfScale, 10) < 0;
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    const s32 reach = f.mBeam ? 12 + NavGraph::GridStep(abe.mHalfScale) : 12;
                    stop = stop || (f.mKind == FeatureKind::eBarrier && f.mHalf == abe.mHalfScale && std::abs(f.mY2 - abe.mY) <= 40 && nx >= f.mX1 - reach && nx <= f.mX2 + reach);
                }
                open = !stop && open == 0 ? dir : open;
            }
            side = open != 0 ? open : side;
        }
        if ((mTries - 2 * n) % 2 == 0)
        {
            // (as far as 250 that way with nothing between that he would set or that would stop him: what the
            // Mudokons go over on the way sets things too. Zulag 13: back over his plate at 1425 it turned on
            // the wall at 1375.)
            const s32 from = side > 0 ? cells.front() : cells.back();
            x = from;
            for (s32 step = 1; step <= 10; step++)
            {
                const s32 nx = from - side * step * NavGraph::GridStep(abe.mHalfScale);
                const s32 node = nav.NodeAt(nx, abe.mY, abe.mHalfScale, 10);
                if (node < 0 || std::abs(nav.Nodes()[node].mX - nx) > 5 || std::abs(nx - plate->mX) > 250 || mNoWay.count(nx) != 0)
                {
                    break;
                }
                bool stop = false;
                for (const Entity& e : world.mEntities)
                {
                    stop = stop || (e.mKind == EntityKind::eFootSwitch && !e.mGone && e.mHalf == abe.mHalfScale && std::abs(e.mY2 - abe.mY) <= 30 && std::abs(e.CentreX() - nx) <= 12);
                }
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    // (an electric wall's reach is a cell more, as above: Zulag 13, out to 2112 by the wall at 2125)
                    const s32 reach = f.mBeam ? 12 + NavGraph::GridStep(abe.mHalfScale) : 12;
                    stop = stop || (f.mKind == FeatureKind::eBarrier && f.mHalf == abe.mHalfScale && std::abs(f.mY2 - abe.mY) <= 40 && nx >= f.mX1 - reach && nx <= f.mX2 + reach);
                }
                if (stop)
                {
                    break;
                }
                x = nx;
            }
        }
        else
        {
            x = side > 0 ? cells.back() : cells.front();
        }
    }
    mTries++;
    mThere = true;
    mWaited = 0;
    mStill = 0;
    mLastX.clear();
    if (std::abs(x - abe.mX) <= 5)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    mGo = GoToTask::To(bot, x, abe.mY, abe.mHalfScale);
    mGoX = x;
    return Next(bot, "");
}

} // namespace BotAe
