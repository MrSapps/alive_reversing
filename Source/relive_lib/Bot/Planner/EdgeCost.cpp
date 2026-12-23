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
#include "../Run/BotHelpers.hpp"
#include "EdgeCost/EdgeRules.hpp"
#include "../../data_conversion/relive_tlvs.hpp"

namespace Bot {

// (AE, saving them: a crossing (and those gone through with it) that ends under a drill at work, with a cell past the drills
// along that floor and no gate between: on to the first of those, not stopped under it. The Mudanchee hub's Secret 13: the
// walk through where slam door #9017 was ends at 887,1240 under the first of the four drills of 875..975, the way to
// Lever#9005; no moment to stop there was ever found in 1,000 frames. fromX is where the walk comes from, for its way.)
s32 Bot::PastSweptCells(const NavGraph& nav, const World& world, bool ae, bool saves, s32 to, s32 fromX)
{
    // (AO: a meat saw seen about that comes down on him stood there, by his middle (MeatSaw::GrindUpObjects). RuptureFarms'
    // path 15, Secret A: "Cross walk 1439,798->1464,798" through the electric wall into the cell under the saw of 1447..1473,
    // then on to the lever at 1489 as the next step: he stood there between the two and the saw had him, three times.)
    const auto over = [&nav, &world, ae](s32 node)
    {
        if (ae)
        {
            return GoToTask::SweepOver(nav, world, node) != nullptr;
        }
        const NavNode& n = nav.Nodes()[node];
        const s32 tall = n.mHalf ? 30 : 60;
        for (const SweepAt& sweep : world.mSweeps)
        {
            const s32 margin = sweep.mByMiddle ? 0 : 12;
            if (sweep.mHalf == n.mHalf && sweep.mVertical && sweep.Hits(0, 200, n.mX - margin, n.mY - tall, n.mX + margin, n.mY))
            {
                return true;
            }
        }
        return false;
    };
    if (!saves || to < 0 || !over(to))
    {
        return to;
    }
    const bool left = nav.Nodes()[to].mX < fromX;
    s32 past = to;
    for (s32 guard = 0; guard < 12 && over(past); guard++)
    {
        s32 next = -1;
        const NavNode& n = nav.Nodes()[past];
        for (s32 k = n.mFirstEdge; k < n.mFirstEdge + n.mEdgeCount; k++)
        {
            if (nav.Edges()[k].mKind == EdgeKind::eWalk && nav.Edges()[k].mLeft == left && (ae || !nav.Nodes()[nav.Edges()[k].mTo].mHazard))
            {
                next = nav.Edges()[k].mTo;
            }
        }
        if (next < 0)
        {
            break;
        }
        past = next;
    }
    // (and on one more cell where that one is the foot of a hoist: the run into a roll under the drills ends there, to be up at once,
    // and not a cell short of it and walked on. The hand run of Mudanchee's Secret 13: rolled to 1012, up held.)
    if (ae && past != to && !over(past))
    {
        const NavNode& n = nav.Nodes()[past];
        for (s32 k = n.mFirstEdge; k < n.mFirstEdge + n.mEdgeCount; k++)
        {
            const NavEdge& e = nav.Edges()[k];
            if (e.mKind != EdgeKind::eWalk || e.mLeft != left || over(e.mTo))
            {
                continue;
            }
            const NavNode& m = nav.Nodes()[e.mTo];
            for (s32 j = m.mFirstEdge; j < m.mFirstEdge + m.mEdgeCount; j++)
            {
                if (nav.Edges()[j].mKind == EdgeKind::eHoistUp)
                {
                    past = e.mTo;
                }
            }
        }
    }
    // (no region check: with the drills known to run, the cells under them are regions of their own, and the cells past
    // them another; a gate between is what would make it another way)
    if (past != to && !over(past) && nav.Nodes()[past].mLine == nav.Nodes()[to].mLine &&
        !Domain::GateBetween(nav, world, nav.Nodes()[to].mX, nav.Nodes()[past].mX, nav.Nodes()[to].mY, nav.Nodes()[to].mHalf))
    {
        return past;
    }
    return to;
}

s32 Bot::PastRunningDrills(s32 to, s32 fromX)
{
    const s32 past = PastSweptCells(mKnow->mNav, mWorld, mIsAe, SavesMudokons(), to, fromX);
    if (past != to)
    {
        Log("the walk ends under a drill at work: on past the drills to " + std::to_string(mKnow->mNav.Nodes()[past].mX) + "," + std::to_string(mKnow->mNav.Nodes()[past].mY));
    }
    return past;
}

s32 Bot::PastScreenGap(s32 node, bool log)
{
    // (told to stop there, he stood two cells short of it for good, the pilot taking the walk as done: the Rupture Farms
    // return's path 11, 2288,316, 240 into its screen, from 2338 three times 400 steps, and the path given up; first by
    // the Cross step's own target, then by the walks that follow one another gone in one go, Replan)
    if (mIsAe || !mKnow || node < 0 || node >= static_cast<s32>(mKnow->mNav.Nodes().size()))
    {
        return node;
    }
    const NavGraph& nav = mKnow->mNav;
    const NavNode& t = nav.Nodes()[node];
    const s32 camX = (t.mX >= 0 ? t.mX / 1024 : (t.mX - 1023) / 1024) * 1024;
    if (t.mX - camX >= 256 && t.mX - camX <= 624)
    {
        return node;
    }
    for (s32 k = t.mFirstEdge; k < t.mFirstEdge + t.mEdgeCount; k++)
    {
        const NavEdge& w = nav.Edges()[k];
        // (and only on, away from where he is: a gap cell on the far side of a step over from his screen is reached by that
        // step, and sent back over it he went to and fro, the Rupture Farms return's path 11's 4336,317 from 3687 on the
        // screen before it)
        const s32 at = AbeNode();
        const bool back = at >= 0 && nav.CameraOf(nav.Nodes()[w.mTo].mX, nav.Nodes()[w.mTo].mY - 5) == nav.CameraOf(nav.Nodes()[at].mX, nav.Nodes()[at].mY - 5);
        // (or, the cell being the first one of its screen, 240 into it, the next cell on along that screen: walked to from the
        // screen before, he comes out of the gap past it, and back to it he went over the gap again, to and fro for good. The
        // Paramonian Temple's path 2, 3687 to 4336 and on to the meat sack at 4536; rolled, its path 6, 615 to 1264.)
        const NavNode& wTo = nav.Nodes()[w.mTo];
        const s32 wLocal = wTo.mX - (wTo.mX >= 0 ? wTo.mX / 1024 : (wTo.mX - 1023) / 1024) * 1024;
        const bool onAlong = (w.mKind == EdgeKind::eWalk || w.mKind == EdgeKind::eRoll) && !back && at >= 0 && nav.CameraOf(wTo.mX, wTo.mY - 5) == nav.CameraOf(t.mX, t.mY - 5) && wLocal >= 256 && wLocal <= 624 &&
                             std::abs(wTo.mX - t.mX) <= NavGraph::GridStep(t.mHalf) && (wTo.mX - t.mX) * (t.mX - nav.Nodes()[at].mX) > 0;
        if (onAlong || (w.mKind == EdgeKind::eWalk && std::abs(nav.Nodes()[w.mTo].mX - t.mX) > 3 * NavGraph::GridStep(t.mHalf) && !back))
        {
            if (log)
            {
                Log("the cell at " + std::to_string(t.mX) + "," + std::to_string(t.mY) + " is past the screen's edge: on over it to " + std::to_string(nav.Nodes()[w.mTo].mX) + "," + std::to_string(nav.Nodes()[w.mTo].mY));
            }
            return w.mTo;
        }
    }
    // (a gap cell on the far side of a step over from his screen: the first cell in from it on its own screen instead. Told
    // to walk to the gap cell itself, he came over the edge and stopped a cell and a half into the screen, outside what the
    // pilot takes as by the edge, walked back for it and over the edge again, to and fro for 20,000 frames: the Rupture
    // Farms return's path 11, 4336,317 from 3487, the way to the board room's door.)
    const s32 cam = nav.CameraOf(t.mX, t.mY - 5);
    // (only for one across the edge from where he is: on its own screen already, he goes on into the gap himself, toward
    // the edge. The Rupture Farms return's path 18, the walk from 265,317 to 240,317 and out to path 16: sent back to 265,
    // where he stood, it was done at once, over and over, in one frame for good.)
    const s32 here = AbeNode();
    const bool across = here >= 0 && nav.CameraOf(nav.Nodes()[here].mX, nav.Nodes()[here].mY - 5) != cam;
    for (s32 k = t.mFirstEdge; across && k < t.mFirstEdge + t.mEdgeCount; k++)
    {
        const NavEdge& w = nav.Edges()[k];
        const NavNode& in = nav.Nodes()[w.mTo];
        const s32 inX = in.mX - camX;
        if (w.mKind == EdgeKind::eWalk && in.mLine == t.mLine && std::abs(in.mX - t.mX) <= 3 * NavGraph::GridStep(t.mHalf) && nav.CameraOf(in.mX, in.mY - 5) == cam && inX >= 256 && inX <= 624)
        {
            if (log)
            {
                Log("the cell at " + std::to_string(t.mX) + "," + std::to_string(t.mY) + " is in its screen's gap: to " + std::to_string(in.mX) + "," + std::to_string(in.mY) + ", the first cell in from it");
            }
            return w.mTo;
        }
    }
    return node;
}

bool Bot::NoStopAt(s32 node) const
{
    if (!mKnow || node < 0 || node >= static_cast<s32>(mKnow->mNav.Nodes().size()))
    {
        return false;
    }
    const NavGraph& nav = mKnow->mNav;
    const NavNode& at = nav.Nodes()[node];
    if (at.mTrapDoor >= 0 && SwitchTurns(nav.Input().mFeatures[at.mTrapDoor].mSwitch))
    {
        return true;
    }
    // (the game's wall gets what is within 4 of where the map puts it, and he is some 12 to a side)
    const s32 reach = 4 + (at.mHalf ? 6 : 12);
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind == FeatureKind::eBarrier && f.mBeam && f.mHalf == at.mHalf && f.mY1 <= at.mY && f.mY2 >= at.mY - 40 && std::abs(at.mX - f.mX1) <= reach && WorkerTurns(f.mSwitch))
        {
            return true;
        }
    }
    return false;
}

