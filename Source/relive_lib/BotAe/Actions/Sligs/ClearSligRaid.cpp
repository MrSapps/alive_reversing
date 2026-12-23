#include <cmath>
#include "../TaskBase.hpp"
#include "ClearSlig.hpp"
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

TaskStep ClearSligTask::Sortie(Bot& bot, const std::string& lastFailed, s32 x, s32 y, bool half)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    // None of that floor's Sligs on its screen or about to be, and one just gone
    bool clear = true;
    bool gone = false;
    for (const SligAt& slig : world.mSligs)
    {
        const s32 about = SligAbout(nav, slig, x, y, half);
        clear = clear && (about == 0 || about == 3);
        gone = gone || about == 3;
    }
    bot.Dash(abe.mFrame + 3);
    const auto giveUp = [&](const std::string& why)
    {
        bot.Log("no sortie: " + why);
        mSortie = 0;
        mGaveUp = true;
        mGo.reset();
        mInner = mMake();
        return mInner->Next(bot, "");
    };
    const NavNode& haven = nav.Nodes()[mSortieNode];
    if (mSortie == 1)
    {
        if (!mGo)
        {
            // A place the thing itself opens the way to is where he goes after it, not before
            std::vector<s32> way;
            if (bot.AbeNode() < 0 || !nav.FindPath(bot.AbeNode(), mSortieNode, bot.EdgeCostFn(), way))
            {
                mSortie = 3;
                mInner = mMake();
                return Sortie(bot, "", x, y, half);
            }
            mGo = GoToNode(mSortieNode);
        }
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            // (no way there as things are, found only on the way: as above. The Barracks' first path, whose
            // ledge over the lever is behind the gate the lever opens: given up, he went out at a sneak.)
            if (step.mFail == FailWhy::eNoRoute)
            {
                mSortie = 3;
                mGo.reset();
                mInner = mMake();
                return Sortie(bot, "", x, y, half);
            }
            return giveUp(step.mWhy);
        }
        mSortie = 2;
        mSortieWaits = 0;
        bot.Log("out of sight at " + std::to_string(haven.mX) + "," + std::to_string(haven.mY) + ": until the Slig has walked off the screen");
    }
    if (mSortie == 2)
    {
        // Or, with a Slig that never leaves the screen: as it turns its back on where he waits, which is when it
        // is longest before it looks that way again. (FeeCo's Executive Offices: "When the top Slig turns away,
        // sneak ahead one step, pull the lever, turn and sneak back one step, all before he turns back around".
        // Waited for to leave, it never did, and the lever pulled then was pulled under its eyes.)
        bool backs = true;
        bool any = false;
        const s32 havenX = nav.Nodes()[mSortieNode].mX;
        // (a thing that shuts an open gate of that floor: with every one of them on the far side of the gate from
        // it, walking away. "All while the Sligs are at the left side, raising a slamdoor to prevent them from
        // shooting you.")
        bool gated = false;
        s32 gateX = 0;
        const Entity* thing = world.Find(mEntity);
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (thing && f.mKind == FeatureKind::eBarrier && f.mSolid && !f.mBeam && !f.mStartClosed && f.mSwitch > 1 && f.mSwitch == thing->mSwitch && f.mHalf == half && std::abs(f.mY1 - y) <= 30)
            {
                gated = true;
                gateX = (f.mX1 + f.mX2) / 2;
            }
        }
        for (const SligAt& slig : world.mSligs)
        {
            const s32 about = SligAbout(nav, slig, x, y, half);
            if (about == 1 && gated)
            {
                any = true;
                backs = backs && slig.mMotion == 2 && (slig.mX - gateX) * (x - gateX) < 0 && slig.mFacingLeft == (slig.mX < gateX) && std::abs(slig.mX - gateX) >= 20;
            }
            else if (about == 1)
            {
                any = true;
                backs = backs && slig.mMotion != 5 && slig.mFacingLeft == (slig.mX < havenX);
            }
            else if (about == 2)
            {
                backs = false;
            }
        }
        const bool turned = any && backs && mSortieFaced >= 0 && static_cast<s32>(abe.mFrame) - mSortieFaced <= 4;
        if (any && !backs)
        {
            mSortieFaced = static_cast<s32>(abe.mFrame);
        }
        if (turned)
        {
            clear = true;
            gone = true;
            bot.Log("the Slig has turned its back: out now");
        }
        if (!clear || !gone)
        {
            if (++mSortieWaits > 3000)
            {
                return giveUp("the Slig never left the screen");
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        mSortie = 3;
        mInner = mMake();
        bot.Log("the Slig is off the screen: out for " + mInner->Name());
        TaskStep step = mInner->Next(bot, "");
        if (step.mKind != TaskStep::Kind::eDone)
        {
            return step;
        }
    }
    if (mSortie == 3)
    {
        TaskStep step = mInner->Next(bot, lastFailed);
        if (step.mKind != TaskStep::Kind::eDone)
        {
            return step;
        }
        mSortie = 4;
        mGo = GoToNode(mSortieNode);
        TaskStep back;
        if (!RunGo(mGo, bot, "", back))
        {
            return back;
        }
    }
    if (mSortie == 4)
    {
        TaskStep step;
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
    }
    // (back or not: the thing is used)
    mSortie = 5;
    return TaskStep::Done();
}

