#include <cmath>
#include "../Actions/TaskBase.hpp"
#include "../Actions/Sligs/ClearSlig.hpp"
#include "GoTo.hpp"
#include "../BeatWay.hpp"
#include "../ZWindow.hpp"
#include "../Bot.hpp"
#include "../Domain.hpp"
#include "../ThrowArc.hpp"
#include "../FartFlight.hpp"
#include "../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../Actions/TaskHelpers.hpp"

namespace BotAe {

GoToTask::FallerCall GoToTask::Faller(const NavGraph& nav, const World& world, const std::vector<s32>& path, s32 cur, s32 boxX1, s32 boxX2, bool settled, s32& lastLeft, s32 waits)
{
    FallerCall call;
    const NavEdge& first = nav.Edges()[path[0]];
    const NavNode& here = nav.Nodes()[cur];
    s32 far = nav.Nodes()[first.mTo].mX;
    // (as far as the same move goes on: a run is not stopped under it)
    for (std::size_t k = 1; k < path.size() && k < 6 && nav.Edges()[path[k]].mKind == first.mKind && nav.Edges()[path[k]].mLeft == first.mLeft && (first.mKind == EdgeKind::eWalk || first.mKind == EdgeKind::eRoll); k++)
    {
        far = nav.Nodes()[nav.Edges()[path[k]].mTo].mX;
    }
    call.mFar = far;
    // (under one where he stands: nothing is waited for there, whatever else falls on the way. Bonewerkz' path
    // 3, the lever at 1170 under the crates of 1161: done with it he stood for the crates of the next stretch.)
    // (under it: his box meets its box, where the game gave its box. It hits what its box meets, and a cell 16
    // from the 9-wide crates of Bonewerkz' path 3 is clear of them. Within reach of it without one.)
    const auto over = [&](const RockAt& r, s32 x)
    {
        const bool boxed = r.mBoxX2 > r.mBoxX1 && boxX2 > boxX1;
        return boxed ? (x + (boxX1 - here.mX) - 2 <= r.mBoxX2 && x + (boxX2 - here.mX) + 2 >= r.mBoxX1) : std::abs(x - r.mX) <= (here.mHalf ? 20 : 40);
    };
    // (and it comes down as far as the first floor under it: what is under that floor it does not get to. The
    // crates of 1251 in Bonewerkz' path 3 land on the ledge at 151; the floor at 200 under it is where the hoist
    // up to that ledge is waited for, and was taken for under them.)
    const auto lands = [&](const RockAt& r)
    {
        s32 fy = 0;
        return nav.FloorBelow(r.mX, r.mY, r.mHalf, &fy) >= 0 ? fy : 1 << 30;
    };
    // (the level he is on, or the one this move takes him up to)
    const s32 level = std::min(here.mY, nav.Nodes()[first.mTo].mY);
    for (const RockAt& r : world.mFallers)
    {
        call.mUnder = call.mUnder || (r.mFallIn >= 0 && r.mHalf == here.mHalf && r.mY < here.mY - (here.mHalf ? 30 : 60) && over(r, here.mX) && lands(r) >= here.mY - 5);
    }
    for (const RockAt& r : world.mFallers)
    {
        const s32 reach = here.mHalf ? 20 : 40;
        if (call.mUnder || r.mFallIn < 0 || r.mHalf != here.mHalf || r.mY >= here.mY - (here.mHalf ? 30 : 60) || here.mY - r.mY > 700 || lands(r) < level - 5 || (over(r, here.mX) && lands(r) >= here.mY - 5) || r.mX < std::min(here.mX, far) - reach || r.mX > std::max(here.mX, far) + reach)
        {
            continue;
        }
        // (down to his head: 1.8 a frame faster each frame up to 20)
        // (or to the floor it lands on, where that is over him)
        const s32 drop = std::max(0, std::min(here.mY - (here.mHalf ? 35 : 70), lands(r)) - r.mY);
        s32 fall = 0;
        for (s32 v = 0, d = 0; d < drop; fall++)
        {
            v = std::min(20, v + 2);
            d += v;
        }
        // (to past it, or to where he stops if that is under it: then all the way there and what he does there)
        const bool stops = std::abs(far - r.mX) <= reach;
        const s32 need = 14 + std::abs((stops ? far : r.mX + (far > here.mX ? reach : -reach)) - here.mX) / 3 + (stops ? 45 : 0) + (first.mKind == EdgeKind::eHoistUp || first.mKind == EdgeKind::eHoistDown ? 30 : 0);
        // (one that comes round too fast for that ever to be: as it smashes, which is the most there is. "Starting
        // immediately after a crate hits".)
        const s32 left = r.mFallIn + fall;
        const bool smashed = lastLeft >= 0 && left > lastLeft + 10;
        lastLeft = left;
        // (or as good as: stood beside it, his box does not meet its box until some frames after he sets off, and
        // by then it is down. FallingItem::DamageHitItems: what it hits is what its box meets. Those frames are
        // what the lever under Bonewerkz' 44-frame crates wants: in under it for the pull, the turn and the
        // first step out is 36 of them, and set off as it smashes he was under it for the next.)
        // (five frames after it is down, not sooner: his box is wider at a walk than stood. Two after, he was hit.)
        const s32 gap = r.mX < here.mX ? boxX1 - r.mBoxX2 : r.mBoxX1 - boxX2;
        const s32 enters = 2 + std::max(0, gap) * 10 / (here.mHalf ? 14 : 28);
        call.mWhat = &r;
        call.mLeft = left;
        call.mNeed = need;
        call.mEnters = enters;
        if (waits > 0 && r.mBoxX2 > r.mBoxX1 && gap > 0 && gap <= NavGraph::GridStep(here.mHalf) && first.mKind == EdgeKind::eWalk && settled && left + 5 <= enters)
        {
            call.mAllButDown = true;
            return call;
        }
        // (a hoist up from under the floor it lands on, the same: he is 18 frames from pressing up to hanging from
        // that floor, and under it till then. Hung there four frames after it is down, not later: the pull up is
        // 24 more, and begun as it smashed he was pulled up into the next one, 44 after. Bonewerkz' path 3, the
        // hoist at 1248 under the crates of 1251.)
        if (first.mKind == EdgeKind::eHoistUp && lands(r) < here.mY - 5 && settled && left + 4 <= kHoistToHang && left + 10 >= kHoistToHang)
        {
            call.mEnters = kHoistToHang;
            call.mAllButDown = true;
            return call;
        }
        // (and not as it smashes, there: that is the latest there is)
        if (smashed && waits > 0 && !(first.mKind == EdgeKind::eHoistUp && lands(r) < here.mY - 5))
        {
            call.mSmashed = true;
            return call;
        }
        if (left < need + 8 && waits < 900)
        {
            // (waited for from the cell beside where it comes down, not from where he first sees it: "stand
            // beside the crate impact point ... starting immediately after a crate hits". From two cells off
            // he was a frame or two late out from under the crates of Bonewerkz' path 3.)
            call.mKind = FallerCall::eWait;
            if (first.mKind == EdgeKind::eWalk && settled)
            {
                s32 beside = here.mX;
                for (std::size_t k = 0; k < path.size() && k < 6 && nav.Edges()[path[k]].mKind == EdgeKind::eWalk && nav.Edges()[path[k]].mLeft == first.mLeft; k++)
                {
                    const s32 x = nav.Nodes()[nav.Edges()[path[k]].mTo].mX;
                    if (over(r, x) || (r.mBoxX2 <= r.mBoxX1 && std::abs(x - r.mX) <= reach + 1))
                    {
                        break;
                    }
                    beside = x;
                }
                if (beside != here.mX)
                {
                    call.mKind = FallerCall::eBeside;
                    call.mBeside = beside;
                }
            }
            return call;
        }
    }
    call.mWhat = nullptr;
    return call;
}

bool GoToTask::MineOnLeg(const std::vector<BombCycle::Seen>& bombs, s32 fromX, s32 toX, s32 y)
{
    const s32 lo = std::min(fromX, toX) - 100;
    const s32 hi = std::max(fromX, toX) + 100;
    for (const BombCycle::Seen& b : bombs)
    {
        if (b.mX / 256 >= lo && b.mX / 256 <= hi && std::abs(b.mY / 256 - y) <= 150)
        {
            return true;
        }
    }
    return false;
}

bool GoToTask::ClawScattersThrowables(const World& world, const NavGraph& nav, const AbeState& abe)
{
    return !nav.Input().mIsAe && world.mRocks > 0 && ClawOnScreen(world, nav, abe);
}

void GoToTask::Bodies(const NavGraph& nav, const std::vector<s32>& path, std::size_t first, std::size_t count, bool rolled, bool rest, std::vector<Body>& out, bool ran, s32 dwell, bool sneaks, std::size_t upright)
{
    // Where Abe is frame by frame: along each edge at an even pace for the frames it takes (measured, see
    // BOT_DESIGN.md)
    EdgeKind before = EdgeKind::eDoor;
    for (std::size_t i = first; i <= first + count && i <= path.size(); i++)
    {
        // (and a moment in the last cell, where what comes next starts)
        const bool last = i == first + count || i == path.size();
        if (last && (i == first || !rest))
        {
            break;
        }
        const NavEdge& e = nav.Edges()[path[last ? i - 1 : i]];
        // (AE, saving them: in a well he is gone, and out of it far off, hung from a ledge or on his feet, where what comes next
        // is timed from: the well where he goes in, and not the way to where it lets him out nor a moment there. The Barracks'
        // path 5, Secret 19's way back, the well of 3312,2300 to 2437,1760 under the flying mine of the 1639 row: taken along a
        // straight line into it and stood at 2437, "the flying mines never leave the time for that". Measured, bk/runs/b5/w3:
        // out at 2461,1731 six frames after he was gone, hung at 2437,1659 twelve after that, and the mine went by him hung.)
        const bool wellAe = nav.Input().mIsAe && nav.Input().mSaves && e.mKind == EdgeKind::eWell;
        if (last && wellAe)
        {
            break;
        }
        const NavNode& a = nav.Nodes()[last ? e.mTo : e.mFrom];
        const NavNode& b = nav.Nodes()[e.mTo];
        // (the first `upright` edges of a run into a roll are run on his feet: the roll begins after them)
        const bool standing = !last && i - first < upright;
        const EdgeKind kind = rolled && !standing && e.mKind == EdgeKind::eWalk ? EdgeKind::eRoll : e.mKind;
        s32 frames = last && i == path.size() ? std::max(12, dwell) : 12;
        if (!last)
        {
            switch (kind)
            {
                case EdgeKind::eWalk:
                    // (at a run 6.24 a frame, the first cell taken getting going: measured at the final Zulag's
                    // drills of 1650..1774,1500, from standing at 1787 he was at 1762 6 frames on and 1712 12 on.
                    // Taken as 8, he was worked out four frames late under them, and a moment that was clear
                    // passed by.)
                    frames = standing ? 4 : ran ? (before == EdgeKind::eWalk ? 4 : 6) : sneaks ? 10 : (before == EdgeKind::eWalk ? 9 : 17);
                    break;
                case EdgeKind::eRoll:
                    // (6.25 pixels a frame)
                    frames = before == EdgeKind::eRoll ? 4 : 6;
                    break;
                case EdgeKind::eHoistUp:
                case EdgeKind::eHoistDown:
                    // (up from a crouch first; then off the floor, and hanging from the ledge)
                    // (AO, measured by hand on Zulag 3's path 5 at 340 and 465, rf/exp/z5_h6.txt and z5_hh_d.txt: down from
                    // the start to standing below in 46, the first 27 over the edge and hung; up from the jump to standing
                    // on top in 42)
                    frames = (nav.Input().mIsAe ? 54 : kind == EdgeKind::eHoistDown ? 46 : 42) + (before == EdgeKind::eRoll ? 8 : 0);
                    break;
                case EdgeKind::eLift:
                    // (measured in the Barracks' path 5: 7 frames until it moves, then 4 a frame)
                    frames = 7 + std::max(1, std::abs(b.mY - a.mY) * (a.mHalf ? 2 : 1) / 4);
                    break;
                case EdgeKind::eWell:
                    // (into a well where he stands: up from a crouch first, then some 14 until he is gone into it.
                    // Measured in Bonewerkz' Executive Office, `dr.txt`: the well under the third of four drills,
                    // rolled to from 162,200. Of 45 frames to begin at, 12 in a row got him through; with the
                    // edge's cost for its frames, as it was, there was never the time.)
                    frames = 16 + (before == EdgeKind::eRoll ? 8 : 0);
                    break;
                default:
                    frames = e.mCost;
                    break;
            }
            before = standing ? EdgeKind::eRoll : kind;
        }
        const bool climbs = !last && (e.mKind == EdgeKind::eHoistUp || e.mKind == EdgeKind::eHoistDown);
        const s32 scale = a.mHalf ? 2 : 1;
        const bool grabs = !last && (kind == EdgeKind::eHop || kind == EdgeKind::eRunJump) && (a.mY - b.mY) * scale > 20;
        // (measured in the Barracks' path 5: he walks off an edge in 6 frames, falls 0.9 t squared and is 10 on
        // his feet again; a hop is 10 where he stands, 5 level through the air at 15 a frame, then down 3 t + 2.3 t squared, and 9
        // landing)
        const bool falls = !last && kind == EdgeKind::eFall && e.mWell < 0 && !e.mHung;
        const bool hops = !last && kind == EdgeKind::eHop && e.mWell < 0 && !grabs;
        s32 air = 0;
        // (a jump up to a ledge, measured there too: run to where he takes off at 6.25 a frame, or the 10 of a
        // hop where he stands; 3 level through the air, 6 up to the ledge, 3 hung from it and 23 pulling himself up)
        const s32 run = kind == EdgeKind::eRunJump ? std::max(1, std::abs(a.mX - e.mX) * scale * 4 / 25) : 10;
        // (a running jump over a gap that ends hung from the ledge at its own height, measured there as well, off
        // 2012,1660 to the ledge at 2137: 16 frames through the air at 7.6 a frame, up to 31 over where he took
        // off and 15 under it as he catches the ledge, then hung and up as above)
        // (a hop over a gap of four cells to a floor at its own height does not reach either: measured in the
        // Barracks' path 5 from 687,620 to the ledge at 587, he is 15 frames in the air, falls 50 in 4, catches
        // the ledge and hangs for 37 before he can pull up, 60 deep, where a flying mine goes by under the
        // ledge with never that long between. Taken for a hop that lands, as it is here still, he got through
        // on the frame he happened to come at; modelled as it is nothing was clear and he went round by a
        // worse way. The way out of that path wants finding anew.)
        // (and a hop that ends hung from the ledge across the gap, its 8 frames over the same shape: down past the edge
        // as he catches it. Scrabania's path 7, off 3537 to the ledge at 3638, by the mine that waits in the gap at
        // 3594,1793 for the zone of 98, which that took him into.)
        const bool hopCatches = !last && kind == EdgeKind::eHop && e.mHung && !grabs && std::abs(a.mY - b.mY) * scale <= 20;
        const bool catches = hopCatches || (!last && kind == EdgeKind::eRunJump && !grabs && e.mFeature >= 0 && std::abs(a.mY - b.mY) * scale <= 20 &&
                                            (nav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eEdge || nav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist));
        const s32 flight = hopCatches ? 8 : 16;
        const s32 offX = hopCatches ? a.mX : e.mX;
        // (AO: a running jump from floor to floor, as one to a ledge but down on the far floor: run to the take-off, 16
        // frames in the air up to 31 over it, and some 10 to come down. Measured on Zulag 3's path 5, 440 to 566 over the
        // gap by the electric wall, in the air at 465 three frames after setting off and down at 566 fifteen frames after
        // that. Taken as its edge's cost, some 60 frames along a straight line, he was worked out to be at 390 some 30
        // frames after he was: dead in the left mine as it left its top stop, on the jump back to 315.)
        // (AE, a run that saves Mudokons, the same: measured in the Mines' path 4 over the drill in the gap at 2088..2112, from a
        // stand at 2012 run held, off at 2062 nine frames on, 1376..1369 over the drill four to eight frames after that, and
        // down at 2161 thirteen after. Taken as its edge's cost along a straight line, he jumped as the drill came down from
        // the top and it had him at 2087,1376, six times.)
        const bool lands = !last && (!nav.Input().mIsAe || nav.Input().mSaves) && kind == EdgeKind::eRunJump && !grabs && !catches && e.mFeature < 0 && std::abs(a.mY - b.mY) * scale <= 20;
        if (grabs)
        {
            frames = run + 35;
        }
        else if (catches)
        {
            frames = run + flight + 26;
        }
        else if (lands)
        {
            frames = run + 16 + 10;
        }
        else if (falls)
        {
            while (9 * air * air < 10 * (b.mY - a.mY) * scale)
            {
                air++;
            }
            frames = 6 + air + 10;
        }
        else if (hops)
        {
            // (10 where he stands, 5 level through the air, and then down)
            s32 drop = 0;
            while (30 * drop + 23 * drop * drop < 10 * (b.mY - a.mY) * scale)
            {
                drop++;
            }
            air = 15 + drop;
            frames = air + 9;
        }
        // (rolled through, or crouched where there is no standing, he is 34 high)
        const bool down = last ? (b.mLow || rolled) : kind == EdgeKind::eRoll;
        const s32 tall = (a.mHalf ? 30 : 60) * (down ? 34 : 60) / 60;
        for (s32 f = 0; f < frames; f++)
        {
            Body body;
            body.mX = wellAe ? a.mX : a.mX + (b.mX - a.mX) * f / frames;
            // (a hoist: on the lower floor until he jumps, then no lower than he hangs)
            // (measured in the Mines' path 4 at 2062,1500, a drill along the floor 15 to 35 above it: there 3
            // frames before the jump starts, and his feet are 23 up 14 frames into it and out of its reach 17 in)
            // (AE, saving them, up: off the floor 12 frames in, hung till 18, then up over the ledge, his box from 46 over it
            // to 42 under it. Measured in the Barracks' Block 2 (bk/runs/p5n), up at 2437,1760 into the flying mine of the
            // 1639 row: worked out as hung under the ledge for all of 34 frames, it was "clear" each time he was killed.
            // With it, that hoist is clear only at a run after it: BombStep's hoist run.)
            // (for the run after a hoist only (BombStep's hoist run): Bodies times the drills too, and the Mines' path 4 hoist
            // at 2062,1500 under its drill went another way with it, full run sbk37)
            const bool upOver = ran && nav.Input().mIsAe && nav.Input().mSaves && e.mKind == EdgeKind::eHoistUp && climbs;
            const s32 onFloor = upOver ? 12 : e.mKind == EdgeKind::eHoistUp ? frames - 34 : nav.Input().mIsAe ? 40 : frames - 27;
            const bool hangs = climbs && (e.mKind == EdgeKind::eHoistUp ? f >= onFloor : f < frames - onFloor);
            body.mY = wellAe ? a.mY : climbs ? (hangs ? std::min(a.mY, b.mY) + tall + 4 : std::max(a.mY, b.mY)) : a.mY + (b.mY - a.mY) * f / frames;
            body.mTall = tall;
            body.mHalf = a.mHalf;
            body.mLeft = e.mLeft;
            // His box about his feet, as it was measured doing each of these (the Barracks' path 5)
            const bool low = down;
            body.mUp = low ? 34 : 55;
            // (going into a well he stands at its mouth: as at the end, 14. The Barracks' path 5, the well of 3312,2300 by the
            // moving bomb stopped at the end of its track, 3338..3363: at 26 its box and his met by a pixel, and it never
            // cleared, bk/runs/b5/b5_v121; there, it didn't go off, bk/runs/b5/w4)
            body.mBack = last || wellAe ? 14 : low ? 24 : 26;
            // (and the walk that ends at a well's mouth, as he comes to a stand there: 20. The same well, its last cell from
            // 3287: at 26, 3309 met the stopped bomb's box as it rocks, 3333..3363, and the way never cleared, b5_v123; on
            // foot to 3312 by it, it didn't go off, w4)
            if (!last && kind == EdgeKind::eWalk && nav.Input().mIsAe && nav.Input().mSaves && i + 1 < path.size() && nav.Edges()[path[i + 1]].mKind == EdgeKind::eWell)
            {
                body.mBack = 20;
            }
            body.mFront = body.mBack;
            if (last)
            {
                body.mUp = low ? 34 : 53;
            }
            else if (climbs)
            {
                body.mBack = 25;
                body.mFront = 25;
                if (upOver && f >= 18)
                {
                    body.mY = std::min(a.mY, b.mY);
                    body.mUp = 46;
                    body.mDown = 42;
                }
            }
            else if (grabs)
            {
                const s32 dir = b.mX < a.mX ? -1 : 1;
                const s32 off = kind == EdgeKind::eRunJump ? e.mX : a.mX;
                const s32 k = f - run;
                body.mY = a.mY;
                if (k < 0)
                {
                    body.mX = a.mX + (off - a.mX) * f / run;
                    body.mBack = kind == EdgeKind::eRunJump ? 25 : f < 5 ? 23 : f < 9 ? 20 : 14;
                    body.mFront = kind == EdgeKind::eRunJump ? 27 : f < 5 ? 19 : f < 9 ? 30 : 45;
                }
                else if (k < 3)
                {
                    body.mX = off + dir * 13 * (k + 1) / (2 * scale);
                    body.mBack = 20;
                    body.mFront = 27;
                }
                else if (k < 9)
                {
                    const s32 from = off + dir * 19 / scale;
                    body.mX = from + (b.mX - dir * 11 / scale - from) * (k - 2) / 6;
                    body.mY = a.mY + (b.mY + 9 / scale - a.mY) * (k - 2) / 6;
                    body.mUp = 68;
                    body.mBack = 23;
                    body.mFront = 33;
                }
                else
                {
                    // (hung under the ledge on the side he came from, then up over it)
                    body.mX = b.mX;
                    body.mY = b.mY;
                    body.mBack = k < 12 ? 27 : 22;
                    body.mFront = k < 12 ? 6 : 18;
                    body.mUp = k < 12 ? -5 : k < 16 ? 20 : k < 28 ? 36 : 53;
                    body.mDown = k < 12 ? 65 : k < 16 ? 70 : k < 28 ? 34 : 11;
                }
            }
            else if (!last && kind == EdgeKind::eLift)
            {
                body.mX = a.mX;
                body.mY = f < 7 ? a.mY : a.mY + (b.mY - a.mY) * (f - 7) / (frames - 7);
                body.mBack = 23;
                body.mFront = 23;
            }
            else if (lands)
            {
                const s32 k = f - run;
                body.mY = a.mY;
                if (k < 0)
                {
                    body.mX = a.mX + (e.mX - a.mX) * f / run;
                    body.mBack = 25;
                    body.mFront = 27;
                }
                else if (k < 16)
                {
                    // (the same arc as the jump that catches a ledge: up to 31 over the floor at its middle)
                    body.mAir = true;
                    body.mX = e.mX + (b.mX - e.mX) * (k + 1) / 16;
                    body.mY = a.mY + (k >= 13 ? 0 : (k - 8) * (k - 8) * 31 / 64 - 31) / scale;
                    body.mUp = 61;
                    body.mBack = 33;
                    body.mFront = 33;
                }
                else
                {
                    body.mX = b.mX;
                    body.mY = b.mY;
                    body.mBack = 26;
                    body.mFront = 26;
                }
            }
            else if (catches)
            {
                const s32 dir = b.mX < a.mX ? -1 : 1;
                const s32 k = f - run;
                body.mY = a.mY;
                if (k < 0)
                {
                    body.mX = a.mX + (offX - a.mX) * f / run;
                    body.mBack = 25;
                    body.mFront = 27;
                }
                else if (k < flight)
                {
                    const s32 to = b.mX - dir * 11 / scale;
                    // (the running jump's 16 frames of flight, or the hop's 8 over the same shape)
                    const s32 k16 = k * 16 / flight;
                    body.mX = offX + (to - offX) * (k + 1) / flight;
                    body.mY = a.mY + (k16 >= 13 ? 15 : (k16 - 8) * (k16 - 8) * 31 / 64 - 31) / scale;
                    body.mUp = 69;
                    body.mBack = 36;
                    body.mFront = 23;
                    body.mDown = 0;
                }
                else
                {
                    const s32 h = k - flight;
                    body.mX = b.mX;
                    body.mY = b.mY;
                    body.mBack = h < 3 ? 27 : 22;
                    body.mFront = h < 3 ? 6 : 18;
                    body.mUp = h < 3 ? -5 : h < 7 ? 20 : h < 19 ? 36 : 53;
                    body.mDown = h < 3 ? 65 : h < 7 ? 70 : h < 19 ? 34 : 11;
                }
            }
            else if (falls)
            {
                const bool flies = f >= 6 && f < 6 + air;
                body.mX = f < 10 ? a.mX + (b.mX - a.mX) * f / 10 : b.mX;
                body.mY = f < 6 ? a.mY : std::min(b.mY, a.mY + 9 * (f - 6) * (f - 6) / (10 * scale));
                body.mUp = flies ? 64 : 59;
                body.mBack = flies ? 35 : 26;
                body.mFront = body.mBack;
            }
            else if (hops)
            {
                // (he leans back, then forward, where he stands before he is off; in the air he trails behind)
                const s32 off = 10;
                const s32 dir = b.mX < a.mX ? -1 : 1;
                const s32 span = std::abs(b.mX - a.mX);
                const s32 level = std::min(span, 15 * 5 / scale);
                body.mX = a.mX;
                body.mY = a.mY;
                if (f < off)
                {
                    body.mBack = f < 5 ? 23 : f < 9 ? 20 : 14;
                    body.mFront = f < 5 ? 19 : f < 9 ? 30 : 45;
                }
                else if (f < off + 5)
                {
                    const s32 k = f - off;
                    body.mAir = true;
                    body.mX = a.mX + dir * level * (k + 1) / 5;
                    body.mBack = std::min(44, 25 + 10 * k);
                    body.mFront = std::max(6, 37 - 7 * k);
                }
                else if (f < air)
                {
                    body.mAir = true;
                    const s32 t = f - off - 5 + 1;
                    body.mX = a.mX + dir * (level + (span - level) * t / (air - off - 5));
                    body.mY = std::min(b.mY, a.mY + (30 * t + 23 * t * t) / (10 * scale));
                    body.mUp = 64;
                    body.mBack = 35;
                    body.mFront = 35;
                }
                else
                {
                    body.mX = b.mX;
                    body.mY = b.mY;
                    body.mBack = 26;
                    body.mFront = 26;
                }
            }
            // (not a well's mouth, where he stands: see above)
            else if (kind != EdgeKind::eWalk && kind != EdgeKind::eRoll && !wellAe)
            {
                body.mUp = 68;
                body.mBack = 35;
                body.mFront = 35;
            }
            Ridden(a, body);
            out.push_back(body);
        }
    }
}

bool GoToTask::UnderFaller(const World& world, s32 x, s32 y, bool half)
{
    // (stood there his box is some 4 to the side he faces and 7 to the other: 9 each way, with a margin. And one down on
    // the floor too, the frame it lands: left out, the Mudokon looked to have none by it, and he ran back under the crates
    // of 1982..1991 at Bonewerkz' path 3 to talk to #11007 from close by.)
    const s32 scale = half ? 2 : 1;
    for (const RockAt& r : world.mFallers)
    {
        if (r.mFallIn >= 0 && r.mHalf == half && r.mBoxX2 > r.mBoxX1 && x + 9 / scale >= r.mBoxX1 && x - 9 / scale <= r.mBoxX2 && r.mY < y + 10 && y - r.mY < 700)
        {
            return true;
        }
    }
    return false;
}

const RockAt* GoToTask::FallerBetween(const World& world, s32 x1, s32 x2, s32 y, bool half)
{
    for (const RockAt& r : world.mFallers)
    {
        if (r.mFallIn >= 0 && r.mHalf == half && r.mBoxX2 > r.mBoxX1 && r.mBoxX2 >= std::min(x1, x2) && r.mBoxX1 <= std::max(x1, x2) && r.mY < y + 10 && y - r.mY < 700)
        {
            return &r;
        }
    }
    return nullptr;
}

s32 GoToTask::FramesToSmash(const RockAt& r, s32 topY, s32 floorY)
{
    // (FallingItem.cpp: 1.8 a frame faster each frame by its scale, until it is going 20; from where it waits, topY, to the
    // floor. Seen at Bonewerkz' path 3, half scale, 158 down: the first frame of mFallIn 0, then 19 frames on it lands, and
    // the frame after its landing it is back up there with mFallIn its interval again: every interval + 21 frames.)
    const double accel = r.mHalf ? 0.9 : 1.8;
    const auto framesFor = [accel](s32 drop)
    {
        s32 n = 0;
        double v = 0;
        for (double d = 0; d < drop; n++)
        {
            v = v < 20 ? v + accel : v;
            d += v;
        }
        return n;
    };
    const s32 whole = framesFor(std::max(0, floorY - topY));
    if (r.mY > topY && r.mY >= floorY - 10 && r.mFallIn > 0)
    {
        // (landed this frame: up again the next)
        return r.mFallIn + 2 + whole;
    }
    if (r.mFallIn > 0 || r.mY <= topY)
    {
        return std::max(0, r.mFallIn) + 1 + whole;
    }
    return std::max(0, whole - framesFor(std::max(0, r.mY - topY)));
}

bool GoToTask::IsClearSteadily(s32& run, s32 clear, s32 need)
{
    run = clear > need ? run + 1 : 0;
    return run >= kSteadyCalls;
}

s32 GoToTask::MinesClearFor(const NavGraph& nav, const BombCycle& bombs, s32 node, s32 from, s32 within, s32 up)
{
    // (his box with a margin: some 12 to a side as he stands, more as he turns and walks, and a mine that touches it goes
    // off)
    Body stand;
    stand.mX = nav.Nodes()[node].mX;
    stand.mY = nav.Nodes()[node].mY;
    stand.mHalf = nav.Nodes()[node].mHalf;
    stand.mBack = 18;
    stand.mFront = 18;
    stand.mUp = up;
    const BombCycle::Box box = BombBody(stand);
    if (bombs.Watching(stand.mHalf, box))
    {
        return 0;
    }
    for (s32 t = from; t <= from + within; t++)
    {
        if (bombs.HitsAnyWait(stand.mHalf, t, box))
        {
            return t - from;
        }
    }
    return within + 1;
}

bool GoToTask::WayClearOfMines(const NavGraph& nav, const BombCycle& bombs, s32 from, s32 to, bool run, s32 up)
{
    const NavNode& a = nav.Nodes()[from];
    const NavNode& b = nav.Nodes()[to];
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& c = nav.Nodes()[n];
        if (c.mLine != a.mLine || c.mHalf != a.mHalf || c.mX < std::min(a.mX, b.mX) || c.mX > std::max(a.mX, b.mX) || static_cast<s32>(n) == to)
        {
            continue;
        }
        // (by it some frames either side of when he is there)
        const s32 at = WalkFrames(nav, from, static_cast<s32>(n), run);
        if (MinesClearFor(nav, bombs, static_cast<s32>(n), std::max(0, at - 6), 12, up) <= 12)
        {
            return false;
        }
    }
    return true;
}

