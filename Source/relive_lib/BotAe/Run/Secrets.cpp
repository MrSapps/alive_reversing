#include "../Bot.hpp"
#include "../OpenPiece.hpp"
#include "../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../ThrowArc.hpp"
#include "../../BaseMap.hpp"
#include "../../GameType.hpp"
#include "../../logger.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../Moves/GoTo.hpp"
#include "../Actions/Mudokons/Rescue.hpp"
#include "../Actions/Mudokons/SecretMuds.hpp"
#include "BotHelpers.hpp"
#include "../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// AE, saving them: in a secret gone into past a Scrab (mSecretPortal), after a few deaths or failed tries in it, its
// Mudokons are given up on
void Bot::SecretFailed()
{
    // (gone back to before it: called and led again, SecretMudsStep)
    if (mSecretPortal >= 0)
    {
        mSecretCalled = false;
        mSecretLed = false;
        mSecretFetched = false;
    }
    mSecretDrawn = 0;
    // (a path gone into by a well: its count kept for the next time it is gone into, and the path itself given up)
    if (mSecretPortal == kSecretByWell)
    {
        mSecretPathDeaths[mSecretPath] = mSecretDeaths + 1;
        if (mSecretDeaths + 1 >= 3)
        {
            mSecretPathsGivenUp.insert(mSecretPath);
        }
    }
    if (mSecretPortal >= 0 && ++mSecretDeaths >= 3)
    {
        for (u32 id : mSecretMuds)
        {
            mSecretsGivenUp.insert({mSecretPath, id});
        }
        Log("giving up on the secret past the Scrab: " + std::to_string(mSecretDeaths) + " deaths in it");
        mSecretPortal = -1;
    }
}

bool Bot::IntoSecret(s32 through, bool notHere)
{
    const NavGraph& nav = mKnow->mNav;
    const NavNode& out = nav.Nodes()[nav.Edges()[through].mTo];
    const s32 outCam = nav.CameraOf(out.mX, out.mY - 5);
    const s32 abeCam = notHere ? nav.CameraOf(mAbe.mX, mAbe.mY - 5) : -2;
    const s32 path = mAbe.mLevel * 1000 + mAbe.mPath;
    std::set<u32> muds;
    for (const Entity& e : mWorld.mEntities)
    {
        const s32 cam = nav.CameraOf(e.CentreX(), e.mY2 - 5);
        if (e.mKind == EntityKind::eMudokon && !e.mGone && mSecretsGivenUp.count({path, e.mId}) == 0 && cam != abeCam && e.CentreX() / 375 == out.mX / 375 && e.mY2 > out.mY - 260 &&
            (cam == outCam || e.mY2 > out.mY))
        {
            muds.insert(e.mId);
        }
    }
    if (muds.empty())
    {
        return false;
    }
    mSecretMuds = muds;
    mSecretPortal = through;
    mSecretPath = path;
    mSecretByWells = false;
    const auto outDeaths = mSecretOutDeaths.find(path);
    mSecretDeaths = mIsAe && SavesMudokons() && outDeaths != mSecretOutDeaths.end() ? outDeaths->second : 0;
    mSecretDashPath = path;
    mSecretDashMuds = muds;
    mSecretOutX = out.mX;
    mSecretOutY = out.mY;
    mSecretCalled = false;
    mSecretLed = false;
    mSecretFetched = false;
    mSecretDrawn = 0;
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mId == *muds.begin())
        {
            mSecretMudX = e.CentreX();
            mSecretMudY = e.mY2;
        }
    }
    std::string ids;
    for (u32 id : mSecretMuds)
    {
        ids += " #" + std::to_string(id);
    }
    Log("into a secret: no saves until its Mudokons (" + ids + " ) are saved; given up on after 3 deaths in it");
    return true;
}

// (a Mudokon's way on foot from one cell to another, as Domain's led one has it: walks, falls and lifts; whether a drill at
// work is on it)
static bool SecretMudWay(const NavGraph& nav, const World& world, s32 from, s32 to, std::vector<s32>& way, bool& drills, bool* mayRun = nullptr)
{
    const NavGraph::EdgeCost mudWalk = [](const NavEdge& e)
    {
        return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift ? e.mCost : -1;
    };
    way.clear();
    drills = false;
    if (mayRun)
    {
        *mayRun = false;
    }
    if (from < 0 || to < 0 || (from != to && !nav.FindPath(from, to, mudWalk, way)))
    {
        return false;
    }
    for (const s32 idx : way)
    {
        for (s32 high = 0; high < 2; high++)
        {
            const Entity* drill = Domain::DrillAt(nav, world, nav.Edges()[idx].mTo, high != 0);
            drills = drills || (drill && world.SweepRuns(*drill));
            // (one a switch turns on and off: at work when that is as it is wanted, as a lever he is to pull turns it)
            if (mayRun && drill && drill->mInputs[0] == 1)
            {
                *mayRun = true;
            }
        }
    }
    return true;
}