bool Bot::ExitAllowed(BaseMap& map, const NavFeature& exit, bool* sideTrip)
{
    s32 destLevel = exit.mDestLevel;
    s32 destPath = exit.mDestPath;
    // AE, saving them: an express well that leads out of the path only with its switch on: to where it leads then. The
    // Mudomo vault's path 3, the well at 2537,1259 that the Paramite's ring (sw100) turns to path 14, Secret 16; read as a
    // well within the path it was a way out to nowhere, and path 14 was never gone to.
    const bool onWell = mIsAe && SavesMudokons() && exit.mKind == FeatureKind::eWellExpress && exit.mSwitch > 1 && exit.mDestPath < 0 && exit.mOnDestPath >= 0 && exit.mOnDestLevel == mAbe.mLevel;
    if (onWell)
    {
        destLevel = exit.mOnDestLevel;
        destPath = exit.mOnDestPath;
        // (not one whose path was given up after deaths in it: SecretFailed)
        if (mSecretPathsGivenUp.count(destLevel * 1000 + destPath) != 0)
        {
            return false;
        }
    }
    *sideTrip = false;
    if (destLevel != mAbe.mLevel)
    {
        return true;
    }
    // A door elsewhere wants a switch that is got at through one of the ways out of here (a hub and the paths
    // around it): that way, and no other while there is one
    std::set<s32> errands = mLevel.ErrandExits(mAbe.mPath, [this](s32 path, s32 sw)
                                               { return mWorld.Switch(sw) == 0 && mErrandsLeft.count({mAbe.mLevel * 1000 + path, sw}) == 0; });
    // (AO: with every errand given up, the ones still off are gone for again: the door that wants them is the only way on,
    // and in the path a way may show this time (AO's errands given up are planned for again there). The Scrabanian
    // Temple's hub, back from path 5 with the torches of paths 4, 6 and 9 given up: nowhere left to go, stuck for good.)
    // (only from a path with no errand of its own, the hub: from one of the paths around it, the door back to the hub was
    // shut to him by the errand of another path off it. The Scrabanian Temple's path 4, its bells rung, held there.)
    if (errands.empty() && !mIsAe && mLevel.Errands(mAbe.mPath).empty())
    {
        errands = mLevel.ErrandExits(mAbe.mPath, [this](s32, s32 sw)
                                     { return mWorld.Switch(sw) == 0; });
    }
    // (not by a door that is shut for good, one that a switch on has shut: Hub 2's doors to the Zulags it has done.
    // With none left, the errand is no bar to the other ways out.)
    // (nor by one given up as no way out at all: Brewery path 18, the door Abe falls in by. Only that way back to
    // the hub was allowed, it never leads out, and the way on to path 19 was never planned.)
    std::set<s32> givenUp;
    for (std::size_t i = 0; mKnow && i < mKnow->mNav.Exits().size(); i++)
    {
        const NavExit& x = mKnow->mNav.Exits()[i];
        const auto total = mFailedTotal.find(Domain::ExitName(mKnow->mNav, x));
        if (total != mFailedTotal.end() && total->second >= 6)
        {
            givenUp.insert(x.mFeature);
        }
    }
    for (auto it = errands.begin(); mKnow && it != errands.end();)
    {
        const bool open = ErrandOpenHere(mKnow->mNav, mWorld, *it, mAbe.mLevel, givenUp, mIsAe && SavesMudokons());
        it = open ? std::next(it) : errands.erase(it);
    }
    // AE, saving them, the Barracks: a door into a path he has been in and left Mudokons in, to a camera of it he has not
    // come into it by: before any errand. The Barracks' path 7 has a door into each of Block 3's suites in path 15. In by
    // Suite D's, the others were "can't be had from here"; with the wheels turned before, no switch of its doors was ever
    // not as it was, and the errand for the War Room's door (Block 4) took the run on with six of them left, smg27.
    if (mIsAe && SavesMudokons() && mWorld.mBarracks && exit.mKind == FeatureKind::eDoor && exit.mDestCamera >= 0 && mVisitedPaths.count({destLevel, destPath}) != 0 && destPath != mAbe.mPath &&
        mTripsGivenUp.count(destLevel * 1000 + destPath) == 0)
    {
        const s32 key = destLevel * 1000 + destPath;
        const auto was = mPathLeft.find(key);
        if (was != mPathLeft.end() && was->second.mMudokons > 0 && was->second.mArrivals < 6 && was->second.mCams.count(exit.mDestCamera) == 0)
        {
            if (mReturnSaid.insert({key, 0x100000000ull + static_cast<u64>(exit.mDestCamera)}).second)
            {
                Log("back into path " + std::to_string(destPath) + " for its " + std::to_string(was->second.mMudokons) + " Mudokons left: by the door into its camera " + std::to_string(exit.mDestCamera) + ", not come in by");
            }
            *sideTrip = true;
            return true;
        }
    }
    if (!errands.empty())
    {
        return errands.count(destPath) != 0;
    }
    const s32 here = mLevel.Distance(mAbe.mPath);
    const s32 there = mLevel.Distance(destPath);
    // (AE save_all, the Brewery's path 20: Secret 27's path 15 is weighed as a path off the way below, though its door out
    // to path 25 makes it one nearer the way on. Taken for the way on, it was not one of the paths off the way worth the
    // detour, and the run left by the wheel's door to path 25 without its three, s27 seed 1.)
    const bool ringThere = mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 20 && destLevel == mAbe.mLevel && destPath == 15;
    // (and not again once given up: put back to the save at its door, he went in again at once, s27 build 16)
    if (ringThere && mTripsGivenUp.count(destLevel * 1000 + destPath) != 0)
    {
        return false;
    }
    if (there >= 0 && (here < 0 || there < here) && !ringThere)
    {
        return true;
    }
    // AE, saving them: back into a path he has been in and left Mudokons in, once a switch of its doors, gates and walls
    // is not as it was when he left it, once for each way they are. The Barracks' Block 3: Suites C and D in path 15,
    // whose doors wheels C and D in path 7 open; turned after the first visit, and the run went on to Block 4.
    if (mIsAe && SavesMudokons() && mWorld.mBarracks && mVisitedPaths.count({destLevel, destPath}) != 0 && destPath != mAbe.mPath && mTripsGivenUp.count(destLevel * 1000 + destPath) == 0)
    {
        const s32 key = destLevel * 1000 + destPath;
        const auto was = mPathLeft.find(key);
        if (was != mPathLeft.end() && was->second.mMudokons > 0)
        {
            auto doors = mPathDoorSwitches.find(key);
            if (doors == mPathDoorSwitches.end())
            {
                std::vector<s32> sws;
                NavInput input;
                World world;
                if (GameView::ReadPath(map, destPath, input, world))
                {
                    for (const NavFeature& f : input.mFeatures)
                    {
                        if (f.mSwitch > 1 && f.mSwitch < 256 && (f.mKind == FeatureKind::eDoor || f.mKind == FeatureKind::eBarrier))
                        {
                            sws.push_back(f.mSwitch);
                        }
                    }
                }
                doors = mPathDoorSwitches.emplace(key, sws).first;
            }
            // (and the switch of the way in itself: the Barracks' path 7 has its own doors into Suites C and D of path 15,
            // on the switches of wheels C and D, 190 and 250)
            std::vector<s32> watched = doors->second;
            if (exit.mSwitch > 1 && exit.mSwitch < 256)
            {
                watched.push_back(exit.mSwitch);
            }
            // (as they were when he was last in it: the snapshot is taken again each think there, so once back in and out
            // with nothing changed there is no going back again)
            s32 changed = -1;
            for (const s32 sw : watched)
            {
                changed = changed < 0 && was->second.mSwitches[sw] != static_cast<u8>(mWorld.Switch(sw) & 0xff) ? sw : changed;
            }
            if (changed >= 0)
            {
                if (mReturnSaid.insert({key, DoorsHash(watched)}).second)
                {
                    Log("back into path " + std::to_string(destPath) + " for its " + std::to_string(was->second.mMudokons) + " Mudokons left: switch " + std::to_string(changed) + " of its doors is not as it was");
                }
                *sideTrip = true;
                return true;
            }
        }
    }
    // Off the way (a secret area, a dead end): only for an ending that wants Mudokons, only once, and only if
    // looking at that path says there's something there to be had and a way back from it
    // (AE save_all: sick ones count only once he can cure them)
    // (AE save_all, the Brewery's path 20: or Secret 27's three sick ones in path 15, whose ring giver #3006 is there with them.
    // With the ring used up on Zulag 13's, path 15 was no way off at all, and the run went on to path 25 without them, s27 seed 1.)
    if (mProfile.mEnding != Ending::eAny && mLevel.Mudokons(destPath, !(mIsAe && SavesMudokons()) || mWorld.mHealing || ringThere) > 0 && mVisitedPaths.count({destLevel, destPath}) == 0 &&
        mTripsGivenUp.count(destLevel * 1000 + destPath) == 0)
    {
        auto known = mSideTrips.find(destPath);
        if (known == mSideTrips.end())
        {
            SideTrip trip;
            NavInput input;
            World world;
            if (GameView::ReadPath(map, destPath, input, world))
            {
                world.mHealing = mWorld.mHealing;
                // (AE, saving them, the Brewery: the Brewery's own, for World::CantCure's ring giver in the path. Path 20's way
                // to Secret 27, path 15: its three sick Mudokons #2003 #2010 #2011 and the ring giver #3006 with them were
                // weighed as one Mudokon there and none in reach, "not worth going", and the run never went, c48.)
                world.mBrewery = mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && destLevel == mAbe.mLevel && mAbe.mPath == 20 && destPath == 15;
                NavGraph nav;
                input.mSaves = SavesMudokons();
                input.mFeeco = destLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot) || destLevel == static_cast<s32>(EReliveLevelIds::eFeeCoDepot_Ender);
                input.mBarracks = destLevel == static_cast<s32>(EReliveLevelIds::eBarracks) || destLevel == static_cast<s32>(EReliveLevelIds::eBarracks_Ender);
                input.mZulag7 = destLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && destPath == 6;
                input.mZulag2 = destLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && destPath == 2;
                nav.Build(input);
                // Where Abe comes in: the door or well this one is paired with, else anywhere on its camera
                s32 entry = -1;
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    const bool pair = (exit.mKind == FeatureKind::eDoor && f.mKind == FeatureKind::eDoor && f.mA == exit.mB) || (exit.mKind == FeatureKind::eWellExpress && (f.mKind == FeatureKind::eWellExpress || f.mKind == FeatureKind::eWellLocal) && f.mB == (onWell ? exit.mOnA : exit.mA));
                    if (pair && f.mCamera == (onWell ? exit.mOnDestCamera : exit.mDestCamera) && entry < 0)
                    {
                        entry = nav.NodeAt((f.mX1 + f.mX2) / 2, f.mY2, f.mHalf, 60);
                    }
                }
                for (std::size_t i = 0; entry < 0 && i < nav.Nodes().size(); i++)
                {
                    for (const NavFeature& f : nav.Input().mFeatures)
                    {
                        if (f.mCamera == (onWell ? exit.mOnDestCamera : exit.mDestCamera) && nav.CameraOf(f.mX1, f.mY1) == nav.CameraOf(nav.Nodes()[i].mX, nav.Nodes()[i].mY - 5))
                        {
                            entry = static_cast<s32>(i);
                            break;
                        }
                    }
                }
                const LevelGraph& level = mLevel;
                const s32 level_ = mAbe.mLevel;
                trip = Domain::WeighSideTrip(nav, world, entry, [&level, level_, there](const NavFeature& f)
                                             { return f.mDestLevel != level_ || (level.Distance(f.mDestPath) >= 0 && (there < 0 || level.Distance(f.mDestPath) < there)); });
            }
            known = mSideTrips.emplace(destPath, trip).first;
            const s32 worth = mProfile.mEnding == Ending::eKillAll ? trip.mMudokons : trip.mRescuable;
            Log("path " + std::to_string(destPath) + " is off the way: " + std::to_string(trip.mThere) + " Mudokons there, " + std::to_string(trip.mMudokons) + " of them in reach, " + std::to_string(trip.mRescuable) + " with a bird portal, " + (trip.mWayBack ? "a way back" : "no way back") + ": " + (worth > 0 && trip.mWayBack ? "worth the detour" : "not worth going"));
        }
        const SideTrip& trip = known->second;
        // A kill only needs Abe next to the Mudokon; a rescue needs a portal too
        const s32 worth = mProfile.mEnding == Ending::eKillAll ? trip.mMudokons : trip.mRescuable;
        if (worth > 0 && trip.mWayBack)
        {
            *sideTrip = true;
            // (gone into by such a well: no saves in it until its Mudokons are saved, given up after a few deaths, MaybeCheckpoint)
            if (onWell)
            {
                mSideTripWellPath = destLevel * 1000 + destPath;
            }
            return true;
        }
        return false;
    }
    if (mNewPathFor == mAbe.mPath && mVisitedPaths.count({destLevel, destPath}) == 0)
    {
        return true;
    }
    // (or one he has been in that leads on to one he has not: a path may be several places, each with its own
    // door from here, and the planner takes the door least gone for. FeeCo's hub back from Bonewerkz: the
    // Barracks are by way of its path 9, been in three times over by two other doors.)
    if (mNewPathFor == mAbe.mPath && mIsAe && mLevel.LeadsToNew(destPath, mAbe.mPath, [this, destLevel](s32 path)
                                                                 { return mVisitedPaths.count({destLevel, path}) != 0; }))
    {
        return true;
    }
    // A level with no way out known: anywhere new
    return here < 0 && there < 0 && mVisitedPaths.count({destLevel, destPath}) == 0;
}

