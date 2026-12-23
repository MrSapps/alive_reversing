#include <cmath>
#include "../../World/WorldView.hpp"
#include "../TaskBase.hpp"
#include "../Items/Disarm.hpp"
#include "../../Moves/GoTo.hpp"
#include "Recruit.hpp"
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

// A wall at his standing height within the slide of a run's stop at that cell, on the way he is going (the slide takes up to 4 cells)
bool RecruitTask::SleeperBy(const World& world, s32 x, s32 y, bool half, s32 extraCells, s32& sligX)
{
    const s32 cell = NavGraph::GridStep(half);
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eSlig || e.mGone || e.mState != 1 || e.mHalf != half || std::abs(e.mY2 - y) > 30)
        {
            continue;
        }
        s32 at = e.CentreX();
        bool asleep = true;
        for (const SligAt& live : world.mSligs)
        {
            if (live.mId == e.mId)
            {
                asleep = live.mAsleep && !live.mPossessed;
                at = live.mX;
            }
        }
        if (asleep && std::abs(at - x) < (e.mInputs[2] + extraCells) * cell)
        {
            sligX = at;
            return true;
        }
    }
    // (a live one the map does not list: woken ones are not, asleep in the game and not in the map's data, as a spawned one)
    for (const SligAt& live : world.mSligs)
    {
        if (live.mAsleep && !live.mPossessed && live.mHalf == half && std::abs(live.mY - y) <= 30 && world.Find(live.mId) == nullptr && std::abs(live.mX - x) < (6 + extraCells) * cell)
        {
            sligX = live.mX;
            return true;
        }
    }
    return false;
}

s32 RecruitTask::BackFromSleeper(const World& world, s32 abeX, s32 abeY, s32 mudX, bool half)
{
    const s32 cell = NavGraph::GridStep(half);
    s32 sligX = 0;
    if (!SleeperBy(world, abeX, abeY, half, kStoppingCells, sligX) && !SleeperBy(world, mudX, abeY, half, kStoppingCells, sligX))
    {
        return -1;
    }
    // (outside the zone on the side he is on, with the Mudokon on the same side to follow)
    s32 wake = 6;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eSlig && !e.mGone && e.mState == 1 && std::abs(e.CentreX() - sligX) <= cell)
        {
            wake = e.mInputs[2];
        }
    }
    const s32 side = abeX >= sligX ? 1 : -1;
    return sligX + side * (wake + kStoppingCells + 1) * cell;
}

// What the next step of the slaps for a wired Mudokon is. A slap is counted when pressed, and counted back if it was pressed and the target is wired
// still with another Mudokon in its cell now (it landed on that one: only the target's own state says it landed). Stood with another: two cells
// on (eStepApart), a wait (eSettle), up to 8 such steps; alone and slapped three times: the gas is still on it.
RecruitTask::SlapWhat RecruitTask::SlapChoice(bool shared, bool& pressed, s32& slaps, s32& shareSteps)
{
    if (pressed)
    {
        pressed = false;
        if (shared)
        {
            slaps = std::max(0, slaps - 1);
        }
    }
    if (shared)
    {
        if (shareSteps >= 8)
        {
            return SlapWhat::eGiveUpShared;
        }
        return shareSteps++ % 2 == 1 ? SlapWhat::eSettle : SlapWhat::eStepApart;
    }
    if (++slaps > 2)
    {
        return SlapWhat::eGiveUpWired;
    }
    pressed = true;
    return SlapWhat::eSlap;
}

// Frames before an awake Slig on the floor at (x, y) can see that spot: none while one is on its screen facing it; else
// till one walking towards it comes onto its screen, or one walking away gets to its beat's end and comes back (two
// pixels a frame, on the safe side). Being seen, not heard: QuietFrames is for talking, which a Slig facing that
// way hears from any distance.
bool RecruitTask::SligWalledOff(const NavGraph& nav, const SligAt& slig, s32 x, s32 y)
{
    return Domain::WallBetween(nav, slig.mX, x, y, slig.mHalf);
}

