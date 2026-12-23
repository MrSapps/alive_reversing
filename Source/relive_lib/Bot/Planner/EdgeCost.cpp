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
    const PathKnowledge* know = mKnow;
    const World* world = &mWorld;
    const std::set<s32>* only = &mOnlyEdges;
    const bool timedRun = TimedRunOn();
    const s32 abeX = mAbe.mX;
    const s32 dangerLet = mAbe.mFrame <= mDangerLetUntil && mDangerLetUntil <= mAbe.mFrame + 10 ? mDangerLet : 0;
    // (switches that keep turning over by themselves, or that an angry Mudokon at the lever turns over as he comes
    // near: what they shut is no bar, it is crossed just after they shut, GoToTask. Zulag 1's trap doors.)
    std::set<s32> cycling;
    // (a switch with no flips seen cycles only through a zone he is in)
    std::array<bool, 256> zoneHere{};
    if (SavesMudokons() && mKnow && IsAe())
    {
        zoneHere = ZonesOver(mKnow->mNav.Input(), mAbe.mX, mAbe.mY);
    }
    for (s32 i = 2; i < 256; i++)
    {
        if (mSwitchFlips[i].empty() && !zoneHere[static_cast<std::size_t>(i)])
        {
            continue;
        }
        if (SwitchCycles(i, nullptr))
        {
            cycling.insert(i);
        }
    }
    for (const Entity& lever : mWorld.mEntities)
    {
        for (const Entity& mud : lever.mKind == EntityKind::eLever ? mWorld.mEntities : NoneOf<Entity>())
        {
            if (mud.mKind == EntityKind::eMudokon && !mud.mGone && Domain::AngryWorker(mud) && std::abs((mud.mLive ? mud.mLiveX : mud.CentreX()) - lever.CentreX()) < 60 && std::abs((mud.mLive ? mud.mLiveY : mud.mY2) - lever.mY2) < 40)
            {
                cycling.insert(lever.mSwitch);
            }
        }
    }
    const s32 fleeEdge = mFleeEdge >= 0 && mAbe.mFrame - mFleeFrame < 300 && mFleeEdge < static_cast<s32>(know->mNav.Edges().size()) ? mFleeEdge : -1;
    // (the power to go unseen in hand makes a Scrab's floor a way like any other, unless it is kept for a step of
    // the plan that is not at hand yet)
    const bool charged = !(mInvisSaved && !mInvisChantNow);
    const bool chanted = mChargeFrame != 0 && mAbe.mFrame - mChargeFrame < 60;
    // (unseen for a crossing over a floor Sligs watch: the quick ways are the cheap ones)
    const bool unseenRun = mWorld.mInvisible && InvisRun();
    // A floor Sligs watch is kept off for the power to go unseen only where that power can be had first: a
    // lock that gives it, got to with no watched floor on the way. Where every such lock is past the Sligs
    // they are got by as anywhere else, behind their backs. The Barracks' path 9 (the trophy room): its three
    // ghost locks are at the far end, past the three Sligs by the door.
    bool powerFirst = mWorld.mInvisible || mWorld.mInvisCharge || mWorld.mInvisComing;
    if (!powerFirst && mOnlyEdges.empty())
    {
        const NavGraph& nav = know->mNav;
        std::vector<s32> locks;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eSlapLock && e.mInputs[0] > 0)
            {
                locks.push_back(Domain::UseNode(nav, e, nullptr));
            }
        }
        const s32 start = locks.empty() ? -1 : nav.NodeAt(mAbe.mX, mAbe.mY, mAbe.mHalfScale, 12);
        if (start >= 0)
        {
            std::vector<char> seen(nav.Nodes().size(), 0);
            std::vector<s32> open{start};
            seen[start] = 1;
            while (!open.empty() && !powerFirst)
            {
                const s32 at = open.back();
                open.pop_back();
                powerFirst = std::find(locks.begin(), locks.end(), at) != locks.end();
                const NavNode& from = nav.Nodes()[at];
                for (s32 k = 0; k < from.mEdgeCount; k++)
                {
                    const NavEdge& e = nav.Edges()[from.mFirstEdge + k];
                    const NavNode& to = nav.Nodes()[e.mTo];
                    s32 sw = 0;
                    s32 value = 0;
                    if (seen[e.mTo] || know->mBannedEdges.count(from.mFirstEdge + k) || (nav.Condition(e, &sw, &value) && mWorld.Switch(sw) != value) ||
                        (Domain::SligWatched(nav, mWorld, to.mX, to.mY, to.mHalf) && !Domain::SligWatched(nav, mWorld, from.mX, from.mY, from.mHalf)))
                    {
                        continue;
                    }
                    seen[e.mTo] = 1;
                    open.push_back(e.mTo);
                }
            }
        }
        else
        {
            powerFirst = !locks.empty();
        }
    }
    // Where flying Sligs that are about fly (the boxes of their tracks): a climb that ends hung from a ledge by
    // one is dear, he is still there for a second with it over him. The Barracks' path 14: up to the ledge at
    // 787,1420, at the end of the track of the one from the spawner at 775, he was bombed; the way under that
    // ledge is rolled.
    std::vector<std::array<s32, 5>> flierBoxes;
    for (const FlierAt& f : mWorld.mFliers)
    {
        s32 x1 = 0;
        s32 y1 = 0;
        s32 x2 = 0;
        s32 y2 = 0;
        if (Domain::FlierTrack(know->mNav.Input(), f.mX, f.mY - 15, x1, y1, x2, y2, nullptr, nullptr, 3))
        {
            flierBoxes.push_back({x1, y1, x2, y2, f.mHalf ? 1 : 0});
        }
    }
    // (and of the ones spawners that are on have let out, whose screens have not been seen yet: decided a screen
    // off, the jump to that ledge was under way before the flying Slig there was to be seen)
    for (const Entity& spawner : mWorld.mEntities)
    {
        s32 x1 = 0;
        s32 y1 = 0;
        s32 x2 = 0;
        s32 y2 = 0;
        if (spawner.mKind == EntityKind::eFlierSpawner && spawner.mSwitch > 1 && mWorld.Switch(spawner.mSwitch) != 0 && mWorld.mNoFlier.count(spawner.mId) == 0 &&
            Domain::FlierTrack(know->mNav.Input(), spawner.CentreX(), (spawner.mY1 + spawner.mY2) / 2, x1, y1, x2, y2, nullptr, nullptr, 3))
        {
            flierBoxes.push_back({x1, y1, x2, y2, spawner.mHalf ? 1 : 0});
        }
    }
    // (which of the reasons below ruled the last edge out, by its line here: for the log of a way not found)
    s32* refused = &mRefusedAt;
    // (the floors a lift is kept at for a summoned Glukkon whose errand is still to come: not ridden away from by Abe.
    // Zulag 1: brought down for the third one, he rode it back up as his way to where he takes it over.)
    std::vector<s32> keepLiftAt;
    for (const std::string& step : mWorld.mGlukkonSpawn.empty() ? NoneOf<std::string>() : mKeptPlan)
    {
        if (step.find("with the Glukkon") != std::string::npos || step.find("Slig under it") != std::string::npos)
        {
            for (const GlukkonSpawn& spawn : mWorld.mGlukkonSpawn)
            {
                keepLiftAt.push_back(spawn.mY);
            }
            break;
        }
    }
    // (and the lifts at a stop the plan needs them at: mPlanLiftStops, AO only)
    std::vector<s32> keepShafts;
    for (const s32 stop : mIsAe || !know ? std::vector<s32>{} : mPlanLiftStops)
    {
        if (stop < 0 || stop >= static_cast<s32>(know->mNav.Input().mFeatures.size()))
        {
            continue;
        }
        const NavFeature& f = know->mNav.Input().mFeatures[stop];
        for (const NavNode& n : know->mNav.Nodes())
        {
            if (n.mLiftStop == stop)
            {
                if (mWorld.LiftAtStop(f.mX1, f.mX2, n.mY, f.mA != 0))
                {
                    keepShafts.push_back(stop);
                }
                break;
            }
        }
    }
    // (the Sligs whose beat never leaves his screen, with its ends: Zulag 9's landings onto such a beat)
    std::vector<std::array<s32, 4>> stayers;
    for (const SligAt& slig : mWorld.mSligs)
    {
        s32 lo = 0;
        s32 hi = 0;
        if (!slig.mAsleep && !slig.mPossessed && mKnow && BeatStaysOnScreen(slig) && BeatOf(slig, lo, hi))
        {
            stayers.push_back({lo, hi, slig.mY, slig.mHalf ? 1 : 0});
        }
    }
    // (and by the map's bounds for them: a short beat is not told from watching. Zulag 9's first screen, 512..576.)
    for (const Entity& ent : mKnow ? mWorld.mEntities : NoneOf<Entity>())
    {
        if (ent.mKind == EntityKind::eSlig && !ent.mGone && ent.mSwitch <= 1 && ent.mState != 1 && ent.mBeatMax > ent.mBeatMin &&
            mKnow->mNav.CameraOf(ent.mBeatMin, ent.mY2 - 5) == mKnow->mNav.CameraOf(ent.mBeatMax, ent.mY2 - 5))
        {
            stayers.push_back({ent.mBeatMin, ent.mBeatMax, ent.mY2, ent.mHalf ? 1 : 0});
        }
    }
    // The beast he rides (AO's Elum): got on where it is (Domain::MountFrom), called over to him at a walk's 9 frames a
    // cell (GoToTask::MountStep)
    const s32 mountX = mWorld.mMount.mX;
    // (on foot into the open in front of a still background Slig, too wide to run across before it shoots: Domain::ZSights)
    const std::vector<Domain::ZSight> sights = mKnow ? Domain::ZSights(mKnow->mNav, mWorld) : std::vector<Domain::ZSight>{};
    // (AO: the switches of the Sligs that walk a floor of one screen in pairs, GameView's MarkAoSligPairs: their stretch is
    // walked dearly with them alive, as Domain plans it (kSligPairWalkCost). The Stock Yards' path 1, the pair of
    // 1289..1639,796 on the only way to the exit: planned through, the way there was refused, "no route", and he stood on
    // the floor of the woken Slig at 4586,218 until it came back and shot him.)
    std::set<s32> sligPairs;
    for (const Entity& slig : !mIsAe && mKnow ? mWorld.mEntities : NoneOf<Entity>())
    {
        if (slig.mKind != EntityKind::eSlig || slig.mGone)
        {
            continue;
        }
        for (const Entity& other : mWorld.mEntities)
        {
            if (&other != &slig && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf && std::abs(other.mY2 - slig.mY2) <= 10 &&
                other.CentreX() / mKnow->mNav.Input().mCamW == slig.CentreX() / mKnow->mNav.Input().mCamW && other.mY2 / mKnow->mNav.Input().mCamH == slig.mY2 / mKnow->mNav.Input().mCamH)
            {
                sligPairs.insert(World::HazardSwitch(slig.mId));
            }
        }
    }
    // AO: a Scrab that waits before it strikes (ScrabReaches leaves those out: they are timed or run from), after him
    // and stood still facing a wall or a ceiling too low for it on its floor: it was stopped there, and it stays so,
    // facing that way, while he is anywhere about. It has him at once by it, its wait spent, so the cells by it are not
    // gone to from elsewhere; a way round is. The Scrabanian Temple's path 2 (the guide's door #1): after the torch's
    // lever at 1589,798 the Scrab stood at 1489 by the low way of 1514..1564, and had him at the hoist of 1514 on the
    // way to the bells 54 times in a run. Round by the hoist at 340 and the ledges of 706 and 698 he got there with no
    // death: "climb where you see the falling debris. Hang from the ledge until the Scrab moves to the right then climb
    // up and run to the right jumping and grabbing the ledge". (Not by where he is: worked out from him, the cells
    // were left out near it and not far off, and he went to and fro between the two ways for good.)
    std::vector<std::array<s32, 3>> guards;
    for (const ScrabAt& scrab : mIsAe || !mKnow ? NoneOf<ScrabAt>() : mWorld.mScrabs)
    {
        const Entity* en = scrab.mId != 0 ? mWorld.Find(scrab.mId) : nullptr;
        const bool stood = scrab.mMotion == 0 || scrab.mMotion == 26 || scrab.mMotion == 122;
        if (!en || en->mInputs[0] < 30 || !scrab.mChasing || !stood || scrab.mPossessed || scrab.mFighting)
        {
            continue;
        }
        const NavGraph& nav = mKnow->mNav;
        const s32 step = NavGraph::GridStep(scrab.mHalf);
        const s32 dir = scrab.mFacesLeft ? -1 : 1;
        bool stopped = Domain::WallBetween(nav, scrab.mX, scrab.mX + dir * 4 * step, scrab.mY, scrab.mHalf);
        for (s32 k = 1; k <= 3 && !stopped; k++)
        {
            const s32 n = nav.NodeAt(scrab.mX + dir * k * step, scrab.mY, scrab.mHalf, 10);
            stopped = n >= 0 && nav.Nodes()[n].mLow;
        }
        if (stopped)
        {
            guards.push_back({scrab.mX, scrab.mY, scrab.mHalf ? 1 : 0});
        }
    }
    // (AE, with lifts called back with their levers here, World::mCallLifts: onto a stop of a lift's mover with the lift there is
    // open whichever way the mover's switch is, as Domain has it)
    const bool callLifts = mIsAe && know && know->mCallLifts;
    const bool savesAe = mIsAe && SavesMudokons();
    const auto firstBase = [savesAe, refused, know, world, only, pastScrabs, charged, chanted, unseenRun, powerFirst, pastFacing, flierBoxes, timedRun, fleeEdge, dangerLet, abeX, cycling, keepLiftAt, keepShafts, stayers, mountX, sights, sligPairs, guards, callLifts](const NavEdge& e) -> s32
    {
        const s32 idx = static_cast<s32>(&e - know->mNav.Edges().data());
        if (know->mBannedEdges.count(idx))
        {
            *refused = __LINE__;
            return -1;
        }
        // AO: a running jump that catches a rim only where the plain jump to that cell lands by a Slig, before the rules below that
        // make a way cheap or dear for what is after him (they overrode a price once and left c122 stuck)
        if (!GoToTask::CatchingRunJumpWanted(know->mNav, *world, e))
        {
            *refused = __LINE__;
            return -1;
        }
        // AE, saving Mudokons: a running jump up to a ledge whose run-up goes along a floor awake Sligs walk, out in
        // the open on their screen for two cells or more (one, up onto the screen of a bird portal): not taken. The run
        // is heard and seen; the way is from shadow to shadow behind their backs and up from the last one (GoToTask). FeeCo's path 1, Secret 18: from the shadow
        // at 2362,980 run along under the three Sligs to the ledge at 2737,920, shot every time; "sneak to the next
        // box when the way is clear ... sneak to the shadow under the ledge and climb up". From 2637, a cell of run-up
        // by the Slig at 2662: up, but it had shot, and a shot scares a portal's doves off (BirdPortal::VUpdate), so
        // the Mudokons were chanted for in vain. (The way back out is such a jump, from the middle box's shadow at
        // 2462: "quickly run, jump and hoist to safety while all of the Sligs' backs are turned".)
        // And up a hoist out of a shadow that a Slig's beat ends within a cell and a half of: dear. Waited for there, the
        // Slig comes up to him (the left box's shadow at 2362,980, the beat's end at 2387: 42 deaths). Dearer than the
        // jump from the middle box with the orb's 4000 on it.
        if (savesAe && e.mKind == EdgeKind::eHoistUp && !world->mInvisible && BeatEndsBy(know->mNav, *world, e.mFrom))
        {
            return e.mCost + 6000;
        }
        if (savesAe && e.mKind == EdgeKind::eRunJump && know->mNav.Nodes()[e.mTo].mY < know->mNav.Nodes()[e.mFrom].mY - 20 && !world->mInvisible && OpenRunUnderSligs(know->mNav, *world, e) >= (OntoDovesScreen(know->mNav, *world, e.mTo) ? 1 : 2))
        {
            *refused = __LINE__;
            return -1;
        }
        // (AO: no fall down to within three cells of a bird portal of his that isn't open, FallScaresPortal)
        if (FallScaresPortal(know->mNav, *world, e, &know->mDovesLet))
        {
            *refused = __LINE__;
            return -1;
        }
        // (AE, saving them: a hop over a scrap of floor, NavEdge::mOverScrap, only once the Mudokons of the floor it lands on are
        // saved: before, they are chanted for from above. The Barracks' path 5, Secret 19, off 3137,2180 to 3237,2300 by the
        // pair of 3237: taken to lead them, he waited on the flying mines for the hop, and the moving bomb of their floor's
        // track got one first, every try (bk/runs/b5/b5_v117). Chanted for from 3137, they were saved at once.)
        if (savesAe && e.mOverScrap)
        {
            const NavNode& to = know->mNav.Nodes()[e.mTo];
            for (const Entity& m : world->mEntities)
            {
                if (m.mKind == EntityKind::eMudokon && !m.mGone && m.mHalf == to.mHalf && std::abs((m.mLive ? m.mLiveY : m.mY2) - to.mY) <= 12 && std::abs((m.mLive ? m.mLiveX : m.CentreX()) - to.mX) < 300)
                {
                    *refused = __LINE__;
                    return -1;
                }
            }
        }
        // (AO: one the flying mines leave no time for, while they are about: Bot::MineBlockEdge)
        const auto mined = know->mMineBlocked.find(idx);
        if (mined != know->mMineBlocked.end())
        {
            for (const u32 id : mined->second)
            {
                const Entity* bomb = world->Find(id);
                if (bomb && world->Switch(bomb->mSwitch) == 0)
                {
                    *refused = __LINE__;
                    return -1;
                }
            }
        }
        if (e.mKind == EdgeKind::eMount)
        {
            if (Domain::MountFrom(know->mNav, *world, e.mFrom) != 0)
            {
                *refused = __LINE__;
                return -1;
            }
            return e.mCost + std::abs(know->mNav.Nodes()[e.mFrom].mX - mountX) * 9 / NavGraph::GridStep(false);
        }
        // (the jump at a hoist a run from a Slog was sent to, MakeSlogFlee: before all that follows, which is for
        // ways taken with time in hand)
        // (any running jump to where that one goes: he is cells on from where it was found by the time it is taken)
        if (fleeEdge >= 0 && e.mKind == EdgeKind::eRunJump && e.mTo == know->mNav.Edges()[fleeEdge].mTo)
        {
            return 20;
        }
        // At a run from Slogs: not down onto their floor right by one of them (he has just come up off it), where
        // there is a way down further from them. Bonewerkz' Executive Office: off the platform of 1637 by its far
        // end, "jump over him and keep going", and not back down the hoist he came up.
        if (world->mFleeing && know->mNav.Nodes()[e.mTo].mY > know->mNav.Nodes()[e.mFrom].mY + 20)
        {
            for (const SlogAt& slog : world->mSlogs)
            {
                if ((!slog.mAsleep || slog.mWaking) && std::abs(slog.mY - know->mNav.Nodes()[e.mTo].mY) <= 30 && std::abs(slog.mX - know->mNav.Nodes()[e.mTo].mX) < 150)
                {
                    return e.mCost + 5000;
                }
            }
        }
        // (and at a run from Slogs the running jump off a floor's end down past what is under it is the way down:
        // NavGraph::kRunDownCost)
        // (only off a floor a drill is on its way along: where nothing drives him on, the drop and the hop are the
        // ways down as ever. In Bonewerkz' first boiler he was off the ledge's far end by this jump with the Slogs
        // still alive under it, fifty-three deaths.)
        if (world->mFleeing && e.mKind == EdgeKind::eRunJump && e.mCost == NavGraph::kRunDownCost)
        {
            const NavNode& off = know->mNav.Nodes()[e.mFrom];
            for (const SweepAt& sweep : world->mSweeps)
            {
                if (sweep.mHalf == off.mHalf && sweep.Hits(0, 250, off.mX - 12, off.mY - (off.mHalf ? 30 : 60), off.mX + 12, off.mY))
                {
                    return 20;
                }
            }
        }
        if (!only->empty() && !only->count(idx))
        {
            *refused = __LINE__;
            return -1;
        }
        // A jump or a drop that ends on a screen where a Slig is awake under a security orb (it is not
        // to be taken over, and it turns to what it hears): dear, so that the quiet way down into a shadow is
        // the one gone. (FeeCo's Executive Offices: "lower yourself down when the bottom Slig is facing right".
        // Hopped off the ledge, he was shot from the one above as he landed.)
        // Through an open gate on a floor Sligs walk under a security orb, from their side to the side its lever is
        // on: dear (as the plan has it, Domain: the way to that lever is one that comes down beside it)
        if (know->mNav.Input().mIsAe && (e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll) && !world->mInvisible)
        {
            const NavGraph& graph = know->mNav;
            const NavNode& from = graph.Nodes()[e.mFrom];
            const NavNode& to = graph.Nodes()[e.mTo];
            for (const NavFeature& gate : graph.Input().mFeatures)
            {
                if (gate.mKind != FeatureKind::eBarrier || !gate.mSolid || gate.mBeam || gate.mStartClosed || gate.mSwitch <= 1 || gate.mA != 0 || gate.mHalf != from.mHalf || std::abs(gate.mY1 - from.mY) > 10 ||
                    std::abs(to.mY - from.mY) > 10 || world->Switch(gate.mSwitch) != 0)
                {
                    continue;
                }
                const s32 gx = (gate.mX1 + gate.mX2) / 2;
                if (std::abs(from.mX - gx) > 40)
                {
                    continue;
                }
                const s32 cam = graph.CameraOf(gx, from.mY - 5);
                bool orb = false;
                bool sligs = false;
                bool lever = false;
                s32 leverX = 0;
                for (const Entity& en : world->mEntities)
                {
                    orb = orb || (en.mKind == EntityKind::eSecurityOrb && !en.mGone && graph.CameraOf(en.mX1, en.mY1) == cam);
                    if (en.mKind == EntityKind::eLever && en.mSwitch == gate.mSwitch && std::abs(en.mY2 - from.mY) <= 30)
                    {
                        lever = true;
                        leverX = en.CentreX();
                    }
                }
                for (const SligAt& sl : world->mSligs)
                {
                    sligs = sligs || (!sl.mAsleep && !sl.mPossessed && sl.mHalf == from.mHalf && std::abs(sl.mY - from.mY) <= 30 && graph.CameraOf(sl.mX, sl.mY - 5) == cam);
                }
                if (orb && sligs && lever && (from.mX - gx) * (leverX - gx) <= 0 && (to.mX - gx) * (leverX - gx) > 0)
                {
                    return e.mCost + 3000;
                }
            }
        }
        // (AE's only: AO's Rupture Farms was four deaths the worse with it)
        if (know->mNav.Input().mIsAe && (e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eRunJump))
        {
            const NavGraph& graph = know->mNav;
            const NavNode& to = graph.Nodes()[e.mTo];
            const s32 cam = graph.CameraOf(to.mX, to.mY - 5);
            bool orb = false;
            for (const Entity& o : world->mEntities)
            {
                orb = orb || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && graph.CameraOf(o.mX1, o.mY1) == cam);
            }
            bool slig = false;
            for (const SligAt& sl : world->mSligs)
            {
                slig = slig || (!sl.mAsleep && !sl.mPossessed && sl.mHalf == to.mHalf && graph.CameraOf(sl.mX, sl.mY - 5) == cam);
            }
            // (into a shadow too: he is seen in the air, and heard as he lands)
            // (where there is a quiet way down to that floor close by: a hoist to be let down by, within three cells
            // of where this leaves its floor. With none the jump is the way, as in Bonewerkz' rock sack room,
            // which was twelve deaths and no plan with this for every jump.)
            bool quiet = false;
            const NavNode& off = graph.Nodes()[e.mFrom];
            for (std::size_t n = 0; orb && slig && !quiet && n < graph.Nodes().size(); n++)
            {
                const NavNode& near = graph.Nodes()[n];
                if (near.mLine != off.mLine || std::abs(near.mX - off.mX) > 3 * NavGraph::GridStep(off.mHalf))
                {
                    continue;
                }
                for (s32 k = 0; k < near.mEdgeCount; k++)
                {
                    const NavEdge& down = graph.Edges()[near.mFirstEdge + k];
                    quiet = quiet || (down.mKind == EdgeKind::eHoistDown && std::abs(graph.Nodes()[down.mTo].mY - to.mY) <= 10);
                }
            }
            // (or a hoist that comes up or down onto the very floor this ends on: the running jump across to the
            // ledge at 1737,1400 there, which the hoist under it leads up to from the shadow)
            for (std::size_t k = 0; orb && slig && !quiet && k < graph.Edges().size(); k++)
            {
                const NavEdge& hoist = graph.Edges()[k];
                quiet = (hoist.mKind == EdgeKind::eHoistUp || hoist.mKind == EdgeKind::eHoistDown) && graph.Nodes()[hoist.mTo].mLine == to.mLine;
            }
            // (and only on a screen with shadows on the floor it ends on: there the way is from shadow to shadow.
            // Without this Bonewerkz' rock sack room was twelve deaths and no plan.)
            bool shadows = false;
            for (std::size_t n = 0; orb && slig && quiet && !shadows && n < graph.Nodes().size(); n++)
            {
                const NavNode& sh = graph.Nodes()[n];
                shadows = sh.mHidden && sh.mHalf == to.mHalf && graph.CameraOf(sh.mX, sh.mY - 5) == cam;
            }
            quiet = quiet && shadows;
            // (not the drop that comes down beside the lever of an open gate across that floor: that is the way to
            // shut the gate on them, timed by GoToTask)
            for (const NavFeature& gate : graph.Input().mFeatures)
            {
                if (!quiet || gate.mKind != FeatureKind::eBarrier || !gate.mSolid || gate.mBeam || gate.mStartClosed || gate.mSwitch <= 1 || gate.mHalf != to.mHalf || std::abs(gate.mY1 - to.mY) > 30 || world->Switch(gate.mSwitch) != 0)
                {
                    continue;
                }
                const s32 gx = (gate.mX1 + gate.mX2) / 2;
                for (const Entity& en : world->mEntities)
                {
                    if (en.mKind == EntityKind::eLever && en.mSwitch == gate.mSwitch && std::abs(en.mY2 - to.mY) <= 30 && (en.CentreX() - gx) * (to.mX - gx) > 0 && std::abs(to.mX - gx) <= 150)
                    {
                        quiet = false;
                    }
                }
            }
            if (orb && slig && quiet && !world->mInvisible)
            {
                return e.mCost + 4000;
            }
        }
        // Running jumps with no stop between: only with a flying Slig about, which gets him where he stops
        // (ridden ones are the only way across the floor between them: NavGraph's ride layer)
        if (e.mX2 != 0 && !know->mNav.Nodes()[e.mFrom].mRide)
        {
            bool flier = false;
            const NavNode& at = know->mNav.Nodes()[e.mFrom];
            for (const FlierAt& f : world->mFliers)
            {
                flier = flier || (f.mHalf == at.mHalf && std::abs(f.mY - at.mY) < 220 && std::abs(f.mX - at.mX) < 1000);
            }
            if (!flier)
            {
                *refused = __LINE__;
                return -1;
            }
        }
        // A running jump begun by a Fleech asleep, with none awake on that screen to get away from: no. The run
        // wakes it: a noise within six cells of it, on the screen shown (Fleech::IncreaseAnger). Measured from where
        // the jump starts, with its run-up: three cells more. (Necrum's path 6: the jumps up to the levers'
        // ledges, new with the stand jumps, woke the one that hangs at 912 in the second room, a cell from the
        // run-up, and had him bitten at the levers of the third: 9 deaths where there were 2. One awake behind a
        // shut door, on another screen, is nothing to run from. The Scrab trial's jump over the pit at 1562,840
        // starts 275 from the one asleep at 1837 and is left alone.)
        if (e.mKind == EdgeKind::eRunJump && !world->mFleechesAsleep.empty() && !world->mInvisible)
        {
            const NavNode& a = know->mNav.Nodes()[e.mFrom];
            const s32 cam = know->mNav.CameraOf(a.mX, a.mY - 5);
            const s32 near = NavGraph::GridStep(a.mHalf) * 9;
            bool asleep = false;
            bool awake = false;
            for (const RockAt& f : world->mFleechesAsleep)
            {
                asleep = asleep || (f.mHalf == a.mHalf && know->mNav.CameraOf(f.mX, f.mY - 5) == cam && std::abs(f.mX - a.mX) < near);
            }
            for (const RockAt& f : world->mFleechesAwake)
            {
                awake = awake || (f.mHalf == a.mHalf && know->mNav.CameraOf(f.mX, f.mY - 5) == cam);
            }
            if (asleep && !awake)
            {
                *refused = __LINE__;
                return -1;
            }
        }
        // Shut now
        s32 condSwitch = 0;
        s32 condValue = 0;
        const auto liftThere = [know, world, &e, &condSwitch]()
        {
            const NavNode& to = know->mNav.Nodes()[e.mTo];
            if (to.mLiftStop < 0 || know->mNav.Nodes()[e.mFrom].mLiftStop >= 0)
            {
                return false;
            }
            const NavFeature& stop = know->mNav.Input().mFeatures[to.mLiftStop];
            return stop.mSwitch == condSwitch && world->LiftAtStop(stop.mX1, stop.mX2, to.mY, stop.mA != 0);
        };
        // (AE, saving them: nor where the lift is at that stop now, whatever its mover's switch says: ridden there with the
        // switch as it was. Bonewerkz' path 3, lift 6 ridden down to 379 with sw5 off: the walk off it and back taken for
        // shut, and the runjump over its shaft for refused with it there, the way left cut off both ways.)
        if (know->mNav.Condition(e, &condSwitch, &condValue) && world->Switch(condSwitch) != condValue && !(condSwitch == dangerLet && dangerLet != 0) && cycling.count(condSwitch) == 0 &&
            !world->RingClears(condSwitch, condValue) && !(condValue == 1 && world->GoingFrom(condSwitch) > 1 && world->Switch(world->GoingFrom(condSwitch), true) != 0) && !((callLifts || savesAe) && liftThere()) &&
            !Domain::PackCornerLifts(know->mNav, *world, e, condSwitch))
        {
            if (condValue == 1 && sligPairs.count(condSwitch) != 0)
            {
                return e.mCost + Domain::kSligPairWalkCost;
            }
            *refused = __LINE__;
            return -1;
        }
        // (AO: nor into a mine that is still there where the condition is an electric wall's beam that reaches its cell
        // too, as Domain has it: the Boardroom's camera 4, the mine of 1527..1551 by the wall at 1552)
        if (!know->mNav.Input().mIsAe && e.mFence >= 0 && e.mClear >= 0)
        {
            const NavFeature& mine = know->mNav.Input().mFeatures[e.mClear];
            // (not a moving bomb set going off its place for good, as above for one that is the condition itself: Zulag 3's
            // Door #2, path 5, #1006 off the far ledge by the wall at 580 once the lever of 329 is pulled)
            if (mine.mKind == FeatureKind::eHazard && mine.mSwitch != condSwitch && world->Switch(mine.mSwitch) == 0 &&
                !(world->GoingFrom(mine.mSwitch) > 1 && world->Switch(world->GoingFrom(mine.mSwitch), true) != 0))
            {
                *refused = __LINE__;
                return -1;
            }
        }
        // (AO: nor a running jump over several mines of different switches while any of the others is still there: NavEdge::mMoreClear)
        for (const s32 more : e.mMoreClear)
        {
            const s32 sw = know->mNav.Input().mFeatures[static_cast<std::size_t>(more)].mSwitch;
            if (sw > 0 && sw != condSwitch && world->Switch(sw) == 0 && !(world->GoingFrom(sw) > 1 && world->Switch(world->GoingFrom(sw), true) != 0))
            {
                *refused = __LINE__;
                return -1;
            }
        }
        // Off a trap door that keeps opening: rolled off to hang from the ledge beyond, out of sight, rather than a
        // hop out onto a floor (Zulag 1's second door: hopping off it onto the Slig's floor he waited for the Slig
        // on the door, and it opened under him)
        {
            const NavNode& on = know->mNav.Nodes()[e.mFrom];
            if (on.mTrapDoor >= 0 && cycling.count(know->mNav.Input().mFeatures[on.mTrapDoor].mSwitch) != 0)
            {
                if (e.mKind == EdgeKind::eFall && e.mHung)
                {
                    return 5;
                }
                if (e.mKind == EdgeKind::eHop)
                {
                    return e.mCost + 400;
                }
            }
        }
        // Onto a lift's platform, or riding it: only where the lift is now
        const NavNode& from = know->mNav.Nodes()[e.mFrom];
        const NavNode& to = know->mNav.Nodes()[e.mTo];
        // Onto a floor a loose Scrab can get at him on
        // (not on a stretch that was timed against where the Scrab is, nor when such a stretch is looked for)
        if (!pastScrabs && only->empty() && Domain::ScrabReaches(know->mNav, *world, to.mX, to.mY, to.mHalf, charged) && !Domain::ScrabReaches(know->mNav, *world, from.mX, from.mY, from.mHalf, charged))
        {
            *refused = __LINE__;
            return -1;
        }
        // (nor to by a Scrab after him that was stopped, see guards: the low cells by it too, where he is had crouched;
        // past Scrabs too, the way a timed crossing is looked for, ScrabWaryTask: through the low way by it, one was
        // waited 5,000 frames for there and gone anyway, where the way round wants no waiting)
        if (only->empty() && !guards.empty())
        {
            const auto guarded = [&guards, know](const NavNode& at)
            {
                for (const std::array<s32, 3>& g : guards)
                {
                    const s32 scale = g[2] != 0 ? 2 : 1;
                    if ((g[2] != 0) == at.mHalf && std::abs(g[1] - at.mY) * scale <= 30 && std::abs(g[0] - at.mX) * scale <= 75 && !Domain::WallBetween(know->mNav, g[0], at.mX, at.mY, at.mHalf))
                    {
                        return true;
                    }
                }
                return false;
            };
            if (guarded(to) && !guarded(from))
            {
                *refused = __LINE__;
                return -1;
            }
        }
        // Onto a floor Sligs watch with no shadow to go by (Domain::SligWatched): only unseen
        // (with the power in hand too, whatever step it is kept for: the chant comes before he is on it,
        // GoToTask. The Mudanchee trial's last room, where it is kept for the locks on the Sligs' level.)
        const bool unseenNow = world->mInvisible || world->mInvisCharge || world->mInvisComing || chanted;
        if (only->empty() && !unseenNow && powerFirst && Domain::SligWatched(know->mNav, *world, to.mX, to.mY, to.mHalf) && !Domain::SligWatched(know->mNav, *world, from.mX, from.mY, from.mHalf))
        {
            *refused = __LINE__;
            return -1;
        }
        // AO: not over a gap to land stood by a Slig awake on that floor's screen (or one the landing wakes), where a jump from the
        // same floor catches the ledge there instead: hung from it he waits for the Slig to go (GoToTask). The Stock Yards' path 2:
        // "jump to the right to hang from the ledge"; the running jump onto 2563 by the Slig it woke was shot every time.
        if (!unseenNow && GoToTask::LandsBySligWithCatch(know->mNav, *world, e))
        {
            return e.mCost + 400;
        }
        // (a climb by a flying Slig's track, see flierBoxes: before the ways a jump up a hoist is the quick one)
        if ((e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop) && to.mY < from.mY - 20 && !to.mHidden && !world->mInvisible)
        {
            for (const std::array<s32, 5>& box : flierBoxes)
            {
                if ((box[4] != 0) == to.mHalf && to.mX >= box[0] - 60 && to.mX <= box[2] + 60 && to.mY >= box[1] - 60 && to.mY <= box[3] + 120)
                {
                    // (dearer than what the way round may cost: by a bird portal is 3000 a cell, six cells of it)
                    return e.mCost + 30000;
                }
            }
        }
        // (AO: a running jump whose run-up starts on the first or last cell of a screen's floor where the walk goes on onto
        // another screen: dear. No stop is made there: come onto it from the other screen he is a cell or two past it before he
        // stands, and a walk back onto it takes him over the edge again. The Rupture Farms return's path 3, the jump over the
        // mines of 1477..1526 from 1264, the first cell of the second screen: from 1314 back to 1264, out at 615, and in again at
        // 1289, for ever. From 1314 he runs and is off at 1439, over them onto 1589.)
        if (!know->mNav.Input().mIsAe && e.mKind == EdgeKind::eRunJump && e.mCost < NavGraph::kRunBackCost && know->mNav.AtScreenEdge(e.mFrom))
        {
            return e.mCost + 100;
        }
        // Under a thing that falls again before he is through: dear, so that the hop over where it comes down is
        // what is taken (Bonewerkz' path 3, the crates of 1618 and 1671 every 18 frames: "hop over the impact
        // point of the right-most falling crate, then hop again from where you land"). Domain::FallersBar.
        if (know->mNav.Input().mIsAe && Domain::FallersBar(know->mNav, *world, e))
        {
            return e.mCost + 2000;
        }
        // (AO: the jump up to a ledge off a lift's platform, cheaper than stepping off it (NavGraph::AddLedgeCatches), only from
        // on that lift: from elsewhere it is no quick way off it, and walked to it is a run-up from far back. The Scrabanian
        // Temple's path 5, under the hoist at 4586,1279 with the lift at its bottom stop of 4424..4499 on his floor: he walked
        // back onto it for the jump at the Scrab come down at 4528, where the hoist was the way up, six times.)
        if (!know->mNav.Input().mIsAe && e.mKind == EdgeKind::eRunJump && e.mFeature >= 0 && from.mLiftStop >= 0 && e.mCost < 20)
        {
            const NavFeature& lift = know->mNav.Input().mFeatures[from.mLiftStop];
            if (abeX < lift.mX1 - 5 || abeX > lift.mX2 + 5)
            {
                return 70;
            }
        }
        // A running jump up a hoist: the way to go with a Scrab on his floor after him, and not otherwise
        // (not the one from a stand, NavGraph::kStandJumpCost: that is for getting off a Slig's floor, MakeFlee,
        // and stays dear here. Made cheap with a Scrab about it had him up the ledge of the Scrab trial's last
        // screen a different way, and the wait for the Scrab that follows was worked out for the old one.)
        // (AO's from a stand too with a Scrab after him or over his floor: with run held he runs at once and is up, where
        // the stop under the hoist and the climb is what the Scrab catches him in. The Scrabanian Temple's door 8, up to
        // the lever of 6002: run past the jump from 6434 to the hoist at 6509, caught as he climbed.)
        bool aoScrabAbout = false;
        for (const ScrabAt& scrab : e.mKind == EdgeKind::eRunJump && e.mCost == NavGraph::kStandJumpCost && !know->mNav.Input().mIsAe ? world->mScrabs : NoneOf<ScrabAt>())
        {
            aoScrabAbout = aoScrabAbout || (!scrab.mPossessed && scrab.mHalf == from.mHalf && scrab.mY - from.mY <= 30 && from.mY - scrab.mY <= 150 && std::abs(scrab.mX - from.mX) < 2500);
        }
        if (aoScrabAbout && e.mFeature >= 0 && know->mNav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist)
        {
            return 20;
        }
        if (e.mKind == EdgeKind::eRunJump && e.mCost != NavGraph::kStandJumpCost && e.mFeature >= 0 && know->mNav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist)
        {
            // (AO: up a hoist where bats fly, without the stop under it: they come at whoever is in their way, and the
            // stop and the climb are twice the jump. The Scrabanian Temple's path 5, the hoist at 2613.)
            // (from its own run-up, not from far back along the floor: from the first cell of a screen he can't be
            // stood to set off, Scrabania's temple path 5 at 2313)
            if (!know->mNav.Input().mIsAe && know->mNav.InBats(to.mX, to.mY) && e.mCost <= 402)
            {
                return 20;
            }
            // (and through something that shuts by itself: the jump and the pull up are some 40 frames, the
            // stop under the hoist and the climb twice that)
            if (timedRun)
            {
                return 20;
            }
            // (unseen on a floor Sligs watch: the power runs out, and the jump is quicker than the stop and the
            // climb. Feeco's path 3, up the block at 1312,2020.)
            if (unseenRun && Domain::SligWatched(know->mNav, *world, from.mX, from.mY, from.mHalf))
            {
                return 20;
            }
            // (or over a pit with Slogs awake in it, to the ledge of its far side: the other way is down among
            // them. The brewery's fourth Zulag: "You can jump across the gap by running for the one step you
            // have, and hoist up without touching the floor". He hopped down to the hoist's foot, twelve times.)
            if (std::abs(to.mY - from.mY) <= 10)
            {
                for (const SlogAt& slog : world->mSlogs)
                {
                    if (!slog.mAsleep && slog.mY > from.mY + 20 && slog.mY < from.mY + 250 && std::abs(slog.mX - from.mX) < 700)
                    {
                        return 20;
                    }
                }
            }
            for (const ScrabAt& scrab : world->mScrabs)
            {
                // (AO: or on a ledge over it, which it comes down off after him: the Scrabanian Temple's door 8, up to the
                // lever of 6002 by the hoist at 6509, caught as he climbed by the one that had jumped down behind him)
                const bool overHead = !know->mNav.Input().mIsAe && scrab.mY < from.mY - 30 && from.mY - scrab.mY <= 150;
                // (AO: not a run-up that starts back at or past the Scrab, from where he is: that runs him into it. The
                // Scrabanian Temple's path 5, the Scrabs lured down off the ledge at 4586,1181: from under its hoist he ran back
                // to the jump from 4511 as one came down there, where the hoist was the way up, six times.)
                const bool atScrab = !know->mNav.Input().mIsAe && from.mX != abeX && scrab.mY - from.mY <= 30 && from.mY - scrab.mY <= 150 && (scrab.mX - abeX) * (scrab.mX - from.mX) <= 0;
                // (that one follows him along its ledge from far off: it was 2000 off as the way was worked out)
                if (!atScrab && !scrab.mPossessed && scrab.mHalf == from.mHalf && (std::abs(scrab.mY - from.mY) <= 30 || overHead) && std::abs(scrab.mX - from.mX) < (overHead ? 2500 : 700))
                {
                    return 20;
                }
            }
            // (or with a Slig that shoots along his floor, or drops onto it from a spawner to do that: the walk to
            // the hoist and the climb are what its first shot catches him at. The Barracks' war room, the lever at
            // 912,1240: "Pull the lever from the right side, then run, jump and hoist to the upper level".)
            for (const SligAt& slig : world->mSligs)
            {
                // (not with that Slig between him and where the jump starts: Phleg's office, the one woken at 237
                // with him at 287 under the hoist, and the jump's run-up at 212)
                const bool between = std::abs(slig.mY - from.mY) <= 30 && (slig.mX - abeX) * (slig.mX - from.mX) <= 0;
                if (!between && slig.mShootsNow && !slig.mPossessed && !world->mInvisible && slig.mHalf == from.mHalf && slig.mY <= from.mY + 30 && slig.mY >= from.mY - 260 && std::abs(slig.mX - from.mX) < 450)
                {
                    return 20;
                }
            }
            // (or with Fleeches awake and after him: the climb they would catch him on is the slow way. Unseen
            // nothing is after him.)
            for (const RockAt& f : world->mFleechesAwake)
            {
                if (!world->mInvisible && f.mHalf == from.mHalf && std::abs(f.mX - from.mX) <= 750 && std::abs(f.mY - from.mY) <= 260)
                {
                    return 20;
                }
            }
            // (or with Paramites on his floor: two together run him down, faster than he runs, and the stop to
            // climb is where they get him. Measured in the Mudomo hub at 2137,460.)
            for (const ParamiteAt& para : world->mParamites)
            {
                // (unseen as well: the power runs out, and the climb is what there is no time for. The Mudomo
                // vaults' path 10.)
                // (AO: two together only, Domain::ParamitePack. One on its own backs off from him and is no matter to a
                // climb: with that rule the Paramonian Temple's path 4 went to and fro under the hoist of 2438,1760 for the
                // run-up to a jump, the one Paramite of that floor eating at 2263.)
                if (!para.mPossessed && !para.Hidden() && para.mHalf == from.mHalf && std::abs(para.mY - from.mY) <= 40 && std::abs(para.mX - from.mX) < 700 &&
                    (know->mNav.Input().mIsAe || Domain::ParamitePack(know->mNav, *world, from.mX, from.mY, from.mHalf)))
                {
                    return 20;
                }
            }
        }
        if (e.mKind == EdgeKind::eLift && from.mLiftStop >= 0)
        {
            for (const s32 y : keepLiftAt)
            {
                if (std::abs(from.mY - y) <= 30)
                {
                    *refused = __LINE__;
                    return -1;
                }
            }
            for (const s32 stop : keepShafts)
            {
                if (NavGraph::SameShaft(know->mNav.Input().mFeatures[from.mLiftStop], know->mNav.Input().mFeatures[stop]))
                {
                    *refused = __LINE__;
                    return -1;
                }
            }
        }
        // (a ride needs no such check: he is only ever on the platform where the lift is, and a way that rides
        // it twice has it somewhere else by the second time)
        // (or from another lift's platform: the final Zulag's of 2075..2151, beside the stop at 1120 of the lift
        // that waits at 1240)
        const bool otherColumn = from.mLiftStop < 0 || (to.mLiftStop >= 0 && !NavGraph::SameShaft(know->mNav.Input().mFeatures[from.mLiftStop], know->mNav.Input().mFeatures[to.mLiftStop]));
        const NavNode* stop = to.mLiftStop >= 0 && otherColumn ? &to : nullptr;
        if (stop)
        {
            const NavFeature& at = know->mNav.Input().mFeatures[stop->mLiftStop];
            // (not one a mover sends to and fro by itself, from another lift: it comes back, and the walk onto it is
            // timed for that, GoToTask::WalkStep. The final Zulag's two between 1962 and 2187 at 1120.)
            bool comesBack = false;
            for (const NavFeature& other : from.mLiftStop >= 0 ? know->mNav.Input().mFeatures : NoneOf<NavFeature>())
            {
                comesBack = comesBack || (other.mKind == at.mKind && std::abs(other.mX1 - at.mX1) <= 2 && other.mSwitch > 1);
            }
            // (a hop or a fall onto a stop it is not at, with the lift waiting a little lower in its shaft: he comes down
            // on it there. The Barracks' path 5 (Workers' Campus), the lift at 3900 at its middle stop 900, hopped
            // onto from the ledge at 840: "stand and jump to the lift once the Mine passes over you again".)
            bool below = false;
            for (const LiftAt& lift : e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eRunJump ? world->mLifts : NoneOf<LiftAt>())
            {
                below = below || (stop->mX >= lift.mX1 && stop->mX <= lift.mX2 && lift.mY > stop->mY + 10 && lift.mY <= stop->mY + 80);
            }
            if (!comesBack && !below && !world->LiftAtStop(at.mX1, at.mX2, stop->mY, at.mA != 0))
            {
                *refused = kRefusedLiftAway;
                return -1;
            }
        }
        // A jump over the shaft of a lift: only while the lift is away
        if (e.mShaft >= 0)
        {
            const NavFeature& shaft = know->mNav.Input().mFeatures[e.mShaft];
            // (AE, saving them, the Barracks: not one off the platform of that same lift where it stands at that stop: he is on
            // it, it is not a shaft under him. Block 2 (path 5): from 3887,1240 on the lift of 121 up to the ledge at 3937,1160,
            // the only way back up to #5017 once lift 122 was left at 1158 by the rescue of #8000.)
            const bool onIt = know->mNav.Input().mIsAe && know->mNav.Input().mSaves && world->mBarracks && from.mLiftStop >= 0 &&
                              NavGraph::SameShaft(know->mNav.Input().mFeatures[from.mLiftStop], shaft) && from.mY == shaft.mY1;
            if (!onIt && world->LiftAtStop(shaft.mX1, shaft.mX2, shaft.mY1, shaft.mA != 0))
            {
                *refused = __LINE__;
                return -1;
            }
        }
        // A hop or a running jump along a floor with a drill at work over a cell of it on the way: no (it can only
        // be timed a cell at a time, which is what walking and rolling are for)
        // (a jump up to a ledge has its run-up on the floor it starts from)
        // (nor a running jump whose flight goes through where a drill travels: in the gap it jumps, the drill
        // that goes up and down there is not under him but in his way. The Mines' path 4, from 2562,1400 over
        // the gap at 2487: drilled in the air.)
        bool timedDrill = false;
        if (e.mKind == EdgeKind::eRunJump && from.mHalf == to.mHalf)
        {
            const s32 cell = NavGraph::GridStep(from.mHalf);
            const s32 scale = from.mHalf ? 2 : 1;
            for (const NavFeature& f : know->mNav.Input().mFeatures)
            {
                // (one that goes along over the floor the jump leaves, and no lower, is that floor's: off its end
                // down to a floor under it he is clear of it. NavGraph: the running jump off 1762,100.)
                const bool overFloor = to.mY > from.mY + 40 / scale && f.mX2 - f.mX1 > f.mY2 - f.mY1 && f.mY2 < from.mY;
                // (nor is one that stands still as the switches are: the drills over the ledge of 2412,100 in the
                // Executive Office of Bonewerkz are set going by his coming up onto it, "jump over the mines and pull
                // up immediately", and were in the way of the jump up to it while they stood)
                if (f.mKind == FeatureKind::eSweep)
                {
                    const Entity* drill = world->Find(f.mId);
                    if (drill && drill->mKind == EntityKind::eDrill && !world->SweepLive(*drill))
                    {
                        continue;
                    }
                }
                if (!overFloor && f.mKind == FeatureKind::eSweep && f.mHalf == from.mHalf && f.mX2 > std::min(from.mX, to.mX) + cell / 2 && f.mX1 < std::max(from.mX, to.mX) - cell / 2 &&
                    f.mY2 >= std::min(from.mY, to.mY) - 60 / scale && f.mY1 <= std::max(from.mY, to.mY))
                {
                    // (one that comes down in the gap between two floors at one height is jumped while it is
                    // down: GoToTask waits for that. The brewery's third Zulag, "continue left across the top,
                    // jumping across each gap": every gap of its top has such a drill, its tip at the floors'
                    // height at the top of its stroke.)
                    // (AE, in a run that saves Mudokons: and one that comes down past the end of a floor, jumped off
                    // that end down onto a floor beyond it, 60 to 110 lower. Necrum's path 2, Secret 11: "the bone drill
                    // starts dropping. Stand and hop across to the center raised platform, then jump to the right past
                    // the well", the drill of 2087..2110 going up and down between 2062,1640 and the well.)
                    const bool downPast = know->mNav.Input().mIsAe && know->mNav.Input().mSaves && to.mY > from.mY && (to.mY - from.mY) * scale >= 60 && (to.mY - from.mY) * scale <= 110;
                    if (know->mNav.Input().mIsAe && f.mY2 - f.mY1 > f.mX2 - f.mX1 && (std::abs(from.mY - to.mY) * scale <= 20 || downPast))
                    {
                        timedDrill = true;
                        (void) timedDrill;
                        continue;
                    }
                    *refused = __LINE__;
                    return -1;
                }
            }
        }
        // (AO, saving them: but a hop over the cells a meat saw comes down on, or a trap door of ones that take turns opens under, is
        // timed as a whole, GoToTask::HopStep: in the air over them while the saw is up. The Rupture Farms' path 20, "When the
        // first grinder is going up, jump to get past it", where the door of 1353 under it is open all but 4 frames in 42.)
        if ((e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop) && from.mHalf == to.mHalf && !GoToTask::AoHopOverSweep(know->mNav, e))
        {
            const s32 cell = NavGraph::GridStep(from.mHalf);
            for (s32 x = std::min(from.mX, to.mX) + cell; x < std::max(from.mX, to.mX); x += cell)
            {
                // (a cell of floor he runs or lands on: a drill down in a gap he jumps is under him)
                if (know->mNav.NodeAt(x, from.mY, from.mHalf, 10) >= 0 && world->SweepOver(x, from.mY, from.mHalf))
                {
                    *refused = __LINE__;
                    return -1;
                }
            }
        }
        // A walk off a ledge down into a shadow on a floor Sligs are awake on: the landing is heard and they turn
        // to it (Feeco's path 9, off 1037,340: both turned and shot). Let down from his hands at a hoist he lands
        // softly, so that is the way where there is one. (AE's only, as measured.)
        // (unseen it is no matter, and the drop is the quicker of the two)
        if (know->mNav.Input().mIsAe && !unseenRun && e.mKind == EdgeKind::eFall && to.mY > from.mY + 30)
        {
            bool hoist = false;
            for (s32 i = from.mFirstEdge; i < from.mFirstEdge + from.mEdgeCount; i++)
            {
                const NavEdge& other = know->mNav.Edges()[i];
                hoist = hoist || (other.mKind == EdgeKind::eHoistDown && know->mNav.Nodes()[other.mTo].mLine == to.mLine);
            }
            for (const SligAt& s : world->mSligs)
            {
                // (AE, saving them, in the Brewery: not one off that screen walking away, which does not hear it, nor one
                // off it standing: a Slig hears a noise on its own screen only. Zulag 9's third executive office, off the
                // ledge of 1187,880 to the Brew machine at 1212,980 as the Slig of 1412..1562 walked off the screen: by the
                // hop to 1287 instead and the walk back, too late back up, s22/brew/z9o59; and still +300 for the Slig of
                // level 5 standing at 537,980 in the shaft, 675 off on another screen, nec/smg24 f=785590.)
                const bool offScreen = know->mNav.CameraOf(s.mX, s.mY - 5) != know->mNav.CameraOf(to.mX, to.mY - 5);
                const bool offAway = savesAe && world->mBrewery && offScreen &&
                                     ((s.mMotion == 2 && s.mFacingLeft == (s.mX < to.mX)) || s.mMotion == 0 || s.mMotion == 5);
                if (hoist && !offAway && !s.mAsleep && !s.mPossessed && s.mHalf == to.mHalf && std::abs(s.mY - to.mY) <= 30 && std::abs(s.mX - to.mX) <= 700)
                {
                    return e.mCost + 300;
                }
            }
        }
        // A standing hop along a floor with a flying Slig about: the stop before it and after is what the Slig
        // gets him in, so a running jump is the way where there is one (it cruises at his run's pace and comes
        // after him at about half that. Feeco's path 7: walked and hopped along its corridor he was blown up at
        // 937,980.)
        if (e.mKind == EdgeKind::eHop && to.mY == from.mY)
        {
            for (const FlierAt& f : world->mFliers)
            {
                if (f.mHalf == from.mHalf && std::abs(f.mY - from.mY) < 220 && std::abs(f.mX - from.mX) < 1000)
                {
                    return e.mCost + 30;
                }
            }
        }
        // A hop off the end of a floor, unseen where Sligs watch: the stop to hop is time the power does not give,
        // so the run off the end is the way where there is one
        if (e.mKind == EdgeKind::eHop && to.mY > from.mY + 20 && unseenRun && Domain::SligWatched(know->mNav, *world, to.mX, to.mY, to.mHalf))
        {
            return e.mCost + 60;
        }
        // (AO: and so in a timed run, through a trap door that shuts by itself: the hop's crouch and spring are some 10 frames
        // before he is off, the run off the end none. RuptureFarms' path 16, from the lever of 3002 at 3387,213 to its door at
        // 3512..3562,313: the walk and the hop off 3462 came down on it as it shut, the door open 39 frames from the pull.)
        if (AoTimedHopSlow(know->mNav.Input().mIsAe, timedRun, e, from, to))
        {
            return e.mCost + 60;
        }
        // A hop down onto a floor a pack of Paramites hunts him on, within 150 px of one of them: he lands
        // standing, and they have him before he is off again. Measured in the Mudomo vaults' path 7, from
        // 1212,1400 onto 1312,1520 with one at 1212: dead 12 frames after landing. (At 150 he gets away: the
        // way in's hop from 1687,360.)
        if (e.mKind == EdgeKind::eHop && to.mY > from.mY + 30 && !world->mInvisible && Domain::ParamitePack(know->mNav, *world, to.mX, to.mY, to.mHalf))
        {
            for (const ParamiteAt& para : world->mParamites)
            {
                if (!para.mPossessed && !para.Hidden() && para.mHalf == to.mHalf && std::abs(para.mY - to.mY) <= 40 && std::abs(para.mX - to.mX) < 150)
                {
                    return e.mCost + 400;
                }
            }
        }
        // Past a drill takes waiting for it, and nerve
        if (to.mSweep >= 0 && GoToTask::SweepOver(know->mNav, *world, e.mTo))
        {
            return e.mCost + 150;
        }
        // Down onto a floor in front of a Slig that is awake and faces where he lands: it shoots before he is off
        // its floor again. Measured in the Mines' path 2 at 837,880, two cells in front of one: shot 37 frames
        // after he lands, at the hoist one cell on. (One asleep that the landing wakes is another matter: it takes
        // 96 frames in the Mines' path 10, where the way on is such a landing and a run to a well: Bot::MakeFlee.)
        // (unseen it is no matter)
        // (hung from the end of its floor he is not seen: GoToTask::Sentry)
        // (hidden stood still where he lands is enough: he stands. Zulag 9, out of the well at 412,460.)
        if (!pastFacing && !unseenNow && Domain::LandsBySlig(know->mNav, *world, e))
        {
            *refused = __LINE__;
            return -1;
        }
        // Down right by a Slig awake on that floor, out of the shadows, where there are Brews to fart it with: no,
        // as Domain has it (that Slig dead first). It turns to the landing and shoots. Zulag 9: let down at
        // 487,1239 by the Slig of level 4 at 512 on the way down the shaft to path 21's door.
        if (know->mNav.Input().mIsAe && !unseenNow && !to.mHidden && !to.mHiddenStill && to.mY > from.mY + 30 &&
            (e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eWell || e.mKind == EdgeKind::eRunJump))
        {
            bool brews = false;
            for (const Entity& b : world->mEntities)
            {
                brews = brews || (b.mKind == EntityKind::eBrew && !b.mGone);
            }
            // (not beside a shadow, as Domain has it: that drop is timed and stepped on from into the shadow)
            for (const NavNode& h : brews ? know->mNav.Nodes() : NoneOf<NavNode>())
            {
                brews = brews && !((h.mHidden || h.mHiddenStill) && h.mLine == to.mLine && std::abs(h.mX - to.mX) <= 2 * NavGraph::GridStep(to.mHalf));
            }
            for (const SligAt& slig : brews ? world->mSligs : NoneOf<SligAt>())
            {
                if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == to.mHalf && std::abs(slig.mY - to.mY) <= 30 && std::abs(slig.mX - to.mX) <= 75)
                {
                    *refused = __LINE__;
                    return -1;
                }
            }
        }
        // A fall or a hop down is heard by every Slig on the screen it lands on, which turns to it (AE: a noise is
        // heard on its screen, Events.cpp); letting go of a ledge is not (Abe::Motion_16_LandSoft). Dear onto the
        // floor of one awake there, where a hoist down is to be had. (Zulag 9's sixth level: "Lower yourself over
        // the edge when the Slig is facing right"; walked off the ledge behind its back, it turned at the thud.)
        // (only where a hoist down from the same cell comes onto that floor: the quiet way is there to be had)
        bool quiet = false;
        for (s32 k = 0; k < from.mEdgeCount; k++)
        {
            const NavEdge& h = know->mNav.Edges()[from.mFirstEdge + k];
            quiet = quiet || (h.mKind == EdgeKind::eHoistDown && know->mNav.Nodes()[h.mTo].mLine == to.mLine);
        }
        if (quiet && know->mNav.Input().mIsAe && !unseenNow && !e.mHung && (e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHop) && to.mY > from.mY + 30)
        {
            for (const SligAt& slig : world->mSligs)
            {
                if (!slig.mPossessed && !slig.mAsleep && slig.mHalf == to.mHalf && std::abs(slig.mY - to.mY) <= 30 && know->mNav.CameraOf(slig.mX, slig.mY - 5) == know->mNav.CameraOf(to.mX, to.mY - 5))
                {
                    return e.mCost + 400;
                }
            }
        }
        // Down onto the beat of a Slig awake that never leaves his screen, in the open, whichever way it looks
        // now: it turns at the end of its beat and he is on it (or two cells past it: shot at 587 by one whose beat ends at 576). Dear, where a hidden cell of that floor is to be had.
        // (Zulag 9's first screen: "hop off the edge of your platform to land in the shadows while the Slig's back
        // is turned"; climbed down onto its beat behind it, he was shot as it turned.)
        // (let down beside a shadow it is not: GoToTask::HoistDownStep times that, and he steps into it)
        bool besideShade = false;
        for (s32 k = 0; e.mKind == EdgeKind::eHoistDown && k < to.mEdgeCount; k++)
        {
            const NavEdge& on = know->mNav.Edges()[to.mFirstEdge + k];
            besideShade = besideShade || (on.mKind == EdgeKind::eWalk && (know->mNav.Nodes()[on.mTo].mHidden || know->mNav.Nodes()[on.mTo].mHiddenStill));
        }
        if (!unseenNow && !to.mHidden && !besideShade && std::abs(to.mY - from.mY) * (to.mHalf ? 2 : 1) > 30 && (e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eHoistDown))
        {
            // (and where the same cell has another way down onto that floor that lands hidden: dear against that
            // one only. FeeCo's path 7, the one way down at 637 made dear, he went back and forth above.)
            bool hiddenWay = false;
            for (s32 k = 0; k < from.mEdgeCount; k++)
            {
                const NavEdge& o = know->mNav.Edges()[from.mFirstEdge + k];
                const NavNode& t = know->mNav.Nodes()[o.mTo];
                // (or a hoist down beside a shadow, which HoistDownStep steps him into: Zulag 9's sixth level, 512)
                bool beside = false;
                for (s32 j = 0; o.mKind == EdgeKind::eHoistDown && j < t.mEdgeCount; j++)
                {
                    const NavEdge& w = know->mNav.Edges()[t.mFirstEdge + j];
                    beside = beside || (w.mKind == EdgeKind::eWalk && (know->mNav.Nodes()[w.mTo].mHidden || know->mNav.Nodes()[w.mTo].mHiddenStill));
                }
                hiddenWay = hiddenWay || (&o != &e && t.mLine == to.mLine && (t.mHidden || t.mHiddenStill || beside) && (o.mKind == EdgeKind::eFall || o.mKind == EdgeKind::eHop || o.mKind == EdgeKind::eHoistDown));
            }
            // (under a security orb only: elsewhere the Slig can be chanted over, or got by in other ways)
            bool orbOver = false;
            for (const Entity& o : world->mEntities)
            {
                orbOver = orbOver || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && know->mNav.CameraOf(o.mX1, o.mY1) == know->mNav.CameraOf(to.mX, to.mY - 5));
            }
            for (const std::array<s32, 4>& beat : orbOver && hiddenWay ? stayers : std::vector<std::array<s32, 4>>{})
            {
                if ((beat[3] != 0) == to.mHalf && std::abs(beat[2] - to.mY) * (to.mHalf ? 2 : 1) <= 30 && to.mX >= beat[0] - 50 && to.mX <= beat[1] + 50)
                {
                    // (dearer than a far hop into the shadow, NavGraph::kFarHop)
                    return e.mCost + NavGraph::kFarHop + 2000;
                }
            }
        }
        // Up a hoist with a Fleech awake on the screen: it is up after him in 25 frames and has him as he hangs.
        // A well or a door on the same screen is the way to be rid of it. (A running jump up a hoist is a climb
        // like the other: with only the one made dear, Necrum's path 1 turned back from the hoist to its well.)
        if (!world->mInvisible && (e.mKind == EdgeKind::eHoistUp || (e.mKind == EdgeKind::eRunJump && e.mFeature >= 0 && know->mNav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist)))
        {
            for (const RockAt& f : world->mFleechesAwake)
            {
                if (f.mHalf == from.mHalf && know->mNav.CameraOf(f.mX, f.mY - 5) == know->mNav.CameraOf(from.mX, from.mY - 5))
                {
                    return e.mCost + 2000;
                }
            }
        }
        // (a far hop down, NavGraph::kFarHop, never onto a floor a Slig walks: unless into the shadow, where it does
        // not see him. Zulag 9's first screen, "hop off the edge of your platform to land in the shadows".)
        if (e.mKind == EdgeKind::eHop && e.mCost >= NavGraph::kFarHop && !to.mHidden && Domain::SligBeat(know->mNav, *world, e.mTo) >= 0)
        {
            *refused = __LINE__;
            return -1;
        }
        // Down onto a floor with Slogs up on it: dear (see Domain's crossings: the pit of the brewery's fourth
        // Zulag, gone down into by the hoist at its side with five Slogs awake in it)
        if (know->mNav.Input().mIsAe && !world->mFleeing && (e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eHop) && to.mY > from.mY + 20)
        {
            for (const SlogAt& slog : world->mSlogs)
            {
                if (!slog.mAsleep && slog.mChasing && !world->SlogFed(slog) && std::abs(slog.mY - to.mY) <= 30 && std::abs(slog.mX - to.mX) < 700 && !Domain::WallBetween(know->mNav, slog.mX, to.mX, to.mY, to.mHalf) && !Domain::GateBetween(know->mNav, *world, slog.mX, to.mX, to.mY, to.mHalf))
                {
                    return e.mCost + 3000;
                }
            }
        }
        // Walked or run onto a plate that turns on a barrier ahead (an electric wall that is off): dear, so that it is
        // hopped over. Zulag 13: the plate at 1175..1199,1140 turns on the electric wall at 1250 (both switch 117),
        // run into three times.
        if (know->mNav.Input().mIsAe && e.mKind == EdgeKind::eWalk && to.mHalf == from.mHalf && std::abs(to.mY - from.mY) <= 2)
        {
            const s32 cell = NavGraph::GridStep(to.mHalf);
            for (const NavFeature& plate : know->mNav.Input().mFeatures)
            {
                const s32 px = (plate.mX1 + plate.mX2) / 2;
                if (plate.mKind != FeatureKind::ePlate || plate.mHalf != to.mHalf || std::abs(plate.mY2 - to.mY) > 30 || std::abs(px - to.mX) > cell / 2 || plate.mSwitch <= 1)
                {
                    continue;
                }
                const bool onNow = world->Switch(plate.mSwitch) != 0;
                const bool onAfter = plate.mA == 0 ? true : plate.mA == 1 ? false : !onNow;
                for (const NavFeature& wall : know->mNav.Input().mFeatures)
                {
                    const s32 wx = (wall.mX1 + wall.mX2) / 2;
                    if (wall.mKind != FeatureKind::eBarrier || wall.mSwitch != plate.mSwitch || wall.mHalf != to.mHalf || std::abs(wall.mY2 - to.mY) > 40 || std::abs(wx - px) > 10 * cell)
                    {
                        continue;
                    }
                    // (on means shut for one that starts open, open for one that starts shut)
                    const bool shutAfter = wall.mStartClosed ? !onAfter : onAfter;
                    const bool shutNow = wall.mStartClosed ? !onNow : onNow;
                    if (shutAfter && !shutNow && (wx - px) * (to.mX - from.mX) > 0)
                    {
                        return e.mCost + 3000;
                    }
                }
            }
        }
        // Coming down from a fall is heard (Abe::Motion_16_LandSoft: not after letting go of a ledge), and a Fleech
        // asleep close by wakes at it
        if (!world->mInvisible && (e.mKind == EdgeKind::eFall || (e.mKind == EdgeKind::eHop && to.mY > from.mY + 20)))
        {
            for (const RockAt& f : world->mFleechesAsleep)
            {
                if (f.mHalf == to.mHalf && std::abs(f.mY - to.mY) <= 90 && std::abs(f.mX - to.mX) < 150)
                {
                    return e.mCost + 3000;
                }
            }
        }
        // Close by a bird portal its birds fly off, and that is the end of it until the screen comes round again
        // (however he gets there: a well that throws him out beside it does the same)
        {
            for (const Entity& p : world->mEntities)
            {
                if (p.mKind == EntityKind::eBirdPortal && p.mRescuePortal && p.mHalf == to.mHalf && std::abs(p.mY2 - to.mY) < 30 && std::abs(p.CentreX() - to.mX) < (to.mHalf ? 37 : 75))
                {
                    return e.mCost + 3000;
                }
            }
        }
        // On foot into the open floor in front of a still background Slig too wide to run across before it shoots: dear
        if (Domain::IntoZSight(know->mNav, sights, e))
        {
            return e.mCost + 3000;
        }
        // (not off the beast by a screen's edge: it doesn't stop there, and it takes him back over; nor is he got off. Scrabania's
        // path 6, off at 2288,1756 "no reaction", then on foot by it at the edge with it in his way.)
        if (e.mKind == EdgeKind::eDismount && know->mNav.AtScreenEdge(e.mTo))
        {
            *refused = __LINE__;
            return -1;
        }
        // (off the beast on the screen of a Slig asleep at its level: dear, Domain::DismountBySleeper)
        if (e.mKind == EdgeKind::eDismount)
        {
            const s32 bySleeper = Domain::DismountBySleeper(know->mNav, *world, e);
            if (bySleeper > 0)
            {
                return e.mCost + bySleeper;
            }
            // (AO: nor on the screen of a Slig in the background that shoots into the foreground, as the plan has it
            // (Domain's crossings): the way there is ridden on to a dismount off that screen. Scrabania's path 6, the
            // plan's "Cross dismount 2313": its region takes the floor of 1539..1639 too, so he got off at 1614 under the
            // Slig of 1321 and was shot off the beast, 12 deaths. Hand checked (build-bot/full3/hp3.txt): ridden on at a
            // run over the screen's edge, let go at 2326, stopped at 2388 and off there unhurt.)
            if (Domain::ZShotScreen(know->mNav, *world, e.mTo))
            {
                return e.mCost + 3000;
            }
        }
        // Along a floor past an awake Slig that stands on it, or walks his way: dear. Past it he is in front of it,
        // and it hears him come up behind it (an awake Slig turns to a footstep, Slig::Brain_*). One that walks away
        // is followed, not passed: the plan is made again as it goes. Zulag 9's third executive office: to the
        // lever at 1662,879 along the floor past the one that stands at 1562 rather than up the ledge at 1412
        // ("Run and climb to the right upper ledge, jump the gap on the right").
        if (know->mNav.Input().mIsAe && !world->mInvisible && e.mKind == EdgeKind::eWalk)
        {
            const NavNode& from = know->mNav.Nodes()[e.mFrom];
            const NavNode& to = know->mNav.Nodes()[e.mTo];
            for (const SligAt& slig : world->mSligs)
            {
                // (and not to the end of its beat close ahead of where this goes, where it stands and turns: the one
                // walking off to 1562 there)
                const bool beat = slig.mBeatMax > slig.mBeatMin;
                const bool farEnd = !beat || (slig.mFacingLeft ? slig.mBeatMin < std::min(from.mX, to.mX) - 150 : slig.mBeatMax > std::max(from.mX, to.mX) + 150);
                const bool away = slig.mMotion == 2 && slig.mFacingLeft == (to.mX < from.mX) && farEnd;
                if (!slig.mAsleep && !slig.mPossessed && !slig.mZShoot && !away && slig.mHalf == from.mHalf && std::abs(slig.mY - from.mY) <= 30 && (slig.mX - from.mX) * (slig.mX - to.mX) < 0)
                {
                    return e.mCost + 3000;
                }
            }
        }
        return e.mCost;
    };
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
    // Sligs that shoot from the background: a cell they see him on costs more than one in cover, and one on
    // their beat (seen whichever way they face) more again, so that of two ways the one with less of the open in
    // it is gone
    bool zSligs = false;
    for (const SligAt& slig : mWorld.mSligs)
    {
        zSligs = zSligs || (slig.mZShoot && !slig.mPossessed);
    }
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