void Bot::BanEdge(s32 edge)
{
    if (mKnow && edge >= 0)
    {
        const NavEdge& e = mKnow->mNav.Edges()[edge];
        Log("ban " + mKnow->mNav.EdgeName(e) + " edge " + std::to_string(mKnow->mNav.Nodes()[e.mFrom].mX) + "," + std::to_string(mKnow->mNav.Nodes()[e.mFrom].mY) + " -> " + std::to_string(mKnow->mNav.Nodes()[e.mTo].mX) + "," + std::to_string(mKnow->mNav.Nodes()[e.mTo].mY));
        mKnow->mBannedEdges.insert(edge);
    }
}

void Bot::UnbanEdge(s32 edge)
{
    if (mKnow && edge >= 0 && mKnow->mBannedEdges.erase(edge) != 0)
    {
        const NavEdge& e = mKnow->mNav.Edges()[edge];
        Log("unban " + mKnow->mNav.EdgeName(e) + " edge " + std::to_string(mKnow->mNav.Nodes()[e.mFrom].mX) + "," + std::to_string(mKnow->mNav.Nodes()[e.mFrom].mY) + " -> " + std::to_string(mKnow->mNav.Nodes()[e.mTo].mX) + "," + std::to_string(mKnow->mNav.Nodes()[e.mTo].mY));
    }
}