s32 GoToTask::MineRefuge(const NavGraph& nav, const BombCycle& bombs, s32 from, s32 frames, s32* clear, bool* rolled)
{
    const NavNode& here = nav.Nodes()[from];
    s32 best = -1;
    s32 bestClear = frames - 1;
    bool bestRolled = false;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& at = nav.Nodes()[n];
        if (static_cast<s32>(n) == from || at.mLine != here.mLine || at.mHalf != here.mHalf || at.mRide || at.mHazard)
        {
            continue;
        }
        // (on along the floor with no wall between)
        std::vector<s32> way;
        const s32 to = static_cast<s32>(n);
        if (!nav.FindPath(from, [to](s32 x)
                          { return x == to; },
                          [](const NavEdge& e) -> s32
                          { return e.mKind == EdgeKind::eWalk ? e.mCost : -1; }, way))
        {
            continue;
        }
        // (a roll goes as fast as a run, some 6.2 a frame, and under what passes over him crouched: "Keep moving to avoid
        // the unpredictable mine ... Quickly roll over and jump in before the mine finishes you off", Scrabania's path 9,
        // where the mine comes down to the floor at each end of the room in turn and goes over the middle)
        const s32 c = MinesClearFor(nav, bombs, to, WalkFrames(nav, from, to, true), 300);
        if (c > bestClear && WayClearOfMines(nav, bombs, from, to, true))
        {
            best = to;
            bestClear = c;
            bestRolled = false;
        }
        else if (rolled && c > bestClear && WayClearOfMines(nav, bombs, from, to, true, kRollUp))
        {
            best = to;
            bestClear = c;
            bestRolled = true;
        }
    }
    if (clear)
    {
        *clear = bestClear;
    }
    if (rolled)
    {
        *rolled = bestRolled;
    }
    return best;
}

