#include <cmath>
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

namespace BotAe {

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
static s32 SweepFreeReach(const NavGraph& nav, const World& world, s32 mudNode, s32 minHalfCells, s32 maxHalfCells, s32 side, const std::vector<char>& got)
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

TaskStep RecruitTask::Next(Bot& bot, const std::string& lastFailed)
{
    const Entity* mud = bot.GetWorld().Find(mMud);
    const AbeState& abe = bot.Abe();
    if (!mud)
    {
        return TaskStep::Failed("no such entity");
    }
    if (mDisarm)
    {
        const TaskStep step = mDisarm->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            bot.Log("couldn't turn the UXB off: " + step.mWhy);
        }
        mDisarm.reset();
        return Next(bot, "");
    }
    if (mud->mGone)
    {
        return TaskStep::Failed("the Mudokon is gone");
    }
    // (AE, saving them: not pressing on at what goes nowhere. The Barracks' Bombing Range: the reflex for wired #6002 tagging
    // along pressed and failed with "no reaction" for 29,000 frames, to the end of the run.)
    if (bot.IsAe() && bot.SavesMudokons())
    {
        mPrimFails = lastFailed.empty() ? 0 : mPrimFails + 1;
        if (mPrimFails > 20)
        {
            return TaskStep::Failed("twenty presses in a row came to nothing");
        }
    }
    if (mud->mFollowing && (!mCalm || mud->mMood == MudMood::eNormal))
    {
        return TaskStep::Done();
    }
    // (AE, saving them: a wired Mudokon is slapped, and talked to, outside the zone of every sleeping Slig on his floor: it runs after him, and a run is a
    // noise that wakes one within its wake-up distance. Walked back to the first cell outside it before. The Mines' path 1: the slap at 4487 with the
    // follower at 4462, 150 from the Slig of 4312.)
    if (bot.IsAe() && bot.SavesMudokons() && mud->mMood == MudMood::eWired && mud->mLive && mBackSteps < 14)
    {
        const s32 back = BackFromSleeper(bot.GetWorld(), abe.mX, abe.mY, mud->mLiveX, mud->mHalf);
        if (back >= 0)
        {
            mBackSteps++;
            bot.Log("a wired Mudokon is too near a sleeping Slig for the slap: back to " + std::to_string(back));
            return TaskStep::Do(Prim::MoveTo(back, Gait::eSneak));
        }
    }
    if (mHelloOnly && mud->mLive && mud->mState / 100 == 4)
    {
        return TaskStep::Done();
    }
    if (mSorryOnly && !Domain::AngryWorker(*mud))
    {
        return TaskStep::Done();
    }
    // (by the Mudokon, that is: on his way to it he may be down for a drill he is to roll under. The brewery's
    // third Zulag: stood up again each time before its first four drills.)
    {
        bool drillBy = false;
        for (const SweepAt& sweep : bot.GetWorld().mSweeps)
        {
            drillBy = drillBy || (sweep.mHalf == abe.mHalfScale && std::abs((sweep.mX1 + sweep.mX2) / 2 - abe.mX) < 200 && std::abs(sweep.mY2 - abe.mY) < 200);
        }
        // (AE, saving them all: by it on its floor too, not under it on another. The Mudomo vault's path 15: under the angry
        // one at 1462,360, at 1287,719 on the floor below, stood up each time he crouched for the drill by him, and drilled)
        const bool byIt = std::abs((mud->mLive ? mud->mLiveX : mud->CentreX()) - abe.mX) < 250 &&
            (!bot.IsAe() || !bot.SavesMudokons() || std::abs((mud->mLive ? mud->mLiveY : mud->mY2) - abe.mY) < 100);
        // (AE, saving them: nor while the way to it has him down in a cover on purpose, timing the Sligs of the background,
        // GoToTask::ZDown. Bonewerkz' Secret 22: down at 637,360 for the walk to the Mudokon of 562 and stood up again here,
        // for 9,000 frames.)
        const bool zDown = bot.IsAe() && bot.SavesMudokons() && mGo && mGo->ZDown();
        // (AE, saving them, the Brewery: nor under a ceiling too low to stand under: up is pressed for nothing there, and he
        // rolls out to a cell to talk from, GoNearMud. Zulag 4's path 19: crouched in the tunnel at 812,640 by the lever,
        // twenty presses and the rescues of the three cured ones given up.)
        const s32 lowAt = bot.AbeNode();
        const bool low = bot.IsAe() && bot.SavesMudokons() && RecruitTask::CantSpeakAt(bot.Nav(), lowAt);
        if (StandsUpByMud(abe.mMove == Move::eCrouch, drillBy, byIt, zDown, low, mGo && mGo->Ducked()))
        {
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
    }

    TaskStep step;
    // Enough quiet for what is left to say: all of it before the first word, a line and its answer after.
    // Asked before going on towards it, so a walk out of the shadow is not begun at the wrong time.
    if (HoldForSlig(bot, *mud, mSaidHello ? 45 : 130, mGo, mHeld, step))
    {
        return step;
    }
    // (a line and no more: its answer is waited for in the cover)
    const bool sorryNext = mud->mLive && ((mud->mMood == MudMood::eUpset && (mSaidHello || mud->mState / 100 == 8) && mSorries < 3) || (mud->mMood == MudMood::eWired && mCalm));
    if (ZHoldForTalk(bot, *mud, 30, sorryNext, mGo, mZTalkFrom, mZTalkUntil, mZTalkHeld, step))
    {
        return step;
    }
    if (!RunGo(mGo, bot, lastFailed, step))
    {
        return step;
    }
    if (step.mKind == TaskStep::Kind::eFailed)
    {
        return step;
    }

    const NavGraph& nav = bot.Nav();
    const s32 cell = NavGraph::GridStep(mud->mHalf);
    const s32 mudNode = Domain::UseNode(nav, *mud, nullptr);
    if (mudNode < 0)
    {
        // (AO: in the gap between two screens, following him from one to the next: it comes onto a floor in a moment.
        // The Rupture Farms return's first Mudokon.)
        // (AE, saving them all: and one farted off its floor, on its way down: the Mudomo vault's path 15, the angry worker
        // off the ledge of 1437,460, given up in the air)
        if ((!bot.IsAe() || bot.SavesMudokons()) && ++mOffFloor < 40)
        {
            return TaskStep::Do(Prim::Wait(5));
        }
        return TaskStep::Failed("the Mudokon isn't on a floor");
    }
    const s32 dx = std::abs((mud->mLive ? mud->mLiveX : mud->CentreX()) - abe.mX);
    const s32 abeNode = bot.AbeNode();
    // (AE, saving them, the Barracks: where no cell of its own floor in reach of it can be got to, the next floor level
    // with it across a shut trap door's edge as well. Block 2's #5017 at 4437,980, whose floor's only other cell 4462
    // is past the ledge's end; the trap doors of 120 by it shut by Lever#5016, Abe came back to 4412 and was not let
    // talk from there: "can't be had" for good.)
    s32 altLine = -1;
    // (AO, saving them, the same: RuptureFarms' path 15, #5004 at 7658,320 on the trap door of 7645..7669, its own line one
    // cell long: "no route ... [goal cells 0, 0 got to]" from its own cell, a5)
    if (bot.SavesMudokons() && (!bot.IsAe() || bot.GetWorld().mBarracks) && abeNode >= 0)
    {
        const NavNode& mn = nav.Nodes()[mudNode];
        std::vector<char> reach(nav.Nodes().size(), 0);
        std::vector<s32> none;
        nav.FindPath(abeNode, [&reach](s32 n)
                     {
                         reach[n] = 1;
                         return false;
                     }, bot.EdgeCostFn(), none);
        bool own = false;
        s32 other = -1;
        s32 otherDx = 0;
        for (const NavNode& node : nav.Nodes())
        {
            const s32 ndx = std::abs(node.mX - mn.mX);
            const bool in = ndx * 2 >= cell && ndx * 2 <= 5 * cell && (node.mX - mn.mX) * mSide >= 0 && !node.mHazard && node.mHalf == mn.mHalf &&
                            reach[&node - nav.Nodes().data()] && nav.CameraOf(node.mX, node.mY - 5) == nav.CameraOf(mn.mX, mn.mY - 5);
            own = own || (in && node.mLine == mn.mLine);
            // (the nearest: a sad one is told sorry from the next cell)
            if (in && node.mLine != mn.mLine && std::abs(node.mY - mn.mY) <= 3 && (other < 0 || ndx < otherDx))
            {
                other = node.mLine;
                otherDx = ndx;
            }
        }
        if (!own && other >= 0)
        {
            altLine = other;
            if (mCloseIns == 0) bot.Log("no cell of Mudokon#" + std::to_string(mMud) + "'s floor by it can be got to: told from the floor level with it across the trap doors");
        }
    }
    const bool sameFloor = abeNode >= 0 && (nav.Nodes()[abeNode].mLine == nav.Nodes()[mudNode].mLine || (altLine >= 0 && nav.Nodes()[abeNode].mLine == altLine));

    // Sorry is said with a pat on the back, from the cell next to it. Anything else from a cell or two away.
    // (and so is a slap)
    // (for the sorry that is still to be said: once said, a sad one stays sad, and is talked to as any other)
    const bool close = mud->mLive && ((mud->mMood == MudMood::eUpset && (mSaidHello || mud->mState / 100 == 8) && mSorries < 3) || (mud->mMood == MudMood::eWired && mCalm));
    s32 minHalf = close ? 1 : 3;
    s32 maxHalf = close ? 3 : 5;
    // (told from across the trap doors, above: a sad one from the next cell, where the sorry, a touch, is heard)
    if (altLine >= 0 && mud->mLive && mud->mMood == MudMood::eUpset && mSorries < 3)
    {
        minHalf = 1;
        maxHalf = 3;
    }
    // (from the next cell where no cell a cell or two away on its floor can be got to: Zulag 5's Mudokon at
    // 812,360, whose floor's other cells are past the gate at 762 that the way in shuts)
    if (!close && abeNode >= 0)
    {
        const s32 line = nav.Nodes()[mudNode].mLine;
        const s32 mudX = nav.Nodes()[mudNode].mX;
        const s32 halfCell = cell / 2;
        std::vector<s32> way;
        if (!nav.FindPath(abeNode, [&nav, line, mudX, halfCell](s32 n)
                          {
                              const NavNode& node = nav.Nodes()[n];
                              const s32 off = std::abs(node.mX - mudX);
                              return node.mLine == line && off >= 3 * halfCell && off <= 5 * halfCell;
                          }, bot.EdgeCostFn(), way))
        {
            minHalf = 2;
            // (AE, saving them all, the Brewery: and from its own cell where no other on its floor can be got to: it hears
            // him from there all the same. Zulag 9's path 17, #2011 at 687,720 in the cell between the open trap door of
            // 625..675 and the shaft's wall at 700, where he lands: "can't get to the Mudokon" each go, s22/brew/z9b72.)
            if (bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && !nav.FindPath(abeNode, [&nav, line, mudX, halfCell](s32 n)
                                                                                                {
                                                                                                    const NavNode& node = nav.Nodes()[n];
                                                                                                    const s32 off = std::abs(node.mX - mudX);
                                                                                                    return node.mLine == line && off >= 2 * halfCell && off <= 5 * halfCell;
                                                                                                }, bot.EdgeCostFn(), way))
            {
                minHalf = 0;
            }
        }
    }
    // (AO: the side and distance AoHelloBlocker found it the nearest from, below)
    const s32 side = mSide != 0 ? mSide : mAoSide;
    if (!bot.IsAe() && mAoHalf != 0 && !close)
    {
        minHalf = mAoHalf;
        maxHalf = mAoHalf;
    }
    // (and he is in place at that cell: two or three cells off it is not the one AoHelloBlocker cleared)
    const bool wrongSide = (abe.mX - (mud->mLive ? mud->mLiveX : mud->CentreX())) * side < 0;
    // (on its screen: it doesn't hear him from the next, however near. With Mudokons to save: the Mines' path 5, a
    // hello said fifty times from 3387 to the one at 3337, the screens parting at 3375.)
    const bool otherScreen = bot.SavesMudokons() && nav.CameraOf(abe.mX, abe.mY - 5) != nav.CameraOf(mud->mLive ? mud->mLiveX : mud->CentreX(), (mud->mLive ? mud->mLiveY : mud->mY2) - 5);
    // (AE, saving them: nor where a drill at work comes down on him while he talks, GoNearMud; from further off if
    // need be, SweepFreeReach)
    // (the cells he can get to from here)
    // (AO too: its meat saws grind him where he stops to talk as AE's drills do, and a hello is heard from anywhere on the
    // Mudokon's screen by the nearest one, Mudokon::LastGameSpeak. RuptureFarms' path 18: #5012 at 6634 told hello from 6684,
    // under the saw of 6666..6691, ground up three times and given up in every full run; from 6609 it is the nearest.)
    std::vector<char> got;
    if (bot.SavesMudokons() && !mRemote && !close && mud->mLive && !mud->mFollowing && abeNode >= 0)
    {
        got.assign(nav.Nodes().size(), 0);
        std::vector<s32> none;
        nav.FindPath(abeNode, [&got](s32 n)
                     {
                         got[n] = 1;
                         return false;
                     }, bot.EdgeCostFn(), none);
        maxHalf = SweepFreeReach(nav, bot.GetWorld(), mudNode, minHalf, maxHalf, mSide, got);
    }
    // (AE, saving them: one with a thing that falls over and over by it, as Bonewerkz' path 3, Annex 7: #12015 at 1649,149
    // between the crates of 1618..1642 and 1671..1695, every 35 frames. Told from a cell clear of them, further off if need
    // be, with the follow me timed for it to come under them just after one lands, below. "Say Hello to the Mudokon, then
    // say Follow me as a crate starts to fall. The Mudokon will pass by after it hits and before the next one comes down.")
    bool fallerBy = false;
    bool pastFaller = false;
    if (bot.IsAe() && bot.SavesMudokons() && !mRemote && !close && mud->mLive && !mud->mFollowing)
    {
        const s32 half = cell / 2;
        fallerBy = GoToTask::FallerBetween(bot.GetWorld(), mud->mLiveX - maxHalf * half - 9, mud->mLiveX + maxHalf * half + 9, mud->mLiveY, mud->mHalf) != nullptr;
        maxHalf = fallerBy ? std::max(maxHalf, 9) : maxHalf;
        // (and from where he is, past it from it, as far as on its screen: not back under it to it. Bonewerkz' path 3, #11007
        // and #11008 told to wait at 2024..2037,159 and he past the crates of 1982..1991 at 1972: he went back to 2011 under them.)
        // (level with it, whatever the graph makes of the floor between: a slam door's cell parts it, as at 1945..1972,159)
        if (std::abs(abe.mY - mud->mLiveY) <= 10 && !otherScreen && GoToTask::FallerBetween(bot.GetWorld(), abe.mX, mud->mLiveX, mud->mLiveY, mud->mHalf) && !GoToTask::UnderFaller(bot.GetWorld(), abe.mX, abe.mY, abe.mHalfScale))
        {
            fallerBy = true;
            pastFaller = true;
            maxHalf = std::max(maxHalf, std::min(30, dx * 2 / cell + 1));
        }
    }
    const bool underFaller = fallerBy && sameFloor && GoToTask::UnderFaller(bot.GetWorld(), abe.mX, abe.mY, abe.mHalfScale);
    const bool underSweep = bot.SavesMudokons() && !mRemote && !close && mud->mLive && !mud->mFollowing && sameFloor && mSweepMoves < 3 && !GoToTask::StandClear(bot.GetWorld(), abe.mX, abe.mY, abe.mHalfScale, 300);
    // (AE, saving them: nor from within reach of a bird portal's doves waiting for the chant, GoNearMud)
    bool byDoves = false;
    if (bot.IsAe() && bot.SavesMudokons() && !mRemote && !close && mud->mLive && !mud->mFollowing && mCloseIns < 6)
    {
        const s32 scale = abe.mHalfScale ? 2 : 1;
        for (const RockAt& doves : bot.GetWorld().mPortalsIdle)
        {
            byDoves = byDoves || (doves.mHalf == abe.mHalfScale && std::abs(abe.mX - doves.mX) * scale < 75 + 2 && std::abs(abe.mY - doves.mY) * scale < 30);
        }
    }
    // (AE, saving them, the Brewery: nor crouched in a tunnel, where he says nothing: GoNearMud)
    const s32 abeAt = bot.AbeNode();
    const bool inTunnel = bot.IsAe() && bot.SavesMudokons() && !mRemote && !close && mud->mLive && !mud->mFollowing && mCloseIns < 6 && RecruitTask::CantSpeakAt(nav, abeAt);
    // (AE, saving them, the Barracks: nor out of cover from the Sligs in the background while a cell in it will do,
    // GoNearMud. Block 1's #6027 of 437,380, told from 462, 3 px out of the cover of 362..473: shot there, and given up.)
    bool zOpen = false;
    if (bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBarracks && !mRemote && !close && mud->mLive && !mud->mFollowing && sameFloor && mCloseIns < 6 &&
        bot.AbeNode() >= 0 && !nav.Nodes()[bot.AbeNode()].mZCover && GoToTask::ZShooterAbout(nav, bot.GetWorld(), abe.mX, abe.mY))
    {
        const s32 line = nav.Nodes()[mudNode].mLine;
        const s32 mudX = nav.Nodes()[mudNode].mX;
        const s32 mudCam = nav.CameraOf(mudX, nav.Nodes()[mudNode].mY - 5);
        for (const NavNode& node : nav.Nodes())
        {
            const s32 ndx = std::abs(node.mX - mudX);
            zOpen = zOpen || (node.mLine == line && ndx * 2 >= minHalf * cell && ndx * 2 <= maxHalf * cell && (node.mX - mudX) * mSide >= 0 && !node.mHazard && node.mZCover &&
                              nav.CameraOf(node.mX, node.mY - 5) == mudCam);
        }
    }
    // (AO, saving them: at the cell AoHelloBlocker found, he is in place: its distance from the Mudokon, in whole cells, is none the
    // 12 px halves above come to)
    const bool aoCell = !bot.IsAe() && bot.SavesMudokons() && mAoHalf != 0 && !close && mAoNode >= 0;
    const bool offDistance = aoCell ? abeNode != mAoNode : (dx * 2 < minHalf * cell || dx * 2 > maxHalf * cell || wrongSide);
    if (!mRemote && ((!sameFloor && !pastFaller && !(aoCell && abeNode == mAoNode)) || offDistance || otherScreen || underSweep || (underFaller && mCloseIns < 6) || byDoves || inTunnel || zOpen))
    {
        mSweepMoves += underSweep ? 1 : 0;
        if (++mCloseIns > 12)
        {
            return TaskStep::Failed("can't get to the Mudokon");
        }
        // UXBs right by it: it would walk onto one coming over, so they are turned off first
        for (const UxbAt& uxb : bot.GetWorld().mUxbs)
        {
            const s32 mudX = mud->mLive ? mud->mLiveX : mud->CentreX();
            if (!uxb.mOff && mDisarms < 3 && uxb.mHalf == mud->mHalf && std::abs(uxb.mY - nav.Nodes()[mudNode].mY) <= 10 && std::abs(uxb.mX - mudX) <= 3 * cell)
            {
                mDisarms++;
                mCloseIns--;
                bot.Log("a UXB at " + std::to_string(uxb.mX) + " is right by the Mudokon: turning it off");
                mDisarm = std::make_unique<DisarmTask>(uxb.mX, uxb.mY, uxb.mHalf);
                return Next(bot, "");
            }
        }
        if (fallerBy && mCloseIns <= 3)
        {
            bot.Log("to Mudokon#" + std::to_string(mMud) + " by a thing that falls: same floor " + std::to_string(sameFloor) + ", past it " + std::to_string(pastFaller) + ", dx " + std::to_string(dx) + " of " +
                    std::to_string(minHalf * cell / 2) + ".." + std::to_string(maxHalf * cell / 2) + (wrongSide ? ", wrong side" : "") + (otherScreen ? ", other screen" : "") + (underFaller ? ", under it" : ""));
        }
        mGo = GoNearMud(nav, bot.GetWorld(), mudNode, minHalf, maxHalf, side, bot.SavesMudokons(), got.empty() ? nullptr : &got, fallerBy, altLine, !bot.IsAe() && mAoHalf != 0 && !close ? mAoNode : -1);
        mGo->SetPullGates(mPullGates);

        return Next(bot, "");
    }
    if (!mud->mLive)
    {
        // Its camera isn't loaded yet, or it has walked off
        if (++mWaits > 30)
        {
            return TaskStep::Failed("the Mudokon isn't there");
        }
        return TaskStep::Do(Prim::Wait(10));
    }

    // (not a word while he is still in a motion of his own: it is not said. The final Zulag: "All o' ya" from wheel
    // 23 as its last turn ended, and the two at their wheels stayed there for the drill.)
    if (!abe.Settled())
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    // (AE, saving them: not from under a thing that falls over and over: out from under it first, the way he came if that
    // is clear. Bonewerkz' path 3, Annex 7: he stopped at 1623,149 under the bone drop of 1613..1623 to tell #12015 at 1649
    // hello and was crushed three times.)
    if (bot.IsAe() && bot.SavesMudokons() && !mRemote && mFallerSteps < 4)
    {
        const s32 cell = NavGraph::GridStep(abe.mHalfScale);
        const s32 scale = abe.mHalfScale ? 2 : 1;
        auto under = [&bot, &abe, scale](s32 x)
        {
            for (const RockAt& r : bot.GetWorld().mFallers)
            {
                if (r.mFallIn >= 0 && r.mHalf == abe.mHalfScale && x + 14 / scale >= r.mBoxX1 && x - 14 / scale <= r.mBoxX2 && r.mY < abe.mY - 60 / scale && abe.mY - r.mY < 700)
                {
                    return true;
                }
            }
            return false;
        };
        if (under(abe.mX))
        {
            const s32 away = mud->mLiveX < abe.mX ? 1 : -1;
            for (const s32 dir : {away, -away})
            {
                for (s32 k = 1; k <= 3; k++)
                {
                    const s32 x = abe.mX + dir * k * cell;
                    const s32 node = nav.NodeAt(x, abe.mY, abe.mHalfScale, 10);
                    if (node >= 0 && std::abs(nav.Nodes()[node].mY - abe.mY) <= 10 && !nav.Nodes()[node].mHazard && !under(nav.Nodes()[node].mX))
                    {
                        mFallerSteps++;
                        bot.Log("under a thing that falls over and over by Mudokon#" + std::to_string(mMud) + ": out from under it to " + std::to_string(nav.Nodes()[node].mX) + " first");
                        return TaskStep::Do(Prim::MoveTo(nav.Nodes()[node].mX, Gait::eWalk));
                    }
                }
            }
        }
    }
    // (AE, saving them: level with it, the other way to it, as then he faces it, Domain::FaceForHello. The Mines' path 4:
    // the blind one of 3437,580 told hello from 3437,720 under it)
    const bool faceLeft = bot.IsAe() && bot.SavesMudokons() && mud->mLiveX == abe.mX ? Domain::FaceForHello(abe.mX, Domain::Hearer{mud->mLiveX, mud->mLiveY, mud->mLiveFacingLeft}) : mud->mLiveX < abe.mX;
    if (abe.mFacingLeft != faceLeft)
    {
        return TaskStep::Do(Prim::Face(faceLeft));
    }
    // A sick one hears nothing until it is cured: chanted at, with the power he has in Necrum once both trials
    // are done (the walkthrough: "Jump through the bird portal and chant to cure your friends"). The chant's rings
    // go out as long as it is held and cure every sick one they reach.
    if (mud->mMood == MudMood::eSick)
    {
        if (mTalks++ == 0)
        {
            bot.Log("Mudokon#" + std::to_string(mMud) + " is sick: chanting to cure it");
        }
        if (mTalks > 40)
        {
            return TaskStep::Failed("the Mudokon stayed sick");
        }
        return TaskStep::Do(Prim::Wait(60, Btn::eChant));
    }
    // Brain_4_ListeningToAbe: it has stood up and waits to be told what to do
    const bool listening = mud->mState / 100 == 4;
    const bool plain = mud->mMood == MudMood::eNormal || (mud->mMood == MudMood::eWired && !mCalm);
    if (plain && !mud->mFollowing)
    {
        // Hello, then nothing more until it listens (that takes it a few seconds), then follow me at once
        if (!listening && mSaidHello && mSinceLine < 220)
        {
            mSinceLine += 6;
            return TaskStep::Do(Prim::Wait(6));
        }
        if (listening && mSaidFollow && mSinceLine < 90)
        {
            mSinceLine += 6;
            return TaskStep::Do(Prim::Wait(6));
        }
        // (AO: one hello is answered by one Mudokon: none while another is alerted (its follower, one that listens, one
        // running for its portal), and only by the nearest to him (Mudokon.cpp: sAlertedMudCount == 0 &&
        // IAmNearestToAbe()). RuptureFarms' path 18: #6014 left following by a rescue given up stood by him at 7558 as he
        // said hello to #6013 at 7483 from 7533, forty times.)
        if (!bot.IsAe() && !listening && mud->mLive)
        {
            bool alerted = false;
            const u32 blocker = AoHelloBlocker(bot.GetWorld(), abe.mX, abe.mY, mMud, &alerted);
            // An alerted one is back at its work once it has stood 150 frames (Brain_10, sub-states 3 and 6): he stands
            // still for that, not a word
            if (blocker != 0 && alerted && mAoReleaseWaits < 600)
            {
                if (mAoReleaseWaits == 0)
                {
                    bot.Log("Mudokon#" + std::to_string(blocker) + " still listens to him: no other answers a hello until it is back at its work, waiting for that");
                }
                mAoReleaseWaits += 6;
                return TaskStep::Do(Prim::Wait(6));
            }
            if (blocker != 0 && !alerted && mAoMoves < 3)
            {
                // (the cells he can get to from here, saving them)
                std::vector<char> reach;
                if (bot.SavesMudokons() && abeNode >= 0)
                {
                    reach.assign(nav.Nodes().size(), 0);
                    reach[abeNode] = 1;
                    std::vector<s32> none;
                    nav.FindPath(abeNode, [&reach](s32 n)
                                 {
                                     reach[n] = 1;
                                     return false;
                                 }, bot.EdgeCostFn(), none);
                }
                const s32 mudX = mud->mLiveX;
                const s32 first = abe.mX >= mudX ? -1 : 1; // the other side of it first
                for (const s32 s : {first, -first})
                {
                    if (mSide != 0 && s != mSide)
                    {
                        continue;
                    }
                    for (const s32 halfCells : {4, 3, 5})
                    {
                        const s32 n = AoHelloCell(nav, bot.GetWorld(), mudNode, mMud, mudX, mud->mLiveY, mud->mHalf, s, halfCells, reach.empty() ? nullptr : &reach);
                        if (n < 0)
                        {
                            continue;
                        }
                        bot.Log("Mudokon#" + std::to_string(blocker == kAoListener ? 0 : blocker) + " is nearer to him than Mudokon#" + std::to_string(mMud) + ": the hello from " +
                                std::to_string(nav.Nodes()[n].mX) + "," + std::to_string(nav.Nodes()[n].mY) + ", where that one is the nearest");
                        mAoMoves++;
                        mAoSide = s;
                        mAoHalf = halfCells;
                        mAoNode = n;
                        mCloseIns = 0;
                        mGo = GoNearMud(nav, bot.GetWorld(), mudNode, halfCells, halfCells, s, bot.SavesMudokons(), nullptr, false, -1, n);
                        return Next(bot, "");
                    }
                }
                {
                    const s32 off = AoHelloCellOff(nav, bot.GetWorld(), mudNode, mMud, mudX, mud->mLiveY, mud->mHalf, reach.empty() ? nullptr : &reach);
                    if (off >= 0)
                    {
                        bot.Log("Mudokon#" + std::to_string(blocker == kAoListener ? 0 : blocker) + " is nearer to him than Mudokon#" + std::to_string(mMud) + " on its floor: the hello from the floor at " +
                                std::to_string(nav.Nodes()[off].mX) + "," + std::to_string(nav.Nodes()[off].mY) + ", where that one is the nearest");
                        mAoMoves++;
                        mAoNode = off;
                        mAoHalf = 1;
                        mCloseIns = 0;
                        mGo = GoNearMud(nav, bot.GetWorld(), mudNode, 0, 0, 0, bot.SavesMudokons(), nullptr, false, -1, off);
                        return Next(bot, "");
                    }
                }
                {
                    std::string where;
                    for (const Entity& e : bot.GetWorld().mEntities)
                    {
                        where += e.mKind == EntityKind::eMudokon && e.mLive && !e.mGone ? " #" + std::to_string(e.mId) + "@" + std::to_string(e.mLiveX) + "," + std::to_string(e.mLiveY) : "";
                    }
                    bot.Log("hello to Mudokon#" + std::to_string(mMud) + " from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": the Mudokons are" + where + ", blocker #" + std::to_string(blocker));
                }
                return TaskStep::Failed("another Mudokon is nearer to him wherever he stands by it: its hello goes to that one", FailWhy::eOther, FailFlag::kOtherMudNearer);
            }
        }
        // At its work it hears a hello only between strokes (Brain_1_Chisle's first states): ducking from a
        // Slig, or getting up, it doesn't
        if (!listening && mud->mState / 100 == 1 && mud->mState % 100 > 2 && mSinceLine < 400)
        {
            mSinceLine += 6;
            return TaskStep::Do(Prim::Wait(6));
        }
        // Not a word until the Slig is off the screen with its back to them, for as long as the answer takes
        if (HoldForSlig(bot, *mud, listening ? 40 : 60, mGo, mHeld, step))
        {
            return step;
        }
        // (AE, saving them: nor while a drill at work is to come down on its way to him in the time it takes. Necrum's
        // path 2, Secret 11: told to follow from 2062,1780, they walked under the drill of 2087..2110 as it came down; "Once
        // the way is clear and the drill raised far enough up")
        if (bot.IsAe() && bot.SavesMudokons() && mud->mLive && !mRemote && std::abs(abe.mY - mud->mLiveY) <= 10 && mSweepHeld < 2000)
        {
            const s32 step2 = NavGraph::GridStep(mud->mHalf);
            const s32 dir = abe.mX > mud->mLiveX ? 1 : -1;
            bool clear = true;
            for (s32 x = mud->mLiveX; clear && (abe.mX - x) * dir > 0; x += dir * step2)
            {
                clear = GoToTask::StandClear(bot.GetWorld(), x, mud->mLiveY, mud->mHalf, listening ? 200 : 300);
            }
            if (!clear)
            {
                if (mSweepHeld == 0)
                {
                    bot.Log("a drill is to come down on the Mudokon's way to him: waiting until it is up and out of the way");
                }
                mSweepHeld += 6;
                return TaskStep::Do(Prim::Wait(6));
            }
        }
        // (AE, saving them: from a ledge over its floor too, where HoldForSlig leaves him be, a line at a time: with its
        // answer some 25 frames on, 30 of quiet will do, and a hello is listened to for 540 frames, so the follow me can
        // wait for the next time the Slig is off the screen. A Slig shoots a Mudokon that speaks on Abe's screen with
        // it facing it, wherever it is on its floor (Slig::Brain_Walking). The Mines' path 5: talked to from the ledge
        // of 2312,620, #9000 at 2487 was shot by Slig 8000 from 2587 for its answer to the follow me.)
        if (mRemote && bot.IsAe() && bot.SavesMudokons())
        {
            const s32 mudY = mud->mLive ? mud->mLiveY : mud->mY2;
            if (std::abs(abe.mY - mudY) > 45 && bot.QuietForWord(mudY, mud->mHalf) < (listening ? 53 : 95))
            {
                // (no count of frames ever opens this gate: the word is spoken in a window, or the errand fails with its cause. The Mines' path 5,
                // two Sligs awake: the 6,000 frames ran out with the Slig facing the Mudokon and it was shot for its answer.)
                if ((mHeld += 2) >= 4000)
                {
                    return TaskStep::Failed("no quiet for a word to the Mudokon on its floor: the Sligs never away for " + std::to_string(mHeld) + " frames", FailWhy::eOther, FailFlag::kNoWindow);
                }
                return TaskStep::Do(Prim::Wait(2));
            }
        }
        // (AE, saving them: the follow me when a thing that falls over and over is between it and him, timed for it to come
        // under that just after it lands. Measured at Bonewerkz' path 3, #12015 at 1649,149 told from 1597 with the crates of
        // 1618..1642 between: begun 4 to 16 frames before a crate lands it passed under unhurt, sooner or later it was
        // crushed. From further off it is that much sooner, at 1.5 a frame.)
        if (listening && bot.IsAe() && bot.SavesMudokons() && !mRemote && mud->mLive && std::abs(abe.mY - mud->mLiveY) <= 10)
        {
            const RockAt* r = GoToTask::FallerBetween(bot.GetWorld(), abe.mX, mud->mLiveX, mud->mLiveY, mud->mHalf);
            // (where it waits up top: seen there, not first seen on its way down)
            if (r && r->mFallIn > 0)
            {
                mFallerTop = r->mY;
            }
            if (r && mFallerTop < 0 && mFallerLearnWaits < 600)
            {
                mFallerLearnWaits++;
                return TaskStep::Do(Prim::Wait(1));
            }
            if (r)
            {
                // (it set off 49 frames after the follow me at #11007, 43 at #12015: told when it comes past them all
                // between their landings either way. Given up on finding that after a while: the middle of it only.)
                // (and the others that hear it with it: #11008 beside #11007 comes too)
                bool clear = true;
                bool middle = mFallerTalkWaits >= 300;
                for (const Entity& e : bot.GetWorld().mEntities)
                {
                    if (e.mKind == EntityKind::eMudokon && e.mLive && (e.mId == mMud || (!e.mFollowing && e.mState / 100 == 4 && e.mHalf == mud->mHalf && std::abs(e.mLiveY - mud->mLiveY) <= 10 && std::abs(e.mLiveX - mud->mLiveX) < 60)))
                    {
                        clear = clear && GoToTask::FollowMeClear(bot.GetWorld(), e.mLiveX, e.mLiveY, abe.mX, e.mHalf, mFallerTop, 41, 51);
                        middle = middle && GoToTask::FollowMeClear(bot.GetWorld(), e.mLiveX, e.mLiveY, abe.mX, e.mHalf, mFallerTop, 44, 48);
                    }
                }
                if (mFallerTalkWaits % 20 == 1)
                {
                    bot.Log("(timed follow me: lands in " + std::to_string(GoToTask::FramesToSmash(*r, mFallerTop, mud->mLiveY)) + ", top " + std::to_string(mFallerTop) + ", in " + std::to_string(r->mFallIn) + ", y " + std::to_string(r->mY) + ")");
                }
                if ((mFallerTalkWaits < 80 || (!clear && !middle)) && mFallerTalkWaits < 600)
                {
                    if (mFallerTalkWaits++ == 0)
                    {
                        bot.Log("a thing that falls between Mudokon#" + std::to_string(mMud) + " and him: the follow me timed to pass it between landings");
                    }
                    return TaskStep::Do(Prim::Wait(1));
                }
                bot.Log("(timed follow me: " + std::string(clear ? "clear" : middle ? "clear for the middle" : "not clear, waited long enough") + ", lands in " + std::to_string(GoToTask::FramesToSmash(*r, mFallerTop, mud->mLiveY)) + ")");
            }
        }
        // (AE, saving them, the Brewery: another blind Mudokon that listens hears the follow me too, from anywhere on the
        // screen, and walks the way of it on its own floor, over the edge if it has one. Zulag 7: #3003 left at 1537,1500
        // by the lift's foot heard it from 1737,1420 up top and walked into the shaft, down to the Slogs; that came after
        // the last checkpoint, so every try died again.)
        // (protects Mudokons)
        if (listening && bot.IsAe() && bot.SavesMudokons())
        {
            if (const u32 off = BlindListenerOffFloor(nav, bot.GetWorld(), mMud, abe.mX, abe.mY))
            {
                const Entity* e = bot.GetWorld().Find(off);
                return TaskStep::Failed("blind Mudokon#" + std::to_string(off) + " at " + std::to_string(e->mLiveX) + "," + std::to_string(e->mLiveY) +
                                        " listens on another floor of this screen and would walk off it to the follow me: not said");
            }
        }
        if (++mTalks > (bot.IsAe() ? 40 : 8))
        {
            return TaskStep::Failed("the Mudokon won't follow");
        }
        bot.Log("talk to Mudokon#" + std::to_string(mMud) + " at " + std::to_string(mud->mLiveX) + (listening ? ": follow me" : ": hello") + " state " + std::to_string(mud->mState));
        mSinceLine = 0;
        mSaidHello = !listening;
        mSaidFollow = listening;
        // (the timed follow me counts from this hello: one counted on from an earlier one came 43 frames after it, and
        // #12015 set off late and was crushed)
        if (!listening)
        {
            mFallerTalkWaits = 0;
        }
        return TaskStep::Do(Prim::Press(listening ? bot.SpeakFollow() : (mAll ? bot.SpeakAll() : bot.SpeakHello()), 6));
    }

    if (HoldForSlig(bot, *mud, mSaidHello ? 45 : 130, mGo, mHeld, step))
    {
        return step;
    }
    if (++mTalks > 40)
    {
        return TaskStep::Failed("the Mudokon won't follow");
    }
    // Every line gets a pause for the answer
    // (AE, saving them: with the Sligs of the background timed, ZHoldForTalk, one line a walk out of the cover, the pause
    // waited out back in it: a hello, its answer and a sorry don't fit in one turn of their backs. Bonewerkz' Secret 22,
    // the Mudokon of 562: shot as Abe walked back from his sorry, s22/var/d19.)
    if (mTalks % 2 == 0 && bot.IsAe() && bot.SavesMudokons() && mZTalkFrom != 0 && abe.mFrame - mZLineAt >= 40)
    {
        ++mTalks;
    }
    if (mTalks % 2 == 0)
    {
        return TaskStep::Do(Prim::Wait(40));
    }
    // (AE, saving them, Zulag 1: an angry worker at its lever stops pulling it once talked to, and whatever trap doors
    // the lever works, through a timer, stay as they are then: talked to just after they have shut. #4005 at 1762,360,
    // whose lever (switch 166) turns the doors of switch 167 at 1625..1825 over: told as they had opened, they were open
    // for good, and the way back over them was hopped into the hole 300 times.)
    if (bot.IsAe() && bot.SavesMudokons() && mud->mState / 100 == 8 && mDoorsShutWaits < 600)
    {
        const s32 mudX = mud->mLive ? mud->mLiveX : mud->CentreX();
        const s32 mudY = mud->mLive ? mud->mLiveY : mud->mY2;
        for (const auto& door : RecruitTask::WorkerTrapDoors(nav, bot.GetWorld(), mudX, mudY))
        {
            {
                const NavFeature& f = *door.second;
                const s32 leverSwitch = door.first;
                s32 since = 100000;
                bot.SwitchCycles(f.mSwitch, &since);
                const bool shut = bot.GetWorld().Switch(f.mSwitch) == (f.mStartClosed ? 0 : 1);
                // (AE, saving them, Zulag 1: and not with the doors open, nor with the lever pulled since they last turned over:
                // the timer turns them over again after that. Seed 1 with the path 2 work: told with no turn over for 200
                // frames, the doors of 167 were open for good, and the way back over them to #2000 was hopped into the hole
                // twenty times, #2000 and #4005 not had on that visit.)
                s32 leverSince = 100000;
                bot.SwitchCycles(leverSwitch, &leverSince);
                const bool pending = leverSince < since;
                if ((since < 200 && !(shut && since < 25)) || !shut || (pending && leverSince < 200))
                {
                    if (mDoorsShutWaits == 0)
                    {
                        bot.Log("the trap doors of switch " + std::to_string(f.mSwitch) + " go with Mudokon#" + std::to_string(mMud) + "'s lever: talked to just after they shut");
                    }
                    mDoorsShutWaits++;
                    mTalks--;
                    return TaskStep::Do(Prim::Wait(1));
                }
            }
        }
    }
    bot.Log("talk to Mudokon#" + std::to_string(mMud) + " at " + std::to_string(mud->mLiveX) + " mood " + std::to_string(static_cast<s32>(mud->mMood)) + (mud->mFollowing ? " following" : "") + " state " + std::to_string(mud->mState));
    mZLineAt = abe.mFrame;
    // (hello until it listens: a sorry is heard only then. The final Zulag's at 1562,980, "Say 'Hi' and 'Sorry' to
    // the Mudokon, then get him to follow you": told sorry as it scrubbed, for 1200 frames.)
    // (not an angry one at its lever, Brain_8_AngryWorker: that hears nothing but sorry. The final Zulag's at
    // 1262,1500, the lever of the trap door of 16.)
    const bool angry = mud->mState / 100 == 8;
    if (!listening && !mud->mFollowing && !angry)
    {
        mSaidHello = true;
        return TaskStep::Do(Prim::Press(bot.SpeakHello(), 6));
    }
    // (AE, saving them: a sorry is a touch, heard by the Mudokon one cell ahead of him and no other, Abe's Motion_63_Sorry:
    // up to it first. The Barracks' Block 0, #15006 at 62,360: told sorry from 112 three times and it stayed sad, and it
    // never followed.)
    const s32 sorryCell = NavGraph::GridStep(mud->mHalf);
    if (mud->mMood == MudMood::eUpset && mSorries < 3 && bot.IsAe() && bot.SavesMudokons() && mud->mLive && std::abs(abe.mY - mud->mLiveY) <= 10 &&
        std::abs(abe.mX - mud->mLiveX) > sorryCell + 6 && mSorryWalks < 3)
    {
        mSorryWalks++;
        bot.Log("Mudokon#" + std::to_string(mMud) + " is sad: up to a cell from it at " + std::to_string(mud->mLiveX) + " for the sorry");
        return TaskStep::Do(Prim::MoveTo(mud->mLiveX + (abe.mX > mud->mLiveX ? sorryCell : -sorryCell), Gait::eWalk));
    }
    if (mud->mMood == MudMood::eUpset && mSorries++ < 3)
    {
        return TaskStep::Do(Prim::Press(bot.SpeakSorry(), 6));
    }
    if (mud->mMood == MudMood::eWired && mCalm)
    {
        // (a slap counts as landed by the target's own state only: pressed, and it is wired still with another Mudokon in its cell now, it
        // landed on that one and is not "the gas is still on it". Mines 1: both followers came to rest on one cell, three slaps all on #21005.)
        // (not stood with another: the slap lands on the first of them in the cell ahead (Abe::Motion_62_Punch). Two cells on, and a wait for the
        // runners to settle again, a few times: slapped when they stand apart.)
        const SlapWhat slapWhat = SlapChoice(Domain::SlapLandsOnAnother(bot.GetWorld(), *mud), mSlapPressed, mSlaps, mShareSteps);
        // (the walks back to the right cell by it after a step apart are not tries at getting to it)
        mCloseIns = slapWhat == SlapWhat::eStepApart || slapWhat == SlapWhat::eSettle ? 0 : mCloseIns;
        switch (slapWhat)
        {
            case SlapWhat::eStepApart:
            {
                bot.Log("Mudokon#" + std::to_string(mMud) + " stands in one cell with another: two cells on, for them to settle apart");
                s32 away = abe.mX < mud->mLiveX ? -1 : 1;
                // (away from a sleeping Slig of his floor first: the runners come after him, and one within 6 cells of it wakes it. Mines 1's
                // two followers at 4662 with the Slig of 4312 the other way: stepped on towards it, they were at 4462 in the end.)
                {
                    s32 sligX = 0;
                    if (SleeperBy(bot.GetWorld(), abe.mX - 4 * NavGraph::GridStep(mud->mHalf), abe.mY, mud->mHalf, 2 * kStoppingCells + 8, sligX) ||
                        SleeperBy(bot.GetWorld(), abe.mX + 4 * NavGraph::GridStep(mud->mHalf), abe.mY, mud->mHalf, 2 * kStoppingCells + 8, sligX))
                    {
                        away = sligX < abe.mX ? 1 : -1;
                    }
                }
                return TaskStep::Do(Prim::MoveTo(abe.mX + away * 2 * NavGraph::GridStep(mud->mHalf), Gait::eWalk));
            }
            case SlapWhat::eSettle:
                return TaskStep::Do(Prim::Wait(25));
            case SlapWhat::eGiveUpShared:
                return TaskStep::Failed("another Mudokon stands with it: the slap would land on that one");
            case SlapWhat::eGiveUpWired:
                return TaskStep::Failed("the Mudokon stays wired");
            case SlapWhat::eSlap:
                break;
        }
        return TaskStep::Do(Prim::Press(bot.SpeakSlap(), 6));
    }
    mSaidHello = false;
    return TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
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

} // namespace BotAe