const Entity* ClearSligTask::NextTeleporter(const NavGraph& nav, const World& world, s32 x1, s32 x2, s32 y, bool half, const std::vector<s32>& seen, const Entity** dest)
{
    for (const Entity& t : world.mEntities)
    {
        if (t.mKind != EntityKind::eTeleporter || t.mHalf != half || std::abs(t.mY2 - y) > 30 || t.CentreX() < x1 - 15 || t.CentreX() > x2 + 15)
        {
            continue;
        }
        // (AE, saving them: one a lever works. One its plate works is no way on for a Slig: the plate is Abe's only. Bonewerkz'
        // Secret 22, the plate of 962,359.)
        bool lever = !(nav.Input().mIsAe && nav.Input().mSaves);
        for (const Entity& l : lever ? NoneOf<Entity>() : world.mEntities)
        {
            lever = lever || (l.mKind == EntityKind::eLever && l.mSwitch == t.mSwitch && t.mSwitch > 1 && l.mHalf == t.mHalf && std::abs(l.mY2 - t.mY2) <= 30);
        }
        if (!lever)
        {
            continue;
        }
        for (const Entity& d : world.mEntities)
        {
            if (d.mKind != EntityKind::eTeleporter || &d == &t || d.mCamera != t.mInputs[0] || d.mInputs[1] != t.mInputs[2])
            {
                continue;
            }
            const s32 line = LineAt(nav, d.CentreX(), d.mY2, d.mHalf);
            if (line >= 0 && std::find(seen.begin(), seen.end(), line) == seen.end())
            {
                if (dest)
                {
                    *dest = &d;
                }
                return &t;
            }
        }
    }
    return nullptr;
}

s32 ClearSligTask::RaidDrop(const NavGraph& nav, const World& world, s32 line, const std::vector<s32>& seen)
{
    if (!nav.Input().mIsAe || !nav.Input().mSaves || line < 0)
    {
        return -1;
    }
    for (std::size_t i = 0; i < nav.Edges().size(); i++)
    {
        const NavEdge& e = nav.Edges()[i];
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        if (e.mKind != EdgeKind::eFall || e.mHung || e.mWell >= 0 || from.mLine != line || to.mHalf != from.mHalf || to.mY <= from.mY + 30 ||
            std::find(seen.begin(), seen.end(), to.mLine) != seen.end())
        {
            continue;
        }
        s32 x1 = to.mX;
        s32 x2 = to.mX;
        for (const NavNode& n : nav.Nodes())
        {
            if (n.mLine == to.mLine)
            {
                x1 = std::min(x1, n.mX);
                x2 = std::max(x2, n.mX);
            }
        }
        std::vector<s32> on = seen;
        on.push_back(to.mLine);
        if (NextTeleporter(nav, world, x1, x2, to.mY, to.mHalf, on, nullptr))
        {
            return static_cast<s32>(i);
        }
    }
    return -1;
}

