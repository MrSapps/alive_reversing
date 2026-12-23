#include <cmath>
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"
#include "ScrabWary.hpp"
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

ScrabWaryTask::~ScrabWaryTask()
{
    if (mKept)
    {
        mKept->KeepTo({});
    }
}

std::vector<Domain::LooseScrab> ScrabWaryTask::Scrabs(const World& world, bool waitingOnly)
{
    std::vector<Domain::LooseScrab> scrabs = Domain::LooseScrabs(world, true);
    if (!waitingOnly)
    {
        const std::vector<Domain::LooseScrab> atOnce = Domain::LooseScrabs(world, false);
        scrabs.insert(scrabs.end(), atOnce.begin(), atOnce.end());
    }
    return scrabs;
}

// AO: an enemy stopper between a Scrab and a cell that stops it going that way, the cell past what it reaches from
// where it stops. At a run it looks two cells ahead for one and pulls up, skidding on some 75 (Scrab's
// Brain_ChasingEnemy), and stood there it kicks what is a cell from it. The Scrabanian Temple's path 2: the Scrab
// that ran at him from 1364 stopped at 1489, in the stopper at 1479..1553, and killed him at 1514; at the lever
// at 1589 it stood and shrieked.
static bool StopperBetween(const World& world, s32 scrabX, s32 x, s32 y, bool half)
{
    const s32 scale = half ? 2 : 1;
    for (const std::array<s32, 5>& s : world.mEnemyStoppers)
    {
        if (std::abs(s[2] - y) * scale > 30 || world.Switch(s[4]) != 0)
        {
            continue;
        }
        // (the same in the background: there it pulled up just short of the stopper at 1315..1353 and had him at 1321
        // as it skidded, the Scrabanian Temple's path 9)
        (void)scale;
        if ((s[3] == 1 || s[3] == 2) && scrabX < s[0] && x > s[0] + 50)
        {
            return true;
        }
        if ((s[3] == 0 || s[3] == 2) && scrabX > s[1] && x < s[1] - 50)
        {
            return true;
        }
    }
    return false;
}