// (one listening to him: following or told to wait, Brain_4_ListeningToAbe, not lost attention)
static bool SecretMudListens(const Entity& mud)
{
    return mud.mFollowing || (mud.mState / 100 == 4 && mud.mState % 100 != 22);
}

s32 Bot::SecretChantFrom(u32 mudId, u32 portalId) const
{
    if (!mIsAe || !SavesMudokons() || !mKnow || mSecretPortal < 0 || mSecretDashMuds.count(mudId) == 0)
    {
        return -1;
    }
    const NavGraph& nav = mKnow->mNav;
    const Entity* mud = mWorld.Find(mudId);
    const Entity* portal = mWorld.Find(portalId);
    // (listening or not: one scrubbing goes for an open portal too, Brain_2_CrouchScrub's FindBirdPortal)
    if (!mud || !portal || mud->mGone)
    {
        return -1;
    }
    const s32 mx = mud->mLive ? mud->mLiveX : mud->CentreX();
    const s32 my = mud->mLive ? mud->mLiveY : mud->mY2;
    if (std::abs(my - portal->mY2) > 12 || std::abs(portal->CentreX() - mx) >= 368)
    {
        return -1;
    }
    const s32 pnode = Domain::UseNode(nav, *portal, nullptr);
    std::vector<s32> way;
    bool drills = false;
    if (!SecretMudWay(nav, mWorld, nav.NodeAt(mx, my, mud->mHalf, 30), pnode, way, drills) || drills || Domain::GateBetween(nav, mWorld, mx, portal->CentreX(), my, mud->mHalf))
    {
        return -1;
    }
    return pnode;
}

