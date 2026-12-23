#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../SligLock.hpp"
#include "../../Use/Use.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Going.hpp"

namespace Bot {

// Sligs on a floor ahead that it would walk in among: shot from the background over them, where it gets to a cell
// there.
std::optional<TaskStep> SligLockTask::ShootFromTheBackgroundOverSligsAhead(Going& going)
{
    Bot& bot = going.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = going.mMe;
    const std::vector<NavNode>& nodes = nav.Nodes();
    const std::vector<NavEdge>& edges = nav.Edges();
    const s32& node = going.mNode;
    std::vector<s32>& way = going.mWay;

    // Sligs on a floor of a screen ahead that it would walk in among: shot from the background over them, where it
    // gets to a cell there. A Slig it is in shoots into the foreground straight down the screen at what is within
    // 25 of it (Bullet.cpp, ePossessedSligZBullet_1; throw with down held, Slig::ShootOrShootZ), and one in the foreground that can't shoot back there is no
    // match for it. Not with a Mudokon in that line. (Zulag 10: "hop down and use the lower teleporter there.
    // Shoot the Sligs in the foreground, watching out for the Mudokon, teleport back and go left." Walked in among
    // the four of them, it was shot.)
    {
        // (the ones of the screen: in the foreground, not his)
        const auto below = [&](s32 cam, s32 floorY, std::vector<s32>* xs)
        {
            bool any = false;
            bool loaded = false;
            for (const SligAt& s : world.mSligs)
            {
                loaded = loaded || nav.CameraOf(s.mX, s.mY - 5) == cam;
                if (!s.mPossessed && !s.mHalf && nav.CameraOf(s.mX, s.mY - 5) == cam && (floorY < 0 || std::abs(s.mY - floorY) <= 45))
                {
                    any = true;
                    if (xs)
                    {
                        xs->push_back(s.mX);
                    }
                }
            }
            // (and on a screen not come to yet, the ones the path has there that are not dead)
            for (const Entity& e : world.mEntities)
            {
                if (!loaded && e.mKind == EntityKind::eSlig && e.mSwitch <= 1 && !e.mGone && !e.mHalf && nav.CameraOf(e.CentreX(), e.mY2 - 5) == cam && (floorY < 0 || std::abs(e.mY2 - floorY) <= 45))
                {
                    any = true;
                    if (xs)
                    {
                        xs->push_back(e.CentreX());
                    }
                }
            }
            return any;
        };
        const auto mudIn = [&](s32 x, s32 cam)
        {
            for (const Entity& m : world.mEntities)
            {
                if (m.mKind == EntityKind::eMudokon && !m.mGone && !m.mHalf && std::abs(m.CentreX() - x) <= 32 && nav.CameraOf(m.CentreX(), m.mY2 - 5) == cam)
                {
                    return true;
                }
            }
            return false;
        };
        // (the switches of what is shut on the way on: a teleporter's lever that is one of them is not pulled for
        // this, it would shut that again. Zulag 10's 72 works the teleporter at 2487 and the walls of 2262..2337.)
        std::set<s32> wayGates;
        for (s32 idx : way)
        {
            s32 sw = 0;
            if (nav.Condition(edges[idx], &sw, nullptr))
            {
                wayGates.insert(sw);
            }
        }
        const auto keepsGates = [&](const std::vector<s32>& route)
        {
            for (s32 idx : route)
            {
                if (edges[idx].mKind == EdgeKind::eTeleport && edges[idx].mFeature >= 0 && wayGates.count(nav.Input().mFeatures[edges[idx].mFeature].mSwitch) != 0)
                {
                    return false;
                }
            }
            return true;
        };
        if (mZCam < 0)
        {
            for (std::size_t i = 0; i < way.size() && mZCam < 0; i++)
            {
                const NavNode& n = nodes[edges[way[i]].mTo];
                const s32 cam = nav.CameraOf(n.mX, n.mY - 5);
                // (from the background already, over them: the screen it is on is one too)
                if (n.mHalf || (cam == nav.CameraOf(me->mX, me->mY - 5) && !me->mHalf) || !below(cam, n.mY, nullptr))
                {
                    continue;
                }
                std::vector<s32> xs;
                below(cam, n.mY, &xs);
                const std::vector<s32> over = Domain::SligWay(nav, node, [&](s32 k)
                                                              {
                                                                  const NavNode& b = nodes[k];
                                                                  if (!b.mHalf || nav.CameraOf(b.mX, b.mY - 5) != cam || mudIn(b.mX, cam))
                                                                  {
                                                                      return false;
                                                                  }
                                                                  for (s32 x : xs)
                                                                  {
                                                                      if (std::abs(b.mX - x) <= 20)
                                                                      {
                                                                          return true;
                                                                      }
                                                                  }
                                                                  return false;
                                                              }, nullptr, &world);
                if ((!over.empty() || (me->mHalf && nav.CameraOf(me->mX, me->mY - 5) == cam)) && over.size() <= i + 40 && keepsGates(over))
                {
                    mZCam = cam;
                    mZFrames = 0;
                    bot.Log("Sligs on the floor ahead at " + std::to_string(n.mX) + "," + std::to_string(n.mY) + ": shot from the background over them first");
                }
                break;
            }
        }
        if (mZCam >= 0)
        {
            std::vector<s32> xs;
            mZFrames += 2;
            if (!below(mZCam, -1, &xs) || mZFrames > 3000)
            {
                bot.Log(mZFrames > 3000 ? "the Sligs below are not all shot: on" : "the Sligs below are shot: on");
                mZCam = -1;
            }
            else if (me->mHalf && nav.CameraOf(me->mX, me->mY - 5) == mZCam)
            {
                // (over the nearest of them that has no Mudokon by it, and down the screen at it)
                s32 best = -1;
                for (s32 x : xs)
                {
                    if (!mudIn(x, mZCam) && (best < 0 || std::abs(x - me->mX) < std::abs(best - me->mX)))
                    {
                        best = x;
                    }
                }
                // (each of them by the Mudokon: waited for, up here out of their reach, until one walks off from it)
                if (best < 0)
                {
                    mStuck = 0;
                    return TaskStep::Do(Prim::Wait(2));
                }
                else if (std::abs(best - me->mX) > 12)
                {
                    mStuck = 0;
                    return StepTo(*me, best);
                }
                else
                {
                    mStuck = 0;
                    return TaskStep::Do(Prim::Wait(2, me->mMotion == 0 || me->mMotion == 42 ? static_cast<u32>(Btn::eThrow | Btn::eDown) : 0u));
                }
            }
            if (mZCam >= 0)
            {
                const s32 cam = mZCam;
                std::vector<s32> over = Domain::SligWay(nav, node, [&](s32 k)
                                                        {
                                                            const NavNode& b = nodes[k];
                                                            return b.mHalf && nav.CameraOf(b.mX, b.mY - 5) == cam;
                                                        }, nullptr, &world);
                if (over.empty() || !keepsGates(over))
                {
                    mZCam = -1;
                }
                else
                {
                    way = over;
                }
            }
        }
    }
    return std::nullopt;
}

} // namespace Bot