// The cells on a Mudokon's floor from minCells to maxCells away from it, either side
// (AE, saving them: how far from it, in half cells, a cell can be found that no drill at work comes down on while he
// talks: maxHalfCells, or up to 4 more. Necrum's path 2, Secret 11: the Mudokons out from under the drill of 2087..2110
// stand at 2137,1780, and no cell near them is clear of it but 2062, three cells off.)
s32 RecruitTask::SweepFreeReach(const NavGraph& nav, const World& world, s32 mudNode, s32 minHalfCells, s32 maxHalfCells, s32 side, const std::vector<char>& got)
{
    const s32 line = nav.Nodes()[mudNode].mLine;
    const s32 mudX = nav.Nodes()[mudNode].mX;
    const s32 half = NavGraph::GridStep(nav.Nodes()[mudNode].mHalf) / 2;
    s32 best = -1;
    for (const NavNode& node : nav.Nodes())
    {
        const s32 dx = std::abs(node.mX - mudX);
        if (node.mLine == line && dx >= minHalfCells * half && dx <= (maxHalfCells + 4) * half && (node.mX - mudX) * side >= 0 && !node.mHazard && got[&node - nav.Nodes().data()] && GoToTask::StandClear(world, node.mX, node.mY, node.mHalf, 300))
        {
            const s32 need = std::max(maxHalfCells, (dx + half - 1) / half);
            best = best < 0 ? need : std::min(best, need);
        }
    }
    return best < 0 ? maxHalfCells : best;
}

std::vector<std::pair<s32, const NavFeature*>> RecruitTask::WorkerTrapDoors(const NavGraph& nav, const World& world, s32 mudX, s32 mudY)
{
    std::vector<std::pair<s32, const NavFeature*>> doors;
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind != EntityKind::eLever || lever.mSwitch <= 1 || std::abs(lever.CentreX() - mudX) >= 60 || std::abs(lever.mY2 - mudY) >= 40)
        {
            continue;
        }
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            if (f.mKind != FeatureKind::eTrapDoor || f.mSwitch <= 1 || f.mSwitch == lever.mSwitch || std::abs((f.mX1 + f.mX2) / 2 - lever.CentreX()) > 300)
            {
                continue;
            }
            doors.emplace_back(lever.mSwitch, &f);
        }
    }
    return doors;
}

bool RecruitTask::BesideLiveHazard(const NavGraph& nav, const World& world, const NavNode& node)
{
    for (s32 side = -1; side <= 1; side += 2)
    {
        const s32 beside = nav.NodeAt(nav.StepX(node.mX, side, node.mHalf), node.mY, node.mHalf, 8);
        if (beside < 0 || !nav.Nodes()[beside].mHazard)
        {
            continue;
        }
        // (a UXB that has been turned off is no more than floor)
        bool off = false;
        for (const UxbAt& uxb : world.mUxbs)
        {
            off = off || (uxb.mOff && uxb.mHalf == node.mHalf && std::abs(uxb.mY - node.mY) <= 10 && std::abs(uxb.mX - nav.Nodes()[beside].mX) <= 8);
        }
        // (nor a mine that is blown up: the graph keeps its cell a hazard. Rupture Farms' path 15,
        // Secret D: Mine#14002 of 8607, blown up, left no cell by #14000 at 8632 but the one in reach
        // of the portal's doves)
        bool blown = false;
        for (const Entity& mine : world.mEntities)
        {
            const bool at = mine.mKind == EntityKind::eMine && mine.mHalf == node.mHalf && std::abs(mine.mY2 - node.mY) <= 10 && std::abs(mine.CentreX() - nav.Nodes()[beside].mX) <= 15;
            if (at && !mine.mGone)
            {
                blown = false;
                break;
            }
            blown = blown || at;
        }
        if (!off && !blown)
        {
            return true;
        }
    }
    return false;
}

bool RecruitTask::TalkScaresDoves(const NavInput& in, const World& world, const NavNode& node)
{
    const s32 scale = node.mHalf ? 2 : 1;
    bool scared = false;
    for (const RockAt& doves : world.mPortalsIdle)
    {
        scared = scared || (doves.mHalf == node.mHalf && std::abs(node.mX - doves.mX) * scale < 75 + 2 && std::abs(node.mY - doves.mY) * scale < 30);
    }
    // (AO's too, Domain::AoDovesScared, by the map's portals: one not on his screen yet, or whose doves are back only once he is on it,
    // is not about. Rupture Farms' path 15, Secret D: #14000 by the portal of 8747,1279, told from 8682 each time he came back onto
    // the screen for the doves, 65 off its left edge: they flew off as he came there, five times.)
    for (const Entity& portal : in.mIsAe ? NoneOf<Entity>() : world.mEntities)
    {
        scared = scared || (portal.mKind == EntityKind::eBirdPortal && portal.mHalf == node.mHalf && Domain::AoDovesScared(node.mX, node.mY, portal.mX1, portal.mY2, portal.mHalf));
    }
    return scared;
}

