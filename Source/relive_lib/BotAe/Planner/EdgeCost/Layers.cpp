#include "../../Bot.hpp"
#include "../../OpenPiece.hpp"
#include "../../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../../ThrowArc.hpp"
#include "../../../BaseMap.hpp"
#include "../../../GameType.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../../Moves/GoTo.hpp"
#include "../../Run/BotHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

#include "EdgeRules.hpp"

namespace BotAe {

// AE, lifts called back with levers: a cell he has died at six times or more is dear to go to (+5000).
NavGraph::EdgeCost Bot::MakeCellsHeDiedAtOftenDear(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const
{
    const auto& know = situation.mKnow;
    const NavGraph::EdgeCost& firstBase = previous;

    // AE, with lifts away called back with their levers in this path (World::mCallLifts, the last resort): a cell he has died
    // at six times or more is dear to go to, so that the way to the lever is not the one that kept killing him. Zulag 10
    // (Brewery path 10): from 2437,1400 down to the floor of the lever at 1500, the hop down was dear by the bird portal there,
    // and the way round went up over the drills of 2287..2437,1240 he had died under forty times.
    std::set<std::pair<s32, s32>> deathCells;
    if (mIsAe && know && know->mCallLifts)
    {
        for (const auto& cell : mDeathCells)
        {
            if (cell.second >= 6)
            {
                deathCells.insert(cell.first);
            }
        }
    }
    const NavGraph::EdgeCost base00 = deathCells.empty() ? NavGraph::EdgeCost(firstBase) : NavGraph::EdgeCost([know, firstBase, deathCells](const NavEdge& e) -> s32
                                                                                                             {
                                                                                                                 const s32 cost = firstBase(e);
                                                                                                                 const NavNode& to = know->mNav.Nodes()[e.mTo];
                                                                                                                 return cost >= 0 && deathCells.count({to.mX / 25, to.mY / 20}) != 0 ? cost + 5000 : cost;
                                                                                                             });

    return base00;
}

// AO, saving Mudokons: a way that lands him within reach of the doves of a Mudokons' bird portal is dear.
NavGraph::EdgeCost Bot::MakeLandingsByADovesScreenDear(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const
{
    const auto& know = situation.mKnow;
    const auto& world = situation.mWorld;
    const NavGraph::EdgeCost& base00 = previous;

    // AE, saving them, in the Brewery: down onto a floor an awake Slig walks on that screen by the hoist off that edge where
    // there is one, not by the fall (the crossing of such a fall is gone by the hoist, Bot's eCross step). Dearer, not
    // refused, and only where it is not refused already.
    // (and not down at all beside an awake Slig that stands and turns where it stands, there, on that floor and screen, into
    // the open: the landing is heard, it turns to it and shoots before he is a cell away. Zulag 9, the Slig of level 3 at
    // 537,980 under the ledge of 462..512,880: the way down the left tunnel by the fall off 512 to 537 or the hoist to 512,
    // shot there again and again, s22/brew/z9_57. The guide comes there by the door of 487,980 and the roll.)
    // (AO, saving them: a way that lands him within reach of the doves of a Mudokons' bird portal from out of it, not along a
    // floor, dear: they fly off, and the way back for them may land him there again (LandsByDoves))
    const NavGraph::EdgeCost base00d = !(!mIsAe && SavesMudokons() && know) ? base00 : NavGraph::EdgeCost([know, world, base00](const NavEdge& e) -> s32
                                                                                                         {
                                                                                                             const s32 cost = base00(e);
                                                                                                             return cost >= 0 && Domain::LandsByDoves(know->mNav, *world, e) ? cost + Domain::kLandsByDovesCost : cost;
                                                                                                         });

    return base00d;
}

// AE, saving Mudokons, in the Brewery: down onto an awake Slig's floor by the fall instead of the hoist is dear
// (+1000), and refused beside one that stands and turns.
NavGraph::EdgeCost Bot::MakeDropsOntoASligsFloorInTheBreweryDearOrRefused(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const
{
    const auto& know = situation.mKnow;
    const auto& world = situation.mWorld;
    const auto& savesAe = situation.mSavesAe;
    const NavGraph::EdgeCost& base00d = previous;

    const Bot* self = this;
    const NavGraph::EdgeCost base0 = !(savesAe && mWorld.mBrewery && know) ? base00d : NavGraph::EdgeCost([know, world, base00d, self](const NavEdge& e) -> s32
                                                                                                         {
                                                                                                             const s32 cost = base00d(e);
                                                                                                             if (cost < 0 || (e.mKind != EdgeKind::eFall && e.mKind != EdgeKind::eHoistDown))
                                                                                                             {
                                                                                                                 return cost;
                                                                                                             }
                                                                                                             const NavGraph& nav = know->mNav;
                                                                                                             const NavNode& from = nav.Nodes()[e.mFrom];
                                                                                                             const NavNode& to = nav.Nodes()[e.mTo];
                                                                                                             for (const SligAt& s : (!to.mHidden && !to.mHiddenStill && to.mY > from.mY + 30) ? world->mSligs : std::vector<SligAt>{})
                                                                                                             {
                                                                                                                 s32 lo = 0;
                                                                                                                 s32 hi = 0;
                                                                                                                 if (!s.mAsleep && !s.mPossessed && s.mSeen && s.mHalf == to.mHalf && std::abs(s.mY - to.mY) <= 30 && std::abs(s.mX - to.mX) <= 50 &&
                                                                                                                     (s.mMotion == 0 || s.mMotion == 5) && !self->BeatOf(s, lo, hi) && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(to.mX, to.mY - 5))
                                                                                                                 {
                                                                                                                     return -1;
                                                                                                                 }
                                                                                                             }
                                                                                                             if (e.mKind != EdgeKind::eFall)
                                                                                                             {
                                                                                                                 return cost;
                                                                                                             }
                                                                                                             bool hoist = false;
                                                                                                             for (s32 k = 0; k < from.mEdgeCount; k++)
                                                                                                             {
                                                                                                                 const NavEdge& h = nav.Edges()[from.mFirstEdge + k];
                                                                                                                 hoist = hoist || (h.mKind == EdgeKind::eHoistDown && nav.Nodes()[h.mTo].mLine == to.mLine);
                                                                                                             }
                                                                                                             for (const SligAt& s : hoist ? world->mSligs : std::vector<SligAt>{})
                                                                                                             {
                                                                                                                 // (not one walking away from it off that screen: the fall is the quick way down behind its back.
                                                                                                                 // Zulag 9's third executive office, off the ledge of 1187,880 to the Brew machine as the Slig of
                                                                                                                 // 1412..1562 walked off the screen: by the hop to 1287 instead, and the walk back, s22/brew/z9o58.)
                                                                                                                 const bool leaving = s.mMotion == 2 && s.mFacingLeft == (s.mX < to.mX) && std::abs(s.mX - to.mX) >= 250;
                                                                                                                 if (!s.mAsleep && !s.mPossessed && !leaving && s.mHalf == to.mHalf && std::abs(s.mY - to.mY) <= 30 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(to.mX, to.mY - 5))
                                                                                                                 {
                                                                                                                     return cost + 1000;
                                                                                                                 }
                                                                                                             }
                                                                                                             return cost;
                                                                                                         });

    return base0;
}

// AE, saving Mudokons, FeeCo Depot's path 10: a fall onto a floor Greeters patrol is dear (+1000): the hoist is the
// way.
NavGraph::EdgeCost Bot::MakeAFallOntoGreetersDearInFeeCoDepotPath10(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const
{
    const auto& know = situation.mKnow;
    const auto& world = situation.mWorld;
    const auto& savesAe = situation.mSavesAe;
    const NavGraph::EdgeCost& base0 = previous;

    // AE, saving them, FeeCo Depot's path 10 (the 3rd time): down onto a floor Greeters patrol by the hoist off that edge where
    // there is one, not by the fall. The walk off the edge and the fall are seen by a beam that sweeps under the ledge, and the
    // Greeter comes and zaps him as he lands; hung and dropped, he lands still, and is kept still for the beams (GoToTask's
    // motion detector rule). The drop 1337,340 -> 1362,460 onto the beat of Greeters #4000 and #4001 (both 1209..1413, out of
    // step): no time when both are off the landing, so the wait for them ran out and he fell, 4 deaths a visit; at the 6th
    // the way out (Exit 437,380 to path 5) was given up and the way back round to the blind pair of the ledge of path 5 with
    // it (c48). The hoist was taken after 3 deaths in c45 and lo2, and lived.
    const NavGraph::EdgeCost baseF = !(savesAe && mWorld.mFeeco && know && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot) && know->mNav.Input().mPath == 10)
                                         ? base0
                                         : NavGraph::EdgeCost([know, world, base0](const NavEdge& e) -> s32
                                                              {
                                                                  const s32 cost = base0(e);
                                                                  return cost >= 0 && e.mKind == EdgeKind::eFall && Domain::FallOntoGreeters(know->mNav, *world, e) ? cost + 1000 : cost;
                                                              });

    return baseF;
}

// AE, saving Mudokons, FeeCo's lobby: the hop onto the ledge a Slig walks under is dear (+1000): the hop to hang from
// the far ledge is the way.
NavGraph::EdgeCost Bot::MakeTheHopOntoASligsLedgeInFeeCoLobbyDear(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const
{
    const auto& know = situation.mKnow;
    const auto& world = situation.mWorld;
    const auto& savesAe = situation.mSavesAe;
    const NavGraph::EdgeCost& baseF = previous;

    // AE, saving them, FeeCo's lobby (path 2, Secret 26's way to Lever#22021): over the gap off the shadow of 1837,360 by the hop
    // to hang from the far ledge and the drop to the floor under it, not by the hop that lands stood on that ledge. Stood there at
    // 1737,360, waiting for the Slig of 1562..1712,460 under it to turn its back before the hoist down, he was in the open as the
    // Slig of 1587..1712,360 turned at its end, and shot, or ran off the edge in front of the one under it: 6 deaths a visit and
    // Mudokons #23007 #23008 #23018 given up (c48, fe/d3). ("When the bottom Slig is facing left, hop to hang from the far ledge.
    // Drop down when he isn't looking again.")
    const NavGraph::EdgeCost baseL = !(savesAe && mWorld.mFeecoLobby && know)
                                         ? baseF
                                         : NavGraph::EdgeCost([know, world, baseF](const NavEdge& e) -> s32
                                                              {
                                                                  const s32 cost = baseF(e);
                                                                  return cost >= 0 && Domain::HopOntoSligsLedge(know->mNav, *world, e) ? cost + 1000 : cost;
                                                              });

    return baseL;
}

// AE, saving Mudokons: the plate of a teleporter is not walked on from, nor run over, on the way to anywhere else
// (+2000); a teleporter down by a portal's doves is dear.
NavGraph::EdgeCost Bot::MakeWalkingOnATeleportersPlateDear(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const
{
    const auto& know = situation.mKnow;
    const NavGraph::EdgeCost& baseL = previous;

    // (AE, saving them: the plate of a teleporter is not walked on from, nor run over to a running jump, on the way to anywhere
    // else: it sends him off. Walked onto, it is the way to its teleporter: a cost there and the raid's way by the plate of
    // 962,359 was given up. Bonewerkz' Secret 22: from 1062,460 to the hoist of 787 by the walk and the running jump over
    // the plate of 862, sent up to 1062,359 each time, and round by the plate of 962 and the lever of 808 for 10,000 frames.
    // Hopped over, it is not stepped on.)
    struct PlateAt
    {
        s32 mX1;
        s32 mX2;
        s32 mY;
        bool mHalf;
    };
    std::vector<PlateAt> telePlates;
    for (const NavFeature& plate : mIsAe && SavesMudokons() && know ? know->mNav.Input().mFeatures : NoneOf<NavFeature>())
    {
        for (const NavFeature& tele : plate.mKind == FeatureKind::ePlate ? know->mNav.Input().mFeatures : NoneOf<NavFeature>())
        {
            const s32 px = (plate.mX1 + plate.mX2) / 2;
            if (tele.mKind == FeatureKind::eTeleporter && tele.mSwitch == plate.mSwitch && tele.mHalf == plate.mHalf && px >= tele.mX1 && px <= tele.mX2)
            {
                telePlates.push_back({plate.mX1, plate.mX2, plate.mY2, plate.mHalf});
                break;
            }
        }
    }
    const World* teleWorld = &mWorld;
    const NavGraph::EdgeCost baseT = telePlates.empty() ? baseL : NavGraph::EdgeCost([know, baseL, telePlates, teleWorld](const NavEdge& e) -> s32
                                                                                    {
                                                                                        const s32 cost = baseL(e);
                                                                                        // (a teleporter's down by a portal's doves, with one back off that floor:
                                                                                        // dear, FallScaresPortal)
                                                                                        bool scares = false;
                                                                                        if (cost >= 0 && e.mKind == EdgeKind::eTeleport && !FallScaresPortal(know->mNav, *teleWorld, e, &know->mDovesLet, &scares) && scares)
                                                                                        {
                                                                                            return cost + 3000;
                                                                                        }
                                                                                        if (cost < 0 || (e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eRunJump))
                                                                                        {
                                                                                            return cost;
                                                                                        }
                                                                                        const NavNode& from = know->mNav.Nodes()[e.mFrom];
                                                                                        const NavNode& to = know->mNav.Nodes()[e.mTo];
                                                                                        // (onto it is the way to its teleporter; a walk on from it is not had)
                                                                                        const s32 lo = e.mKind == EdgeKind::eWalk ? from.mX : std::min(from.mX, e.mX);
                                                                                        const s32 hi = e.mKind == EdgeKind::eWalk ? from.mX : std::max(from.mX, e.mX);
                                                                                        for (const PlateAt& p : telePlates)
                                                                                        {
                                                                                            if (p.mHalf == from.mHalf && std::abs(p.mY - from.mY) <= 30 && hi >= p.mX1 - 2 && lo <= p.mX2 + 2)
                                                                                            {
                                                                                                return cost + 2000;
                                                                                            }
                                                                                        }
                                                                                        return cost;
                                                                                    });

    return baseT;
}

// AE, saving Mudokons, the Brewery's path 20: a hop that comes down by an electric wall whose switch the Mudokons
// turn over on their plates is dear (+1000).
NavGraph::EdgeCost Bot::MakeAHopByAnElectricWallThatPlatesTurnOnDear(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const
{
    const auto& know = situation.mKnow;
    const auto& savesAe = situation.mSavesAe;
    const NavGraph::EdgeCost& baseT = previous;

    // (AE, saving them, the Brewery's path 20, Zulag 13: a hop that comes down by an electric wall whose switch the Mudokons
    // under him turn over on their plates is dear: walked, the way stops two cells short of such a wall and waits for them
    // (WalkStep's othersSet). Hopped from 1287 to 1362, by the wall of 118 at 1375, he was killed as they went over a plate,
    // on every seed, and the rewinds after it split them up: #1014/#1017, or #1012/#1015, never saved, nor Secret 27.)
    std::vector<std::array<s32, 3>> plateWalls;
    for (const NavFeature& f : savesAe && mWorld.mBrewery && know && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && know->mNav.Input().mPath == 20 ? know->mNav.Input().mFeatures : NoneOf<NavFeature>())
    {
        bool others = false;
        for (const Entity& plate : f.mKind == FeatureKind::eBarrier && f.mBeam ? mWorld.mEntities : NoneOf<Entity>())
        {
            others = others || (plate.mKind == EntityKind::eFootSwitch && !plate.mGone && plate.mInputs[0] == 1 && plate.mSwitch == f.mSwitch);
        }
        if (others)
        {
            plateWalls.push_back({f.mX1, f.mY1, f.mY2});
        }
    }
    const NavGraph::EdgeCost base = plateWalls.empty() ? baseT : NavGraph::EdgeCost([know, baseT, plateWalls](const NavEdge& e) -> s32
                                                                                     {
                                                                                         const s32 cost = baseT(e);
                                                                                         if (cost < 0 || e.mKind != EdgeKind::eHop)
                                                                                         {
                                                                                             return cost;
                                                                                         }
                                                                                         const NavNode& to = know->mNav.Nodes()[e.mTo];
                                                                                         for (const std::array<s32, 3>& w : plateWalls)
                                                                                         {
                                                                                             if (std::abs(to.mX - w[0]) <= 25 && w[1] <= to.mY && w[2] >= to.mY - 40)
                                                                                             {
                                                                                                 return cost + 1000;
                                                                                             }
                                                                                         }
                                                                                         return cost;
                                                                                     });

    return base;
}

// AO, saving Mudokons: a step onto another floor with an awake Slig on it, on that floor's screen, is dear.
NavGraph::EdgeCost Bot::MakeAStepOntoAFloorWithAnAwakeSligDearInAo(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const
{
    const auto& know = situation.mKnow;
    const auto& world = situation.mWorld;
    const NavGraph::EdgeCost& base = previous;

    // (AO, saving them: a step onto another floor with an awake Slig on it, on that floor's screen, is dear: AoSligFloorCost. The Stock Yards'
    // path 3: from the landing at 340,313, the leap up the hoist of 440 and along the floor of 213 under the Slig of 565 to the next screen was
    // the shortest way to the stand at 1614,214; the way is the floor he is on, rolled out.)
    NavGraph::EdgeCost wrapped = base;
    if (!mIsAe && SavesMudokons() && know && !mWorld.mSligs.empty())
    {
        wrapped = [know, world, base](const NavEdge& e) -> s32
        {
            const s32 cost = base(e);
            return cost >= 0 ? cost + AoSligFloorCost(know->mNav, e, world->mSligs) : cost;
        };
    }

    return wrapped;
}

// AE, saving Mudokons: an edge an open piece found no window for is dear (+4000).
NavGraph::EdgeCost Bot::MakeAWayAnOpenPieceFoundNoWindowForDear(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const
{
    const auto& know = situation.mKnow;
    const auto& world = situation.mWorld;
    NavGraph::EdgeCost wrapped = previous;

    // (AE, saving them: an edge an open piece found no window for, a way known closed for now: dear, so that another is taken if there is one)
    if (mIsAe && SavesMudokons() && know && !mNoWindow.empty())
    {
        NavGraph::EdgeCost inner = wrapped;
        const std::map<std::pair<s32, s32>, NoWindowStops>* marks = &mNoWindow;
        const s32 ax = mAbe.mX;
        const s32 ay = mAbe.mY;
        wrapped = [know, world, marks, ax, ay, inner](const NavEdge& e) -> s32
        {
            const s32 cost = inner(e);
            return cost >= 0 && NoWindowMarkHolds(*marks, know->mNav, *world, e, ax, ay) ? cost + kNoWindowCost : cost;
        };
    }

    return wrapped;
}

// AE, saving Mudokons: the way down onto a Slig's floor with the fewest open frames to the next safe place is the
// cheapest.
NavGraph::EdgeCost Bot::PreferTheWayDownWithTheFewestOpenFrames(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const
{
    const auto& know = situation.mKnow;
    const auto& world = situation.mWorld;
    NavGraph::EdgeCost wrapped = previous;

    // (AE, saving them: the way down onto a Slig's floor with the fewest open frames to the next safe place, AeOpenWayCost: by what fits, not by
    // the cost of the walk. The Mines' path 5: the hop off the ledge at 2312 is 100 frames in the open to the car, the let-down beside it 80.)
    if (mIsAe && SavesMudokons() && know && !mWorld.mSligs.empty() && !mWorld.mInvisible)
    {
        NavGraph::EdgeCost inner = wrapped;
        const std::vector<SligBeat>* beats = &mBeats;
        wrapped = [know, world, beats, inner](const NavEdge& e) -> s32
        {
            const s32 cost = inner(e);
            if (cost < 0)
            {
                return cost;
            }
            const s32 extra = AeOpenWayCost(know->mNav, *world, *beats, e);
            return extra < 0 ? -1 : cost + extra;
        };
    }

    return wrapped;
}

// For the way GoToTask goes: a cell the Sligs in the background see him on costs more than one in cover.
NavGraph::EdgeCost Bot::MakeCellsInTheOpenOfBackgroundSligsDear(const EdgeSituation& situation, const NavGraph::EdgeCost& previous) const
{
    const auto& inTheOpen = situation.mInTheOpen;
    const auto& know = situation.mKnow;
    const auto& world = situation.mWorld;
    const auto& zSligs = situation.mZSligs;
    const NavGraph::EdgeCost& wrapped = previous;

    if (!inTheOpen || !zSligs || mWorld.mInvisible)
    {
        return wrapped;
    }
    return [know, world, base = wrapped](const NavEdge& e) -> s32
    {
        s32 cost = base(e);
        const NavNode& to = know->mNav.Nodes()[e.mTo];
        if (cost < 0 || to.mHalf)
        {
            return cost;
        }
        const auto seen = [&](s32 x, s32 y)
        {
            s32 sum = 0;
            const s32 cam = know->mNav.CameraOf(x, y - 5);
            for (const SligAt& slig : world->mSligs)
            {
                if (slig.mZShoot && !slig.mPossessed && know->mNav.CameraOf(slig.mX, slig.mY - 5) == cam)
                {
                    sum += x >= slig.mBeatMin && x <= slig.mBeatMax ? 90 : 30;
                }
            }
            return sum;
        };
        // (a running jump or a hop is as much of the open as the cells it goes over: the rifle range's fourth
        // screen, where one long running jump past two covers looked cheaper than the rolls between them)
        if (e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop)
        {
            const NavNode& from = know->mNav.Nodes()[e.mFrom];
            const s32 cell = NavGraph::GridStep(from.mHalf);
            const s32 cells = std::abs(to.mX - from.mX) / cell;
            for (s32 k = 1; k < cells; k++)
            {
                cost += seen(from.mX + (to.mX < from.mX ? -k : k) * cell, from.mY);
            }
        }
        if (to.mZLow || to.mZCover)
        {
            return cost;
        }
        // (AE, saving them: a fall that lands in the open is that open twice over, he lands and gets up in it. FeeCo's
        // path 4, the way back from Secret 21: off the ledge at 1387,620 to 1362,720 rather than the hoist down into the
        // cover of 1387, shot as he got up.)
        if (e.mKind == EdgeKind::eFall && know->mNav.Input().mIsAe && know->mNav.Input().mSaves)
        {
            cost += seen(to.mX, to.mY);
        }
        return cost + seen(to.mX, to.mY);
    };
}

} // namespace BotAe