bool GoToTask::LaneHop(Bot& bot, const std::vector<s32>& path, TaskStep& step)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    if (abe.mMove != Move::eCrouch || path.empty())
    {
        return false;
    }
    // The cells on at a roll, along his floor his way, to the first past the last a drill reaches
    const bool left = nav.Edges()[path[0]].mLeft;
    const s32 y = abe.mY;
    std::vector<s32> xs = {abe.mX};
    std::size_t lastSwept = path.size();
    for (std::size_t k = 0; k < path.size() && k < 16; k++)
    {
        const NavEdge& e = nav.Edges()[path[k]];
        const NavNode& n = nav.Nodes()[e.mTo];
        if ((e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eRoll) || e.mLeft != left || n.mY != y || n.mHazard || n.mHalf != abe.mHalfScale)
        {
            break;
        }
        xs.push_back(n.mX);
        if (SweepOver(nav, world, e.mTo))
        {
            lastSwept = k;
        }
        else if (lastSwept != path.size())
        {
            break;
        }
    }
    if (lastSwept == path.size() || xs.size() < 2 + lastSwept + 1 || abe.mFacingLeft != left)
    {
        return false;
    }
    xs.resize(lastSwept + 3);
    const s32 cells = static_cast<s32>(xs.size());
    const s32 lo = std::min(xs.front(), xs.back()) - 40;
    const s32 hi = std::max(xs.front(), xs.back()) + 40;

    // Where each drill by the row kills, frame by frame from now (SweepAt::At: frame 0 is as it is now)
    constexpr s32 kAhead = 240;
    constexpr s32 kFrames = kAhead + 40;
    struct Box final
    {
        s32 mX1, mY1, mX2, mY2;
    };
    std::vector<std::vector<Box>> boxes(kFrames);
    s32 unclocked = 0;
    for (const SweepAt& sweep : world.mSweeps)
    {
        if (sweep.mHalf != abe.mHalfScale || std::max(sweep.mX2, sweep.mX1) < lo - 200 || std::min(sweep.mX1, sweep.mX2) > hi + 200)
        {
            continue;
        }
        // (by its stroke as seen, frame by frame, where that repeats: SweepAt::At's sum drifted from the drills of Secret 24
        // by some frames a stroke, its kill box going down and up by its animation, not evenly, and a roll timed by it
        // was drilled at 812 and 887. Seen for long enough, a drill that does the same stroke over and over is
        // where it was a period back.)
        const auto it = sweep.mId != 0 ? bot.SweepsSeen().find(sweep.mId) : bot.SweepsSeen().end();
        const std::vector<SweepSeen>* seen = it != bot.SweepsSeen().end() ? &it->second : nullptr;
        s32 n = 0;
        if (seen && !seen->empty() && seen->back().mFrame == static_cast<s32>(abe.mFrame))
        {
            n = 1;
            while (n < static_cast<s32>(seen->size()) && (*seen)[seen->size() - 1 - n].mFrame == seen->back().mFrame - n)
            {
                n++;
            }
        }
        s32 period = 0;
        for (s32 p = 1; p <= 240 && period == 0; p++)
        {
            const s32 window = std::max(p, 60);
            if (p + window > n)
            {
                break;
            }
            bool same = true;
            for (s32 i = 0; i < window && same; i++)
            {
                const std::size_t at = seen->size() - 1 - static_cast<std::size_t>(i);
                same = (*seen)[at].Same((*seen)[at - static_cast<std::size_t>(p)]);
            }
            period = same ? p : 0;
        }
        unclocked += period == 0 ? 1 : 0;
        for (s32 t = 0; t < kFrames; t++)
        {
            Box b{};
            bool on = false;
            if (period > 0)
            {
                const SweepSeen& was = (*seen)[seen->size() - 1 - static_cast<std::size_t>(period * ((t + period - 1) / period) - t)];
                b = Box{was.mX1, was.mY1, was.mX2, was.mY2};
                on = was.mMoving;
            }
            else
            {
                on = sweep.At(t, b.mX1, b.mY1, b.mX2, b.mY2);
            }
            if (on && b.mX2 >= lo && b.mX1 <= hi && y >= b.mY1 && y - 60 <= b.mY2)
            {
                boxes[t].push_back(b);
            }
        }
    }
    const auto hit = [&](s32 t, s32 x, s32 tall)
    {
        if (t < 0)
        {
            t = 0;
        }
        if (t >= kFrames)
        {
            return true;
        }
        for (const Box& b : boxes[t])
        {
            if (x + 3 >= b.mX1 && x - 3 <= b.mX2 && y - tall <= b.mY2)
            {
                return true;
            }
        }
        return false;
    };
    // (measured there: asked for on frame 0, crouched where he is for frames 0 and 1, down into the roll on 2, then 6.24 a
    // frame, crouched again where it ends; the next roll can be asked for 3 frames after that, as the move ends)
    constexpr s32 kSlack = 2;
    constexpr s32 kSettle = 3;
    const auto rollFrames = [](s32 dist)
    {
        return 2 + (dist * 100 + 623) / 624;
    };
    const auto rollClear = [&](s32 i, s32 j, s32 t0)
    {
        const s32 dist = std::abs(xs[j] - xs[i]);
        const s32 dir = xs[j] > xs[i] ? 1 : -1;
        const s32 end = rollFrames(dist);
        for (s32 k = 0; k <= end + kSettle; k++)
        {
            const s32 gone = k <= 2 ? 0 : std::min(dist, ((k - 2) * 624 + 50) / 100);
            const s32 tall = gone >= dist ? 34 : k <= 2 ? 33 : k == 3 ? 32 : k == 4 ? 28 : 26;
            for (s32 d = -kSlack; d <= kSlack; d++)
            {
                if (hit(t0 + k + d, xs[i] + dir * gone, tall))
                {
                    return false;
                }
            }
        }
        return true;
    };
    // Soonest frame through from each cell, crouched there on each frame (backwards from the last)
    constexpr s32 kNever = 1 << 28;
    std::vector<std::vector<s32>> done(cells, std::vector<s32>(kAhead + 1, kNever));
    for (s32 t = 0; t <= kAhead; t++)
    {
        done[cells - 1][t] = t;
    }
    for (s32 t = kAhead - 1; t >= 0; t--)
    {
        for (s32 i = cells - 2; i >= 0; i--)
        {
            s32 best = kNever;
            bool stay = true;
            for (s32 d = -kSlack; d <= kSlack && stay; d++)
            {
                stay = !hit(t + 1 + d, xs[i], 34);
            }
            if (stay)
            {
                best = done[i][t + 1];
            }
            for (s32 j = i + 1; j < cells && j <= i + 6; j++)
            {
                const s32 at = t + rollFrames(std::abs(xs[j] - xs[i])) + kSettle;
                if (at <= kAhead && done[j][at] < best && rollClear(i, j, t))
                {
                    best = done[j][at];
                }
            }
            done[i][t] = best;
        }
    }
    // Now: the roll that gets through soonest, the shortest of those; else a frame's wait if that does as well
    s32 to = -1;
    for (s32 j = 1; j < cells && j <= 6 && to < 0; j++)
    {
        const s32 at = rollFrames(std::abs(xs[j] - xs[0])) + kSettle;
        if (at <= kAhead && done[j][at] == done[0][0] && done[0][0] < kNever && rollClear(0, j, 0))
        {
            to = j;
        }
    }
    if (to > 0)
    {
        bot.Log("under the row of drills a cell or more at a time: a roll to " + std::to_string(xs[to]) + " (through to " + std::to_string(xs.back()) + " in about " +
                std::to_string(done[0][0]) + " frames" + (unclocked > 0 ? ", " + std::to_string(unclocked) + " drills by their sum" : std::string()) + ")");
        mLaneWait = 0;
        mSweepDuck = true;
        step = TaskStep::Do(Prim::MoveTo(xs[to], Gait::eRoll));
        return true;
    }
    // (waiting where he is, crouched, while that stays clear: for a way through to come in sight)
    bool stay = true;
    for (s32 t = 0; t <= kSlack + 2 && stay; t++)
    {
        stay = !hit(t, xs[0], 34);
    }
    if (!stay || (done[0][0] >= kNever && ++mLaneWait > 600))
    {
        return false;
    }
    if (mLaneWait == 1 && done[0][0] >= kNever)
    {
        bot.Log("(under the row of drills a cell or more at a time: no way through in sight yet, waiting crouched at " + std::to_string(abe.mX) + ")");
    }
    mSteps--;
    mSweepDuck = true;
    step = TaskStep::Do(Prim::Wait(1));
    return true;
}