s32 RecruitTask::AoDistance(s32 x1, s32 y1, s32 x2, s32 y2)
{
    const s32 dx = std::abs(x1 - x2);
    const s32 dy = std::abs(y1 - y2);
    return dx <= dy ? dy + dx / 2 : dx + dy / 2;
}

// AO, saving them: the cell of the Mudokon's line halfCells half cells off it on a side that no other Mudokon is nearer to, or -1. The cell is
// one of the graph's: GoNearMud's distances, in 12 px halves, are none that a 25 px cell has.
s32 RecruitTask::AoHelloCell(const NavGraph& nav, const World& world, s32 mudNode, u32 mudId, s32 mudX, s32 mudY, s32 mudHalf, s32 side, s32 halfCells, const std::vector<char>* got)
{
    const s32 n = nav.NodeAt(mudX + side * halfCells * NavGraph::GridStep(mudHalf) / 2, mudY, mudHalf, 8);
    // (nor one he can't get to from where he is. The Rupture Farms return's path 8: #5012 by #5003 at the end of the floor of 4611,214,
    // "the hello from 4711,214", a cell of that floor no way open leads to; "no route" each time, and at six of those the rescue was
    // given up for good, and #5012 lost, where after #5003's rescue it is told from where he stands.)
    if (n >= 0 && got && (static_cast<std::size_t>(n) >= got->size() || !(*got)[n]))
    {
        return -1;
    }
    if (n < 0 || nav.Nodes()[n].mLine != nav.Nodes()[mudNode].mLine || nav.Nodes()[n].mHazard || AoHelloBlocker(world, nav.Nodes()[n].mX, nav.Nodes()[n].mY, mudId) != 0)
    {
        return -1;
    }
    // (nor one in the gap past the screen's edge, where he can't stop: AoPastScreenEdge)
    if (AoPastScreenEdge(nav.Nodes()[n]))
    {
        return -1;
    }
    // (nor a cell he can't stand up and talk in: under a drill, where the way there has him down to roll under it, or under a ceiling too
    // low. RuptureFarms' path 18, #5011 at 6534,314: "the hello from 6484,315", under a drill; the way to it crouched him at 6509, the hello
    // stood him up again, over and over, "2000 frames with nothing new" twice, a19.)
    if (nav.Nodes()[n].mLow || nav.Nodes()[n].mSweep >= 0 || nav.Nodes()[n].mSweepHigh >= 0 || world.SweepOver(nav.Nodes()[n].mX, nav.Nodes()[n].mY, nav.Nodes()[n].mHalf) != nullptr)
    {
        return -1;
    }
    // (nor one where he scares a bird portal's doves off, Domain::AoDovesScared: then there is no portal for it to go into until its
    // screen is come into again. The Rupture Farms return's path 9: "the hello from 3587" to #5000 of 3537, 64 from the left edge of
    // portal 5003, its doves gone as he spoke, every time he came back onto the screen.)
    for (const Entity& portal : world.mEntities)
    {
        if (portal.mKind == EntityKind::eBirdPortal && portal.mHalf == nav.Nodes()[n].mHalf &&
            Domain::AoDovesScared(nav.Nodes()[n].mX, nav.Nodes()[n].mY, portal.mX1, portal.mY2, portal.mHalf))
        {
            return -1;
        }
    }
    return n;
}

bool RecruitTask::AoScrabOnFloor(const World& world, s32 y, bool half)
{
    for (const ScrabAt& scrab : world.mScrabs)
    {
        if (!scrab.mPossessed && scrab.mHalf == half && std::abs(scrab.mY - y) <= 30)
        {
            return true;
        }
    }
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eScrab && e.mHalf == half && std::abs(e.mY2 - y) <= 30 && !world.ScrabOf(e.mId))
        {
            return true;
        }
    }
    return false;
}

