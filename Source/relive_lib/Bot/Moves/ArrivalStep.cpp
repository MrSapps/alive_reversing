#include <cmath>
#include "../Actions/TaskBase.hpp"
#include "Throw.hpp"
#include "../Actions/Items/BlowMine.hpp"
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

namespace Bot {

bool GoToTask::PastDrills(const World& world, s32 x, s32 footY, s32 ledgeY, bool half, bool unknownHits, s32 frames)
{
    const s32 tall = half ? 30 : 60;
    bool any = false;
    for (const SweepAt& sweep : world.mSweeps)
    {
        if (sweep.mHalf != half)
        {
            continue;
        }
        any = true;
        if (sweep.Hits(0, frames > 0 ? frames : kHoistPastDrill, x - 12, ledgeY - tall, x + 12, footY))
        {
            return true;
        }
    }
    // (one that is known of by the map and not seen: not gone up under)
    return unknownHits && !any;
}

bool GoToTask::DormantDrillOver(const World& world, s32 x, s32 y, bool half)
{
    const s32 tall = half ? 30 : 60;
    for (const Entity& e : world.mEntities)
    {
        // (a cell either side of one that comes down: he was had at 2512, a cell short of the one at 2525..2549)
        const s32 reach = e.mX2 - e.mX1 > e.mY2 - e.mY1 ? 20 : (half ? 13 : 26);
        // (one that a switch turns: mInputs[0] is 1 for those)
        if (e.mKind == EntityKind::eDrill && e.mHalf == half && e.mInputs[0] == 1 && e.mSwitch > 1 && x >= e.mX1 - reach && x <= e.mX2 + reach && y - tall <= e.mY2 && y >= e.mY1 && !world.SweepLive(e))
        {
            return true;
        }
    }
    return false;
}

// AE, saving them, in FeeCo: two or more following, with a fast drill to go under, split up: told to wait where they are, he
// stays with them till none listens any more (Mudokon Brain_4: 540 frames idle), then a hello, which the nearest one only
// hears, and a follow me: that one follows, alone. mDrillSplit: 1 told to wait, 2 hello to say, 3 hello said, 4 follow me
// said, 5 done. True with the step to take. The lobby's Secret 26, the drill of 1762 (18 a frame, a stroke every 22 frames):
// leading three from 1812,460 they set off after his run 6 to 12 frames apart, and from every start one of them was drilled;
// told to wait by the drill, the two left there ran for the portal of 1562 as it opened (Mudokon::FindBirdPortal, within 368
// of it on its floor) and into the drill. RecruitTask found no cell to talk from by them there ("goal cells 0").
bool GoToTask::DrillSplitStep(Bot& bot, const char* where, TaskStep& step)
{
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    s32 following = 0;
    bool heeding = false;
    bool listening = false;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon || !e.mLive || e.mHalf != abe.mHalfScale || std::abs(e.mLiveY - abe.mY) > 10 || std::abs(e.mLiveX - abe.mX) > 150)
        {
            continue;
        }
        following += e.mFollowing ? 1 : 0;
        const bool told = std::find(mFollowers.begin(), mFollowers.end(), e.mId) != mFollowers.end();
        heeding = heeding || (told && (e.mFollowing || e.mState / 100 == 4));
        listening = listening || (!e.mFollowing && e.mState / 100 == 4);
    }
    if (mDrillSplit == 0)
    {
        if (following < 2)
        {
            return false;
        }
        mDrillSplit = 1;
        mDrillSplitWaits = 0;
        bot.Log("leading " + std::to_string(following) + " " + where + ": told to wait here, then one at a time");
        mSteps--;
        step = TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
        return true;
    }
    mDrillSplitWaits += 2;
    if (mDrillSplit == 1)
    {
        if (heeding && mDrillSplitWaits < 1200)
        {
            mSteps--;
            step = TaskStep::Do(Prim::Wait(2));
            return true;
        }
        mDrillSplit = 2;
        mDrillSplitWaits = 0;
    }
    if (mDrillSplit == 2)
    {
        bot.Log("one at a time " + std::string(where) + ": hello, to the nearest");
        mDrillSplit = 3;
        mDrillSplitWaits = 0;
        mSteps--;
        step = TaskStep::Do(Prim::Press(bot.SpeakHello(), 6));
        return true;
    }
    if (mDrillSplit == 3)
    {
        // (its answer some 25 frames on)
        if (!listening && mDrillSplitWaits < 80)
        {
            mSteps--;
            step = TaskStep::Do(Prim::Wait(2));
            return true;
        }
        mDrillSplit = 4;
        mDrillSplitWaits = 0;
        mSteps--;
        step = TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
        return true;
    }
    if (mDrillSplit == 4)
    {
        if (following == 0 && mDrillSplitWaits < 120)
        {
            mSteps--;
            step = TaskStep::Do(Prim::Wait(2));
            return true;
        }
        if (following == 0 && ++mDrillSplitTries < 5)
        {
            mDrillSplit = 2;
            mSteps--;
            step = TaskStep::Do(Prim::Wait(2));
            return true;
        }
        bot.Log(std::string("one at a time ") + where + ": " + std::to_string(following) + " following");
        mDrillSplit = 5;
        mFollowers.clear();
    }
    return false;
}