void Bot::BanZEdge(s32 edge, s32 at)
{
    BanEdge(edge);
    if (mKnow && edge >= 0 && at >= 0)
    {
        const NavNode& n = mKnow->mNav.Nodes()[at];
        mZBans[{mAbe.mLevel * 1000 + mAbe.mPath, mKnow->mNav.CameraOf(n.mX, n.mY - 5)}].insert(edge);
    }
}

bool Bot::ForgiveMineBlocks()
{
    if (mIsAe || !SavesMudokons() || !mKnow || mKnow->mMineBlocked.empty() || mLastChances[{mAbe.mLevel, mAbe.mPath}] >= 4)
    {
        return false;
    }
    Log("no plan at all: the " + std::to_string(mKnow->mMineBlocked.size()) + " ways the flying mines left no time for once more");
    mKnow->mMineBlocked.clear();
    mWorld.mMineBlocked.clear();
    return true;
}

bool Bot::MineBlockEdge(s32 edge)
{
    if (mIsAe || !mKnow || edge < 0)
    {
        BanEdge(edge);
        return false;
    }
    const NavGraph& nav = mKnow->mNav;
    const NavEdge& e = nav.Edges()[edge];
    const s32 camFrom = nav.CameraOf(nav.Nodes()[e.mFrom].mX, nav.Nodes()[e.mFrom].mY - 5);
    const s32 camTo = nav.CameraOf(nav.Nodes()[e.mTo].mX, nav.Nodes()[e.mTo].mY - 5);
    std::vector<u32> bombs;
    for (const Entity& bomb : mWorld.mEntities)
    {
        const s32 cam = nav.CameraOf(bomb.CentreX(), bomb.mY2 - 5);
        if (bomb.mKind == EntityKind::eMovingBomb && !bomb.mGone && mWorld.Switch(bomb.mSwitch) == 0 && bomb.mHalf == nav.Nodes()[e.mFrom].mHalf && (cam == camFrom || cam == camTo))
        {
            bombs.push_back(bomb.mId);
        }
    }
    if (bombs.empty())
    {
        BanEdge(edge);
        return false;
    }
    Log("the way " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + " -> " + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + " wants the " +
        std::to_string(bombs.size()) + " flying mines of its screen gone");
    mKnow->mMineBlocked[edge] = bombs;
    return true;
}