bool ClearSligTask::RaidFromHere(const NavGraph& nav, const World& world, const SligAt& me)
{
    const s32 line = LineAt(nav, me.mX, me.mY, me.mHalf);
    if (line < 0)
    {
        return false;
    }
    s32 x1 = me.mX;
    s32 x2 = me.mX;
    for (const NavNode& n : nav.Nodes())
    {
        if (n.mLine == line && n.mHalf == me.mHalf)
        {
            x1 = std::min(x1, n.mX);
            x2 = std::max(x2, n.mX);
        }
    }
    // (by a drop only for sad ones: Secret 22's, kept on the top floor of 537..787 under the orb of 425,317)
    const bool byTele = NextTeleporter(nav, world, x1, x2, me.mY, me.mHalf, {line}, nullptr) != nullptr;
    if (!byTele && RaidDrop(nav, world, line, {line}) < 0)
    {
        return false;
    }
    for (const Entity& slig : world.mEntities)
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mState == 1 || slig.mSwitch > 1 || (me.mId != 0 && slig.mId == me.mId) || slig.mBeatMax <= slig.mBeatMin)
        {
            continue;
        }
        const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
        const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
        const s32 cam = nav.CameraOf(sx, sy - 5);
        if (nav.CameraOf(slig.mBeatMin, sy - 5) != cam || nav.CameraOf(slig.mBeatMax, sy - 5) != cam)
        {
            continue;
        }
        bool orb = false;
        for (const Entity& o : world.mEntities)
        {
            orb = orb || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && nav.CameraOf(o.mX1, o.mY1) == cam);
        }
        for (const Entity& mud : orb ? world.mEntities : NoneOf<Entity>())
        {
            const s32 mx = mud.mLive ? mud.mLiveX : mud.CentreX();
            const s32 my = mud.mLive ? mud.mLiveY : mud.mY2;
            if (mud.mKind == EntityKind::eMudokon && !mud.mGone && mud.mHalf == slig.mHalf && std::abs(my - sy) <= 45 && std::abs(mx - sx) < 450 && nav.CameraOf(mx, my - 5) == cam &&
                (byTele || mud.mSad))
            {
                return true;
            }
        }
    }
    return false;
}

bool ClearSligTask::FindRaid(Bot& bot, std::function<bool(s32)>& spot) const
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    for (const Entity& e : world.mEntities)
    {
        // (one from a spawner isn't there to be taken over until its screen has been seen)
        if (e.mKind != EntityKind::eSlig || e.mGone || e.mSwitch > 0)
        {
            continue;
        }
        const s32 x = e.CentreX();
        const s32 y = e.mY2;
        const s32 cam = nav.CameraOf(x, y - 5);
        bool orb = false;
        for (const Entity& o : world.mEntities)
        {
            orb = orb || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && nav.CameraOf(o.mX1, o.mY1) == cam);
        }
        const s32 line = LineAt(nav, x, y, e.mHalf);
        if (orb || line < 0)
        {
            continue;
        }
        s32 x1 = x;
        s32 x2 = x;
        for (const NavNode& n : nav.Nodes())
        {
            if (n.mLine == line && n.mHalf == e.mHalf)
            {
                x1 = std::min(x1, n.mX);
                x2 = std::max(x2, n.mX);
            }
        }
        if (!NextTeleporter(nav, world, x1, x2, y, e.mHalf, {line}, nullptr))
        {
            continue;
        }
        const NavGraph* graph = &nav;
        spot = [graph, cam, y](s32 n)
        {
            const NavNode& node = graph->Nodes()[n];
            return std::abs(node.mY - y) > 45 && graph->CameraOf(node.mX, node.mY - 5) == cam;
        };
        std::vector<s32> way;
        if (bot.AbeNode() >= 0 && nav.FindPath(bot.AbeNode(), spot, bot.EdgeCostFn(), way))
        {
            bot.Log("a Slig at " + std::to_string(x) + "," + std::to_string(y) + " can be taken over and has a teleporter on its floor: going for it");
            return true;
        }
    }
    return false;
}