BombCycle::Box GoToTask::BombBody(const Body& body)
{
    const s32 scale = body.mHalf ? 2 : 1;
    const s32 left = (body.mLeft ? body.mFront : body.mBack) / scale;
    const s32 right = (body.mLeft ? body.mBack : body.mFront) / scale;
    return BombCycle::Box{body.mX - left, body.mY - body.mUp / scale - 1, body.mX + right, body.mY - 1 + body.mDown / scale};
}

bool GoToTask::BombStop(const NavGraph& nav, const BombCycle& bombs, s32 node, bool& duck)
{
    const NavNode& n = nav.Nodes()[node];
    Body body;
    body.mX = n.mX;
    body.mY = n.mY;
    body.mHalf = n.mHalf;
    body.mUp = n.mLow ? 34 : 53;
    Ridden(n, body);
    duck = false;
    if (!bombs.Ever(n.mHalf, BombBody(body)))
    {
        return true;
    }
    if (n.mLow || n.mLiftStop >= 0 || n.mRide)
    {
        return false;
    }
    body.mUp = 34;
    duck = !bombs.Ever(n.mHalf, BombBody(body));
    return duck;
}

bool GoToTask::BombsClear(const NavGraph& nav, const BombCycle& bombs, const std::vector<s32>& path, std::size_t count, bool rolled, s32 delay, s32 later, bool ran, s32 hang, s32 dwell, bool crouched)
{
    std::vector<Body> bodies;
    s32 hangX = 0;
    const s32 gap = hang >= 0 ? HangGap(nav, path, count, &hangX) : -1;
    if (hang >= 0 && gap < 0)
    {
        return false;
    }
    // (what he is asked to do he starts on two frames later: measured)
    delay += 2;
    if (!path.empty())
    {
        // (up from a crouch first)
        const NavNode& n = nav.Nodes()[nav.Edges()[path[0]].mFrom];
        Body body;
        body.mX = n.mX;
        body.mY = n.mY;
        body.mHalf = n.mHalf;
        // (from a crouch he is crouched for them, as he rolls on from it: not the standing 56 of one who is to get up and go)
        body.mUp = CrouchedWaits(crouched, rolled) ? 34 : 56;
        bodies.assign(static_cast<std::size_t>(delay), body);
    }
    // (AE, saving them: a sneak from standing gets going at once, 2.5 a frame from the first frame: the walk's 17 for
    // the first cell had him 18 back of where he was. The Barracks' Block 2, Secret 19's floor: sneaked off 2087,1760
    // into the mine turning back over 2144 on the 24th frame, worked out at 2126 then. Both paces are looked at.)
    std::vector<Body> sneaked;
    if (gap < 0)
    {
        Bodies(nav, path, 0, count, rolled, true, bodies, ran, dwell);
        if (nav.Input().mIsAe && nav.Input().mSaves && !ran && !rolled && !path.empty() && nav.Edges()[path[0]].mKind == EdgeKind::eWalk)
        {
            sneaked.assign(bodies.begin(), bodies.begin() + std::min<std::ptrdiff_t>(static_cast<std::ptrdiff_t>(bodies.size()), delay));
            Bodies(nav, path, 0, count, rolled, true, sneaked, ran, dwell, true);
        }
    }
    else
    {
        // At a run to the end of the floor and off it (measured: 8 frames from the end to hung), hung below the far
        // end (his box from 4 to 72 under its floor), and up (about 20 frames)
        const NavEdge& e = nav.Edges()[path[static_cast<std::size_t>(gap)]];
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        Bodies(nav, path, 0, static_cast<std::size_t>(gap), false, false, bodies, true);
        Body air;
        air.mHalf = to.mHalf;
        air.mLeft = e.mLeft;
        // (falling as he goes: some 26 under the floor before he catches the edge, measured off 2500 at the gap of
        // 2501..2552 in Scrabania's path 7, and at 3605,1776 off 3587, where the mine that waits in the gap got him)
        const s32 scale = to.mHalf ? 2 : 1;
        for (s32 k = 0; k < 10; k++)
        {
            air.mX = from.mX + (hangX - from.mX) * k / 10;
            air.mY = from.mY + (to.mY - from.mY) * k / 10 + (k < 3 ? 0 : 26 * (k - 2) * (k - 2) / (49 * scale));
            bodies.push_back(air);
        }
        Body hung = air;
        hung.mX = hangX;
        hung.mY = to.mY;
        hung.mUp = -5;
        hung.mDown = 72;
        bodies.insert(bodies.end(), static_cast<std::size_t>(hang + 8), hung);
        Body up = hung;
        up.mUp = 53;
        up.mDown = 0;
        bodies.insert(bodies.end(), 12, up);
        if (static_cast<std::size_t>(gap) + 1 < count)
        {
            Bodies(nav, path, static_cast<std::size_t>(gap) + 1, count - static_cast<std::size_t>(gap) - 1, false, true, bodies, ran);
        }
    }
    for (std::size_t k = 0; k < sneaked.size(); k++)
    {
        const BombCycle::Box box = BombBody(sneaked[k]);
        for (s32 slip = 0; slip <= 1; slip++)
        {
            if (bombs.Hits(sneaked[k].mHalf, std::max(0, later + static_cast<s32>(k) + slip), box))
            {
                return false;
            }
        }
    }
    for (std::size_t k = 0; k < bodies.size(); k++)
    {
        const BombCycle::Box box = BombBody(bodies[k]);
        // (or a frame later than worked out)
        for (s32 slip = 0; slip <= 1; slip++)
        {
            if (bombs.Hits(bodies[k].mHalf, std::max(0, later + static_cast<s32>(k) + slip), box))
            {
                return false;
            }
        }
    }
    // A mine set going on the way: from the frame he is in the zone of its switch (and that zone's delay) on
    for (const s32 sw : bombs.Sleepers())
    {
        s32 woke = -1;
        for (std::size_t k = 0; k < bodies.size() && woke < 0; k++)
        {
            for (const NavFeature& z : nav.Input().mFeatures)
            {
                if (z.mKind == FeatureKind::eSwitchZone && z.mSwitch == sw && z.mA == 0 && (z.mAnyScale || z.mHalf == bodies[k].mHalf) && bodies[k].mX >= z.mX1 && bodies[k].mX <= z.mX2 &&
                    bodies[k].mY - 5 >= z.mY1 && bodies[k].mY - 5 <= z.mY2)
                {
                    woke = static_cast<s32>(k) + z.mB + 1;
                    break;
                }
            }
        }
        for (std::size_t k = static_cast<std::size_t>(std::max(0, woke)); woke >= 0 && k < bodies.size(); k++)
        {
            const BombCycle::Box box = BombBody(bodies[k]);
            // (a few frames either way of when that is worked out to be)
            for (s32 slip = -2; slip <= 2; slip++)
            {
                if (bombs.WokenHits(sw, bodies[k].mHalf, static_cast<s32>(k) - woke + slip, box))
                {
                    return false;
                }
            }
        }
    }
    return true;
}