// AO: a fall down to within three cells (and one) of a bird portal of his that isn't open: landing there its doves fly off,
// and it is gone (AO BirdPortal::IsScaredAway, 75 off). A walk there is chanted open first (GoToTask); a fall can't be
// stopped. The Stock Yards' way back, path 2: off the floor's end at 1464,315 he landed at 1514,722, 74 off the portal of
// 1590, and it was gone; the hoist down at 1464 lands out of its reach. (Kept from both the plan (Bot's domain) and the
// ways (EdgeCostFn).)
bool Bot::FallScaresPortal(const NavGraph& nav, const World& world, const NavEdge& e, const std::set<s32>* let, bool* dear)
{
    // (AE, in a run that saves Mudokons: any way at all from out of the reach of the doves of a Mudokons' bird portal that wait
    // for the chant into it (World::mPortalsIdle, BirdPortal::IsScaredAway: under 75 off, within 30 of their floor). Necrum's
    // path 2, Secret 11: down from 1912,1640 to 1937,1780 by the portal of 1912 for the UXBs, its doves flew off, and the
    // Mudokons were chanted for in vain. The guide comes onto that floor from the right and chants from right of the drill.)
    // (only a way down, more than 30 lower, that he can't take back: along a floor or up, he goes on off the screen and
    // back, and the doves are there again. The Mines' path 4: the walk along 1500 past the portal of 1812 and the one
    // along 980 past the portal of 3437 are the only ways on, and refused they cut the path in two.)
    if (nav.Input().mIsAe && nav.Input().mSaves)
    {
        const NavNode& to = nav.Nodes()[e.mTo];
        const NavNode& from = nav.Nodes()[e.mFrom];
        const s32 scale = to.mHalf ? 2 : 1;
        // (and from a floor he was left on with no way on but such a one, PathKnowledge::mDovesLet: down there all the
        // same, and the doves are brought back later. The Mines' path 4: the ledge of 1837..2062,1400, whose fall and hoist
        // down by the portal of 1812,1500 are its ways off but back past the drills; he died there 175 times.)
        if ((to.mY - from.mY) * scale <= 30 || (let && let->count(from.mLine) != 0))
        {
            return false;
        }
        for (const RockAt& doves : world.mPortalsIdle)
        {
            const bool toIn = doves.mHalf == to.mHalf && std::abs(to.mX - doves.mX) * scale < 75 && std::abs(to.mY - doves.mY) * scale < 30;
            const bool fromIn = doves.mHalf == from.mHalf && std::abs(from.mX - doves.mX) * scale < 75 && std::abs(from.mY - doves.mY) * scale < 30;
            // (but a teleporter's to a floor with another teleporter on it that leads off it: a way he takes back, as a
            // walk. Bonewerkz' Secret 22: the lever's of 808,328 to 1062,460, by the portal of 1087, whose plate of 862 sends
            // him up to 1062,359; refused, the rescue waited on the raid's cell for 12,000 frames.)
            bool back = false;
            for (const NavEdge& o : toIn && !fromIn && e.mKind == EdgeKind::eTeleport ? nav.Edges() : NoneOf<NavEdge>())
            {
                back = back || (o.mKind == EdgeKind::eTeleport && nav.Nodes()[o.mFrom].mLine == to.mLine && nav.Nodes()[o.mTo].mLine != to.mLine);
            }
            // (dear then, for whoever asks: the doves fly off all the same, and the way back onto the screen for them is had
            // otherwise where there is one)
            if (toIn && !fromIn && back && dear)
            {
                *dear = true;
            }
            if (toIn && !fromIn && !back)
            {
                return true;
            }
        }
        return false;
    }
    // (AO: a hoist up or down that puts him within reach of the doves of a bird portal, AoDovesScared, when another hoist
    // between the same two floors doesn't. RuptureFarms' return path 15: back up from 7508,1175 to 7508,793, 37 off the
    // portal of 7471, after the two rescues below; its doves flew off and that portal was the only way out. The hoist at 7558
    // lands 87 off it. Open too: the way into it is from out of its doves' reach (NavGraph), and from 7508 back over the hole
    // to 7558 he turned back every time.)
    if (!nav.Input().mIsAe && (e.mKind == EdgeKind::eHoistUp || e.mKind == EdgeKind::eHoistDown))
    {
        // (a Mudokons' bird portal too, World's: the same doves. The Rupture Farms return's path 16, the portal of 3624.)
        const auto scares = [&nav, &world](const NavEdge& h)
        {
            const NavNode& to = nav.Nodes()[h.mTo];
            const NavNode& from = nav.Nodes()[h.mFrom];
            for (const NavFeature& portal : nav.Input().mFeatures)
            {
                if (portal.mKind != FeatureKind::ePortal || portal.mHalf != to.mHalf || !Domain::AoDovesScared(to.mX, to.mY, portal.mX1, portal.mY2, to.mHalf) ||
                    Domain::AoDovesScared(from.mX, from.mY, portal.mX1, portal.mY2, from.mHalf))
                {
                    continue;
                }
                return true;
            }
            for (const Entity& portal : nav.Input().mSaves && Domain::MudokonLeft(world) ? world.mEntities : NoneOf<Entity>())
            {
                if (portal.mKind == EntityKind::eBirdPortal && !portal.mGone && portal.mHalf == to.mHalf && Domain::AoDovesScared(to.mX, to.mY, portal.mX1, portal.mY2, to.mHalf) &&
                    !Domain::AoDovesScared(from.mX, from.mY, portal.mX1, portal.mY2, from.mHalf))
                {
                    return true;
                }
            }
            return false;
        };
        if (!scares(e))
        {
            return false;
        }
        // (or from a floor level with it on its screen that a way goes straight onto from it: the Rupture Farms return's path
        // 16, down from 3562,1174 to 3562,1276, 62 off the portal of 3624: its doves flew off every time, and the way back down
        // landed there again. The guide jumps the gap to the left floor and comes down by the hoist of 3462 out of their reach.)
        const s32 fromLine = nav.Nodes()[e.mFrom].mLine;
        const NavNode& eFrom = nav.Nodes()[e.mFrom];
        std::set<s32> levelLines{fromLine};
        for (const NavEdge& j : nav.Edges())
        {
            const NavNode& jFrom = nav.Nodes()[j.mFrom];
            const NavNode& jTo = nav.Nodes()[j.mTo];
            if (jFrom.mLine == fromLine && jTo.mLine != fromLine && jTo.mHalf == eFrom.mHalf && std::abs(jTo.mY - eFrom.mY) <= 5 &&
                nav.CameraOf(jTo.mX, jTo.mY - 5) == nav.CameraOf(eFrom.mX, eFrom.mY - 5))
            {
                levelLines.insert(jTo.mLine);
            }
        }
        for (const NavEdge& o : nav.Edges())
        {
            // (the same floor he leaves, and up or down to the same height on the same screen: there 7508,793 and 7558,793 are
            // two floors either side of the hole, hopped between)
            const NavNode& oTo = nav.Nodes()[o.mTo];
            const NavNode& eTo = nav.Nodes()[e.mTo];
            if (&o != &e && o.mKind == e.mKind && levelLines.count(nav.Nodes()[o.mFrom].mLine) != 0 && oTo.mHalf == eTo.mHalf && std::abs(oTo.mY - eTo.mY) <= 5 &&
                nav.CameraOf(oTo.mX, oTo.mY - 5) == nav.CameraOf(eTo.mX, eTo.mY - 5) && !scares(o))
            {
                return true;
            }
        }
        return false;
    }
    if (nav.Input().mIsAe || e.mKind != EdgeKind::eFall)
    {
        return false;
    }
    const NavNode& to = nav.Nodes()[e.mTo];
    const NavNode& from = nav.Nodes()[e.mFrom];
    if (std::abs(from.mY - to.mY) <= 30)
    {
        return false;
    }
    for (const NavFeature& portal : nav.Input().mFeatures)
    {
        const s32 px = (portal.mX1 + portal.mX2) / 2;
        const s32 near = (to.mHalf ? 38 : 76) + NavGraph::GridStep(to.mHalf);
        if (portal.mKind != FeatureKind::ePortal || portal.mHalf != to.mHalf || std::abs(portal.mY2 - to.mY) > 30 || std::abs(px - to.mX) >= near)
        {
            continue;
        }
        bool open = false;
        for (const RockAt& at : world.mPortalsOpen)
        {
            open = open || (std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 120);
        }
        if (!open)
        {
            return true;
        }
    }
    return false;
}