// (AO) How far off from (x,y) along the way a meat thrown that way comes down on his screen, on a floor within 30 of levelY
// (a Paramite goes for meat on a floor within 100 of its own), at least a cell off; 0 none. kind: the throw that does it.
static s32 AoMeatDownOff(const NavGraph& nav, s32 x, s32 y, bool half, bool left, s32 levelY, s32& kind)
{
    const s32 cam = nav.CameraOf(x, y - 5);
    const s32 cell = NavGraph::GridStep(half);
    s32 best = 0;
    for (ThrowSpot::Kind k : {ThrowSpot::eForward, ThrowSpot::eUp, ThrowSpot::eLob})
    {
        const ThrowArc::Flight flight = ThrowArc::Throw(nav, x, y, half, left, k);
        for (std::size_t i = 1; i < flight.mPoints.size(); i++)
        {
            const ThrowArc::Point& p = flight.mPoints[i];
            if (p.mY <= flight.mPoints[i - 1].mY)
            {
                continue;
            }
            const s32 land = nav.NodeAt(p.mX, p.mY, half, 14);
            if (land < 0)
            {
                continue;
            }
            const NavNode& on = nav.Nodes()[static_cast<std::size_t>(land)];
            const s32 off = (on.mX - x) * (left ? -1 : 1);
            if (nav.CameraOf(on.mX, on.mY - 5) == cam && std::abs(on.mY - levelY) * (half ? 2 : 1) <= 30 && off >= cell && off > best)
            {
                best = off;
                kind = static_cast<s32>(k);
            }
            break;
        }
    }
    return best;
}

bool GoToTask::ArrivalTowardPack(const NavGraph& nav, const World& world, const NavNode& here, bool& left, s32& kind)
{
    s32 packX = 0;
    s32 packs = 0;
    for (const ParamiteAt& p : world.mParamites)
    {
        if (!p.mPossessed && !p.Hidden() && p.mHalf == here.mHalf && std::abs(p.mX - here.mX) < 1536 && std::abs(p.mY - here.mY) * (here.mHalf ? 2 : 1) <= 40)
        {
            packX += p.mX;
            packs++;
        }
    }
    if (packs < 2)
    {
        return false;
    }
    // (asked of that side itself: the way on is not always the side that was worked out, and a throw 2 cells off the other way was enough to
    // leave this one unasked. The temple's third trip: the meat thrown to the left, 50 off, under the pack as it ran by him to it, and they had him.)
    const bool packLeft = packX / packs < here.mX;
    s32 packKind = 0;
    if (AoMeatDownOff(nav, here.mX, here.mY, here.mHalf, packLeft, here.mY, packKind) <= 0)
    {
        return false;
    }
    left = packLeft;
    kind = packKind;
    return true;
}