std::vector<char> ScrabWaryTask::Hot(const Bot& bot, bool waitingOnly)
{
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const std::vector<Domain::LooseScrab> scrabs = Scrabs(world, waitingOnly);
    std::vector<char> hot(nav.Nodes().size(), 0);
    for (std::size_t i = 0; i < nav.Nodes().size() && !scrabs.empty(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        for (const Domain::LooseScrab& scrab : scrabs)
        {
            if (scrab.mHalf == n.mHalf && std::abs(scrab.mY - n.mY) * (n.mHalf ? 2 : 1) <= 30 && !Domain::GateBetween(nav, world, scrab.mX, n.mX, n.mY, n.mHalf) && !Domain::WallBetween(nav, scrab.mX, n.mX, n.mY, n.mHalf) &&
                !(!bot.IsAe() && StopperBetween(world, scrab.mX, n.mX, n.mY, n.mHalf)))
            {
                hot[i] = 1;
            }
        }
    }
    return hot;
}

// AO: the go for the race along a floor of several screens (Stock Yards 6's lower floor, Secret A), from where the Scrab is. Measured by the bot's own
// stint (sy6h/g3_*): the go with the Scrab at 1514 walking left away from the landing at 1489 (it was at 1464 as he landed, and ran after him 16
// frames later) won, the run to the ledge at 5635 with the Scrab one pixel under him; with it at 1555 (it came by the landing as he did: dead on
// it) and with it at the wall at 1314 turning (it ran at him from there) he was dead before the first screen was out. So: where it will be as he lands
// (it walks its beat at about 2.2 px a frame), it is to be past the landing, walking away from it, by a cell, and a good way from the end of its
// beat, where it turns (the walk away goes on until after it has seen him).
// AO: a Scrab on its beat, walking on (World's motion: 102 walk, 110 the stand into one): not standing, not one that howls (26, it has seen him) or runs or feeds
bool ScrabWaryTask::Patrols(s32 motion)
{
    return motion == 102 || motion == 110;
}

bool ScrabWaryTask::RaceGo(s32 scrabX, bool scrabWalksLeft, bool abeRunsRight, bool moving, s32 beatEnd, s32 landingX, s32 framesToLand, s32* gapAtLanding)
{
    static const s32 kWalk10 = 22;
    static const s32 kPastLanding = 20;
    static const s32 kFromEnd = 40;
    const s32 dir = scrabWalksLeft ? -1 : 1;
    const s32 at = scrabX + dir * kWalk10 * framesToLand / 10;
    // (positive: the landing is on the side it walks away from, by that much)
    const s32 gap = (landingX - at) * -dir;
    if (gapAtLanding)
    {
        *gapAtLanding = gap;
    }
    // (it walks the way he does not run, and is behind him: one that walks along with him, or ahead of him, is run past or at)
    if (!moving || scrabWalksLeft != abeRunsRight || gap < kPastLanding)
    {
        return false;
    }
    return (at - beatEnd) * -dir >= kFromEnd;
}

// (the frames until RaceGo will say go, the Scrab walking on as it does: -1 when it is not in the next maxFrames. The word to the Mudokon is begun that many
// frames short of it: hello and follow me are about 58 frames, and the Mudokon forgets the word after 150 idle ones. g4: begun 70 short, "follow me" said 38 before the go.)
s32 ScrabWaryTask::FramesToGo(s32 scrabX, bool scrabWalksLeft, bool abeRunsRight, bool moving, s32 beatEnd, s32 landingX, s32 framesToLand, s32 maxFrames)
{
    if (!moving)
    {
        return -1;
    }
    const s32 dir = scrabWalksLeft ? -1 : 1;
    for (s32 t = 0; t <= maxFrames; t++)
    {
        if (RaceGo(scrabX + dir * 22 * t / 10, scrabWalksLeft, abeRunsRight, moving, beatEnd, landingX, framesToLand))
        {
            return t;
        }
    }
    return -1;
}

bool ScrabWaryTask::WantsLure(s32 screenChanges, s32 framesOnFloor, bool scrabSeen, bool scrabKnown, bool onALedge, s32 lureState)
{
    return lureState == 0 && screenChanges >= kLongFloorScreens && framesOnFloor >= kLongFloorFrames && !scrabSeen && scrabKnown && onALedge;
}

bool ScrabWaryTask::StaysOnTheFloor(bool curOnIt, bool targetOnIt, bool endsInAPortalOnIt)
{
    return !curOnIt && (targetOnIt || endsInAPortalOnIt);
}

bool ScrabWaryTask::LeavesTheFloorOfATarget(bool targetOnItAndHeComesOntoIt, bool fromOnIt, bool toOnIt, bool byAPortal)
{
    // (the portal that ends the way is the way off it, not a leaving of it)
    return targetOnItAndHeComesOntoIt && fromOnIt && !toOnIt && !byAPortal;
}

bool ScrabWaryTask::UsesChase(s32 screenChanges, s32 framesOnFloor, bool scrabSeenOnHisScreen)
{
    // (a floor along which the stint goes over two gaps between screens at least: the gap puts him and the Scrab over it in the frame, each screen is a stretch of its own)
    return screenChanges >= kLongFloorScreens && framesOnFloor >= kLongFloorFrames && scrabSeenOnHisScreen;
}

// AO: the stint's own walk runs to its target cell: a portal on the way is the plan's next step, not part of it (the Scrabanian Temple's path 8: the
// way back to the right ledge went out by the exit portal at 1489, the way to another area, and was lost there), unless it comes out at the target's x
bool ScrabWaryTask::BansPortalEdge(bool isAe, EdgeKind kind, s32 destX, s32 targetX)
{
    return !isAe && kind == EdgeKind::ePortal && destX != targetX;
}

// AO: with a Scrab's beat deciding the go (between two refuges) the go moment comes round every beat: no going anyway, and so no giving the
// round up for want of frames to spare, before three times the usual wait
bool ScrabWaryTask::BeatAllowsGoAnyway(bool beatDecides, s32 waits, s32 goAnywayAfter)
{
    return !beatDecides || waits >= goAnywayAfter;
}

// AO: once set out over a Scrab's floor the jumps are chained at a run: no stop between them to stand for it
bool ScrabWaryTask::HurryOnTheFloor(bool isAe, bool going, s32 wentAt)
{
    return going && !isAe && wentAt != 0;
}

// AO: the go moment for a Scrab behind him that walks its beat away from where he is going: it is seen as he lands, and it goes on to the
// end of its floor, turns there (12 frames) and stands a while (16) before it runs at him (measured, the Scrabanian Temple's path 8,
// Secret C: landed with it 19 short of the wall at 1614, it ran 36 frames on; landed with it nearer the middle it turned at once and
// was on him at the far ledge). So he sets off when it will be just short of its floor's far end as he lands (a drop takes some 29
// frames, it walks 2.4 a frame), not before and not much after.
// A hop down that lands on the take-off cell of the running jump after it begins that jump from a stand, a cell from the edge, and falls
// short into the gap. The fall off the same edge that lands further out leaves the run-up. Measured, the Scrabanian Temple's path 8: hop
// 1564,694 -> 1464,795 then the jump over 1373..1453: dead at 1382,912; down to 1514 and run, across. Returns the fall edge or -1.
s32 ScrabWaryTask::FallInsteadOfHop(const NavGraph& nav, const std::vector<s32>& path, const std::vector<char>& hot)
{
    if (path.size() < 2 || nav.Edges()[path[0]].mKind != EdgeKind::eHop || nav.Edges()[path[1]].mKind != EdgeKind::eRunJump)
    {
        return -1;
    }
    const NavEdge& hop = nav.Edges()[path[0]];
    const NavNode& from = nav.Nodes()[hop.mFrom];
    for (s32 k = from.mFirstEdge; k < from.mFirstEdge + from.mEdgeCount; k++)
    {
        const NavEdge& fall = nav.Edges()[k];
        if (fall.mKind == EdgeKind::eFall && fall.mLeft == hop.mLeft && hot[fall.mTo] && fall.mTo != hop.mTo)
        {
            return k;
        }
    }
    return -1;
}

// The far end of the floor a stint lands on, away from the goal. A wall across the floor stops a Scrab 14 short: it turned at 1614 under
// the wall at 1628.
s32 ScrabWaryTask::FloorEnd(const NavGraph& nav, const NavNode& land, const std::vector<char>& hot, s32 dir)
{
    s32 end = land.mX;
    for (const NavNode& n : nav.Nodes())
    {
        if (n.mLine == land.mLine && hot[static_cast<std::size_t>(&n - nav.Nodes().data())] && (n.mX - end) * -dir > 0)
        {
            end = n.mX;
        }
    }
    for (const NavLine& line : nav.Input().mLines)
    {
        const bool wall = land.mHalf ? (line.mType == 5 || line.mType == 6) : (line.mType == 1 || line.mType == 2);
        if (wall && line.mX1 == line.mX2 && (line.mX1 - land.mX) * -dir > 0 && (line.mX1 - end) * -dir <= 0 && std::min(line.mY1, line.mY2) <= land.mY - 20 && std::max(line.mY1, line.mY2) >= land.mY - 5)
        {
            end = line.mX1 + dir * 14;
        }
    }
    return end;
}

// Whether the Scrab's beat on the floor is short enough for its walk to time the go: no more than a Scrab walks (2.4 a frame) while he is
// on the floor. On a long one, the Scrabanian Temple's floor to the bells, the sum of the frames to spare is what counts.
bool ScrabWaryTask::ShortBeat(s32 floorLength, s32 frames)
{
    return floorLength * 5 <= frames * 12;
}

bool ScrabWaryTask::GoMoment(const Bot& bot, const NavEdge& first, const std::vector<char>& hot, s32 goalX, std::string* note, s32 window, s32 low, bool turning)
{
    const NavGraph& nav = bot.Nav();
    const NavNode& land = nav.Nodes()[first.mTo];
    const s32 dir = goalX < land.mX ? -1 : 1;
    const s32 end = FloorEnd(nav, land, hot, dir);
    const ScrabAt* only = nullptr;
    for (const ScrabAt& scrab : bot.GetWorld().mScrabs)
    {
        if (scrab.mPossessed || scrab.mFighting || scrab.mHalf != land.mHalf || std::abs(scrab.mY - land.mY) > 30)
        {
            continue;
        }
        // (one of this floor's line)
        const s32 on = nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
        if (on < 0 || nav.Nodes()[static_cast<std::size_t>(on)].mLine != land.mLine)
        {
            continue;
        }
        if (only)
        {
            return false;
        }
        only = &scrab;
    }
    // (turning or standing at the near end of its beat, for the word that comes before the go: Scrab motions 104 and 0)
    const bool motionOk = turning ? only && (only->mMotion == 104 || only->mMotion == 0) : only && only->mMotion == 102 && only->mFacesLeft == (dir > 0);
    if (!only || !motionOk || (only->mX - land.mX) * dir >= 0)
    {
        return false;
    }
    const s32 fall = first.mKind == EdgeKind::eHoistDown ? 45 : 24;
    const s32 left = std::abs(end - only->mX) - fall * 12 / 5;
    if (note)
    {
        *note = " (the Scrab behind him at " + std::to_string(only->mX) + " walking away, " + std::to_string(left) + " short of the end of its floor as he lands)";
    }
    return left >= low && left <= window;
}

bool ScrabWaryTask::ChantOpens(const World& world, const NavGraph& nav, const NavFeature& portal, const AbeState& abe, bool half)
{
    return !Domain::AoDovesScared(abe.mX, abe.mY, portal.mX1, portal.mY2, half) && !GoToTask::DovesGone(world, nav, portal, abe);
}

bool ScrabWaryTask::OpenPortalStep(Bot& bot, const std::vector<char>& hot, TaskStep& out)
{
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (bot.IsAe() || mPortalChants >= 40)
    {
        return false;
    }
    const bool restless = mPortalChants == 0 && !(abe.Settled() && abe.mMove == Move::eIdle);
    const s32 here = nav.CameraOf(abe.mX, abe.mY - 5);
    for (const NavEdge& e : nav.Edges())
    {
        if (e.mKind != EdgeKind::ePortal || e.mFeature < 0 || !hot[static_cast<std::size_t>(e.mFrom)])
        {
            continue;
        }
        const NavFeature& portal = nav.Input().mFeatures[static_cast<std::size_t>(e.mFeature)];
        const s32 px = (portal.mX1 + portal.mX2) / 2;
        if (nav.CameraOf(px, portal.mY2 - 5) != here || !ChantOpens(bot.GetWorld(), nav, portal, abe, nav.Nodes()[static_cast<std::size_t>(e.mFrom)].mHalf))
        {
            continue;
        }
        bool open = false;
        for (const RockAt& at : bot.GetWorld().mPortalsOpen)
        {
            open = open || (std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 120);
        }
        if (open)
        {
            continue;
        }
        if (restless)
        {
            // (just landed, or still on his feet from the last step: the go is not taken before the chant, the Scrab's moment may be there now)
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        if (mPortalChants++ == 0)
        {
            bot.Log("chanting open the bird portal at " + std::to_string(px) + " before the Scrab is drawn onto its floor");
        }
        out = TaskStep::Do(Prim::Wait(20, Btn::eChant));
        return true;
    }
    return false;
}

// AO: the tease (see ScrabWaryTask::mTease): the Scrab's motions are 100 + its own: 3 runs, 5 the slide that stops its run, 11 sets off
// at a run, 13 and 14 the running jump over a gap
bool ScrabWaryTask::TeaseStep(Bot& bot, TaskStep& out)
{
    const AbeState& abe = bot.Abe();
    const u32 now = abe.mFrame;
    const ScrabAt* scrab = nullptr;
    for (const ScrabAt& s : bot.GetWorld().mScrabs)
    {
        scrab = s.mId == mTeaseId ? &s : scrab;
    }
    if (mTease == 1)
    {
        if (abe.mMove == Move::eHang)
        {
            mTease = 2;
            mTeaseFrom = now;
            mTeaseRunAt = 0;
            bot.Log("hung from the ledge over the Scrab's floor to draw it over to his side");
        }
        else if (abe.Settled() && abe.mMove == Move::eIdle && ++mTeaseTries <= 4)
        {
            out = TaskStep::Do(Prim::Press(Btn::eDown, 12));
            return true;
        }
        else if (!abe.Settled() || abe.mMove != Move::eIdle)
        {
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        else
        {
            mTease = -1;
            return false;
        }
    }
    if (mTease == 2)
    {
        if (abe.mMove != Move::eHang)
        {
            // (dropped, or up already)
            mTease = -1;
            return false;
        }
        const bool runs = scrab && (scrab->mMotion == 103 || scrab->mMotion == 111 || scrab->mMotion == 113 || scrab->mMotion == 114);
        if (runs && mTeaseRunAt == 0)
        {
            mTeaseRunAt = now;
        }
        else if (!runs)
        {
            mTeaseRunAt = 0;
        }
        // (measured: seen from 250 off, set off 12 frames on, over the gap and on him 26 after, the pull up takes some 26: pulled up 6 or 18
        // frames into its run it ran on under him, 0 frames into it it stayed on its own side. As soon as it runs, then.)
        if (runs)
        {
            bot.Log("the Scrab is running at him: up");
            mTease = 3;
            mTeaseTries = 0;
        }
        else if (now > mTeaseFrom + 500)
        {
            bot.Log("the Scrab did not come for him: up again");
            mTease = 3;
            mTeaseTries = 0;
        }
        else
        {
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
    }
    if (mTease == 3)
    {
        if (abe.mMove == Move::eHang && ++mTeaseTries <= 6)
        {
            out = TaskStep::Do(Prim::Press(Btn::eUp, 20));
            return true;
        }
        if (!abe.Settled())
        {
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        mTease = -1;
        bot.Log("up again: the Scrab is " + std::string(scrab ? "at " + std::to_string(scrab->mX) : "off") + ", it is waited for from here");
    }
    return false;
}

// (AO: how long a wait with no moment goes on before he goes anyway: a little longer with each death, so that a try
// gone back to is not the same one again. The Scrabanian Temple's path 6, past the Scrab of the floor at 796 to the bells:
// each try waited as long from the same moment and died where the last did.)
s32 ScrabWaryTask::GoAnywayAfter(const Bot& bot)
{
    return 300 + bot.Deaths() % 5 * 47;
}

// Where the way along the floor he lands on leads to: the last place on it, not the end of the whole way (a portal's far side is another
// screen, and the Scrab is behind or ahead of him by where the portal is, not where it comes out)
s32 ScrabWaryTask::GoalOnFloor(const NavGraph& nav, const std::vector<s32>& path, const NavNode& land, s32 target)
{
    s32 goal = nav.Nodes()[static_cast<std::size_t>(target)].mX;
    bool any = false;
    for (std::size_t i = 1; i < path.size(); i++)
    {
        const NavNode& from = nav.Nodes()[nav.Edges()[path[i]].mFrom];
        if (from.mLine != land.mLine || from.mHalf != land.mHalf)
        {
            break;
        }
        goal = from.mX;
        any = true;
        const NavEdge& step = nav.Edges()[path[i]];
        if (step.mKind == EdgeKind::ePortal && step.mFeature >= 0)
        {
            // (a portal is stepped into where it stands, which may be some way off the cell the edge starts from)
            const NavFeature& portal = nav.Input().mFeatures[static_cast<std::size_t>(step.mFeature)];
            goal = (portal.mX1 + portal.mX2) / 2;
            break;
        }
        const NavNode& to = nav.Nodes()[nav.Edges()[path[i]].mTo];
        if (to.mLine == land.mLine && to.mHalf == land.mHalf)
        {
            goal = to.mX;
        }
    }
    // (the way leaves the landing's cell at once, a running jump or a hop from it: no place along the floor, the end of the whole way tells the side)
    return any && goal != land.mX ? goal : nav.Nodes()[static_cast<std::size_t>(target)].mX;
}

} // namespace BotAe
