#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "NavGraphHelpers.hpp"

namespace Bot {

void NavGraph::AddRideLayer(std::vector<NavEdge>& edges)
{
    // A twin for each cell on a full size floor it can stand on: not on a mine (it sets them off), a lift or a trap door
    // (one that a switch clears is, as it is on foot, with the same condition: Scrabania's path 2, the floor past the
    // gap at its bottom, in the way of the two moving bombs until they are blown up)
    const std::size_t footCount = mNodes.size();
    const std::size_t footEdges = edges.size();
    // (the part of each that its mine keeps coming round: the round of one whose lines lead into one, none of one that
    // waits for a switch and goes along it once (Scrabania's path 7: the floor from 2430 to 3432 under the way into
    // the round by the gap at 3412..3462, ridden along as it chases), all of the rest)
    std::vector<BombCycle::Track> mineTracks = BombCycle::Tracks(mInput);
    for (BombCycle::Track& track : mineTracks)
    {
        if (track.mLoopFrom > 0)
        {
            track.mXs.erase(track.mXs.begin(), track.mXs.begin() + track.mLoopFrom);
            track.mYs.erase(track.mYs.begin(), track.mYs.begin() + track.mLoopFrom);
            track.mLoopFrom = 0;
        }
        else if (track.mLoopFrom < 0 && track.mWakeSwitch > 1)
        {
            track.mXs.clear();
            track.mYs.clear();
        }
    }
    for (std::size_t i = 0; i < footCount; i++)
    {
        const NavNode& n = mNodes[i];
        // (a lift's platform too: it carries the beast as it does him, and he works it on foot, NavGraph's ridden lift)
        if (n.mHalf || (n.mHazard && n.mClear < 0) || n.mTrapDoor >= 0)
        {
            continue;
        }
        NavNode r;
        r.mX = n.mX;
        r.mY = n.mY;
        r.mLine = n.mLine;
        r.mRide = true;
        r.mTwin = static_cast<s32>(i);
        // (on a lift's platform: walked onto only while the lift is there, as on foot)
        r.mLiftStop = n.mLiftStop;
        r.mHazard = n.mHazard;
        r.mClear = n.mClear;
        r.mHidden = n.mHidden;
        r.mHiddenStill = n.mHiddenStill;
        r.mZCover = n.mZCover;
        mNodes[i].mTwin = static_cast<s32>(mNodes.size());
        mNodes.push_back(r);
    }
    const s32 step = GridStep(false);
    // The riding cell on a floor nearest x, or -1
    // (AO: come down between a screen's last cell and its edge, he is on that cell as far as the cells go: Scrabania's
    // path 3, the hop off the island of 2502..2578 lands at 2687, past the last cell 2663)
    const auto rideAt = [&](s32 line, s32 x) -> s32
    {
        const s32 foot = NodeOnLine(line, x);
        const bool margin = foot >= 0 && ((Mod(x, mInput.mGrid.mW) > mInput.mGrid.mLastCellX && Mod(x, mInput.mGrid.mW) < mInput.mGrid.mLastCellX + step && Mod(mNodes[foot].mX, mInput.mGrid.mW) == mInput.mGrid.mLastCellX) ||
                                                           (Mod(x, mInput.mGrid.mW) < mInput.mGrid.mFirstCellX && Mod(x, mInput.mGrid.mW) >= mInput.mGrid.mFirstCellX - step && Mod(mNodes[foot].mX, mInput.mGrid.mW) == mInput.mGrid.mFirstCellX));
        return foot >= 0 && (std::abs(mNodes[foot].mX - x) <= step / 2 || margin) ? mNodes[foot].mTwin : -1;
    };
    const auto floorLine = [&](s32 x, s32 y) -> s32
    {
        s32 fy = 0;
        return FloorNear(x, y, false, 4, &fy);
    };
    // Ridden running jumps that come down on a floor too short to run out on (taken only on into another, below)
    struct ShortJump final
    {
        s32 mFrom = 0;
        s32 mTakeoff = 0;
        s32 mLine = 0;
        s32 mLandX = 0;
        bool mLeft = false;
    };
    std::vector<ShortJump> shortJumps;
    // The walks on foot from each cell, left and right, and the lifts
    std::vector<s32> footWalk(footCount * 2, -1);
    std::vector<NavEdge> footLifts;
    // Where up is for a ledge, a door or a well: stood beside the beast it would get him on again (Abe::TryMountElum: within 2 of it)
    std::vector<bool> upIsTaken(footCount, false);
    for (const NavEdge& w : edges)
    {
        if ((w.mKind == EdgeKind::eHoistUp || w.mKind == EdgeKind::eDoor || w.mKind == EdgeKind::eWell) && static_cast<std::size_t>(w.mFrom) < footCount)
        {
            upIsTaken[static_cast<std::size_t>(w.mFrom)] = true;
        }
        if (w.mKind == EdgeKind::eWalk && static_cast<std::size_t>(w.mFrom) < footCount)
        {
            footWalk[static_cast<std::size_t>(w.mFrom) * 2 + (w.mLeft ? 0 : 1)] = w.mTo;
        }
        if (w.mKind == EdgeKind::eLift && static_cast<std::size_t>(w.mFrom) < footCount)
        {
            footLifts.push_back(w);
        }
    }
    // A lift ridden with the beast on it: he gets off on the platform, works the lift on foot, and gets on again where it
    // stops (the beast stands on the platform the while, Elum's BaseAliveGameObject_PlatformId). Scrabania's path 2:
    // "Go down the elevator and obtain the Spirit Rings ... Have the Elum wait".
    for (const NavEdge& lift : footLifts)
    {
        const s32 a = mNodes[lift.mFrom].mTwin;
        const s32 b = mNodes[lift.mTo].mTwin;
        if (a >= 0 && b >= 0)
        {
            AddEdge(edges, a, b, EdgeKind::eLift, lift.mCost + kMountCost + kDismountCost, lift.mFeature, lift.mLeft);
        }
    }
    for (std::size_t i = footCount; i < mNodes.size(); i++)
    {
        const s32 from = static_cast<s32>(i);
        const NavNode n = mNodes[i];
        // (not on a way out of the path: stopped there he goes out, and the beast is left behind it. Scrabania's path 2,
        // off at 240,317 as he came in, and back there for it he was in path 1)
        bool exit = false;
        for (const NavExit& x : mExits)
        {
            exit = exit || x.mNode == n.mTwin;
        }
        // (nor where a flying mine's track comes by: getting on or off is some 80 frames stood still. Scrabania's path 3,
        // off on the island of 2502..2578 under the three that go round over it)
        for (const BombCycle::Track& track : mineTracks)
        {
            for (std::size_t k = 0; !exit && k < track.mXs.size(); k++)
            {
                const s32 tx1 = std::min(track.mXs[k], track.mXs[(k + 1) % track.mXs.size()]) - 15;
                const s32 tx2 = std::max(track.mXs[k], track.mXs[(k + 1) % track.mXs.size()]) + 15;
                const s32 ty1 = std::min(track.mYs[k], track.mYs[(k + 1) % track.mYs.size()]) - 25;
                const s32 ty2 = std::max(track.mYs[k], track.mYs[(k + 1) % track.mYs.size()]) + 5;
                exit = tx2 >= n.mX - 50 && tx1 <= n.mX + 50 && ty2 >= n.mY - 69 && ty1 <= n.mY;
            }
        }
        if (!exit)
        {
            AddEdge(edges, n.mTwin, from, EdgeKind::eMount, kMountCost, -1, false);
            if (!upIsTaken[static_cast<std::size_t>(n.mTwin)])
            {
                AddEdge(edges, from, n.mTwin, EdgeKind::eDismount, kDismountCost, -1, false);
            }
        }
        for (s32 dir = -1; dir <= 1; dir += 2)
        {
            const bool left = dir < 0;
            const s32 nx = n.mX + dir * step;
            // A walk to the next cell along: where he walks on foot (over a screen's edge too, from its last cell to the
            // next screen's first), and nothing stops it at its height
            const s32 walkTo = footWalk[static_cast<std::size_t>(n.mTwin) * 2 + (left ? 0 : 1)];
            if (walkTo >= 0 && mNodes[walkTo].mTwin >= 0 && !WallBetween(n.mX, mNodes[walkTo].mX, n.mY, false, kRideWallHeight))
            {
                AddEdge(edges, from, mNodes[walkTo].mTwin, EdgeKind::eWalk, kRideWalkCost, -1, left);
                continue;
            }
            // The floor ends here (or a mine is next): a walk off it, a hop and a running jump over
            if (WallBetween(n.mX, nx, n.mY, false, kRideWallHeight))
            {
                continue;
            }
            const bool floorOn = floorLine(nx, n.mY) == n.mLine;
            s32 landY = 0;
            if (!floorOn)
            {
                const s32 lx = RideFlight(n.mX + dir * (step / 2), n.mY, dir, kRideWalk, 0, 180, 180, 0, &landY);
                const s32 line = lx == kNoLanding ? -1 : floorLine(lx, landY);
                const s32 to = line >= 0 ? rideAt(line, lx) : -1;
                if (to >= 0 && to != from)
                {
                    AddEdge(edges, from, to, EdgeKind::eFall, kRideFallCost, -1, left);
                }
            }
            // A hop: put 56 on, then off
            if (!WallBetween(n.mX, n.mX + dir * kRideHopJump, n.mY, false, kRideWallHeight))
            {
                const s32 lx = RideFlight(n.mX + dir * kRideHopJump, n.mY, dir, 985, -270, 90, 180, 215, &landY);
                const s32 line = lx == kNoLanding ? -1 : floorLine(lx, landY);
                const s32 to = line >= 0 ? rideAt(line, lx) : -1;
                if (to >= 0 && to != from)
                {
                    AddEdge(edges, from, to, EdgeKind::eHop, kRideHopCost, -1, left);
                }
            }
            // A running jump off this cell, run at from the one before it
            const s32 back = rideAt(n.mLine, n.mX - dir * step);
            if (back >= 0 && back != from)
            {
                const s32 lx = RideFlight(n.mX, n.mY, dir, 1143, -400, 80, 180, 110, &landY);
                s32 line = lx == kNoLanding ? -1 : floorLine(lx, landY);
                // (not onto the last pixels of a floor's end: a pixel or two out it goes down past it. Paramonia's path 5, off
                // 6684 west over the gap of 6547..6674: worked out to come down at 6547, in the game it went past that end and
                // fell, three deaths; off the cell past the edge, 6659, it is over, as at 3487 the other way)
                s32 inY = 0;
                if (line >= 0 && FloorNear(lx - dir * 8, landY, false, 4, &inY) != line)
                {
                    line = -1;
                }
                const s32 stop = lx + dir * kRideJumpRunOut;
                const s32 to = line >= 0 ? rideAt(line, stop) : -1;
                // (it has to have the floor to run out on, with nothing on it)
                bool clear = to >= 0 && to != from && !WallBetween(lx, stop, landY, false, kRideWallHeight);
                for (s32 x = lx; clear && (x - stop) * dir <= 0; x += dir * step)
                {
                    clear = rideAt(line, x) >= 0;
                }
                if (clear)
                {
                    AddEdge(edges, back, to, EdgeKind::eRunJump, kRideJumpCost, -1, left);
                    edges.back().mX = n.mX;
                }
                // (one that comes down on a floor too short to run out on: only taken on into the next jump, below)
                else if (line >= 0 && rideAt(line, lx) >= 0 && rideAt(line, lx) != from)
                {
                    shortJumps.push_back({back, n.mX, line, lx, left});
                }
                // (and off the cell past the floor's end: the beast holds its line by where it was a cell back
                // (Elum::MoveOnLine's look behind), so its run reaches that cell and the jump is asked for there.
                // Paramonia's path 1, the gap of 3475..3600: off the last cell at 3462 it comes down a pixel short
                // of 3600 (measured), off 3487 it is over. "When the Elum reaches the very edge of the gap jump".)
                if (!floorOn && !clear)
                {
                    const s32 lx2 = RideFlight(nx, n.mY, dir, 1143, -400, 80, 180, 110, &landY);
                    s32 line2 = lx2 == kNoLanding ? -1 : floorLine(lx2, landY);
                    s32 in2Y = 0;
                    if (line2 >= 0 && FloorNear(lx2 - dir * 8, landY, false, 4, &in2Y) != line2)
                    {
                        line2 = -1;
                    }
                    const s32 stop2 = lx2 + dir * kRideJumpRunOut;
                    const s32 to2 = line2 >= 0 ? rideAt(line2, stop2) : -1;
                    bool clear2 = to2 >= 0 && to2 != from && !WallBetween(lx2, stop2, landY, false, kRideWallHeight);
                    for (s32 x = lx2; clear2 && (x - stop2) * dir <= 0; x += dir * step)
                    {
                        clear2 = rideAt(line2, x) >= 0;
                    }
                    if (clear2)
                    {
                        AddEdge(edges, back, to2, EdgeKind::eRunJump, kRideJumpCost, -1, left);
                        edges.back().mX = nx;
                    }
                }
            }
        }
    }
    // Ridden running jumps that come down on a floor too short to run out on, each taken on into the next running jump
    // whose run-up begins on it, at a run all the way (Prim::RunJump's mX2). Scrabania's path 7: over the gap of
    // 3425..3476 onto the floor of 3476..3576 and on over the gap of 3576..3626, "keep running and jump the gap and jump
    // again over the second gap with the mines".
    for (const ShortJump& a : shortJumps)
    {
        const s32 dir = a.mLeft ? -1 : 1;
        const std::size_t have = edges.size();
        for (std::size_t k = footEdges; k < have; k++)
        {
            const NavEdge& b = edges[k];
            // (or a hop off it: come at a run, the jump there is a running one, Elum's Motion_33_RunJumpBegin)
            const bool on = (b.mKind == EdgeKind::eRunJump && b.mX2 == 0) || b.mKind == EdgeKind::eHop;
            if (on && mNodes[b.mFrom].mRide && b.mLeft == a.mLeft && mNodes[b.mFrom].mLine == a.mLine && (mNodes[b.mFrom].mX - a.mLandX) * dir >= 0 && b.mTo != a.mFrom)
            {
                AddEdge(edges, a.mFrom, b.mTo, EdgeKind::eRunJump, kRideJumpCost + b.mCost - 20, -1, a.mLeft);
                edges.back().mX = a.mTakeoff;
                edges.back().mX2 = b.mKind == EdgeKind::eRunJump ? b.mX : mNodes[b.mFrom].mX;
            }
        }
    }
    // Ridden running jumps where the first comes down short of where the next one's run-up begins, on its floor: taken
    // together, as on foot (Build's running jumps), he never stops between them. Scrabania's path 3, "jump over the gap
    // on the third screen and when you land jump again": the island of 2502..2578 is in the way of the mines that go
    // round over it, and stood on it, one stops behind the beast.
    {
        const std::size_t have = edges.size();
        for (std::size_t i = footEdges; i < have; i++)
        {
            const NavEdge a = edges[i];
            if (a.mKind != EdgeKind::eRunJump || !mNodes[a.mFrom].mRide || a.mX2 != 0)
            {
                continue;
            }
            const s32 dir = a.mLeft ? -1 : 1;
            const s32 land = mNodes[a.mTo].mX - dir * kRideJumpRunOut;
            for (std::size_t k = footEdges; k < have; k++)
            {
                const NavEdge& b = edges[k];
                if (k != i && b.mKind == EdgeKind::eRunJump && mNodes[b.mFrom].mRide && b.mLeft == a.mLeft && b.mX2 == 0 && mNodes[b.mFrom].mLine == mNodes[a.mTo].mLine &&
                    (mNodes[b.mFrom].mX - land) * dir >= 0 && b.mTo != a.mFrom)
                {
                    NavEdge both = a;
                    both.mTo = b.mTo;
                    both.mCost = a.mCost + b.mCost - 20;
                    both.mX2 = b.mX;
                    edges.push_back(both);
                }
            }
        }
    }
    // No ridden hop or jump starts from or comes down on a floor that lies wholly where a flying mine's track comes by: it
    // is only gone across, in one of the jumps above (stopped there for a run-up, a mine that stops on its track stops by
    // the beast; and come down on it, the run on after the landing takes it off the far end)
    {
        const auto underMines = [&](const NavNode& n)
        {
            if (n.mLine < 0 || n.mLine >= static_cast<s32>(mInput.mLines.size()))
            {
                return false;
            }
            const NavLine& line = mInput.mLines[static_cast<std::size_t>(n.mLine)];
            for (const BombCycle::Track& track : mineTracks)
            {
                // (AO: not a moving bomb that waits for a switch: it is blown up before he goes by, and the jump is had
                // on that, by the hazard its box clears, below. Scrabania's path 2, "When both mines are together on the
                // right furthest from you chant to blow them up ... Mount the Elum and jump the gap to the right": the
                // round of the two by the bottom lift lies over the lift's floor, and the jump off it was never had.)
                if (track.mXs.size() < 2 || (track.mWakeSwitch > 1))
                {
                    continue;
                }
                const s32 tx1 = *std::min_element(track.mXs.begin(), track.mXs.end()) - 15;
                const s32 tx2 = *std::max_element(track.mXs.begin(), track.mXs.end()) + 15;
                const s32 ty1 = *std::min_element(track.mYs.begin(), track.mYs.end()) - 25;
                const s32 ty2 = *std::max_element(track.mYs.begin(), track.mYs.end()) + 5;
                if (tx1 <= std::min(line.mX1, line.mX2) && tx2 >= std::max(line.mX1, line.mX2) && ty2 >= n.mY - 69 && ty1 <= n.mY)
                {
                    return true;
                }
            }
            return false;
        };
        edges.erase(std::remove_if(edges.begin() + static_cast<std::ptrdiff_t>(footEdges), edges.end(), [&](const NavEdge& e)
                                   { return (e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop) && mNodes[e.mFrom].mRide && (underMines(mNodes[e.mFrom]) || underMines(mNodes[e.mTo])); }),
                    edges.end());
    }
    // Into a cell a switch clears, or out of one: not until it is cleared, as on foot (Build's mines). And a hop or a
    // jump through such a hazard on the way (some 60 over the floor it goes from, the beast's height): the same.
    // Scrabania's path 2, the jump over the gap at its bottom went through the still moving bomb at 2525,1594.
    for (std::size_t i = footEdges; i < edges.size(); i++)
    {
        NavEdge& e = edges[i];
        e.mClear = mNodes[e.mTo].mClear >= 0 ? mNodes[e.mTo].mClear : mNodes[e.mFrom].mClear;
        if (e.mClear >= 0 || (e.mKind != EdgeKind::eHop && e.mKind != EdgeKind::eRunJump))
        {
            continue;
        }
        const NavNode& a = mNodes[e.mFrom];
        const NavNode& b = mNodes[e.mTo];
        const s32 x1 = std::min(a.mX, b.mX);
        const s32 x2 = std::max(a.mX, b.mX);
        const s32 y1 = std::min(a.mY, b.mY) - 60;
        const s32 y2 = std::max(a.mY, b.mY);
        for (const NavFeature& f : mInput.mFeatures)
        {
            if (f.mKind == FeatureKind::eHazard && f.mSwitch > 0 && f.mX2 >= x1 && f.mX1 <= x2 && f.mY2 >= y1 && f.mY1 <= y2)
            {
                e.mClear = static_cast<s32>(&f - mInput.mFeatures.data());
                break;
            }
        }
    }
    // AO: on a screen where Sligs in the background shoot into the foreground (one with cover from them), a ridden way
    // under the round of a flying mine is not had until the mine has gone off (its switch, GameView). On the beast he can
    // neither duck nor stand and wait there for the mine to come round: stopped to time it he was shot, and ridden on the
    // mine met the beast. Scrabania's path 6, the mine of 3474..3628,1715..1752 over the floor of 3312..3687 under the
    // two Sligs at 1690, 8 deaths at 3412..3437 riding and the run stuck: "Chant to blow up the circling mine and the
    // Anti-Chant Droid ... hop in the well and join up with your Elum. Jump the gap and keep going right".
    for (const BombCycle::Track& track : mineTracks)
        {
            s32 mine = -1;
            for (std::size_t fi = 0; fi < mInput.mFeatures.size(); fi++)
            {
                const NavFeature& f = mInput.mFeatures[fi];
                mine = f.mKind == FeatureKind::eFlyingMine && f.mId == track.mId && f.mSwitch > 0 ? static_cast<s32>(fi) : mine;
            }
            if (mine < 0 || track.mHalf || track.mXs.size() < 2)
            {
                continue;
            }
            // (the beast's box is some 70 wide about him and 69 tall, the mine's some 20 about its place)
            const s32 tx1 = *std::min_element(track.mXs.begin(), track.mXs.end()) - 50;
            const s32 tx2 = *std::max_element(track.mXs.begin(), track.mXs.end()) + 50;
            const s32 ty1 = *std::min_element(track.mYs.begin(), track.mYs.end()) - 25;
            const s32 ty2 = *std::max_element(track.mYs.begin(), track.mYs.end()) + 5;
            const auto under = [&](const NavNode& n)
            {
                if (!n.mRide || n.mX < tx1 || n.mX > tx2 || ty2 < n.mY - 69 || ty1 > n.mY)
                {
                    return false;
                }
                const s32 cam = CameraOf(n.mX, n.mY - 5);
                for (const NavFeature& cover : mInput.mFeatures)
                {
                    if (cover.mKind == FeatureKind::eZCover && CameraOf((cover.mX1 + cover.mX2) / 2, (cover.mY1 + cover.mY2) / 2) == cam)
                    {
                        return true;
                    }
                }
                return false;
            };
            for (std::size_t i = footEdges; i < edges.size(); i++)
            {
                NavEdge& e = edges[i];
                if (e.mClear < 0 && (e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eFall) &&
                    (under(mNodes[e.mFrom]) || under(mNodes[e.mTo])))
                {
                    e.mClear = mine;
                }
            }
        }
    // The ways out of the path that are walked into are ridden into as well
    const std::size_t exits = mExits.size();
    for (std::size_t i = 0; i < exits; i++)
    {
        const NavExit x = mExits[i];
        if (x.mNode >= 0 && mNodes[x.mNode].mTwin >= 0 && mInput.mFeatures[x.mFeature].mKind == FeatureKind::ePathExit)
        {
            mExits.push_back({mNodes[x.mNode].mTwin, x.mFeature});
        }
    }
    // (AO: on a background floor, at half size, the beast is only got off: a way into a path can put him there riding, and
    // nothing ridden goes on from there. Paramonia's path 9, "You appear on the next screen hidden in the shadows ... Tell
    // your Elum to wait then hop in the well": come in at 258,265 on the ledge of 245..323, off the nav graph, stuck.)
    for (std::size_t i = 0; i < footCount; i++)
        {
            const NavNode& n = mNodes[i];
            if (!n.mHalf || n.mTwin >= 0 || (n.mHazard && n.mClear < 0) || n.mTrapDoor >= 0 || n.mLiftStop >= 0)
            {
                continue;
            }
            // (not past the screen's edge: there he can not stand, the game has him on the next screen)
            const s32 onScreen = Mod(n.mX, mInput.mGrid.mW);
            if (onScreen < mInput.mGrid.mShownFrom || onScreen > mInput.mGrid.mShownTo)
            {
                continue;
            }
            NavNode r;
            r.mX = n.mX;
            r.mY = n.mY;
            r.mLine = n.mLine;
            r.mHalf = true;
            r.mRide = true;
            r.mTwin = static_cast<s32>(i);
            r.mHazard = n.mHazard;
            r.mClear = n.mClear;
            r.mHidden = n.mHidden;
            r.mHiddenStill = n.mHiddenStill;
            r.mZCover = n.mZCover;
            mNodes[i].mTwin = static_cast<s32>(mNodes.size());
            mNodes.push_back(r);
            AddEdge(edges, mNodes[i].mTwin, static_cast<s32>(i), EdgeKind::eDismount, kDismountCost, -1, false);
        }
}

} // namespace Bot