// Flying mines on the way: from one place none of them ever reaches (standing, or crouched) to the next in one go,
// when all of that fits in between them. True with the step to take while he waits.
bool GoToTask::MinesOverhead(Bot& bot, s32 node)
{
    bool duck = false;
    return node >= 0 && bot.GetBombCycle().Any() && BombStop(bot.Nav(), bot.GetBombCycle(), node, duck) && duck;
}

bool GoToTask::BombStep(Bot& bot, s32 cur, const std::vector<s32>& path, std::size_t& stop, std::size_t& roll, TaskStep& step)
{
    const NavGraph& nav = bot.Nav();
    const BombCycle& bombs = bot.GetBombCycle();
    const AbeState& abe = bot.Abe();
    mBombDuck = false;
    // (AO: down a hoist from a ledge the mines do not reach, onto a floor under which they pass, and on off its end by a fall: timed as one move, DescentGap,
    // from the start with the widest gap over a lap, which he waits for where he is safe. The Scrabanian Temple's path 6, 390,213 down to 390,317 and off.)
    if (!nav.Input().mIsAe && path.size() >= 2 && abe.Settled() && mDescendWaits < 1500 && nav.Edges()[path[0]].mKind == EdgeKind::eHoistDown && nav.Edges()[path[1]].mKind == EdgeKind::eFall &&
        nav.Edges()[path[1]].mFrom == nav.Edges()[path[0]].mTo && nav.Edges()[path[0]].mFrom == cur && !nav.Nodes()[cur].mHalf && DescentTimable(bombs))
    {
        s32 now = DescentGap(nav, bombs, cur, path[0], abe.mFacingLeft, 1);
        s32 best = now;
        for (s32 later = 2; later <= 80; later++)
        {
            best = std::max(best, DescentGap(nav, bombs, cur, path[0], abe.mFacingLeft, later));
        }
        if (now >= 0 && now >= best)
        {
            bot.Log("the mines are clear for the way down to " + std::to_string(nav.Nodes()[nav.Edges()[path[0]].mTo].mX) + "," + std::to_string(nav.Nodes()[nav.Edges()[path[0]].mTo].mY) + " and off its end by " + std::to_string(now) +
                    " px, the widest of a lap: down, held");
            mDescend = 1;
            mDescendFloor = nav.Nodes()[nav.Edges()[path[0]].mTo].mY;
            mDescendLeft = nav.Edges()[path[1]].mLeft;
            mDescendWaits = 0;
            mSteps--;
            step = TaskStep::Do(Prim::Wait(1, Btn::eDown));
            return true;
        }
        if (mDescendWaits++ == 0)
        {
            bot.Log("up on " + std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + " for the flying mines: down when the way down and off the floor under fit between their passes");
        }
        mSteps--;
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    // The first edge of the way one of them crosses at some time
    std::vector<Body> bodies;
    const std::size_t far = std::min<std::size_t>(path.size(), 24);
    std::size_t in = 0;
    for (; in < far; in++)
    {
        bodies.clear();
        Bodies(nav, path, in, 1, false, in + 1 == path.size(), bodies);
        bool hot = false;
        for (const Body& b : bodies)
        {
            hot = hot || bombs.Ever(b.mHalf, BombBody(b));
        }
        if (hot)
        {
            break;
        }
    }
    if (in == far)
    {
        return false;
    }
    const NavNode& here = nav.Nodes()[cur];
    // (AO: and the while he stands at the end for what he is there for, a lever's pull: Zulag 3's Door #2, path 5, the
    // lever of 329 under the mine whose track's foot is along his floor, met as he pulled it; its pull is 20 frames there)
    // (and round first where he comes down to it by a hoist: he lets go facing the way he came from, the lever on the
    // other side. Measured by hand there (rf/exp/z5_h6.txt): down from 58 to 104, turned 107..119, pulled 121..140: the
    // turn is 12 and the pull 20. More than that for getting off the cell after never left a time to go down at, the
    // mine of 393,652 waiting at its top stop no longer than some 60 frames.)
    const bool downTurns = mStand > 0 && !path.empty() && nav.Edges()[path.back()].mKind == EdgeKind::eHoistDown;
    // (AE, saving them, the Barracks: the same, the stand for a lever's pull. Block 2's Lever#10005 at 1012,1380 under the
    // mine of the 1320..1336 row: hopped to as the hop was clear, he got there 2 to 40 frames before the mine and was had
    // at the lever, crouched or pulling, 18 times.)
    const s32 dwell = GoToTask::LeverDwell(nav.Input().mIsAe, bot.SavesMudokons(), mStand, downTurns);
    // The last place before it that none reaches: up to there as ever
    bool duck = false;
    bool found = false;
    std::size_t at = in;
    for (;; at--)
    {
        if (BombStop(nav, bombs, at == 0 ? cur : nav.Edges()[path[at - 1]].mTo, duck))
        {
            found = true;
            break;
        }
        if (at == 0)
        {
            break;
        }
    }
    if (!found)
    {
        // (in their way already: on. On the beast, at a run along the floor of his screen, and on into a jump at its
        // end: it can't duck, and there is nowhere for it to be out of their way. Scrabania's path 3, the screens of
        // gaps after the first: "jump over the gap on the third screen and when you land jump again")
        std::size_t walks = 0;
        const s32 screen = nav.CameraOf(nav.Nodes()[cur].mX, nav.Nodes()[cur].mY - 5);
        while (walks < path.size() && walks < 40 && nav.Edges()[path[walks]].mKind == EdgeKind::eWalk && nav.Edges()[path[walks]].mLeft == nav.Edges()[path[0]].mLeft &&
               nav.CameraOf(nav.Nodes()[nav.Edges()[path[walks]].mFrom].mX, nav.Nodes()[nav.Edges()[path[walks]].mFrom].mY - 5) == screen)
        {
            walks++;
        }
        // (when that and what comes after it on his screen is clear of them: now, or when it will be, so long as they
        // don't come to where he waits first. Scrabania's path 3, onto the island of 2502..2578 and off it again)
        const bool jumps = walks < path.size() && (nav.Edges()[path[walks]].mKind == EdgeKind::eHop || nav.Edges()[path[walks]].mKind == EdgeKind::eRunJump);
        std::size_t span = std::min(path.size(), walks + (jumps ? 1 : 0));
        // (AO, on foot: a climb or drop from there is timed too, with what comes after it up to the next place out of their
        // way, not gone on with blind. Zulag 3's Door #2, path 5: from the lever of 329 back up at 340 and over to 415 as the
        // mine of 393,652 came down there, 23 deaths; it never leaves the time for that, and the way up at 465 does.)
        if (!nav.Input().mIsAe && !nav.Nodes()[cur].mRide && walks == 0 && !jumps && !path.empty())
        {
            span = 1;
            bool stopDuck = false;
            while (span < path.size() && span < 8 && !BombStop(nav, bombs, nav.Edges()[path[span - 1]].mTo, stopDuck))
            {
                span++;
            }
        }
        // (on foot too where their laps are known from the map at once (NavInput::mMapLaps): where one of them is
        // ahead is known, and he waits where he is while it doesn't come there. Scrabania's path 7: the floor from
        // 2563 to 3412 is all under the mine that goes round the gap at its end.)
        const bool waits = nav.Nodes()[cur].mRide || nav.Input().mMapLaps;
        // (AO: clear if it starts a few frames late too, as a run from a stand does: Zulag 3's Door #2, path 5, the run
        // jump from the lever of 329..404 under the mine whose track's foot is along his floor, met at 365)
        bool clear = true;
        for (s32 late = 0; clear && waits && span > 0 && abe.Settled() && late <= (nav.Input().mIsAe ? 0 : 6); late++)
        {
            clear = BombsClear(nav, bombs, path, span, false, 0, late, walks > 0 && nav.Nodes()[cur].mRide);
        }
        if (waits && span > 0 && abe.Settled() && !clear)
        {
            Body still;
            still.mX = nav.Nodes()[cur].mX;
            still.mY = nav.Nodes()[cur].mY;
            still.mHalf = nav.Nodes()[cur].mHalf;
            Ridden(nav.Nodes()[cur], still);
            for (s32 later = 1; later <= 200; later++)
            {
                if (bombs.Hits(still.mHalf, later, BombBody(still)))
                {
                    // (where he waits is met first: on foot, out of its way to where it is longest in coming, at a run or
                    // a roll, and looked at again from there. Scrabania's path 9, on his way to the well at 1414 in the
                    // ring Mudokon's room, waited where the mine came down on him.)
                    s32 clear = 0;
                    bool rolled = false;
                    const s32 refuge = !nav.Nodes()[cur].mRide ? MineRefuge(nav, bombs, cur, later + 1, &clear, &rolled) : -1;
                    if (refuge >= 0)
                    {
                        bot.Log("a mine comes where he waits: off to " + std::to_string(nav.Nodes()[refuge].mX) + "," + std::to_string(nav.Nodes()[refuge].mY) + (rolled ? " at a roll" : "") + ", clear for " + std::to_string(clear) + " frames there");
                        mSteps--;
                        step = TaskStep::Do(Prim::MoveTo(nav.Nodes()[refuge].mX, rolled ? Gait::eRoll : Gait::eRun));
                        return true;
                    }
                    break;
                }
                if (BombsClear(nav, bombs, path, span, false, 0, later, walks > 0 && nav.Nodes()[cur].mRide))
                {
                    if (mBombWait++ == 0)
                    {
                        bot.Log("flying mines over the way on: waiting " + std::to_string(later) + " frames for it to be clear");
                    }
                    mSteps--;
                    step = TaskStep::Do(Prim::Wait(1));
                    return true;
                }
            }
        }
        if (nav.Nodes()[cur].mRide)
        {
            mBombWait = 0;
        }
        // (and on foot no further than that: what comes after it is looked at from there)
        // (AO, on foot: a climb, drop or jump the mines leave no time for from here, with nowhere to wait or run to, is not
        // gone on with blind but given up, and another way looked for: Zulag 3's Door #2, path 5, after the lever of 329,
        // "on by hoist_up over 3 edges, not clear, no wait or way off found" and up at 340 into the mine of 393,652, 23
        // deaths. The way up at 465 has the time.)
        // (not a drop: the one down at 340 is the only way to the lever of 329, and banned at 340,693 the lever was given up)
        // (a running jump or hop from there too: after the climb at 340 was given up, the running jump from the lever's floor
        // went on blind the same way, "on by runjump over 1 edges, not clear, no wait or way off found", and onto the far
        // floor at 565 into the mine of 604, 11 deaths)
        if (!nav.Input().mIsAe && waits && !nav.Nodes()[cur].mRide && span > 0 && abe.Settled() && !clear && walks == 0 &&
            (nav.Edges()[path[0]].mKind == EdgeKind::eHoistUp || nav.Edges()[path[0]].mKind == EdgeKind::eRunJump || nav.Edges()[path[0]].mKind == EdgeKind::eHop))
        {
            // (first off to where they are longest in coming, if anywhere is better than here: given up with bans alone, every
            // way from the lever's floor at 340..465 was banned in turn and he stood there with no plan as the mine came, 31
            // deaths)
            s32 longest = 0;
            bool rolledOff = false;
            const s32 off = MineRefuge(nav, bombs, cur, 1, &longest, &rolledOff);
            const s32 hereClear = MinesClearFor(nav, bombs, cur, 0, 300);
            // (nor banned while where he is stays clear a while: waited out there, looked at again each frame. Banned at once,
            // the ways off the lever's floor of 465 went one by one in a few frames, and with no plan left he stood there
            // until the mine came, 35 deaths "with no task".)
            if (hereClear > 30 && (off < 0 || longest <= hereClear))
            {
                if (mBombWait++ == 0)
                {
                    bot.Log("mines: no time from " + std::to_string(here.mX) + "," + std::to_string(here.mY) + " for the " + EdgeKindName(nav.Edges()[path[0]].mKind) + " yet: waiting, clear here for " +
                            std::to_string(hereClear) + " frames");
                }
                mSteps--;
                step = TaskStep::Do(Prim::Wait(1));
                return true;
            }
            if (off >= 0 && longest > hereClear)
            {
                bot.Log("mines: no time from " + std::to_string(here.mX) + "," + std::to_string(here.mY) + " for the " + EdgeKindName(nav.Edges()[path[0]].mKind) + ": off to " +
                        std::to_string(nav.Nodes()[off].mX) + "," + std::to_string(nav.Nodes()[off].mY) + ", clear for " + std::to_string(longest) + " frames there");
                mSteps--;
                step = TaskStep::Do(Prim::MoveTo(nav.Nodes()[off].mX, rolledOff ? Gait::eRoll : Gait::eRun));
                return true;
            }
            // (nor while where the mines on that step go is not known yet: their laps watched first, from where he is. The
            // Stock Yards' path 6, at 1439,235 by the mines of the screen he had just come onto, "unknown lap": the hop to 1339
            // and every way on from there banned in turn, he went back over the Scrab's floor and died there; watched, the
            // mines let him by.)
            bool unknown = false;
            {
                std::vector<Body> stepBodies;
                Bodies(nav, path, 0, 1, false, path.size() == 1, stepBodies);
                for (const Body& b : stepBodies)
                {
                    unknown = unknown || bombs.Watching(b.mHalf, BombBody(b));
                }
            }
            // (not where one of them as it is worked out comes onto him first: the way given up at once, as ever. The Stock
            // Yards' return, path 4, at 3362,217 on his way back from the rock sack: watched there, the mine of the screen's
            // lap 151 came down on him 30 frames later, and with the hop to 3437 never banned he went that way again and
            // again, 40 deaths)
            if (unknown)
            {
                Body stand;
                stand.mX = here.mX;
                stand.mY = here.mY;
                stand.mHalf = here.mHalf;
                stand.mBack = 18;
                stand.mFront = 18;
                stand.mUp = kStandUp;
                const BombCycle::Box box = BombBody(stand);
                for (s32 t = 0; unknown && t <= 30; t++)
                {
                    unknown = !bombs.HitsAnyWait(stand.mHalf, t, box);
                }
            }
            if (unknown && mBombUnknownWaits++ < 600)
            {
                if (mBombUnknownWaits == 1)
                {
                    bot.Log("mines: no time from " + std::to_string(here.mX) + "," + std::to_string(here.mY) + " for the " + EdgeKindName(nav.Edges()[path[0]].mKind) + " by what is known of them: watching their laps first");
                }
                mSteps--;
                step = TaskStep::Do(Prim::Wait(1));
                return true;
            }
            bot.Log("mines: no time from " + std::to_string(here.mX) + "," + std::to_string(here.mY) + " for the " + EdgeKindName(nav.Edges()[path[0]].mKind) + " and nowhere to wait: another way");
            bot.BanEdge(path[0]);
            step = TaskStep::Failed("the flying mines leave no time for that from here");
            return true;
        }
        // (AO, on foot along his floor: timed by every wait a hovering mine can make at its stoppers too, not by its least
        // alone; and where that leaves no time, out of their way to where they are longest in coming, or waited out where
        // he is while it stays clear a while, not walked on blind. Scrabania's path 9, from the ring Mudokon to the well at
        // 1414 under the mine that waits at both ends of the room: "not clear, no wait or way off found", and "clear" by
        // its least waits, walked into it at 1564 and 1489 again and again.)
        if (!nav.Input().mIsAe && waits && !nav.Nodes()[cur].mRide && span > 0 && walks > 0 && abe.Settled() && mBombWait < 600)
        {
            if (clear && bombs.Hovers() && !WayClearOfMines(nav, bombs, cur, nav.Edges()[path[walks - 1]].mTo, false))
            {
                clear = false;
            }
            if (!clear)
            {
                s32 longest = 0;
                bool rolledOff = false;
                const s32 off = MineRefuge(nav, bombs, cur, 1, &longest, &rolledOff);
                const s32 hereClear = MinesClearFor(nav, bombs, cur, 0, 300);
                if (off >= 0 && longest > hereClear)
                {
                    bot.Log("mines: no time from " + std::to_string(here.mX) + "," + std::to_string(here.mY) + " along the floor: off to " + std::to_string(nav.Nodes()[off].mX) + "," +
                            std::to_string(nav.Nodes()[off].mY) + (rolledOff ? " at a roll" : "") + ", clear for " + std::to_string(longest) + " frames there");
                    mBombWait++;
                    mSteps--;
                    step = TaskStep::Do(Prim::MoveTo(nav.Nodes()[off].mX, rolledOff ? Gait::eRoll : Gait::eRun));
                    return true;
                }
                if (hereClear > 30)
                {
                    if (mBombWait++ == 0)
                    {
                        bot.Log("mines: no time from " + std::to_string(here.mX) + "," + std::to_string(here.mY) + " along the floor yet: waiting, clear here for " + std::to_string(hereClear) + " frames");
                    }
                    mSteps--;
                    step = TaskStep::Do(Prim::Wait(1));
                    return true;
                }
            }
        }
        if (waits && !nav.Nodes()[cur].mRide && span > 0)
        {
            // (AO: a diagnostic, Zulag 3's Door #2, path 5: what the way on from where they come went by)
            if (!nav.Input().mIsAe && abe.Settled())
            {
                const NavEdge& first = nav.Edges()[path[0]];
                bot.Log(std::string("mines: in their way at ") + std::to_string(here.mX) + "," + std::to_string(here.mY) + ", on by " + EdgeKindName(first.mKind) + " over " + std::to_string(span) +
                        " edges, " + (clear ? "clear" : "not clear, no wait or way off found"));
            }
            mBombWait = 0;
            stop = std::min(stop, span);
        }
        if (nav.Nodes()[cur].mRide && walks > 0 && RunOn(bot, path, walks, screen, roll, step))
        {
            return true;
        }
        if (nav.Nodes()[cur].mRide && walks > 0)
        {
            mRunOn = true;
        }
        return false;
    }
    if (at > 0)
    {
        stop = std::min(stop, at);
        return false;
    }
    // From here to the next such place
    std::size_t count = 1;
    bool endDuck = false;
    // (AE, saving them, the Barracks: leading one, it comes over the same cells a little after him, and waits a cell behind
    // him: both clear of the mines too. Block 2's #5017 led left along 980 over the shut trap doors of 120, killed under
    // the mine of 4321..4341 a cell behind Abe as he waited at 4287: "Make sure you stop on the left edge of each platform
    // (the sections between the closed trapdoors) so that he'll be clear of the Flying Mines too.")
    const bool trailed = mLeading && nav.Input().mIsAe && bot.SavesMudokons();
    const auto trailStop = [&](std::size_t k)
    {
        bool d = false;
        return !trailed || BombStop(nav, bombs, nav.Edges()[path[k - 1]].mFrom, d);
    };
    // (no further than his screen: the mines of the next are not about until it is, and what there is to do there is
    // made out there. Scrabania's path 3: across the first screen at a run, onto the second, and on)
    const s32 screen = nav.CameraOf(here.mX, here.mY - 5);
    while (count < path.size() && count < 40 && !(BombStop(nav, bombs, nav.Edges()[path[count - 1]].mTo, endDuck) && trailStop(count)) &&
           nav.CameraOf(nav.Nodes()[nav.Edges()[path[count - 1]].mTo].mX, nav.Nodes()[nav.Edges()[path[count - 1]].mTo].mY - 5) == screen)
    {
        count++;
    }
    const bool crouched = abe.mMove == Move::eCrouch && !here.mLow;
    bool go = false;
    // What he does before he is off (measured): up from a crouch in 9, round in 12; and a running jump with a
    // run-up of a cell starts turned away (10 to turn if he isn't) and comes round in 5 as it starts
    s32 before = crouched ? 9 : 0;
    {
        const NavEdge& e = nav.Edges()[path[0]];
        const bool faces = abe.mFacingLeft == e.mLeft;
        if (e.mKind == EdgeKind::eRunJump)
        {
            const bool shortRun = std::abs(e.mX - here.mX) * (here.mHalf ? 2 : 1) <= 38;
            before += shortRun ? (faces ? 15 : 5) : (faces ? 0 : 12);
        }
        else if (!faces && (e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHop))
        {
            before += 12;
        }
        // (AO: and round to a hoist's way first, up or down: measured on Zulag 3's path 5, 10 to 12 frames at 340 and 465.
        // Not counted, he jumped up at 340 the moment the lever of 329 was pulled, turned to it while the mine of 393,652
        // came down, and was in it at 173.)
        else if (!nav.Input().mIsAe && !faces && (e.mKind == EdgeKind::eHoistUp || e.mKind == EdgeKind::eHoistDown) && e.mFeature >= 0 &&
                 nav.Input().mFeatures[static_cast<std::size_t>(e.mFeature)].mDir != 2)
        {
            before += 12;
        }
    }
    // (and the one he leads, over the same cells some 10 frames after him: see trailed above)
    const auto trail = [&](s32 later)
    {
        return !trailed || BombsClear(nav, bombs, path, count, false, before, later + 10, false, -1, count == path.size() ? dwell : 0);
    };
    // A mine of that stretch not seen for a lap yet, or not there yet: watched from here
    bodies.clear();
    Bodies(nav, path, 0, count, false, true, bodies);
    // Another way with a mine: a Slig on the floor it comes down to, taken over and walked into it. From where
    // the blast does not reach him (60 to either side of the mine and 60 over it), with nothing to see him
    // chant: the Slig asleep or on another floor, no orb on his screen, and no other Slig about to be taken
    // over in its stead.
    // (AE, saving them: or on his way, walking, stopped first. The Barracks' path 5 on the way back west: he walked into
    // 2212,1760 from 2362 with #10900 ahead and the Slig asleep at 2012, and walking was never idle there; on the roll, which
    // woke that Slig.)
    const bool stopFirst = nav.Input().mIsAe && bot.SavesMudokons() && !abe.mRiding && (abe.mMove == Move::eWalk || abe.mMove == Move::eRun || abe.mMove == Move::eSneak);
    if (!mBombSligTried && (abe.mMove == Move::eIdle || stopFirst) && !here.mLow)
    {
        const World& world = bot.GetWorld();
        const s32 abeCam = nav.CameraOf(abe.mX, abe.mY - 5);
        bool orb = false;
        for (const Entity& e : world.mEntities)
        {
            orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.CentreX(), e.mY2 - 5) == abeCam);
        }
        s32 sligs = 0;
        for (const SligAt& s : world.mSligs)
        {
            sligs += s.mPossessed ? 0 : 1;
        }
        for (const BombCycle::Seen& bomb : world.mBombs)
        {
            const s32 bx = bomb.mX / 256;
            const s32 by = bomb.mY / 256;
            bool inWay = false;
            for (const Body& b : bodies)
            {
                inWay = inWay || (b.mHalf == bomb.mHalf && std::abs(b.mX - bx) <= 150 && std::abs(b.mY - by) <= 150);
            }
            if (!inWay || orb || sligs != 1)
            {
                continue;
            }
            for (const SligAt& s : world.mSligs)
            {
                // (AE, saving them: or nearer, with the mine between him and the Slig: ClearSligTask holds the Slig short of it
                // until it goes off where its blast misses him. The Barracks' path 5 on the way back west, from 2212,1760 with
                // #10900 rounding 2125..2175 and the Slig asleep at 2012: at 130 never, "never" the time to roll under it, the roll
                // woke that Slig, and #14000, #8000 and #5017 were given up.)
                const bool across = nav.Input().mIsAe && bot.SavesMudokons() && (s.mX < bx) != (abe.mX < bx);
                // (AE, saving them: on the Slig's side of it and nearer, back along his floor first, out of its reach, where
                // he can stand on the same screen. The walkthrough does it on the way in: "possess the sleeping Slig. Use him
                // to blow up the Flying Mine", the Barracks' path 5, from the west, with #10900 rounding 2125..2175 and the
                // Slig asleep at 2012. The bot waited at 2087, 63 off it, and went under; it was still there on the way back
                // west, which the low ceiling of 2187..2300 leaves no place to chant on, and the roll under it woke the Slig.)
                // (a cell over the Slig's floor: the chant wakes one asleep, and on his floor it shoots him first)
                bool back = false;
                s32 backNode = -1;
                if (std::abs(abe.mX - bx) < 130 && !across && nav.Input().mIsAe && bot.SavesMudokons() && !abe.mRiding && !abe.mHalfScale && !s.mHalf)
                {
                    s32 best = 1 << 30;
                    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                    {
                        const NavNode& c = nav.Nodes()[n];
                        const s32 cost = std::abs(c.mX - abe.mX) + std::abs(c.mY - abe.mY);
                        if (c.mHalf || c.mLow || c.mHazard || c.mY > s.mY - 60 || c.mY < s.mY - 160 || std::abs(c.mX - bx) < 130 || cost > 300 || cost >= best ||
                            nav.CameraOf(c.mX, c.mY - 5) != abeCam)
                        {
                            continue;
                        }
                        best = cost;
                        backNode = static_cast<s32>(n);
                    }
                    back = backNode >= 0;
                }
                const s32 scale = s.mHalf ? 2 : 1;
                const s32 from = nav.NodeAt(s.mX, s.mY, s.mHalf, 12);
                const s32 to = nav.NodeAt(bx, s.mY, s.mHalf, 30);
                if (std::abs(abe.mX - bx) < 130 && !across && !back)
                {
                    continue;
                }
                if (s.mPossessed || s.mHalf != bomb.mHalf || from < 0 || to < 0 || nav.Nodes()[from].mLine != nav.Nodes()[to].mLine || nav.CameraOf(s.mX, s.mY - 5) != abeCam ||
                    by > s.mY + 4 || by < s.mY - 62 / scale || std::abs(s.mX - bx) > 400 || !(s.mAsleep || std::abs(s.mY - abe.mY) * scale > 40))
                {
                    continue;
                }
                if (back && abe.mMove == Move::eIdle)
                {
                    mBombSligTried = true;
                    bot.Log("a flying mine in the way with a Slig on its floor: up to " + std::to_string(nav.Nodes()[backNode].mX) + "," + std::to_string(nav.Nodes()[backNode].mY) + ", out of its reach and off the Slig's floor, then the Slig at " + std::to_string(s.mX) + "," + std::to_string(s.mY) + " taken over and walked into it");
                    mBombSlig = ClearSligTask::IntoMine(bomb.mId, backNode);
                    step = mBombSlig->Next(bot, "");
                    return true;
                }
                if (abe.mMove != Move::eIdle)
                {
                    bot.Log("a flying mine in the way with a Slig on its floor: stopping to take it over");
                    mSteps--;
                    step = TaskStep::Do(Prim::Wait(1));
                    return true;
                }
                mBombSligTried = true;
                bot.Log("a flying mine in the way with a Slig on its floor: the Slig at " + std::to_string(s.mX) + "," + std::to_string(s.mY) + " taken over and walked into it");
                mBombSlig = ClearSligTask::IntoMine(bomb.mId);
                step = mBombSlig->Next(bot, "");
                return true;
            }
        }
    }
    bool watching = false;
    bool missing = false;
    for (const Body& b : bodies)
    {
        watching = watching || bombs.Watching(b.mHalf, BombBody(b));
        missing = missing || bombs.Missing(b.mHalf, BombBody(b));
    }
    missing = missing && mBombWatch < 90;
    if (watching || missing)
    {
        if (mBombWatch == 0 || (watching && mBombWatch < 1000))
        {
            bot.Log("flying mines on the way: watching where they go");
            mBombWatch = 1000;
        }
        mBombWatch += missing && !watching ? 1 : 0;
    }
    else if (crouched)
    {
        // (AE, saving them, the Barracks: off the end of a ledge under a mine's track crouched, by a roll over the edge, as
        // stood up there the mine never leaves the time. Block 2's Lever#10005 at 1012,1380 under the mine of the 1320..1336
        // row: the fall to 987,1500 and the hop to 937,1400 waited on 1,500 frames each, then banned, and he was stuck up
        // there. "Pull the lever, and crouch again. Roll left off the edge".)
        const NavEdge& off = nav.Edges()[path[0]];
        if (bot.IsAe() && bot.SavesMudokons() && GoToTask::RollsOffUnderMines(nav, bombs, cur, off))
        {
            {
                bot.Log("crouched under the flying mines at the edge: rolled off it" + std::string(abe.mFacingLeft == off.mLeft ? "" : " (turned first)") + " to " + std::to_string(nav.Nodes()[off.mTo].mX) + "," + std::to_string(nav.Nodes()[off.mTo].mY));
            }
            mBombWait = 0;
            step = TaskStep::Do(Prim::Press(off.mLeft ? Btn::eLeft : Btn::eRight));
            return true;
        }
        std::size_t lead = 0;
        while (lead < count)
        {
            const NavEdge& e = nav.Edges()[path[lead]];
            if ((e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eRoll) || e.mLeft != nav.Edges()[path[0]].mLeft || nav.Nodes()[e.mTo].mHazard)
            {
                break;
            }
            lead++;
        }
        // (AO: not rolled on into the waking reach of a Slig asleep on the screen it goes onto: a roll is a noise, up and at a
        // sneak instead. Zulag 3's Door #2, path 5: rolled from 615 onto the second screen at 1289, the Slig asleep at 1364
        // woke and shot him.)
        bool sleeperAhead = false;
        for (const SligAt& slig : nav.Input().mIsAe ? NoneOf<SligAt>() : bot.GetWorld().Threats())
        {
            const s32 wake = (slig.mWake > 0 ? slig.mWake : 6 * NavGraph::GridStep(slig.mHalf)) + 2 * NavGraph::GridStep(slig.mHalf);
            for (std::size_t k = 0; slig.mAsleep && !slig.mPossessed && k < count && k < path.size(); k++)
            {
                const NavNode& n = nav.Nodes()[nav.Edges()[path[k]].mTo];
                sleeperAhead = sleeperAhead || (nav.CameraOf(n.mX, n.mY - 5) == nav.CameraOf(slig.mX, slig.mY - 5) && std::abs(n.mX - slig.mX) <= wake);
            }
        }
        if (lead == count && !sleeperAhead && BombsClear(nav, bombs, path, count, true, 0, 0, false, -1, 0, crouched))
        {
            bot.Log("rolling on under the flying mines");
            roll = count;
            go = true;
        }
        else if ((mBombUp == cur && abe.mFrame < mBombUpAt) || (BombsClear(nav, bombs, path, count, false, before, 0, false, -1, count == path.size() ? dwell : 0) && trail(0)))
        {
            // Up first: what comes next is done standing
            if (mBombUp != cur || abe.mFrame >= mBombUpAt)
            {
                mBombUp = cur;
                mBombUpAt = abe.mFrame + static_cast<u32>(before) + 6;
            }
            if (mBombWait > 0)
            {
                bot.Log("the flying mines are out of the way for " + std::to_string(count) + " edges: up and on");
            }
            mBombWait = 0;
            mSteps--;
            step = TaskStep::Do(Prim::Press(Btn::eUp));
            return true;
        }
    }
    else if (mBombUp == cur && abe.mFrame < mBombUpAt)
    {
        // (set to go: no second thoughts)
        go = true;
        if (!nav.Input().mIsAe)
        {
            bot.Log("mines: set to go at " + std::to_string(here.mX) + "," + std::to_string(here.mY) + " till f=" + std::to_string(mBombUpAt));
        }
    }
    else
    {
        go = BombsClear(nav, bombs, path, count, false, before, 0, false, -1, count == path.size() ? dwell : 0) && trail(0);
        if (go && before > 0)
        {
            mBombUp = cur;
            mBombUpAt = abe.mFrame + static_cast<u32>(before) + 6;
        }
        // (AE, saving them: up a hoist onto a floor a mine sweeps all along once a lap, and along it at a run as soon as he
        // is up (mRollTo, as after a roll under a drill). The Barracks' Block 2, up at 2437,1760 and over to 2362 for the
        // fall: the mine of the 1639 row crosses all of 2325..2475 each 107 frames, and up and along at a walk is 128.)
        if (!go && !crouched && nav.Input().mIsAe && bot.SavesMudokons() && count >= 2 && nav.Edges()[path[0]].mKind == EdgeKind::eHoistUp &&
            nav.Edges()[path[1]].mKind == EdgeKind::eWalk && BombsClear(nav, bombs, path, count, false, before, 0, true))
        {
            std::size_t k = 1;
            while (k < count && nav.Edges()[path[k]].mKind == EdgeKind::eWalk && nav.Edges()[path[k]].mLeft == nav.Edges()[path[1]].mLeft)
            {
                k++;
            }
            mRollTo = nav.Edges()[path[k - 1]].mTo;
            mRollOn = 0;
            mHoistRun = true;
            bot.Log("the flying mines leave the time to go up and on at a run: up, and at a run to " + std::to_string(nav.Nodes()[mRollTo].mX));
            go = true;
        }
    }
    // (or at a run, along a floor, where a walk never has the time (below): Scrabania's path 3, "3 mines circling this
    // screen with a gap just big enough for you and your Elum to slip into. Get the timing down then run across")
    bool walks = true;
    for (std::size_t k = 0; k < count && k < path.size(); k++)
    {
        walks = walks && nav.Edges()[path[k]].mKind == EdgeKind::eWalk;
    }
    // (or, with a mine the way sets going after him, all of it at a run from a running jump: on along the floor
    // ahead of the mine and into the next running jump with no stop between (Prim::RunJump's mX2, mX3), past the
    // end of his screen too. Scrabania's path 7: over the gap of 3576..3626 from behind the Slig there, ahead of the
    // mine the landing sets going, and over the gap of 4474..4575, "keep running and jump the gap".)
    // (riding, from where he is along the floor into the first: the beast runs and jumps as he does. Scrabania's path 7
    // on the beast, the guide's way: "Start running and jump the gap and go to the next screen. The mine is still after
    // you, so keep running and jump the gap and jump again over the second gap with the mines".)
    const bool rideChain = here.mRide && (nav.Edges()[path[0]].mKind == EdgeKind::eWalk || nav.Edges()[path[0]].mKind == EdgeKind::eRunJump);
    if (!go && !crouched && !bombs.Sleepers().empty() && (nav.Edges()[path[0]].mKind == EdgeKind::eRunJump || rideChain))
    {
        std::vector<s32> takeoffs;
        std::size_t chain = 0;
        for (; chain < path.size() && chain < 80; chain++)
        {
            const NavEdge& e = nav.Edges()[path[chain]];
            const std::size_t more = e.mKind != EdgeKind::eRunJump ? 0 : 1 + (e.mX2 != 0 ? 1 : 0) + (e.mX3 != 0 ? 1 : 0);
            if (e.mLeft != nav.Edges()[path[0]].mLeft || (e.mKind != EdgeKind::eWalk && e.mKind != EdgeKind::eRunJump) || takeoffs.size() + more > 4)
            {
                break;
            }
            if (e.mKind == EdgeKind::eRunJump)
            {
                takeoffs.push_back(e.mX);
                for (const s32 x : {e.mX2, e.mX3})
                {
                    if (x != 0)
                    {
                        takeoffs.push_back(x);
                    }
                }
            }
        }
        // (up to the last running jump of it, and the floor after that on to the next stop)
        std::size_t last = 0;
        for (std::size_t k = 0; k < chain; k++)
        {
            last = nav.Edges()[path[k]].mKind == EdgeKind::eRunJump ? k : last;
        }
        std::size_t upTo = last + 1;
        bool endDuck2 = false;
        while (upTo < chain && !BombStop(nav, bombs, nav.Edges()[path[upTo - 1]].mTo, endDuck2))
        {
            upTo++;
        }
        if (takeoffs.size() > 1 && BombsClear(nav, bombs, path, upTo, false, before, 0, true))
        {
            const NavEdge& first = nav.Edges()[path[0]];
            bot.Log("a flying mine the way sets going after him: at a run, " + std::to_string(takeoffs.size()) + " running jumps in one, to " + std::to_string(nav.Nodes()[nav.Edges()[path[last]].mTo].mX));
            Prim jump = Prim::RunJump(takeoffs[0], first.mLeft);
            jump.mX2 = takeoffs[1];
            jump.mX3 = takeoffs.size() > 2 ? takeoffs[2] : 0;
            jump.mX4 = takeoffs.size() > 3 ? takeoffs[3] : 0;
            mLastEdge = path[last];
            mBombWait = 0;
            step = TaskStep::Do(jump);
            return true;
        }
    }
    mRunOnly = mRunOnly && mBombWait > 0;
    // (or, from a roll, on at a roll through the cells on foot after it (mRollTo), where at a walk there is never the time:
    // see below)
    mRollAlong = mRollAlong && mBombWait > 0;
    if (!go && mRollAlong && BombsClear(nav, bombs, path, count, true, before, 0, false, -1, 0, crouched))
    {
        mRollTo = nav.Edges()[path[count - 1]].mTo;
        mRollOn = 0;
        mRollAlong = false;
        mRollAlongOn = true;
        bot.Log("the flying mines leave the time to roll on to " + std::to_string(nav.Nodes()[mRollTo].mX) + " after the roll: on");
        go = true;
    }
    if (!go && mRunOnly && !trailed && walks && !crouched && BombsClear(nav, bombs, path, count, false, before, 0, true))
    {
        if (RunOn(bot, path, count, screen, roll, step))
        {
            return true;
        }
        mRunOn = true;
        mBombWait = 0;
        return false;
    }
    if (go)
    {
        // (AO, to see what the timing went by: each mine's box worked out for the frames ahead, as the way is set off on.
        // A diagnostic for Zulag 3's Door #2, path 5, where clear moments that were not killed him.)
        // (AE, saving Mudokons too: the Barracks' Block 2, Secret 19's floor at 2087..2212,1760: sneaked into the mine
        // turning back over him at 2137)
        if ((!nav.Input().mIsAe || bot.SavesMudokons()) && bombs.Count() > 0)
        {
            const NavEdge& first = nav.Edges()[path[0]];
            std::string what = "mines clear for " + std::string(EdgeKindName(first.mKind)) + " " + std::to_string(nav.Nodes()[first.mFrom].mX) + "," + std::to_string(nav.Nodes()[first.mFrom].mY) + "->" +
                               std::to_string(nav.Nodes()[first.mTo].mX) + "," + std::to_string(nav.Nodes()[first.mTo].mY) + " edges " + std::to_string(count) + " before " + std::to_string(before) +
                               " bodies " + std::to_string(bodies.size()) + ":";
            for (const BombCycle::Seen& b : bot.GetWorld().mBombs)
            {
                what += " #" + std::to_string(b.mId) + " at " + std::to_string(b.mX / 256) + "," + std::to_string(b.mY / 256) + " wait " + std::to_string(b.mWaitLeft) + (bombs.Known(b.mId) ? " known" : " unknown") + " lap " +
                        std::to_string(bombs.Lap256(b.mId) / 256) + " then";
                for (s32 t = 0; t <= 80; t += 10)
                {
                    BombCycle::Box box;
                    if (bombs.At(b.mId, t, box))
                    {
                        what += " " + std::to_string(t) + ":" + std::to_string((box.mX1 + box.mX2) / 2) + "," + std::to_string(box.mY2);
                    }
                }
            }
            bot.Log(what);
        }
        if (mBombWait > 0)
        {
            bot.Log("the flying mines are out of the way for " + std::to_string(count) + " edges: on");
        }
        stop = std::min(stop, count);
        mBombWait = 0;
        return false;
    }
    // Whether it ever will be: the mines as they will be for the next 600 frames
    if (!watching && !missing && mBombWait == 0)
    {
        bool ever = false;
        for (s32 later = 1; later <= 600 && !ever; later++)
        {
            ever = (BombsClear(nav, bombs, path, count, false, before, later) || (duck && BombsClear(nav, bombs, path, count, true, 0, later, false, -1, 0, crouched)));
        }
        for (s32 later = 1; later <= 600 && !ever && walks && !crouched; later++)
        {
            mRunOnly = !trailed && BombsClear(nav, bombs, path, count, false, before, later, true);
            ever = mRunOnly;
        }
        if (mRunOnly)
        {
            bot.Log("the flying mines never leave the time for that at a walk: at a run");
        }
        // (AE, saving them: a roll and the cells on foot after it the same way rolled through as well, as GoToTask goes on
        // at a roll from the crouch a roll ends in (mRollTo). Low, 34 high, he is under a mine's round that he can't walk
        // under. The Barracks' path 5, west from 2212,1760 under #10900's round of 2125..2175,1700..1740: a walk there is
        // 55 high and 41 frames in its reach after the roll, "never"; on the way in, east, four walks then the roll had
        // the time. Never there, the roll, the one way west, was barred, and #14000, #8000 and #5017 given up.)
        if (!ever && !crouched && nav.Input().mIsAe && bot.SavesMudokons() && count >= 2 && nav.Edges()[path[0]].mKind == EdgeKind::eRoll)
        {
            bool along = true;
            for (std::size_t k = 1; k < count && k < path.size(); k++)
            {
                along = along && nav.Edges()[path[k]].mKind == EdgeKind::eWalk && nav.Edges()[path[k]].mLeft == nav.Edges()[path[0]].mLeft;
            }
            for (s32 later = 1; later <= 600 && !ever && along; later++)
            {
                ever = BombsClear(nav, bombs, path, count, true, before, later);
            }
            mRollAlong = ever;
            if (ever)
            {
                bot.Log("the flying mines never leave the time for that at a walk after the roll: rolled on");
            }
        }
        // (or, with a mine the way sets going after him, at a run off into the gap ahead and hung from its far edge
        // while it goes over: Scrabania's path 7)
        const s32 gap = ever || bombs.Sleepers().empty() ? -1 : HangGap(nav, path, count);
        for (s32 hang = 0; gap >= 0 && hang <= 200; hang += 2)
        {
            if (BombsClear(nav, bombs, path, count, false, before, 0, true, hang))
            {
                const NavEdge& jump = nav.Edges()[path[static_cast<std::size_t>(gap)]];
                bot.Log("a flying mine the way sets going after him: at a run off into the gap at " + std::to_string(nav.Nodes()[jump.mFrom].mX) + " and hung from its far edge at " +
                        std::to_string(nav.Nodes()[jump.mTo].mX) + "," + std::to_string(nav.Nodes()[jump.mTo].mY) + " while it goes over");
                Prim off = Prim::WalkOff(jump.mLeft);
                off.mRunOff = 1;
                off.mToHang = true;
                mLastEdge = path[static_cast<std::size_t>(gap)];
                mMineHang = true;
                mBombWait = 0;
                step = TaskStep::Do(off);
                return true;
            }
        }
        // (not where a mine waits at a stopper on its track: its laps are not alike, and while it waits the way may well be
        // clear. Scrabania's path 8: "Wait for the mine to hover then jump the bomb and duck".)
        if (!ever && bombs.Hovers() && mBombWait < 1500)
        {
            ever = true;
            if (mBombWait == 0)
            {
                bot.Log("the flying mines leave no time for that by their laps, but one hovers at a stopper: waiting for it to");
            }
        }
        if (!ever)
        {
            // (another way, then)
            bot.Log("the flying mines never leave the time for that");
            // (AE, saving them: which edges, and how he stands, for the log)
            if (nav.Input().mIsAe && bot.SavesMudokons())
            {
                std::string way;
                for (std::size_t i = 0; i < count && i < path.size(); i++)
                {
                    const NavEdge& e = nav.Edges()[path[i]];
                    way += std::string(i ? " " : "") + EdgeKindName(e.mKind) + ">" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY);
                }
                bot.Log("(" + std::to_string(count) + " edges: " + way + "; crouched " + std::to_string(crouched ? 1 : 0) + ", duck " + std::to_string(duck ? 1 : 0) + ", walks " + std::to_string(walks ? 1 : 0) + ")");
                // (and what meets him first, set off now: which mine, where, and where he is then)
                std::vector<Body> now;
                Bodies(nav, path, 0, count, false, true, now);
                for (std::size_t k = 0; k < now.size(); k++)
                {
                    u32 who = 0;
                    BombCycle::Box where;
                    if (bombs.HitsAnyWait(now[k].mHalf, before + 2 + static_cast<s32>(k), BombBody(now[k]), &who, &where))
                    {
                        bot.Log("(first met " + std::to_string(k) + " frames in at " + std::to_string(now[k].mX) + "," + std::to_string(now[k].mY) + " by #" + std::to_string(who) + " at " +
                                std::to_string(where.mX1) + ".." + std::to_string(where.mX2) + "," + std::to_string(where.mY1) + ".." + std::to_string(where.mY2) + ")");
                        break;
                    }
                }
            }
            // (AE, saving them: the last edge of the stretch that is a way up or down rather than along the floor, not the
            // first, which may be the only way on. The Barracks' path 5, west under the flying mine #10900 that rounds
            // 2125..2175,1700..1740: roll 2212->2187, walk to 2137 and up there through its round. The roll was banned, it
            // is the one way west, and #14000, #8000 and #5017 were given up with it; on along the floor, under its round
            // as on the way in, to the hoist of 2012, is clear of it.)
            std::size_t block = 0;
            for (std::size_t i = 1; nav.Input().mIsAe && bot.SavesMudokons() && i < count && i < path.size(); i++)
            {
                const EdgeKind kind = nav.Edges()[path[i]].mKind;
                block = kind != EdgeKind::eWalk && kind != EdgeKind::eRoll ? i : block;
            }
            if (block > 0)
            {
                const NavEdge& e = nav.Edges()[path[block]];
                bot.Log("(the way up or down at the end of it barred, " + std::string(EdgeKindName(e.mKind)) + ">" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + ", not the first edge)");
            }
            bot.MineBlockEdge(path[block]);
            mSteps--;
            step = TaskStep::Do(Prim::Wait(1));
            return true;
        }
    }
    if (mBombWait > 1500)
    {
        bot.BanEdge(path[0]);
        step = TaskStep::Failed("the flying mines leave no time to get through");
        return true;
    }
    if (!watching && !missing && mBombWait++ == 0)
    {
        std::string way;
        for (std::size_t i = 0; i < count; i++)
        {
            const NavEdge& e = nav.Edges()[path[i]];
            way += std::string(" ") + EdgeKindName(e.mKind) + ">" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY);
        }
        bot.Log(std::string("flying mines cross the way ahead: waiting") + (duck ? " crouched" : "") + " for them to be out of the way (" + std::to_string(count) + " edges:" + way + ", " + std::to_string(bodies.size()) + " frames)");
    }
    // (riding, there is no ducking: down gets him off the beast, and on foot the way back to it is the same way again. Scrabania's
    // path 6, by the mine over 3437,1766: off at 3437, on again at 3387, off again, for 100,000 frames. On the beast that way
    // is not had while they come by; another, the one on foot through the well the walkthrough takes ("dismount and jump into
    // the well to land on the other side"), or the mines blown up first.)
    if (duck && abe.mRiding)
    {
        bot.Log("flying mines cross the way ahead and on the beast he can't duck under them: not that way riding");
        bot.MineBlockEdge(path[0]);
        step = TaskStep::Do(Prim::Wait(1));
        return true;
    }
    mSteps--;
    if (duck)
    {
        mBombDuck = true;
        if (abe.mMove != Move::eCrouch)
        {
            step = abe.Settled() ? TaskStep::Do(Prim::Press(Btn::eDown)) : TaskStep::Do(Prim::Wait(1));
            return true;
        }
    }
    step = TaskStep::Do(Prim::Wait(1));
    return true;
}

// (on its screen if there is a place there; else from the next screen: the Brewery's Zulag 2, #2004 at 1837,1140 on the floor
// of 1812..1962, 3 to 5 half cells off on its side of 1875 is no cell at all, and it was given up ("goal cells 0"), nec/f_m5)
bool GoToTask::RollsOffUnderMines(const NavGraph& nav, const BombCycle& bombs, s32 cur, const NavEdge& off)
{
    const NavNode& here = nav.Nodes()[cur];
    return off.mKind == EdgeKind::eFall && off.mFrom == cur && std::abs(nav.Nodes()[off.mTo].mX - here.mX) <= NavGraph::GridStep(here.mHalf) && MinesClearFor(nav, bombs, cur, 0, 25, kRollUp) > 25;
}

} // namespace BotAe