s32 RecruitTask::AoHelloCellOff(const NavGraph& nav, const World& world, s32 mudNode, u32 mudId, s32 mudX, s32 mudY, s32 mudHalf, const std::vector<char>* got)
{
    s32 best = -1;
    for (std::size_t k = 0; k < nav.Nodes().size(); k++)
    {
        const NavNode& c = nav.Nodes()[k];
        if (c.mHalf != mudHalf || c.mLine == nav.Nodes()[mudNode].mLine || c.mHazard || c.mRide || c.mLow || std::abs(c.mY - mudY) > 160 || std::abs(c.mX - mudX) > 100 ||
            nav.CameraOf(c.mX, c.mY - 5) != nav.CameraOf(mudX, mudY - 5) || (got && (k >= got->size() || !(*got)[k])) || AoPastScreenEdge(c) || c.mSweep >= 0 || c.mSweepHigh >= 0 ||
            AoHelloBlocker(world, c.mX, c.mY, mudId) != 0)
        {
            continue;
        }
        bool scares = false;
        for (const Entity& portal : world.mEntities)
        {
            scares = scares || (portal.mKind == EntityKind::eBirdPortal && portal.mHalf == c.mHalf && Domain::AoDovesScared(c.mX, c.mY, portal.mX1, portal.mY2, portal.mHalf));
        }
        // (not on a floor a Scrab is on, seen or only known from the map: the hello from there is a stay on its floor. Stock Yards 6's walkway of 1184 over
        // the lower floor of 1276, the cell of 1614 under #7002: the wait there was on the Scrab's floor, with no way off it)
        scares = scares || AoScrabOnFloor(world, c.mY, c.mHalf);
        if (!scares && (best < 0 || std::abs(c.mX - mudX) < std::abs(nav.Nodes()[best].mX - mudX)))
        {
            best = static_cast<s32>(k);
        }
    }
    return best;
}

u32 RecruitTask::AoHelloBlocker(const World& world, s32 x, s32 y, u32 mudId, bool* alerted)
{
    if (alerted)
    {
        *alerted = false;
    }
    const Entity* mud = world.Find(mudId);
    if (!mud || !mud->mLive)
    {
        return 0;
    }
    const s32 own = AoDistance(x, y, mud->mLiveX, mud->mLiveY);
    u32 nearer = 0;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon || !e.mLive || e.mGone || e.mId == mudId)
        {
            continue;
        }
        if (e.mAlerted)
        {
            if (alerted)
            {
                *alerted = true;
            }
            return e.mId;
        }
        // (as near counts: both pass the game's test then, and the first one updated answers)
        if (nearer == 0 && AoDistance(x, y, e.mLiveX, e.mLiveY) <= own)
        {
            nearer = e.mId;
        }
    }
    for (const World::ListenerAt& l : world.mListeners)
    {
        if (nearer == 0 && AoDistance(x, y, l.mX, l.mY) <= own)
        {
            nearer = kAoListener;
        }
    }
    return nearer;
}

bool RecruitTask::StandsUpByMud(bool crouched, bool drillBy, bool byIt, bool zDown, bool low, bool ducked)
{
    // (nor while the way to it has him down on purpose to roll under a drill, GoToTask::Ducked: by it is within 250, which
    // can be across that drill. Rupture Farms' path 15, Secret Area A: down at 1339,797 for the saw of 1347..1373 on the way
    // to #15016 at 1489, stood up again by this each time, for 4,000 frames.)
    return crouched && (!drillBy || byIt) && !zDown && !low && !ducked;
}

u32 RecruitTask::BlindListenerOffFloor(const NavGraph& nav, const World& world, u32 mud, s32 abeX, s32 abeY)
{
    const s32 abeCam = nav.CameraOf(abeX, abeY - 5);
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon || !e.mBlind || e.mGone || !e.mLive || e.mId == mud || e.mState / 100 != 4 || std::abs(e.mLiveY - abeY) <= 10 ||
            nav.CameraOf(e.mLiveX, e.mLiveY - 5) != abeCam)
        {
            continue;
        }
        const s32 from = nav.NodeAt(e.mLiveX, e.mLiveY, e.mHalf, 12);
        const s32 to = nav.NodeAt(abeX, e.mLiveY, e.mHalf, 12);
        if (from < 0 || to < 0 || nav.Nodes()[from].mLine != nav.Nodes()[to].mLine)
        {
            return e.mId;
        }
    }
    return 0;
}

} // namespace Bot