// (the throw's wait is over: the pack seen all at the meat after a few frames, or a long while; or none of them on his screen yet while the pack is up and about off it: they
// see the meat as they come, and every frame is theirs)
bool GoToTask::ArrivalDone(s32 frames, s32 seen, bool after, bool packNear)
{
    return frames > 60 || (seen > 0 && after && frames > 10) || (seen == 0 && packNear);
}

bool GoToTask::ArrivalFeedStep(Bot& bot, TaskStep& out)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const s32 cur = bot.AbeNode();
    if (mArrivalFeed == 1 && mArrivalFrames == 0)
    {
        if (!abe.Settled())
        {
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
        if (cur < 0 || world.mRocks <= 0)
        {
            mArrivalFeed = 0;
            return false;
        }
        // Away from the way on if it comes down there, else on along it, as far as it goes (they run past him to it)
        const NavNode& here = nav.Nodes()[static_cast<std::size_t>(cur)];
        std::vector<s32> path;
        bool wayLeft = false;
        if (nav.FindPath(cur, mIsGoal, bot.EdgeCostFn(), path) && !path.empty())
        {
            wayLeft = nav.Nodes()[static_cast<std::size_t>(nav.Edges()[path.back()].mTo)].mX < here.mX;
        }
        s32 kind = 0;
        const s32 away = AoMeatDownOff(nav, here.mX, here.mY, here.mHalf, !wayLeft, here.mY, kind);
        const s32 awayKind = kind;
        const s32 along = away >= 2 * NavGraph::GridStep(here.mHalf) ? 0 : AoMeatDownOff(nav, here.mX, here.mY, here.mHalf, wayLeft, here.mY, kind);
        if (away == 0 && along == 0)
        {
            mArrivalFeed = 0;
            bot.Log("let out on the level of Paramites that team up: no throw puts meat down on his screen");
            return false;
        }
        mArrivalLeft = along > away ? wayLeft : !wayLeft;
        mArrivalKind = along > away ? kind : awayKind;
        // (AO: towards the pack when it is up and about on his floor off his screen: it runs for the meat and passes him, as he rolls on
        // under it. "Throw the meat to your right and drop and roll, passing the Paramites as they charge towards the meat".)
        {
            bool packLeft = false;
            s32 packKind = 0;
            if (ArrivalTowardPack(nav, world, here, packLeft, packKind))
            {
                mArrivalLeft = packLeft;
                mArrivalKind = packKind;
            }
        }
        mArrivalFrames = 1;
        bot.Log("let out by the bird portal on the level of Paramites that team up at " + std::to_string(here.mX) + "," + std::to_string(here.mY) + ": meat for them to the " + (mArrivalLeft ? "left" : "right") +
                " at once, " + std::to_string(std::max(away, along)) + " off");
    }
    switch (mArrivalFeed)
    {
        case 1:
            if (!abe.Settled())
            {
                out = TaskStep::Do(Prim::Wait(1));
                return true;
            }
            if (abe.mFacingLeft != mArrivalLeft)
            {
                out = TaskStep::Do(Prim::Face(mArrivalLeft));
                return true;
            }
            mArrivalFeed = 2;
            out = TaskStep::Do(Prim::Wait(8, Btn::eThrow));
            return true;
        case 2:
            mArrivalFeed = 3;
            mArrivalFrames = 1;
            out = TaskStep::Do(Prim::Wait(6, Btn::eThrow | Throw::AimBits(static_cast<ThrowSpot::Kind>(mArrivalKind), abe.mFacingLeft)));
            return true;
        default:
        {
            bool after = true;
            s32 seen = 0;
            const s32 cam = nav.CameraOf(abe.mX, abe.mY - 5);
            for (const ParamiteAt& p : world.mParamites)
            {
                if (p.mPossessed || p.Hidden() || p.mHalf != abe.mHalfScale || std::abs(p.mY - abe.mY) * (abe.mHalfScale ? 2 : 1) > 40 || nav.CameraOf(p.mX, p.mY - 5) != cam)
                {
                    continue;
                }
                seen++;
                after = after && p.mBrain == 5;
            }
            // (none of them on his screen yet, as the pack is off it up and about: rolled on at once, they see the meat as they come)
            if (ArrivalDone(++mArrivalFrames, seen, after, Domain::PackAwakeNear(nav, world, bot.AbeNode() >= 0 ? bot.AbeNode() : 0)))
            {
                bot.Log(std::string(seen > 0 && after ? "the Paramites are after the meat" : "on without the Paramites all after the meat") + ": on");
                mArrivalFeed = 0;
                return false;
            }
            out = TaskStep::Do(Prim::Wait(1));
            return true;
        }
    }
}