// The cells of a running jump's run-up (from where it starts to where it takes off, NavEdge::mX) that are out in the
// open on a screen where an awake Slig walks that floor (one that shoots at once at what it sees)
s32 Bot::OpenRunUnderSligs(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[e.mFrom];
    const s32 takeoff = e.mX != 0 ? e.mX : from.mX;
    const s32 lo = std::min(from.mX, takeoff);
    const s32 hi = std::max(from.mX, takeoff);
    s32 open = 0;
    for (const NavNode& n : nav.Nodes())
    {
        if (n.mLine != from.mLine || n.mX < lo || n.mX > hi || n.mHidden || n.mHiddenStill)
        {
            continue;
        }
        const s32 cam = nav.CameraOf(n.mX, n.mY - 5);
        for (const SligAt& slig : world.mSligs)
        {
            if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == n.mHalf && std::abs(slig.mY - n.mY) <= 30 && slig.mSightDelay < World::kOutrunDelay && nav.CameraOf(slig.mX, slig.mY - 5) == cam)
            {
                open++;
                break;
            }
        }
    }
    return open;
}

// AE: a node on the screen of a bird portal (one of the map's: its doves are only there while that screen is shown)
bool Bot::OntoDovesScreen(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& n = nav.Nodes()[node];
    const s32 cam = nav.CameraOf(n.mX, n.mY - 5);
    for (const Entity& portal : world.mEntities)
    {
        if (portal.mKind == EntityKind::eBirdPortal && !portal.mGone && nav.CameraOf(portal.CentreX(), portal.mY2 - 5) == cam)
        {
            return true;
        }
    }
    return false;
}

// AE: a node in a shadow on a floor an awake Slig walks on its screen, whose beat as watched ends within 40 of it
bool Bot::BeatEndsBy(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& n = nav.Nodes()[node];
    if (!n.mHidden && !n.mHiddenStill)
    {
        return false;
    }
    const s32 cam = nav.CameraOf(n.mX, n.mY - 5);
    for (const SligAt& slig : world.mSligs)
    {
        if (slig.mAsleep || slig.mPossessed || slig.mHalf != n.mHalf || std::abs(slig.mY - n.mY) > 30 || nav.CameraOf(slig.mX, slig.mY - 5) != cam || slig.mBeatMax <= slig.mBeatMin)
        {
            continue;
        }
        if (std::abs(slig.mBeatMin - n.mX) <= 40 || std::abs(slig.mBeatMax - n.mX) <= 40 || (n.mX > slig.mBeatMin && n.mX < slig.mBeatMax))
        {
            return true;
        }
    }
    return false;
}

std::vector<s32> Bot::OpenSligKey(const World& world, const NavNode& to)
{
    std::vector<s32> key;
    const s32 scale = to.mHalf ? 2 : 1;
    for (std::size_t i = 0; i < world.mSligs.size(); i++)
    {
        const SligAt& s = world.mSligs[i];
        if (!s.mAsleep && !s.mPossessed && s.mHalf == to.mHalf && std::abs(s.mY - to.mY) * scale <= 45)
        {
            key.push_back(s.mId != 0 ? static_cast<s32>(s.mId) : (1 << 20) + static_cast<s32>(i));
        }
    }
    std::sort(key.begin(), key.end());
    return key;
}