std::unique_ptr<Task> Bot::SecretMudsStep(bool waitOnly, bool fetchOnly)
{
    const s32 path = mAbe.mLevel * 1000 + mAbe.mPath;
    if (waitOnly)
    {
        mSecretWordPending = false;
    }
    if (!mIsAe || !SavesMudokons() || !mKnow || mSecretDashPath != path || (!waitOnly && !mAbe.Settled()))
    {
        return nullptr;
    }
    const NavGraph& nav = mKnow->mNav;
    const s32 abeNode = AbeNode();
    if (abeNode < 0)
    {
        return nullptr;
    }
    std::vector<const Entity*> muds;
    for (const Entity& e : mWorld.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && !e.mGone && mSecretDashMuds.count(e.mId) != 0)
        {
            muds.push_back(&e);
        }
    }
    const s32 abeCam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
    if (!muds.empty() && mSecretPortal >= 0)
    {
        std::vector<u32> ids;
        bool callable = !mSecretCalled && !waitOnly && !fetchOnly;
        s32 mudNode = -1;
        bool oneLine = true;
        for (const Entity* m : muds)
        {
            ids.push_back(m->mId);
            const s32 mx = m->mLive ? m->mLiveX : m->CentreX();
            const s32 my = m->mLive ? m->mLiveY : m->mY2;
            // Called down: from a floor over theirs on their screen, before he goes on (the guide: before the lever that
            // drops him in after them, and lets the Fleeches out)
            callable = callable && !SecretMudListens(*m) && m->mHalf == nav.Nodes()[abeNode].mHalf && nav.CameraOf(mx, my - 5) == abeCam && my > mAbe.mY + 40;
            const s32 node = nav.NodeAt(mx, my, m->mHalf, 30);
            oneLine = oneLine && node >= 0 && (mudNode < 0 || nav.Nodes()[node].mLine == nav.Nodes()[mudNode].mLine);
            mudNode = mudNode < 0 ? node : mudNode;
        }
        if (callable)
        {
            mSecretCalled = true;
            Log("the secret's Mudokons are on a floor under his, on his screen: called down after him first");
            return std::make_unique<SecretMudsTask>(SecretMudsTask::Mode::eCallDown, ids, -1, 0, 0);
        }
        // Led to wait: on his floor, with a drill at work on their way to the portal. Where their way comes onto the
        // portal's floor is where they wait; he goes a cell on past it, away from the portal, and they stop there.
        const Entity* portal = nullptr;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eBirdPortal && !e.mGone && mudNode >= 0 &&
                (!portal || std::abs(e.CentreX() - nav.Nodes()[mudNode].mX) + std::abs(e.mY2 - nav.Nodes()[mudNode].mY) <
                                std::abs(portal->CentreX() - nav.Nodes()[mudNode].mX) + std::abs(portal->mY2 - nav.Nodes()[mudNode].mY)))
            {
                portal = &e;
            }
        }
        if (!mSecretLed && oneLine && portal && nav.Nodes()[mudNode].mLine == nav.Nodes()[abeNode].mLine)
        {
            const s32 pnode = Domain::UseNode(nav, *portal, nullptr);
            std::vector<s32> way;
            bool drills = false;
            bool mayRun = false;
            if (pnode >= 0 && SecretMudWay(nav, mWorld, mudNode, pnode, way, drills, &mayRun) && (drills || (waitOnly && mayRun)))
            {
                // (followers on his screen are told to wait where they stand: the word alone, no led walk first. Before the lever that
                // turns the drills on, as well: the Mudanchee hub's Secret 13, "wait" said where they stand beside the lever)
                bool followers = true;
                bool onScreen = true;
                bool waiting = true;
                for (const Entity* m : muds)
                {
                    followers = followers && m->mFollowing;
                    waiting = waiting && m->mState / 100 == 4 && !m->mFollowing;
                    onScreen = onScreen && nav.CameraOf(m->mLive ? m->mLiveX : m->CentreX(), (m->mLive ? m->mLiveY : m->mY2) - 5) == abeCam;
                }
                if (!waiting && SecretMudsTask::WordsFor(followers, onScreen, true, true) == SecretMudsTask::Words::eWait)
                {
                    // (said once he is at rest among them: till then the caller stands by, SecretWordPending)
                    if (!mAbe.Settled() || mAbe.mMove != Move::eIdle)
                    {
                        mSecretWordPending = true;
                        return nullptr;
                    }
                    mSecretLed = true;
                    return std::make_unique<SecretMudsTask>(SecretMudsTask::Mode::eWaitWhereTheyStand, ids, -1, 0, 0);
                }
                if (waitOnly)
                {
                    return nullptr;
                }
                s32 wait = -1;
                for (const s32 idx : way)
                {
                    const s32 to = nav.Edges()[idx].mTo;
                    if (wait < 0 && nav.Nodes()[to].mLine == nav.Nodes()[pnode].mLine)
                    {
                        wait = to;
                    }
                }
                if (wait >= 0)
                {
                    const NavNode& w = nav.Nodes()[wait];
                    const s32 dir = portal->CentreX() > w.mX ? 1 : -1;
                    s32 stand = nav.NodeAt(w.mX - dir * NavGraph::GridStep(w.mHalf), w.mY, w.mHalf, 10);
                    stand = stand >= 0 && nav.Nodes()[stand].mLine == w.mLine ? stand : wait;
                    mSecretLed = true;
                    Log("a drill at work on the way of the secret's Mudokons to the portal: led to " + std::to_string(w.mX) + "," + std::to_string(w.mY) + " to wait there, from " +
                        std::to_string(nav.Nodes()[stand].mX));
                    return std::make_unique<SecretMudsTask>(SecretMudsTask::Mode::eLeadToWait, ids, stand, w.mX, w.mY);
                }
            }
        }
        if (waitOnly)
        {
            return nullptr;
        }
        // Fetched: they wait on a floor over his on his screen, their way to the portal clear (the drills stopped): all o' ya and follow
        // me from here, and he goes on along his floor to a cell 36 or more past the end they walk off, where they come down after him
        // (they step off only when he is that far on). The hand run of Secret 13: "all o' ya", "follow me" from 962,1240, run left to 787.
        if (portal && mSecretLed && !mSecretFetched && !waitOnly && mudNode >= 0)
        {
            bool fetch = true;
            for (const Entity* m : muds)
            {
                const s32 my = m->mLive ? m->mLiveY : m->mY2;
                fetch = fetch && !m->mFollowing && m->mHalf == nav.Nodes()[abeNode].mHalf && nav.CameraOf(m->mLive ? m->mLiveX : m->CentreX(), my - 5) == abeCam && my < mAbe.mY - 40;
            }
            const s32 pnode = Domain::UseNode(nav, *portal, nullptr);
            std::vector<s32> way;
            bool drills = false;
            if (fetch && pnode >= 0 && SecretMudWay(nav, mWorld, mudNode, pnode, way, drills) && !drills)
            {
                s32 stand = -1;
                for (const s32 idx : way)
                {
                    if (nav.Edges()[idx].mKind == EdgeKind::eFall)
                    {
                        stand = GoToTask::FetchStand(nav, nav.Edges()[idx], nav.Nodes()[abeNode].mLine, nav.Nodes()[abeNode].mHalf);
                        break;
                    }
                }
                if (stand >= 0)
                {
                    mSecretFetched = true;
                    Log("the secret's Mudokons wait on a floor over his and their way to the portal is clear: called, and he goes on to " + std::to_string(nav.Nodes()[stand].mX) + "," +
                        std::to_string(nav.Nodes()[stand].mY) + ", where they come down after him");
                    return std::make_unique<SecretMudsTask>(SecretMudsTask::Mode::eFetch, ids, stand, 0, 0);
                }
            }
        }
        if (fetchOnly)
        {
            return nullptr;
        }
        // Chanted for as soon as their way to the portal is clear (the drills stopped), all at once, from where the portal
        // is used: not by the plan's way, which went back to them first. (e5: walked back to 837,1240 for the rescue
        // step, he was on the left as the Fleeches were let out, they came down through the gap, and one Mudokon was
        // killed.)
        if (portal && (mSecretCalled || mSecretLed))
        {
            bool all = true;
            for (const Entity* m : muds)
            {
                all = all && SecretChantFrom(m->mId, portal->mId) >= 0;
            }
            const s32 from = all ? SecretChantFrom(muds[0]->mId, portal->mId) : -1;
            if (from >= 0)
            {
                Log("the secret's Mudokons have a clear way to the portal: chanted for from " + std::to_string(nav.Nodes()[from].mX) + "," + std::to_string(nav.Nodes()[from].mY) + " at once");
                auto rescue = std::make_unique<RescueTask>(muds[0]->mId, portal->mId);
                rescue->ChantFrom(from);
                return rescue;
            }
        }
        return nullptr;
    }
    if (!muds.empty() || waitOnly || fetchOnly)
    {
        return nullptr;
    }
    // All saved: the way out, a well by where they were, not gone for while Fleeches are let out over it or crawl by it.
    // They crawl to under where he is: he waits at the end of his floor away from it. (The Mudanchee hub's Secret 13: let
    // out 790 frames after he dropped in, onto the well's floor; with him at 1062 they crawled to 1079..1087 and he got
    // into the well at 1037 by them, x10.)
    s32 wellX = 0;
    s32 wellY = 0;
    s32 best = -1;
    for (const NavEdge& e : nav.Edges())
    {
        const NavNode& n = nav.Nodes()[e.mFrom];
        const s32 d = std::abs(n.mX - mSecretMudX) + std::abs(n.mY - mSecretMudY);
        if (e.mKind == EdgeKind::eWell && (best < 0 || d < best))
        {
            best = d;
            wellX = n.mX;
            wellY = n.mY;
        }
    }
    if (best < 0 || best > 400 || mSecretDrawn >= 60)
    {
        return nullptr;
    }
    bool near = false;
    for (const RockAt& f : mWorld.mFleechesAwake)
    {
        near = near || (std::abs(f.mX - wellX) < 120 && f.mY < wellY - 20 && f.mY > wellY - 160) || (std::abs(f.mY - wellY) <= 15 && std::abs(f.mX - wellX) < 40);
    }
    if (!near)
    {
        return nullptr;
    }
    // (only from the well's far side from where the way out goes, as he is after the chant: drawn further off it there.
    // Gone on past it already, there is no cell that draws them off his way: h4 spun on a draw-off to 762.)
    if (mAbe.mX < wellX)
    {
        return nullptr;
    }
    const s32 side = 1;
    s32 stand = abeNode;
    for (s32 k = 0; k < static_cast<s32>(nav.Nodes().size()); k++)
    {
        const NavNode& n = nav.Nodes()[k];
        if (n.mLine == nav.Nodes()[abeNode].mLine && nav.CameraOf(n.mX, n.mY - 5) == abeCam && (n.mX - nav.Nodes()[stand].mX) * side > 0)
        {
            stand = k;
        }
    }
    if (mSecretDrawn++ == 0)
    {
        Log("the secret's Mudokons saved; Fleeches let out over its way out (the well at " + std::to_string(wellX) + "," + std::to_string(wellY) + ") or by it: drawn off to " +
            std::to_string(nav.Nodes()[stand].mX) + "," + std::to_string(nav.Nodes()[stand].mY) + " and waited for");
    }
    return std::make_unique<SecretMudsTask>(SecretMudsTask::Mode::eDrawOff, std::vector<u32>{}, stand, 0, 0);
}

} // namespace BotAe