TaskStep ClearSligTask::RaidStep(Bot& bot, const SligAt& me)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const s32 grid = NavGraph::GridStep(me.mHalf);
    const s32 line = LineAt(nav, me.mX, me.mY, me.mHalf);
    if (line < 0 || mPullWait > 0)
    {
        // Between teleporters, or off the cells for a moment
        mPullWait = std::max(0, mPullWait - 4);
        return TaskStep::Do(Prim::Wait(4));
    }
    if (line != mRaidLine)
    {
        mRaidLine = line;
        mRaidLines.push_back(line);
        mFloorFrames = 0;
        mPullTries = 0;
        mHitWait = 0;
        mRaidCams.clear();
        mRaidHome = nav.CameraOf(me.mX, me.mY - 5);
        bot.Log("the Slig is on the floor at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + (me.mHalf ? " behind" : ""));
    }
    s32 x1 = me.mX;
    s32 x2 = me.mX;
    for (const NavNode& n : nav.Nodes())
    {
        if (n.mLine == line && n.mHalf == me.mHalf)
        {
            x1 = std::min(x1, n.mX);
            x2 = std::max(x2, n.mX);
        }
    }
    // (AE, saving them: the stretch of that floor it can walk, not all of it. Bonewerkz' Secret 22: the floor of 460 runs
    // under three screens with a wall at 787 between the second and the third; taken over at 987, the Slig walked into that
    // wall for the teleporter of 512 for 11,000 frames.)
    const s32 start = bot.IsAe() && bot.SavesMudokons() ? nav.NodeAt(me.mX, me.mY, me.mHalf) : -1;
    if (start >= 0)
    {
        // (by its walks, and over a screen's edge to the next cell of the floor on the next screen)
        std::vector<s32> todo{start};
        std::set<s32> seen{start};
        x1 = x2 = nav.Nodes()[start].mX;
        while (!todo.empty())
        {
            const s32 at = todo.back();
            todo.pop_back();
            const NavNode& an = nav.Nodes()[at];
            x1 = std::min(x1, an.mX);
            x2 = std::max(x2, an.mX);
            for (s32 k = 0; k < an.mEdgeCount; k++)
            {
                const NavEdge& e = nav.Edges()[an.mFirstEdge + k];
                if (e.mKind == EdgeKind::eWalk && nav.Nodes()[e.mTo].mLine == line && seen.insert(e.mTo).second)
                {
                    todo.push_back(e.mTo);
                }
            }
            for (s32 i = 0; i < static_cast<s32>(nav.Nodes().size()); i++)
            {
                const NavNode& n = nav.Nodes()[i];
                if (n.mLine == line && n.mHalf == an.mHalf && std::abs(n.mX - an.mX) <= grid + 6 && nav.CameraOf(n.mX, n.mY - 5) != nav.CameraOf(an.mX, an.mY - 5) && seen.insert(i).second)
                {
                    todo.push_back(i);
                }
            }
        }
    }
    mFloorFrames += 4;

    // What there is to shoot from this floor: on it, or in front of it
    bool have = false;
    bool inFront = false;
    s32 targetX = 0;
    bool hitOne = false;
    const SligAt* takenSlig = nullptr;
    if (mFloorFrames < 2400)
    {
        const auto take = [&](s32 x, bool front, const SligAt* slig = nullptr)
        {
            if (!have || std::abs(x - me.mX) < std::abs(targetX - me.mX))
            {
                have = true;
                inFront = front;
                targetX = x;
                takenSlig = slig;
            }
        };
        for (const SligAt& s : world.mSligs)
        {
            if (s.mPossessed)
            {
                continue;
            }
            // (AE: one hit already, shaking (Slig's Motion_37_Possess, the same motion) or falling to bits (Motion_44_Smash),
            // is no target: a shot out of the screen leaves out one in Motion_37 (Bullet::ShootObject) and takes the next
            // nearest. The Mines' path 1: the Slig of 3187 hit, the shots after went to #33006 lying by it, and it died.)
            if (nav.Input().mIsAe && (s.mMotion == 37 || s.mMotion == 44))
            {
                hitOne = hitOne || (std::abs(s.mY - me.mY) < 120 && s.mX >= x1 - 450 && s.mX <= x2 + 450);
                continue;
            }
            if (s.mHalf == me.mHalf && std::abs(s.mY - me.mY) <= 45 && s.mX >= x1 - 25 && s.mX <= x2 + 25)
            {
                // (AE, saving them: one on its own screen only. Bonewerkz' Secret 22: the floor of 460 runs under three
                // screens, and the Slig taken over at 987 walked left for the one of the next screen into the wall at 787,
                // for 11,000 frames.)
                if (bot.IsAe() && bot.SavesMudokons() && nav.CameraOf(s.mX, s.mY - 5) != nav.CameraOf(me.mX, me.mY - 5))
                {
                    continue;
                }
                take(s.mX, false, &s);
            }
            else if (me.mHalf && !s.mHalf && std::abs(s.mY - me.mY) < 120 && s.mX >= x1 - 450 && s.mX <= x2 + 450)
            {
                // (AE, saving them: only one it can stand behind, within a shot's reach of its floor. Bonewerkz' Secret 22: the
                // Slig of 1037,360 a cell past the end of the background floor of 899, waited for 2400 frames.)
                if (bot.IsAe() && bot.SavesMudokons() && (s.mX < x1 - 25 || s.mX > x2 + 25))
                {
                    continue;
                }
                take(s.mX, true, &s);
            }
        }
        // (AE, saving them: the Slig it came for, seen alive in reach: where, for when it walks out of reach, AwayCheck)
        if (bot.IsAe() && bot.SavesMudokons() && have && takenSlig)
        {
            mSeenAlive = true;
            mSeenX = takenSlig->mX;
            mSeenY = takenSlig->mY;
        }
        for (const Entity& e : world.mEntities)
        {
            // Mudokons, when they are to die: those back here, and those in front that it can get behind
            if (!mShootIt || e.mKind != EntityKind::eMudokon || !e.mLive || e.mGone)
            {
                continue;
            }
            if (e.mHalf == me.mHalf && std::abs(e.mLiveY - me.mY) <= 45 && e.mLiveX >= x1 - 25 && e.mLiveX <= x2 + 25)
            {
                take(e.mLiveX, false);
            }
            else if (me.mHalf && !e.mHalf && std::abs(e.mLiveY - me.mY) < 120 && e.mLiveX >= x1 && e.mLiveX <= x2)
            {
                take(e.mLiveX, true);
            }
        }
    }
    // (AE, saving them: what it is after, as that changes)
    if (bot.IsAe() && bot.SavesMudokons())
    {
        std::string seen;
        for (const SligAt& s : world.mSligs)
        {
            seen += " " + std::to_string(s.mX) + "," + std::to_string(s.mY) + (s.mHalf ? "h" : "") + "m" + std::to_string(s.mMotion) + (s.mPossessed ? "p" : "");
        }
        const std::string why = std::string("the Slig on ") + std::to_string(x1) + ".." + std::to_string(x2) + "," + std::to_string(me.mY) + (have ? std::string(inFront ? " shoots out of the screen at " : " shoots along its floor at ") + std::to_string(targetX) : std::string(" has nothing to shoot (f" + std::to_string(mFloorFrames) + ";" + seen + ")"));
        if (why != mRaidWhy)
        {
            mRaidWhy = why;
            mRaidLooksOnto = false;
            bot.Log(why);
        }
    }
    if (have && !inFront)
    {
        // (a shot goes as far as the edge of the screen shown, Bullet.cpp: onto the screen of what it is for first.
        // Bonewerkz' fourth annex: twenty-four hundred frames of shots at two Sligs a screen on.)
        if (!ShotReaches(nav, me, targetX))
        {
            return TaskStep::Do(Prim::Wait(4, targetX < me.mX ? Btn::eLeft : Btn::eRight));
        }
        mRaidShot = true;
        return TaskStep::Do(Prim::Wait(4, ShootLevel(world, me, targetX, 4)));
    }
    if (have)
    {
        // Behind it, and shoot out of the screen: that hits what is within a cell of the Slig's place
        s32 standX = std::max(x1, std::min(x2, targetX));
        // (AE, saving them: one on its beat is not followed, at half the speed of a full-scale walk it is never caught up
        // with; it is waited for at a place on its beat clear of the Mudokons the shot could take, and shot as it comes by.
        // Bonewerkz' Secret 22: followed to and fro over 587..637 for 2,000 frames, never shot, while it beat the Mudokon of
        // 562 to death.)
        if (bot.IsAe() && bot.SavesMudokons() && !mShootIt)
        {
            if (mTargetSeen++ == 0 || std::abs(targetX - (mTargetLo + mTargetHi) / 2) > 200)
            {
                mTargetLo = mTargetHi = targetX;
            }
            mTargetLo = std::min(mTargetLo, targetX);
            mTargetHi = std::max(mTargetHi, targetX);
            if (mTargetSeen > 15 && mTargetHi - mTargetLo >= 20)
            {
                s32 best = standX;
                s32 bestClear = -1;
                for (s32 x = mTargetLo; x <= mTargetHi; x += 5)
                {
                    s32 clearBy = 1000;
                    for (const Entity& e : world.mEntities)
                    {
                        if (e.mKind == EntityKind::eMudokon && e.mLive && !e.mGone && !e.mHalf && std::abs(e.mLiveY - me.mY) < 260 && !nav.ZCovered(e.mLiveX, e.mLiveY, -12, 12, 55))
                        {
                            clearBy = std::min(clearBy, std::abs(e.mLiveX - x));
                        }
                    }
                    // (the middle of the beat where all else is even: it comes by there both ways)
                    const s32 score = std::min(clearBy, 60) * 4 - std::abs(x - (mTargetLo + mTargetHi) / 2);
                    if (score > bestClear && x >= x1 && x <= x2)
                    {
                        bestClear = score;
                        best = x;
                    }
                }
                if (best != mAmbushX)
                {
                    mAmbushX = best;
                    bot.Log("the Slig waits at " + std::to_string(best) + " for the one on " + std::to_string(mTargetLo) + ".." + std::to_string(mTargetHi) + " to come by");
                }
                standX = best;
            }
        }
        const s32 dx = standX - me.mX;
        if (std::abs(dx) > grid)
        {
            return TaskStep::Do(Prim::Wait(4, dx < 0 ? Btn::eLeft : Btn::eRight));
        }
        s32 ahead = targetX;
        if (mHasLastTarget && std::abs(targetX - mLastTargetX) <= 20)
        {
            ahead = targetX + ((targetX - mLastTargetX) * 10) / 4;
        }
        mLastTargetX = targetX;
        mHasLastTarget = true;
        // (with a Mudokon to kill it is the profile that kills them all: none is spared)
        // (AE, saving them: a Mudokon wholly in a cover against shots from the background is no bar (Mudokon::VTakeDamage,
        // InZBulletCover), and one further from the Slig's place than what it is after is not the nearest the shot takes
        // (Bullet::ShootObject). Bonewerkz' Secret 22: the Mudokon of 687 under the cover of 611..776 by the Slig of 587..637,
        // the shot never taken for 2,200 frames.)
        const bool clear = mShootIt ? std::max(std::abs(targetX - me.mX), std::abs(ahead - me.mX)) <= 30
                           : bot.IsAe() && bot.SavesMudokons() ? RaidShotClear(nav, world, me, targetX, ahead)
                                                                : BehindShotClear(world, me, targetX, ahead);
        if (clear)
        {
            // (AE, every Mudokon to save: one shot a press. Down and fire still held at the last frame of Motion_42_ShootZ
            // shoot again (Slig.cpp), and that second shot, with the Slig hit by the first shaking and left out, takes
            // the next nearest. The Mines' path 1: the Slig of 3187 hit as it beat #33006 at 3162,1400, and the second
            // shot killed #33006; three times over, and #6001's rescue, under way, was given up.)
            if (bot.IsAe() && bot.SavesMudokons() && !mShootIt && (me.mMotion == 42 || me.mMotion == 43))
            {
                return TaskStep::Do(Prim::Wait(4));
            }
            mRaidShot = true;
            return TaskStep::Do(Prim::Wait(4, Btn::eDown | Btn::eThrow));
        }
        return TaskStep::Do(Prim::Wait(4));
    }

    // (AE, saving them: the Slig it came for was seen alive here and has walked out of reach, but is still in the world: away, not gone. Not
    // looked for on the next screen, nor on by the teleporter, nor burst: waited for at the end of its stretch nearest it, facing its way,
    // for kAwayBudget frames. The Mines' path 1: Slig#33009 walked off to 3053 past the reach end of 3098 and the raider, taking it for gone,
    // looked onto the next screen and was burst with it alive: #33006 lost on 2 of 4 timings.)
    if (bot.IsAe() && bot.SavesMudokons() && mFloorFrames < 2400)
    {
        const Away away = AwayCheck(world.mSligs, mSeenAlive, mSeenX, mSeenY, me, x1, x2, mAwayFrames);
        if (away.mKind != Away::Kind::eNo)
        {
            mAwayFrames += 4;
            mSeenX = away.mX;
            mSeenY = away.mY;
            if (!mAwayLogged)
            {
                mAwayLogged = true;
                bot.Log("the Slig it came for is away at " + std::to_string(away.mX) + ": waited for at the end of its stretch");
            }
            if (away.mKind == Away::Kind::eWait)
            {
                return TaskStep::Do(Prim::Wait(4));
            }
            return TaskStep::Do(Prim::Wait(away.mKind == Away::Kind::eTurn ? 2 : 4, away.mLeft ? Btn::eLeft : Btn::eRight));
        }
        if (mAwayFrames >= kAwayBudget && mSeenAlive && mAwayLogged)
        {
            mAwayLogged = false;
            bot.Log("the Slig it came for stayed away " + std::to_string(mAwayFrames) + " frames: given up on");
        }
    }
    // (and no shots, nor going on, while one hit is still going down: it is gone in a moment)
    if (hitOne && mHitWait < 200)
    {
        mHitWait += 4;
        return TaskStep::Do(Prim::Wait(4));
    }
    // Nothing here: on through the next teleporter
    const Entity* dest = nullptr;
    const Entity* tele = NextTeleporter(nav, world, x1, x2, me.mY, me.mHalf, mRaidLines, &dest);
    // (AE, saving them: nothing on this screen, and its floor goes on onto another not looked at: there, for what is on it
    // is only known with it shown. Bonewerkz' Secret 22: the background walkway of 485..886 under two screens, taken onto at
    // 808 on the second, the Slig of the first's top floor at 637 not seen from there and the Slig burst.)
    // (only with no teleporter on from this floor: one there is the way on, as it was. The Mines' path 1: sent round by the
    // teleporters of 662, 979 and 1987, it looked onto the next screen of the floor of 562..912,1139 instead, and the whole run
    // went otherwise.)
    // (nor onto further screens once it has shot: what it was sent for is done, and it is burst. The Mines' path 1, on the floor
    // of 3123..3563 after the Slig of 3187.)
    if (bot.IsAe() && bot.SavesMudokons() && mFloorFrames < 2400 && !(tele && mPullTries < 6))
    {
        const s32 here = nav.CameraOf(me.mX, me.mY - 5);
        mRaidCams.insert(here);
        const s32 camW = nav.Input().mCamW;
        for (s32 x = x1; camW > 0 && !mRaidShot && x <= x2; x += camW / 2)
        {
            const s32 cam = nav.CameraOf(x, me.mY - 5);
            if (mRaidCams.count(cam) == 0)
            {
                if (!mRaidLooksOnto)
                {
                    mRaidWhy = "the Slig looks onto the next screen of its floor";
                    mRaidLooksOnto = true;
                    bot.Log(mRaidWhy + " at " + std::to_string(x));
                }
                return TaskStep::Do(Prim::Wait(4, x < me.mX ? Btn::eLeft : Btn::eRight));
            }
        }
        // (and back off a screen with an orb on it before the chant: the orb's bolt at the chant)
        bool orb = false;
        for (const Entity& e : world.mEntities)
        {
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.CentreX(), e.mY2 - 5) == here);
        }
        if (orb && mRaidHome >= 0 && here != mRaidHome)
        {
            const s32 homeX = (mRaidHome % 256) * camW + camW / 2;
            return TaskStep::Do(Prim::Wait(4, homeX < me.mX ? Btn::eLeft : Btn::eRight));
        }
    }
    if (tele && mPullTries < 6)
    {
        if (me.mX < tele->mX1 || me.mX > tele->mX2)
        {
            const bool left = me.mX > tele->CentreX();
            const s32 off = std::abs(me.mX - tele->CentreX());
            // Walking, it comes to a stop a cell or two after the key is let go: the last bit is single steps,
            // each a tap from standing
            if (off > 3 * grid)
            {
                return TaskStep::Do(Prim::Wait(2, left ? Btn::eLeft : Btn::eRight));
            }
            if (me.mMotion != 0 || mTapped)
            {
                mTapped = false;
                return TaskStep::Do(Prim::Wait(1));
            }
            mTapped = true;
            return TaskStep::Do(Prim::Wait(1, left ? Btn::eLeft : Btn::eRight));
        }
        if (me.mMotion != 0)
        {
            return TaskStep::Do(Prim::Wait(2));
        }
        // Its lever is a cell in front of the Slig, on one side or the other
        const Entity* lever = nullptr;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eLever && e.mSwitch == tele->mSwitch)
            {
                lever = &e;
            }
        }
        bool faceLeft = lever ? lever->CentreX() < me.mX : me.mFacingLeft;
        if (mPullTries % 2 == 1)
        {
            faceLeft = !faceLeft;
        }
        if (me.mFacingLeft != faceLeft)
        {
            return TaskStep::Do(Prim::Wait(2, faceLeft ? Btn::eLeft : Btn::eRight));
        }
        mPullTries++;
        mPullWait = 60;
        bot.Log("the Slig pulls the lever of the teleporter at " + std::to_string(tele->CentreX()) + " (switch " + std::to_string(tele->mSwitch) + ")");
        return TaskStep::Do(Prim::Wait(3, Btn::eAction));
    }

    // (AE, saving them: or off the end of the floor onto one below with a teleporter's lever. Bonewerkz' Secret 22: the Slig
    // of the top floor of 937..1162 off its end at 937 onto the floor of 460, the Slig there shot, and on by the lever of
    // 1037 to the background: "Kill the other Slig and pull the lever at the bottom from the right side".)
    const s32 drop = tele ? -1 : RaidDrop(nav, world, line, mRaidLines);
    if (drop >= 0 && mFloorFrames < 1200)
    {
        const NavEdge& e = nav.Edges()[drop];
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        const bool left = to.mX < from.mX;
        if (mFloorFrames <= 4)
        {
            bot.Log("the Slig goes off the end of its floor at " + std::to_string(from.mX) + "," + std::to_string(from.mY));
        }
        // (on over the end, the way off it)
        return TaskStep::Do(Prim::Wait(2, left ? Btn::eLeft : Btn::eRight));
    }

    // Done: chant, and it bursts
    mFrames += 20;
    if (mFrames > 600)
    {
        return TaskStep::Failed("the Slig wouldn't burst");
    }
    return TaskStep::Do(Prim::Wait(20, Btn::eChant));
}

} // namespace BotAe