NavGraph::EdgeCost Bot::EdgeCostFn(bool pastScrabs, bool inTheOpen, bool pastFacing) const
{
    // What is true of the world is taken once (Planner/EdgeCost/Facts.cpp), the rules ask about a way (Planner/EdgeCost/*.cpp, listed in Rules.cpp), and
    // the costs put round them (Layers.cpp) make a way dearer or stricter, in this order.
    const std::shared_ptr<EdgeSituation> situation = std::make_shared<EdgeSituation>();
    situation->mPastScrabs = pastScrabs;
    situation->mInTheOpen = inTheOpen;
    situation->mPastFacing = pastFacing;
    situation->mFrameNow = &mAbe.mFrame;
    TakeThePlainFacts(*situation);
    FindTheSwitchesThatKeepTurningOver(*situation);
    FindTheEdgeHeWasSentToFleeBy(*situation);
    FindWhetherHeHasThePowerToGoUnseen(*situation);
    FindWhetherThePowerToGoUnseenCanBeHadFirst(*situation);
    FindWhereFlyingSligsFly(*situation);
    FindWhereARefusalIsNoted(*situation);
    FindTheLiftsKeptForAGlukkon(*situation);
    FindTheLiftsThePlanNeeds(*situation);
    FindTheSligsThatNeverLeaveTheirScreen(*situation);
    FindTheBeastAndTheBackgroundSligs(*situation);
    FindTheSligsThatWalkInPairs(*situation);
    FindTheScrabsThatWereStopped(*situation);
    FindWhetherLiftsAreCalledBack(*situation);
    NavGraph::EdgeCost cost = EdgeRules::AsCostFunction(situation);
    cost = MakeCellsHeDiedAtOftenDear(*situation, cost);
    cost = MakeLandingsByADovesScreenDear(*situation, cost);
    cost = MakeDropsOntoASligsFloorInTheBreweryDearOrRefused(*situation, cost);
    cost = MakeAFallOntoGreetersDearInFeeCoDepotPath10(*situation, cost);
    cost = MakeTheHopOntoASligsLedgeInFeeCoLobbyDear(*situation, cost);
    cost = MakeWalkingOnATeleportersPlateDear(*situation, cost);
    cost = MakeAHopByAnElectricWallThatPlatesTurnOnDear(*situation, cost);
    FindTheSligsThatShootFromTheBackground(*situation);
    cost = MakeAStepOntoAFloorWithAnAwakeSligDearInAo(*situation, cost);
    cost = MakeAWayAnOpenPieceFoundNoWindowForDear(*situation, cost);
    cost = PreferTheWayDownWithTheFewestOpenFrames(*situation, cost);
    return MakeCellsInTheOpenOfBackgroundSligsDear(*situation, cost);
}

NavGraph::EdgeCost Bot::MemoEdgeCost(NavGraph::EdgeCost inner) const
{
    struct Memo final
    {
        std::vector<s32> mCost;
        // 0: not asked yet, 1: asked and no line written, 2: asked and mWrote written to RefusedAt
        std::vector<u8> mState;
        std::vector<s32> mWrote;
    };
    if (!mKnow)
    {
        return inner;
    }
    const NavEdge* first = mKnow->mNav.Edges().data();
    const std::size_t count = mKnow->mNav.Edges().size();
    const std::shared_ptr<Memo> memo = std::make_shared<Memo>();
    memo->mCost.assign(count, 0);
    memo->mState.assign(count, 0);
    memo->mWrote.assign(count, 0);
    s32* refused = &mRefusedAt;
    return [inner = std::move(inner), memo, first, count, refused](const NavEdge& e) -> s32
    {
        if (std::less<const NavEdge*>()(&e, first) || !std::less<const NavEdge*>()(&e, first + count))
        {
            return inner(e);
        }
        const std::size_t i = static_cast<std::size_t>(&e - first);
        if (memo->mState[i] != 0)
        {
            if (memo->mState[i] == 2)
            {
                *refused = memo->mWrote[i];
            }
            return memo->mCost[i];
        }
        const s32 kept = *refused;
        const s32 kNone = -987654321;
        *refused = kNone;
        const s32 cost = inner(e);
        memo->mCost[i] = cost;
        if (*refused == kNone)
        {
            *refused = kept;
            memo->mState[i] = 1;
        }
        else
        {
            memo->mWrote[i] = *refused;
            memo->mState[i] = 2;
        }
        return cost;
    };
}

bool Bot::BeatIn(const std::vector<SligBeat>& beats, const SligAt& slig, s32& lo, s32& hi)
{
    lo = slig.mBeatMin;
    hi = slig.mBeatMax;
    if (hi <= lo)
    {
        for (const SligBeat& beat : beats)
        {
            if (beat.mHalf == slig.mHalf && std::abs(beat.mY - slig.mY) <= 45 && slig.mX >= beat.mMinX - 30 && slig.mX <= beat.mMaxX + 30 && beat.mMaxX - beat.mMinX >= 150)
            {
                lo = beat.mMinX;
                hi = beat.mMaxX;
            }
        }
    }
    return hi > lo;
}

bool Bot::BeatOf(const SligAt& slig, s32& lo, s32& hi) const
{
    return BeatIn(mBeats, slig, lo, hi);
}

bool Bot::BeatStaysOnScreen(const SligAt& slig) const
{
    const NavGraph& nav = mKnow->mNav;
    const s32 cam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
    s32 lo = 0;
    s32 hi = 0;
    BeatOf(slig, lo, hi);
    return hi > lo && nav.CameraOf(lo, slig.mY - 5) == cam && nav.CameraOf(hi, slig.mY - 5) == cam && nav.CameraOf(slig.mX, slig.mY - 5) == cam;
}