bool GoToTask::PackAwakeAt(const World& world, const NavGraph& nav, s32 x, s32 y, bool half)
{
    s32 about = 0;
    for (const ParamiteAt& p : world.mParamites)
    {
        about += !p.mPossessed && !p.Hidden() && p.mHalf == half && std::abs(p.mY - y) * (half ? 2 : 1) <= 40 && nav.CameraOf(p.mX, p.mY - 5) == nav.CameraOf(x, y - 5) ? 1 : 0;
    }
    return about >= 2;
}

s32 GoToTask::DovesOffCell(const NavGraph& nav, const NavGraph::EdgeCost& cost, s32 cur, const NavFeature& portal)
{
    if (cur < 0)
    {
        return -1;
    }
    const s32 cam = nav.CameraOf((portal.mX1 + portal.mX2) / 2, portal.mY2 - 5);
    const std::vector<s32> costs = nav.CostsFrom(cur, [&cost](const NavEdge& e) -> s32
                                                 { return e.mKind == EdgeKind::ePortal ? -1 : cost(e); });
    s32 best = -1;
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        if (costs[i] >= 0 && !n.mHazard && nav.CameraOf(n.mX, n.mY - 5) != cam && (best < 0 || costs[i] < costs[static_cast<std::size_t>(best)]))
        {
            best = static_cast<s32>(i);
        }
    }
    return best;
}

bool GoToTask::DovesOffStep(Bot& bot, const NavFeature& portal, TaskStep& out)
{
    if (mDovesOff)
    {
        return false;
    }
    const s32 to = DovesOffCell(bot.Nav(), bot.EdgeCostFn(), bot.AbeNode(), portal);
    if (to < 0)
    {
        return false;
    }
    // (once for each time he is off its screen: the same ask with no trip made between is the loop of frame 5657 of the Stock Yards' path 2,
    // the portal of 3661 asked about by one GoToTask after another, each failed at once, for good)
    const std::string why = bot.DovesCause((portal.mX1 + portal.mX2) / 2);
    if (!bot.AskDovesOff((portal.mX1 + portal.mX2) / 2, why))
    {
        if (!why.empty())
        {
            bot.Log("the bird portal at " + std::to_string((portal.mX1 + portal.mX2) / 2) + ": the doves go again, " + why + ": no more trips off its screen for it");
        }
        return false;
    }
    const NavNode& n = bot.Nav().Nodes()[static_cast<std::size_t>(to)];
    bot.Log("the bird portal at " + std::to_string((portal.mX1 + portal.mX2) / 2) + " has lost its doves: off its screen to " + std::to_string(n.mX) + "," + std::to_string(n.mY) + " and back to bring them back");
    mDovesOff = std::make_unique<GoToTask>("off the bird portal's screen", [to](s32 k)
                                           { return k == to; });
    out = Next(bot, "");
    return out.mKind == TaskStep::Kind::ePrim;
}

bool GoToTask::DovesGone(const World& world, const NavGraph& nav, const NavFeature& portal, const AbeState& abe)
{
    const s32 px = (portal.mX1 + portal.mX2) / 2;
    if (nav.CameraOf(px, portal.mY2 - 5) != nav.CameraOf(abe.mX, abe.mY - 5))
    {
        return false;
    }
    for (const RockAt& at : world.mPortalsOpen)
    {
        if (std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 120)
        {
            return false;
        }
    }
    for (const RockAt& at : world.mAoPortalsIdle)
    {
        if (std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 60)
        {
            return false;
        }
    }
    return true;
}