Gait Bot::GaitFor(s32 cells)
{
    // Runs when it's worth it; a person isn't as exact about when that is
    // With a Slog up and about there is no time to stroll
    for (const SlogAt& slog : mWorld.mSlogs)
    {
        if (!slog.mAsleep && std::abs(slog.mX - mAbe.mX) < 2500 && std::abs(slog.mY - mAbe.mY) < 600)
        {
            return cells >= 2 ? Gait::eRun : Gait::eWalk;
        }
    }
    // (nor with an AO Scrab on his floor, which comes after him as soon as it sees him: the Scrabanian Temple's door 8,
    // "start running right with the Scrab in hot pursuit", walked to the lever of 6002 it had him from behind)
    for (const ScrabAt& scrab : mWorld.mScrabs)
    {
        // (or on a ledge over it, which it comes down off to him: there it followed him along its ledge and jumped down)
        if (!mIsAe && !scrab.mPossessed && std::abs(scrab.mX - mAbe.mX) < 1000 && scrab.mY - mAbe.mY <= 30 && mAbe.mY - scrab.mY <= 150)
        {
            return cells >= 2 ? Gait::eRun : Gait::eWalk;
        }
    }
    // (AE, saving them all: nor on a run of crossings unseen for a while only, gone in one go. FeeCo's path 3: walked the four cells from 1112,2020 to the fence's
    // gap with the lock's power running out)
    if (mIsAe && SavesMudokons() && mWorld.mInvisible && mUnseenMerged)
    {
        return cells >= 2 ? Gait::eRun : Gait::eWalk;
    }
    const s32 runFrom = mProfile.mHuman ? 5 + static_cast<s32>(mRng.Below(5)) : 6;
    return cells >= runFrom ? Gait::eRun : Gait::eWalk;
}

bool Bot::UndoFloorRule(StuckWhy why)
{
    const s32 key = mAbe.mLevel * 1000 + mAbe.mPath;
    if (!mFloorRule.mSet || mFloorRule.mKey != key || why != StuckWhy::eNoPlan || mIsAe || !SavesMudokons())
    {
        return false;
    }
    std::size_t floor = mCheckpoints.size();
    for (std::size_t i = 0; i < mCheckpoints.size(); i++)
    {
        if (mCheckpoints[i].mCheckpoint.mFrame == mFloorRule.mFrame && mCheckpoints[i].mPathKey == key)
        {
            floor = i;
        }
    }
    mFloorRule.mSet = false;
    if (floor == mCheckpoints.size() || floor == 0)
    {
        return false;
    }
    mRuledOut.erase({key, mFloorRule.mAction});
    mFailedActions.erase(mFloorRule.mAction);
    mActionDeaths.erase(mFloorRule.mAction);
    mFloorUndone[key]++;
    mCheckpoints.resize(floor);
    mCheckpoints.back().mAttempts = 0;
    Log("no way out with " + mFloorRule.mAction + " ruled out from the save after the rescue: taken back, and back to f=" + std::to_string(mCheckpoints.back().mCheckpoint.mFrame) + ", the one before it (" +
        std::to_string(mFloorUndone[key]) + " of " + std::to_string(kFloorUndoneMax) + ")");
    return true;
}

// The frames in the open from the key press of a way down to the nearest safe place of the floor it lands on (a shadow, or a mine car:
// boarding it is kBoardCar more), the walk between at OpenPiece's pace; -1 when the floor has none
static s32 AeOpenFramesToSafe(const NavGraph& nav, const World& world, const NavEdge& e)
{
    const NavNode& to = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
    s32 best = -1;
    for (const NavNode& n : nav.Nodes())
    {
        if ((n.mHidden || n.mHiddenStill) && n.mLine == to.mLine && n.mHalf == to.mHalf)
        {
            const s32 f = OpenPiece::WalkFrames(n.mX - to.mX);
            best = best < 0 ? f : std::min(best, f);
        }
    }
    for (const Entity& car : world.mEntities)
    {
        const s32 carX1 = car.mLive ? car.mLiveX - 25 : car.mX1;
        const s32 carX2 = car.mLive ? car.mLiveX + 25 : car.mX2;
        if (car.mKind == EntityKind::eMineCar && !car.mGone && std::abs((car.mLive ? car.mLiveY : car.mY2) - to.mY) <= 70)
        {
            const s32 gap = to.mX < carX1 ? carX1 - to.mX : to.mX > carX2 ? to.mX - carX2 : 0;
            const s32 f = OpenPiece::WalkFrames(gap) + OpenPiece::kBoardCar;
            best = best < 0 ? f : std::min(best, f);
        }
    }
    return best < 0 ? -1 : GoToTask::OpenEdgeFrames(nav, e) + best;
}

s32 Bot::AeOpenWayCost(const NavGraph& nav, const World& world, const std::vector<SligBeat>& beats, const NavEdge& e)
{
    const NavNode& from = nav.Nodes()[static_cast<std::size_t>(e.mFrom)];
    const NavNode& to = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
    const s32 scale = to.mHalf ? 2 : 1;
    if (!(e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistDown) || to.mY <= from.mY + 30 || to.mHidden || to.mHiddenStill)
    {
        return 0;
    }
    bool slig = false;
    for (const SligAt& s : world.mSligs)
    {
        slig = slig || (!s.mAsleep && !s.mPossessed && s.mHalf == to.mHalf && std::abs(s.mY - to.mY) * scale <= 45 && std::abs(s.mX - to.mX) <= 900);
    }
    const s32 mine = slig ? AeOpenFramesToSafe(nav, world, e) : -1;
    if (mine < 0)
    {
        return 0;
    }
    // (another way down from this cell onto the same floor with fewer frames in the open)
    for (s32 k = 0; k < from.mEdgeCount; k++)
    {
        const NavEdge& o = nav.Edges()[static_cast<std::size_t>(from.mFirstEdge + k)];
        const NavNode& t = nav.Nodes()[static_cast<std::size_t>(o.mTo)];
        if (&o != &e && t.mLine == to.mLine && t.mY > from.mY + 30 && (o.mKind == EdgeKind::eHop || o.mKind == EdgeKind::eFall || o.mKind == EdgeKind::eHoistDown))
        {
            const s32 other = AeOpenFramesToSafe(nav, world, o);
            if (other >= 0 && mine > other + kOpenWayGap)
            {
                // (a way whose piece can never fit, more open frames than the longest the Sligs of that floor are all away, is not offered)
                const OpenPiece::Screen screen = {nav.Nodes()[static_cast<std::size_t>(e.mFrom)].mX / nav.Input().mCamW * nav.Input().mCamW, nav.Nodes()[static_cast<std::size_t>(e.mFrom)].mX / nav.Input().mCamW * nav.Input().mCamW + nav.Input().mCamW};
                s32 most = OpenPiece::kForever;
                for (const SligAt& s : world.mSligs)
                {
                    if (!s.mAsleep && !s.mPossessed && s.mHalf == to.mHalf && std::abs(s.mY - to.mY) * scale <= 45 && std::abs(s.mX - to.mX) <= 900)
                    {
                        s32 lo = 0;
                        s32 hi = 0;
                        BeatIn(beats, s, lo, hi);
                        most = std::min(most, OpenPiece::MostCertain(OpenPiece::From(s, lo, hi), screen));
                    }
                }
                return mine + OpenPiece::kMargin > most ? -1 : kOpenWayCost;
            }
        }
    }
    return 0;
}

} // namespace Bot