bool GoToTask::BeatRoom(const SligAt& s, s32 x1, s32 x2, s32 need)
{
    // (facing any of it, or at the end of its beat with its back to it, about to turn: no room)
    const bool away = s.mFacingLeft ? x1 > s.mX : x2 < s.mX;
    if (!away)
    {
        return false;
    }
    const s32 toEnd = s.mFacingLeft ? s.mX - s.mBeatMin : s.mBeatMax - s.mX;
    // (it walks some 2.4 a frame, SligAt::FramesUntilSees)
    return std::max(0, toEnd) * 10 / 24 + s.mBeatPause + s.mSightDelay >= need;
}

s32 GoToTask::TalkCamera(const NavGraph& nav, s32 mudNode, s32 minHalfCells, s32 maxHalfCells, s32 side, s32 altLine)
{
    const s32 mudCam = nav.CameraOf(nav.Nodes()[mudNode].mX, nav.Nodes()[mudNode].mY - 5);
    const s32 line = nav.Nodes()[mudNode].mLine;
    const s32 mudX = nav.Nodes()[mudNode].mX;
    const s32 half = NavGraph::GridStep(nav.Nodes()[mudNode].mHalf) / 2;
    for (const NavNode& node : nav.Nodes())
    {
        const s32 dx = std::abs(node.mX - mudX);
        if ((node.mLine == line || (altLine >= 0 && node.mLine == altLine)) && dx >= minHalfCells * half && dx <= maxHalfCells * half && (node.mX - mudX) * side >= 0 &&
            nav.CameraOf(node.mX, node.mY - 5) == mudCam)
        {
            return mudCam;
        }
    }
    return -1;
}

// (AE, saving them, the Barracks) As DovesSpot, on any floor of the portal's screen: the chant opens the portal from
// wherever he is on its screen (BirdPortal, IdlePortal_1: kEventAbeOhm), and only coming within 75 of it on its level
// scares the doves (IsScaredAway). Block 3, Suite D, path 15: the only way back down to the portal's floor of 720 is the
// drop at 637,620, within reach of the doves of 675; "Bring everyone down, walk off-screen on the top left and come back
// in, then chant to save them".
bool GoToTask::DovesSpotAny(const NavGraph& g, const World& w, s32 n, s32 cam, s32 left, s32 py, s32 scale, s32 minOff)
{
    const NavNode& at = g.Nodes()[n];
    const s32 off = std::abs(at.mX - left) * scale;
    if (g.CameraOf(at.mX, at.mY - 5) != cam || at.mHazard || at.mLow || at.mTrapDoor >= 0 || (std::abs(at.mY - py) * scale < 30 && off < minOff))
    {
        return false;
    }
    for (const LiftAt& lift : w.mLifts)
    {
        if (at.mX >= lift.mX1 - 4 && at.mX <= lift.mX2 + 4 && std::abs(lift.mY - at.mY) <= 10)
        {
            return false;
        }
    }
    return true;
}

bool GoToTask::LeadTalkDue(s32 now, s32& last, bool canSay)
{
    if (last < 0 || now - last > 260)
    {
        last = now;
    }
    if (now - last >= 250 && canSay)
    {
        last = now;
        return true;
    }
    return false;
}

u32 GoToTask::StoppedFollowerBy(const World& world, const std::vector<u32>& followers, s32 abeX, s32 abeY, bool half)
{
    for (const u32 id : followers)
    {
        const Entity* mud = world.Find(id);
        if (!mud || !mud->mLive || mud->mFollowing || mud->mHalf != half || std::abs(mud->mLiveY - abeY) > 30 || std::abs(mud->mLiveX - abeX) > 200)
        {
            continue;
        }
        return id;
    }
    return 0;
}

} // namespace Bot
