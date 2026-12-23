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
#include "../Actions/Items/Disarm.hpp"
#include "../Actions/Use/Exit.hpp"
#include "../Actions/Items/GetRocks.hpp"
#include "../Moves/GoTo.hpp"
#include "../Actions/Mudokons/GreetOff.hpp"
#include "../Actions/Items/Table.hpp"
#include "../Actions/Sligs/GrenadeSlig.hpp"
#include "../Actions/Sligs/HangDrillSlig.hpp"
#include "../Actions/Use/RideCar.hpp"
#include "../Actions/Bridge.hpp"
#include "../Actions/Moves/Table.hpp"
#include "../Actions/Scrabs/ScrabFight.hpp"
#include "../Actions/Scrabs/ScrabWary.hpp"
#include "../Actions/Scrabs/ScrabWellLure.hpp"
#include "../Actions/Use/Sequence.hpp"
#include "../Actions/Sligs/SligCall.hpp"
#include "../Actions/Sligs/SligLock.hpp"
#include "../Actions/Slogs/SlogFlee.hpp"
#include "../Actions/Slogs/SlogMine.hpp"
#include "../Actions/Slogs/SlogPortalDash.hpp"
#include "../Actions/Use/SwapFloors.hpp"
#include "../Actions/Slogs/Table.hpp"
#include "BotHelpers.hpp"
#include "../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// AO: of the failures forgiven, the ones that are to stay counted: an action given up with no death, for want of a moment
// (ScrabWaryTask::kNoMoment). Its count is what has the next try go anyway; cleared, it waits again, gives up again and
// is forgiven again. The Scrabanian Temple's path 6 waited at 6609,687 for its Scrab for 10,000 frames and its torch was
// given up; path 9 gave up the lever of 1007 at 1425,716 and was gone back into for nothing.
std::map<std::string, s32> FailuresKept(const std::map<std::string, s32>& failedActions, const std::map<std::string, s32>& deaths, const std::map<std::string, s32>& total)
{
    std::map<std::string, s32> kept;
    for (const auto& failed : failedActions)
    {
        const auto died = deaths.find(failed.first);
        const auto all = total.find(failed.first);
        if (failed.second >= 2 && (died == deaths.end() || died->second == 0) && all != total.end())
        {
            kept[failed.first] = all->second;
        }
    }
    return kept;
}

bool Bot::SlogHoldsSaveOff(const SlogAt& slog, s32 x, s32 y)
{
    return !slog.mAsleep && std::abs(slog.mX - x) < 400 && std::abs(slog.mY - y) < 200;
}

bool Bot::ThrowIsBad(u32 mine, const ThrowSpot& spot) const
{
    return mKnow && mKnow->mBadThrows.count(std::make_tuple(mine, spot.mNode, static_cast<s32>(spot.mKind))) != 0;
}

// A task "Use #6000 and through at once" failed with "no route from ...": the thing pulled ("#6000"), else nothing
std::string Bot::TimedPullMissed(const std::string& task, const std::string& why, FailWhy fail)
{
    return (fail == FailWhy::eNoRoute) ? TimedPullThing(task) : std::string();
}

std::string Bot::TimedPullThing(const std::string& task)
{
    const std::string head = "Use ";
    const std::string tail = " and through at once";
    if (task.rfind(head, 0) != 0 || task.size() <= head.size() + tail.size() || task.compare(task.size() - tail.size(), tail.size(), tail) != 0)
    {
        return std::string();
    }
    return task.substr(head.size(), task.size() - head.size() - tail.size());
}

// An action that pulls that thing and goes through at once ("Use PullRing#6000 sw5 on and at once Cross fall ...")
bool Bot::TimedPullOf(const std::string& action, const std::string& thing)
{
    return !thing.empty() && action.rfind("Use ", 0) == 0 && action.find(" and at once ") != std::string::npos && action.find(thing + " ") != std::string::npos &&
           action.find(thing + " ") < action.find(" and at once ");
}

// (Bot.hpp)
bool Bot::AoSlogStandsOff(bool ae, const SlogAt& slog, s32 abeX, bool otherScreen)
{
    if (ae || !slog.mChasing || !otherScreen || std::abs(slog.mX - abeX) < 500)
    {
        return false;
    }
    // (Slog.cpp's motions it stands in: idle, head up and down, scratch, growl, the barks)
    switch (slog.mMotion)
    {
        case 0:
        case 6:
        case 13:
        case 14:
        case 15:
        case 17:
        case 23:
        case 24:
            return true;
        default:
            return false;
    }
}

// How far along a flying Slig's track (its track lines, end to end in the order they are in the path) the place
// nearest to (x, y) is, and how long the track is. False with no track.
bool TrackAt(const NavInput& in, s32 x, s32 y, s32& along, s32& total, s32* off)
{
    static const s32 kTrackLine = 8;
    total = 0;
    s64 best = -1;
    for (const NavLine& line : in.mLines)
    {
        if (line.mType != kTrackLine)
        {
            continue;
        }
        const s32 lx = line.mX2 - line.mX1;
        const s32 ly = line.mY2 - line.mY1;
        const s32 len = std::max(1, std::abs(lx) + std::abs(ly));
        const s64 sq = static_cast<s64>(lx) * lx + static_cast<s64>(ly) * ly;
        s64 t1000 = sq == 0 ? 0 : (static_cast<s64>(x - line.mX1) * lx + static_cast<s64>(y - line.mY1) * ly) * 1000 / sq;
        t1000 = std::max<s64>(0, std::min<s64>(1000, t1000));
        const s64 px = line.mX1 + lx * t1000 / 1000;
        const s64 py = line.mY1 + ly * t1000 / 1000;
        const s64 d = (px - x) * (px - x) + (py - y) * (py - y);
        if (best < 0 || d < best)
        {
            best = d;
            along = total + static_cast<s32>(len * t1000 / 1000);
        }
        total += len;
    }
    if (off && best >= 0)
    {
        // (how far from the track the place is, as the larger of across and up)
        s32 far = 0;
        while (static_cast<s64>(far) * far < best)
        {
            far += 25;
        }
        *off = far;
    }
    return best >= 0;
}

bool Bot::FlierThreat() const
{
    const NavGraph& nav = mKnow->mNav;
    const s32 cam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
    const s32 abeNode = AbeNode();
    for (const FlierAt& flier : mWorld.mFliers)
    {
        if (flier.mHalf != mAbe.mHalfScale)
        {
            continue;
        }
        if (Domain::FlierFar(nav.Input(), flier, mAbe.mX, mAbe.mY, !mPlanNodes.empty() && mPlanNodes[0] >= 0 ? &nav.Nodes()[mPlanNodes[0]] : nullptr))
        {
            continue;
        }
        // Not one he only runs by: the next thing to do is on a screen its track does not come onto, and all of
        // the way there that is on its screens is run along a floor (after no more than a hoist up onto it).
        // Seen, it is some 30 frames to its first grenade, which comes down 17 later where he was, 90 behind him
        // by then. The Barracks' path 14: from the shaft at 1437 west along the long floor, under the one of
        // 1186 to 1551 (run with nothing kept off: no grenade thrown).
        if (abeNode >= 0 && !mPlanNodes.empty() && mPlanNodes[0] >= 0)
        {
            s32 x1 = 0;
            s32 y1 = 0;
            s32 x2 = 0;
            s32 y2 = 0;
            std::vector<NavLine> lines;
            std::set<s32> cams;
            if (Domain::FlierTrack(nav.Input(), flier.mX, flier.mY - 15, x1, y1, x2, y2, nullptr, &lines, 3))
            {
                for (const NavLine& line : lines)
                {
                    cams.insert(nav.CameraOf(line.mX1, line.mY1));
                    cams.insert(nav.CameraOf(line.mX2, line.mY2));
                }
                // (a screen its track only just comes onto, 60 of it or less, is none of its: Domain has the
                // same for a lever there)
                const s32 camW = nav.Input().mCamW;
                for (auto it = cams.begin(); it != cams.end();)
                {
                    const s32 lo = (*it % 256) * camW;
                    it = std::min(x2, lo + camW - 1) - std::max(x1, lo) <= 60 ? cams.erase(it) : std::next(it);
                }
            }
            const NavNode& thing = nav.Nodes()[mPlanNodes[0]];
            std::vector<s32> route;
            // (nor one whose track comes onto no screen he is on or goes over on his way: it sees what is on its
            // screen. Bonewerkz' path 2: hidden eighteen thousand frames at 1687,440 from the one that flies the
            // mines' floor at 3400,1190.)
            if (!cams.empty() && cams.count(cam) == 0 && nav.FindPath(abeNode, mPlanNodes[0], EdgeCostFn(), route))
            {
                bool touches = false;
                for (const s32 edge : route)
                {
                    const NavNode& to = nav.Nodes()[nav.Edges()[edge].mTo];
                    touches = touches || cams.count(nav.CameraOf(to.mX, to.mY - 5)) != 0;
                }
                if (!touches)
                {
                    continue;
                }
                route.clear();
            }
            if (!cams.empty() && cams.count(nav.CameraOf(thing.mX, thing.mY - 5)) == 0 && nav.FindPath(abeNode, mPlanNodes[0], EdgeCostFn(), route))
            {
                bool runs = true;
                bool begun = false;
                for (s32 edge : route)
                {
                    const NavEdge& e = nav.Edges()[edge];
                    const NavNode& to = nav.Nodes()[e.mTo];
                    if (cams.count(nav.CameraOf(to.mX, to.mY - 5)) == 0)
                    {
                        continue;
                    }
                    runs = runs && (e.mKind == EdgeKind::eWalk || (e.mKind == EdgeKind::eHoistUp && !begun));
                    begun = true;
                }
                if (runs)
                {
                    continue;
                }
            }
        }
        // On his screen it sees him as soon as it faces him
        if (nav.CameraOf(flier.mX, flier.mY) == cam)
        {
            mFlierWhy = "it is on his screen";
            mFlierWayOn = false;
            return true;
        }
        s32 total = 0;
        s32 at = 0;
        s32 abeAt = 0;
        if (abeNode < 0 || !TrackAt(nav.Input(), flier.mX, flier.mY, at, total) || !TrackAt(nav.Input(), mAbe.mX, mAbe.mY - 40, abeAt, total))
        {
            continue;
        }
        // The frames until it can be at a place on its track: straight there if it is coming, by way of the
        // end it is making for if not.
        const s32 dir = mFlierDir;
        const auto arrives = [at, total, dir](s32 place)
        {
            // (measured: 624 pixels of track in 100 frames at its fastest, 30 to 60 frames at an end)
            const s32 gap = std::abs(place - at);
            const bool coming = dir == 0 || (place - at) * dir > 0;
            return coming ? gap / 6 : ((dir > 0 ? total - at : at) * 2 + gap) / 6 + 30;
        };
        const auto along = [&nav, &total](s32 node)
        {
            s32 place = 0;
            TrackAt(nav.Input(), nav.Nodes()[node].mX, nav.Nodes()[node].mY - 40, place, total);
            return place;
        };
        // What he is out in the open for next: from here (or the zone he is at) to the next invisible zone on
        // his way, or to the thing to do and from it to a zone, or, with none after it, on to the thing after
        // that. It mustn't be anywhere on that stretch before he is through with it.
        s32 frames = 250;
        s32 endAt = abeAt;
        if (!mPlanNodes.empty() && mPlanNodes[0] >= 0)
        {
            std::vector<s32> home;
            const s32 homeLine = ShadowNear(abeNode, 16, &home, nullptr) ? (home.empty() ? nav.Nodes()[abeNode].mLine : nav.Nodes()[nav.Edges()[home.back()].mTo].mLine) : -1;
            std::vector<s32> route;
            if (nav.FindPath(abeNode, mPlanNodes[0], EdgeCostFn(), route))
            {
                bool found = false;
                s32 gone = 0;
                for (std::size_t i = 0; i < route.size() && !found; i++)
                {
                    const NavEdge& e = nav.Edges()[route[i]];
                    // Out of reach of its track from here on (the run to the way out): that far is all
                    s32 place = 0;
                    s32 off = 0;
                    TrackAt(nav.Input(), nav.Nodes()[e.mTo].mX, nav.Nodes()[e.mTo].mY - 40, place, total, &off);
                    if (off > 300)
                    {
                        frames = gone;
                        found = true;
                        break;
                    }
                    endAt = place;
                    gone += e.mCost;
                    std::vector<s32> way;
                    s32 wayCost = 0;
                    if (ShadowNear(e.mTo, 16, &way, &wayCost))
                    {
                        const s32 line = way.empty() ? nav.Nodes()[e.mTo].mLine : nav.Nodes()[nav.Edges()[way.back()].mTo].mLine;
                        if (line != homeLine)
                        {
                            frames = gone + wayCost;
                            endAt = along(e.mTo);
                            found = true;
                        }
                    }
                }
                if (!found)
                {
                    // (60: the thing itself. The frames the way takes, not what the path search paid for it: by a
                    // bird portal is 3000 a cell, and the Barracks' path 14 waited out a flier for ever on the
                    // 15343 frames that came to on the floor of 1500.)
                    frames = gone + 60;
                    endAt = along(mPlanNodes[0]);
                    // Then either back to a zone, or on to the next thing for as long as that is within
                    // reach of its track: whichever it leaves time for
                    s32 backCost = 0;
                    // (AE, saving them, the Barracks: the frames the way back takes, not what the path search paid for it, as
                    // for the way there: path 14's Lever#4002 at 2511, "15162 back" to the zone of 1662,1500, never clear,
                    // nec/smg30)
                    std::vector<s32> backWay;
                    const bool backNear = ShadowNear(mPlanNodes[0], 40, &backWay, &backCost);
                    if (backNear && mIsAe && SavesMudokons() && mWorld.mBarracks)
                    {
                        backCost = 0;
                        for (s32 edge : backWay)
                        {
                            backCost += nav.Edges()[edge].mCost;
                        }
                    }
                    const bool back = backNear && arrives(endAt) >= frames + backCost + 60;
                    bool onward = false;
                    std::vector<s32> on;
                    std::string onWhy;
                    // (as the map is, whatever is shut now: the thing to do may be what opens the way on)
                    const NavGraph::EdgeCost plain = [](const NavEdge& e) -> s32
                    {
                        return e.mCost;
                    };
                    if (!back && mPlanNodes.size() > 1 && mPlanNodes[1] >= 0 && nav.FindPath(mPlanNodes[0], mPlanNodes[1], plain, on))
                    {
                        s32 onCost = 0;
                        s32 onAt = endAt;
                        // (AE, saving them: only as far as the first invisible zone on the way on, not off the thing's
                        // floor, as for the way to it. The Mines' path 6: WorkWheel#6006 at 1812,880 with the way on
                        // to WorkWheel#2006 at 1062,360 all along the flier's track, 40 cells: it never left that much
                        // time, and he hid at 1287,880 for 280,000 frames.)
                        const bool toZone = mIsAe && SavesMudokons();
                        const s32 thingLine = nav.Nodes()[mPlanNodes[0]].mLine;
                        for (s32 edge : on)
                        {
                            const NavNode& n = nav.Nodes()[nav.Edges()[edge].mTo];
                            s32 place = 0;
                            s32 off = 0;
                            TrackAt(nav.Input(), n.mX, n.mY - 40, place, total, &off);
                            if (off > 300)
                            {
                                break;
                            }
                            onCost += nav.Edges()[edge].mCost;
                            onAt = place;
                            std::vector<s32> zoneWay;
                            s32 zoneCost = 0;
                            if (toZone && ShadowNear(nav.Edges()[edge].mTo, 16, &zoneWay, &zoneCost) &&
                                (zoneWay.empty() ? n.mLine : nav.Nodes()[nav.Edges()[zoneWay.back()].mTo].mLine) != thingLine)
                            {
                                onCost += zoneCost;
                                break;
                            }
                        }
                        onward = arrives(endAt) >= frames + 60 && arrives(onAt) >= frames + onCost + 60 && (at - abeAt) * (at - onAt) >= 0;
                        onWhy = " (" + std::to_string(onCost) + " frames of it to " + std::to_string(onAt) + ", there in " + std::to_string(arrives(onAt)) + ")";
                    }
                    // (AE, saving them: hidden for a long while with only the way on after it never clear (FlierLoose),
                    // the thing itself is done whenever it is clear, and the way on is minded step by step after it)
                    const bool loose = !back && !onward && mIsAe && SavesMudokons() && mFlierLooseNode == mPlanNodes[0];
                    if (loose && arrives(endAt) >= frames + 60 && (at - abeAt) * (at - endAt) >= 0)
                    {
                        onward = true;
                    }
                    if (!back && !onward)
                    {
                        mFlierWhy = "at " + std::to_string(at) + " going " + std::to_string(dir) + ", he at " + std::to_string(abeAt) + ": the next thing at " + std::to_string(endAt) + " takes " + std::to_string(frames) + " frames and " + std::to_string(backCost) + " back, it is there in " + std::to_string(arrives(endAt)) + (on.empty() ? ", no way on" : ", way on of " + std::to_string(on.size()) + (mIsAe && SavesMudokons() ? onWhy : std::string())) + (loose ? ", the thing alone not clear either" : "");
                        mFlierWayOn = !on.empty();
                        return true;
                    }
                }
            }
        }
        // (where he sets out from he has left at once: only where he ends up counts, which it gets to later
        // than where he is if it comes from behind him)
        // On the stretch already (within a few cells of it), it meets him on it
        if (arrives(endAt) < frames + 60 || (at >= std::min(abeAt, endAt) - 75 && at <= std::max(abeAt, endAt) + 75))
        {
            mFlierWhy = "at " + std::to_string(at) + " going " + std::to_string(dir) + ", he at " + std::to_string(abeAt) + ": the stretch to " + std::to_string(endAt) + " takes " + std::to_string(frames) + " frames, it is there in " + std::to_string(arrives(endAt));
            mFlierWayOn = false;
            return true;
        }
    }
    return false;
}

bool Bot::SlogRefuge(const SlogAt& slog, s32 from, s32& refuge, bool& left, bool& inTime, s32& fromX, s32* lastEdge) const
{
    const NavGraph& nav = mKnow->mNav;
    const NavNode& at = nav.Nodes()[from];
    const s32 side = slog.mX >= at.mX ? 1 : -1;
    const s32 floorY = at.mY;
    const NavGraph::EdgeCost all = EdgeCostFn(true);
    const NavGraph* graph = &nav;
    const World* worldNow = &mWorld;
    const s32 startX = at.mX;
    const NavGraph::EdgeCost awayOnly = [this, &all, graph, side, floorY, worldNow, startX](const NavEdge& e) -> s32
    {
        const NavNode& a = graph->Nodes()[e.mFrom];
        const NavNode& b = graph->Nodes()[e.mTo];
        // (AO: nor by way of a floor a Slig that is awake walks, AoSligFloor: the run up onto the ledge of 2513 was the way
        // to the refuge past the tunnel at 3637)
        if (AoSligFloor(*graph, *worldNow, b))
        {
            return -1;
        }
        // (not towards it along its floor, and only by what is quick)
        if (std::abs(b.mY - floorY) <= 45 && (b.mX - a.mX) * side > 0)
        {
            return -1;
        }
        // (a running jump that catches the ledge over a hoist, away from it: no stop under the hoist, which is what
        // the Slog catches him in. Bonewerkz' first annex: "Two screens later, jump and pull up to the ledge".)
        if (e.mKind == EdgeKind::eRunJump && e.mFeature >= 0 && graph->Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist)
        {
            if ((b.mX - a.mX) * side > 0)
            {
                return -1;
            }
            // (up onto a ledge a drill comes by on, where the drill is away while he gets there and pulls himself
            // up, as far as it is known: he does not stand there, the way goes on along the ledge. Bonewerkz' first
            // boiler, with three Slogs after him: "jump up to the ledge at the right of the next screen and run
            // ahead of the drill". The only other way off their floor is past a drill that comes down on it.)
            const Entity* drill = b.mSweep >= 0 ? GoToTask::SweepOver(*graph, *worldNow, e.mTo) : nullptr;
            if (drill)
            {
                const SweepAt* sweep = worldNow->SweepOf(drill->mId);
                const s32 reach = std::abs(e.mX - startX) * 10 / 62 + 14;
                return sweep && sweep->Hits(reach, reach + 50, b.mX - 20, b.mY - 60, b.mX + 20, b.mY) ? -1 : 20;
            }
            // (not by what the pilot's costs say of it otherwise: those are for ways taken with time in hand, and
            // one of them is that no jump goes where a drill may go by, running or not. Only one he was stopped
            // on is kept off.)
            return Banned(static_cast<s32>(&e - graph->Edges().data())) ? -1 : 20;
        }
        // (a floor that is the Slogs' while they are after him is no bar to the run from them: it is where he
        // runs. Bonewerkz' Executive Office: three let out behind him, and four screens of floor to the first
        // way up.)
        if ((e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll) && all(e) < 0)
        {
            s32 sw = 0;
            s32 value = 0;
            if (graph->Condition(e, &sw, &value))
            {
                for (const World::SlogFloor& floor : worldNow->mSlogFloors)
                {
                    if (floor.mSwitch == sw)
                    {
                        return e.mCost;
                    }
                }
            }
        }
        return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll || e.mKind == EdgeKind::eWell || e.mKind == EdgeKind::eHoistUp || e.mKind == EdgeKind::eTeleport || e.mKind == EdgeKind::eFall ? all(e) : -1;
    };
    std::vector<s32> way;
    // (a floor with Slogs up on it is no way off: nor is one at this height that a pit is not between. Over a pit
    // it does not come: it falls in. The brewery's fourth Zulag: "pull the lever to release the Sloggies, then
    // roll back left and jump across the gap", and the pit under that gap has two Slogs awake in it: he went
    // down to them.)
    const s32 fromX0 = at.mX;
    const bool half = at.mHalf;
    // (in AO the other side of a well on its floor, back on it: one after him loses him while he is in it and goes idle
    // where it was. Measured in Scrabania's path 9, "the Slog is hot on your heels so jump into the well and pop back out
    // on the right of him": into the well at 3412 with it 100 off, it leapt on past and stood at 3423, he out at 3462.)
    // (gone to its near side, away from it, and into it there: SlogFleeTask::SetWell. One that throws him out on the
    // far side, towards it, past where it is by then.)
    std::map<s32, s32> wellIns;
    for (std::size_t k = 0; !nav.Input().mIsAe && k < nav.Edges().size(); k++)
    {
        const NavEdge& w = nav.Edges()[k];
        const NavNode& in = nav.Nodes()[w.mFrom];
        if (w.mKind == EdgeKind::eWell && std::abs(in.mY - floorY) <= 45 && in.mHalf == half && std::abs(nav.Nodes()[w.mTo].mY - floorY) <= 45 &&
            (nav.Nodes()[w.mTo].mX - in.mX) * side > 0 && (in.mX - at.mX) * side < 0)
        {
            wellIns.insert({w.mFrom, static_cast<s32>(k)});
        }
    }
    if (!nav.FindPath(from, [graph, floorY, worldNow, fromX0, half, &wellIns](s32 n)
                      {
                          const NavNode& node = graph->Nodes()[n];
                          if (node.mHalf != half)
                          {
                              return false;
                          }
                          if (std::abs(node.mY - floorY) <= 45)
                          {
                              if (!graph->Input().mIsAe)
                              {
                                  return wellIns.count(n) != 0;
                              }
                              const s32 cell = NavGraph::GridStep(half);
                              s32 missing = 0;
                              for (s32 x = std::min(node.mX, fromX0) + cell; x < std::max(node.mX, fromX0); x += cell)
                              {
                                  missing += graph->NodeAt(x, floorY, half, 45) < 0 ? 1 : 0;
                              }
                              return missing >= 3;
                          }
                          for (const SlogAt& other : worldNow->mSlogs)
                          {
                              if (graph->Input().mIsAe && !other.mAsleep && std::abs(other.mY - node.mY) <= 30 && std::abs(other.mX - node.mX) < 600)
                              {
                                  return false;
                              }
                          }
                          // (AO: nor up onto the floor of a Slig that is awake there: AoSligFloor)
                          if (AoSligFloor(*graph, *worldNow, node))
                          {
                              return false;
                          }
                          return true;
                      }, awayOnly, way) || way.empty())
    {
        return false;
    }
    const NavEdge& last = nav.Edges()[way.back()];
    refuge = last.mTo;
    fromX = nav.Nodes()[last.mFrom].mX;
    if (lastEdge)
    {
        *lastEdge = way.back();
    }
    // (a way with a roll in it is the pilot's from the start: where the run ends is at the first of those)
    for (s32 edge : way)
    {
        if (nav.Edges()[edge].mKind == EdgeKind::eRoll)
        {
            fromX = at.mX;
            break;
        }
    }
    const s32 dist = std::abs(nav.Nodes()[last.mFrom].mX - at.mX);
    left = dist > 0 ? nav.Nodes()[last.mFrom].mX < at.mX : side > 0;
    // He runs 6.2 pixels a frame, and is 14 frames getting off the ground at a hoist, 12 on a teleporter's plate.
    // The Slog runs some 7, leaps at him from 60 off, and is 24 frames turning when he is behind it (measured in
    // the Mudanchee trial: 27 to 30 after he came down behind it, then from 118 to 346 in 36 frames).
    const s32 gap = std::abs(slog.mX - at.mX);
    const s32 abeFrames = dist * 10 / 62 + (last.mKind == EdgeKind::eHoistUp ? 14 : last.mKind == EdgeKind::eTeleport ? 12 : 4);
    const bool facesAway = slog.mFacesLeft != (side > 0);
    const s32 slogFrames = std::max(0, gap + dist - 60) * 10 / 70 + (facesAway ? 24 : 0);
    inTime = abeFrames + 4 < slogFrames;
    return true;
}

std::unique_ptr<Task> Bot::MakeSlogFlee()
{
    if (mSlogFlees >= 12)
    {
        return nullptr;
    }
    // (hung from a ledge he is on no floor of theirs: GoToTask::HungBySlog says when to go up)
    if (mAbe.mMove == Move::eHang)
    {
        return nullptr;
    }
    // (nor on his run from one to a ledge, RunJumpUp: the run is the way off)
    if (!mIsAe && mAbe.mFrame <= mSlogRunUntil && mPilotActive && mPilot.Current().mKind == Prim::Kind::eRunJump)
    {
        return nullptr;
    }
    // (on his way down to a ring that drops them, or at it: SlogRingTask has their floor let to him)
    if (mTask && mTask->Name().rfind("Drop the Slogs under", 0) == 0 && mAbe.mFrame <= mDangerLetUntil)
    {
        return nullptr;
    }
    const NavGraph& nav = mKnow->mNav;
    for (const SlogAt& slog : mWorld.mSlogs)
    {
        s32 node = -1;
        // (one with a bone to go for is not after him, nor one eating one: Zulag 5's pen, he went down to lever 140
        // as the Slog ate the bone at 895, took it for one after him and was back up at once. 20: AE's
        // Motion_20_Eating)
        // (or one a bone lies by on its floor, that it is on its way to: it stops at it)
        bool byBone = false;
        for (const RockAt& bone : mWorld.mBones)
        {
            byBone = byBone || (std::abs(bone.mY - slog.mY) <= 20 && std::abs(bone.mX - slog.mX) <= 80 && (bone.mX - slog.mX) * (mAbe.mX - slog.mX) <= 0);
        }
        if (mWorld.SlogFed(slog) || (mIsAe && slog.mMotion == 20) || byBone)
        {
            continue;
        }
        // (and while the mine is still there at all, the Slog on it or just past it: stood up from his crouch as it went up,
        // the blast knocked him onto the mine of 367. The same path, sy47.)
        // (AO: nor one lured onto a mine that lies between it and him (SlogMineTask): it is to run onto it. The Stock Yards'
        // way back, path 2: woken from 1414,218 and down in the pit past Mine#4013, he ran from it up to 315,218 instead of
        // crouching out of the blast, and the blast took him on the way.)
        // (nor while a grenade is rolled at one asleep and he rolls away from it, ZoneSlogTask: the roll is the way off)
        if (!mIsAe && IsRollingAGrenadeAtASlog(mTask.get()))
        {
            continue;
        }
        // (nor while a kennel's trigger zone is walked into to be back up on the ledge at once, Domain's KennelLure: its task
        // has the way off. The Rupture Farms return's path 11, camera 3: stood at 3437 as the Slog came out, this turned him to it
        // and stepped him back to 3462 for a run-up, into it, before the task's own jump; dead each time, rf/exp/br_k11.)
        if (!mIsAe && mTask && mTask->Name().rfind("Set off the kennel of switch", 0) == 0)
        {
            continue;
        }
        // (nor while he dashes into a portal past one that keeps to its floor, SlogPortalDashTask: the dash is the way off)
        if (!mIsAe && dynamic_cast<const SlogPortalDashTask*>(mTask.get()))
        {
            continue;
        }
        const SlogMineTask* lure = !mIsAe ? dynamic_cast<const SlogMineTask*>(mTask.get()) : nullptr;
        const Entity* lureMine = lure ? mWorld.Find(lure->Mine()) : nullptr;
        if (lureMine && !lureMine->mGone && std::abs(lureMine->mY2 - slog.mY) <= 20)
        {
            continue;
        }
        if (mAbe.mOnGround)
        {
            // One that is up, or about to be, on his floor
            // (AO: one after him from further off too, a screen back: it follows him onto his. Zulag 2's path 10, the Slog
            // off the ledge over the door: run from onto the next screen, he ran on along the floor into its Slig's sight
            // instead of up to the hidden ledge of 1464,216.)
            const s32 reach = !mIsAe && slog.mChasing ? 1100 : 500;
            if ((slog.mAsleep && !slog.mWaking) || std::abs(slog.mY - mAbe.mY) > 30 || std::abs(slog.mX - mAbe.mX) >= reach)
            {
                continue;
            }
            // (in AO one that is awake only growls where it is until it is angered (AO Slog::Brain_1_Idle: by him within
            // 100 of it, a while): Scrabania's path 9, the Slog by the bird portal at 4650, "chant to open it then turn and
            // run". Fled from as he came onto its screen, he ran into the other one at 2544. The plan keeps him from
            // going by one, Domain's loose Slogs.)
            if (!mIsAe && !slog.mChasing)
            {
                continue;
            }
            node = AbeNode();
        }
        else
        {
            // Coming down next to one, asleep or not: what brings him there may well be what wakes it
            // (judged where he will come down, a few frames before he does)
            if (slog.mY <= mAbe.mY || slog.mY - mAbe.mY > 60 || mAbe.mVelYFp <= 0)
            {
                continue;
            }
            const s32 landX = mAbe.mX + static_cast<s32>(static_cast<s64>(mAbe.mVelXFp) * (slog.mY - mAbe.mY) / mAbe.mVelYFp);
            if (std::abs(slog.mX - landX) >= 60)
            {
                continue;
            }
            node = nav.NodeAt(landX, slog.mY, mAbe.mHalfScale, 30);
        }
        if (node < 0 || Domain::WallBetween(nav, slog.mX, nav.Nodes()[node].mX, nav.Nodes()[node].mY, mAbe.mHalfScale) ||
            Domain::GateBetween(nav, mWorld, slog.mX, nav.Nodes()[node].mX, nav.Nodes()[node].mY, mAbe.mHalfScale))
        {
            continue;
        }
        // (on a floor of its own, a pit between: it does not come over)
        const s32 slogNode = nav.NodeAt(slog.mX, slog.mY, mAbe.mHalfScale, 30);
        // (AO: one after him from the screen before is on his floor all the same, wherever the floor's line ends: it
        // follows him over)
        const bool overScreens = !mIsAe && slog.mChasing && nav.CameraOf(slog.mX, slog.mY - 5) != nav.CameraOf(mAbe.mX, mAbe.mY - 5);
        // (AO: nor yet from one stood still on another screen, half a screen off or more, AoSlogStandsOff)
        if (mAbe.mOnGround && AoSlogStandsOff(mIsAe, slog, mAbe.mX, overScreens))
        {
            continue;
        }
        if (slogNode >= 0 && nav.Nodes()[slogNode].mLine != nav.Nodes()[node].mLine && !overScreens)
        {
            continue;
        }
        s32 refuge = -1;
        bool left = false;
        bool inTime = false;
        s32 fromX = 0;
        s32 lastEdge = -1;
        // (and from that one, up out of its reach is better than a run on into what else is ahead: Zulag 2's path 10, run
        // on along the floor into the Slig of 1539)
        if (!SlogRefuge(slog, node, refuge, left, inTime, fromX, &lastEdge) || (mAbe.mOnGround && inTime && (mAbe.mMove == Move::eRun || mAbe.mMove == Move::eRoll) && mAbe.mFacingLeft == left && !(overScreens && lastEdge >= 0 && (nav.Edges()[lastEdge].mKind == EdgeKind::eRunJump || nav.Edges()[lastEdge].mKind == EdgeKind::eHoistUp))))
        {
            // (at a run away from it with time in hand, or a roll, which is as quick: what he is at is as good)
            continue;
        }
        mSlogFlees++;
        Log(std::string(mAbe.mOnGround ? "a Slog after him" : "coming down next to a Slog") + " at " + std::to_string(slog.mX) + "," + std::to_string(slog.mY) + ": off its floor to " + std::to_string(nav.Nodes()[refuge].mX) + "," + std::to_string(nav.Nodes()[refuge].mY));
        // (the jump at a hoist that was found as the way off is the way the run there takes: what the pilot's own
        // costs make of it otherwise is the long way round by the floor. Bonewerkz' first boiler: on along the
        // floor to the far end of the ledge, into the drill that comes down there.)
        mFleeEdge = lastEdge >= 0 && nav.Edges()[lastEdge].mKind == EdgeKind::eRunJump ? lastEdge : -1;
        mFleeFrame = mAbe.mFrame;
        mWorld.mFleeing = true;
        auto flee = std::make_unique<SlogFleeTask>(refuge, left, fromX, mFleeEdge);
        // (to a well on its floor, in AO: into it there, SlogRefuge's wells)
        for (std::size_t k = 0; !mIsAe && k < nav.Edges().size(); k++)
        {
            const NavEdge& w = nav.Edges()[k];
            if (w.mKind == EdgeKind::eWell && w.mFrom == refuge && std::abs(nav.Nodes()[w.mTo].mY - nav.Nodes()[refuge].mY) <= 45)
            {
                Log("into the well at " + std::to_string(nav.Nodes()[refuge].mX) + " and out at " + std::to_string(nav.Nodes()[w.mTo].mX) + ": the Slog loses him in it");
                flee->SetWell(static_cast<s32>(k));
                break;
            }
        }
        return flee;
    }
    return nullptr;
}

std::unique_ptr<Task> Bot::MakeScrabFlee()
{
    // AO: a Scrab after him on his floor, near: off to the nearest place it can't get at him (Domain::ScrabReaches), by
    // what is quick, not towards it. (The Scrabanian Temple's door 8: the Scrab the lift of 32 brings up as he walks into
    // the zone of 31, "turn and run back to the right and roll under the stone wall as another Scrab chases you".)
    // (not from the Scrab being led away: that is the running from it, ScrabWellLureTask)
    if (mIsAe || !mKnow || !mAbe.mOnGround || mScrabFlees >= 12 || dynamic_cast<const ScrabWellLureTask*>(mTask.get()) || dynamic_cast<const ScrabFightTask*>(mTask.get()))
    {
        return nullptr;
    }
    const NavGraph& nav = mKnow->mNav;
    const s32 here = AbeNode();
    if (here < 0)
    {
        return nullptr;
    }
    const bool reached = Domain::ScrabReaches(nav, mWorld, nav.Nodes()[here].mX, nav.Nodes()[here].mY, nav.Nodes()[here].mHalf);
    for (const ScrabAt& scrab : mWorld.mScrabs)
    {
        const s32 scale = scrab.mHalf ? 2 : 1;
        // (or one on a lift below him on its way up to him: "When the elevator in this room starts to rise, turn and run
        // back to the right". Run from as it came off the lift, 100 off, it had him in 40 frames.)
        bool riding = false;
        for (const LiftAt& lift : mWorld.mLifts)
        {
            riding = riding || (scrab.mX >= lift.mX1 - 10 && scrab.mX <= lift.mX2 + 10 && std::abs(lift.mY - scrab.mY) <= 30 && scrab.mY > mAbe.mY && (scrab.mY - mAbe.mY) * scale <= 500);
        }
        if (scrab.mPossessed || scrab.mFighting || scrab.mHalf != mAbe.mHalfScale || (std::abs(scrab.mY - mAbe.mY) * scale > 30 && !riding) || std::abs(scrab.mX - mAbe.mX) * scale > 400 || (!riding && !reached))
        {
            continue;
        }
        const s32 side = scrab.mX >= mAbe.mX ? 1 : -1;
        // (nor in the timed crossing of its floor, ScrabWaryTask, facing away from it: the stint's next step is off its floor
        // the way he faces. The Stock Yards' path 6: down at 2463,339 from the ledge of 2563 with the Scrab at 2538 turned to
        // him, the reflex's way to the same ledge of 2363 turned him to face it first and it had him; the stint's running
        // jump straight on had him hung from 2363 in 18 frames.)
        if (dynamic_cast<const ScrabWaryTask*>(mTask.get()) && mAbe.mFacingLeft == (side > 0))
        {
            continue;
        }
        // (at a run away from it already, or a roll: what he is at is as good. Door 8's first floor, run from the one at
        // his back to the jump up to the lever: stopped for a run of his own, it had him.)
        if ((mAbe.mMove == Move::eRun || mAbe.mMove == Move::eRoll || !mAbe.Settled()) && mAbe.mFacingLeft == (side > 0))
        {
            continue;
        }
        const NavGraph::EdgeCost all = EdgeCostFn(true);
        const NavGraph* graph = &nav;
        const s32 floorY = mAbe.mY;
        const NavGraph::EdgeCost away = [graph, &all, side, floorY](const NavEdge& e) -> s32
        {
            const NavNode& a = graph->Nodes()[e.mFrom];
            const NavNode& b = graph->Nodes()[e.mTo];
            if (std::abs(b.mY - floorY) <= 45 && (b.mX - a.mX) * side > 0)
            {
                return -1;
            }
            const bool quick = e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHoistUp ||
                               e.mKind == EdgeKind::eHoistDown || e.mKind == EdgeKind::eWell || e.mKind == EdgeKind::eRunJump;
            return quick ? all(e) : -1;
        };
        std::vector<s32> way;
        // (where it can go: along its floors and down off them, from where it comes out onto his floor; not under what is
        // too low to stand under, which he rolls under: "roll under the stone wall as another Scrab chases you")
        std::set<s32> its;
        {
            const s32 start = riding ? here : nav.NodeAt(scrab.mX, scrab.mY, scrab.mHalf, 30);
            std::vector<s32> open{start >= 0 ? start : here};
            its.insert(open.back());
            while (!open.empty())
            {
                const s32 n = open.back();
                open.pop_back();
                for (const NavEdge& e : nav.Edges())
                {
                    // (and over a gap to a floor at its height: chasing one not below it, it jumps off the end of
                    // its floor, Scrab::Brain_ChasingEnemy's ToJump. The Scrabanian Temple's path 5: fled to 3512
                    // over the gap at 3525..3600, it came over after him.)
                    const bool level = (e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRunJump) && std::abs(nav.Nodes()[e.mTo].mY - nav.Nodes()[e.mFrom].mY) <= 10;
                    const bool goes = (e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || level) && !nav.Nodes()[e.mTo].mLow && !nav.Nodes()[e.mFrom].mLow;
                    if (e.mFrom == n && goes && its.insert(e.mTo).second)
                    {
                        open.push_back(e.mTo);
                    }
                }
            }
        }
        const std::set<s32>* reach = &its;
        if (!nav.FindPath(here, [graph, reach](s32 n)
                          { return reach->count(n) == 0 && !graph->Nodes()[n].mLow; },
                          away, way) ||
            way.empty() || way.size() > 16)
        {
            continue;
        }
        const s32 refuge = nav.Edges()[way.back()].mTo;
        // (only a refuge the run there can be made to: the way above may lead down onto a Scrab's floor, which the run
        // (GoToTask, not past Scrabs) won't take. The Scrabanian Temple's path 5, on the ledge of 4586,1181 with the
        // Scrab coming up below on its lift: off to 3412,1178 by a drop onto its floor, refused, and fled to again and
        // again in the same frame until the bot stopped there.)
        std::vector<s32> run;
        if (!nav.FindPath(here, refuge, EdgeCostFn(), run))
        {
            continue;
        }
        mScrabFlees++;
        Log("a Scrab after him at " + std::to_string(scrab.mX) + "," + std::to_string(scrab.mY) + ": off to " + std::to_string(nav.Nodes()[refuge].mX) + "," + std::to_string(nav.Nodes()[refuge].mY) + ", where it can't get at him");
        mWorld.mFleeing = true;
        auto go = std::make_unique<GoToTask>("out of the Scrab's reach", [refuge](s32 n)
                                             { return n == refuge; });
        go->SetHurry(true);
        return go;
    }
    return nullptr;
}

u64 Bot::TakeOverKey(const Domain& domain, const Goap::Action& action)
{
    if (action.mTag < 0 || action.mTag >= static_cast<s32>(domain.mSteps.size()))
    {
        return 0;
    }
    const DomainStep& step = domain.mSteps[static_cast<std::size_t>(action.mTag)];
    if (step.mKind != StepKind::eBurstSlig || step.mEntity == 0 || step.mEdge < 0)
    {
        return 0;
    }
    return (static_cast<u64>(step.mEntity) << 32) | static_cast<u64>(static_cast<u32>(step.mEdge));
}

s32 Bot::AoSligFloorCost(const NavGraph& nav, const NavEdge& e, const std::vector<SligAt>& sligs)
{
    const NavNode& from = nav.Nodes()[static_cast<std::size_t>(e.mFrom)];
    const NavNode& node = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
    if (from.mLine == node.mLine)
    {
        return 0;
    }
    const s32 cam = nav.CameraOf(node.mX, node.mY - 5);
    for (const SligAt& slig : sligs)
    {
        if (!slig.mAsleep && !slig.mPossessed && slig.mHalf == node.mHalf && std::abs(slig.mY - node.mY) <= (node.mHalf ? 25 : 45) && nav.CameraOf(slig.mX, slig.mY - 5) == cam)
        {
            return kSligFloorCost;
        }
    }
    return 0;
}

std::unique_ptr<Task> Bot::MakeFlee()
{
    if (std::unique_ptr<Task> slog = MakeSlogFlee())
    {
        return slog;
    }
    if (std::unique_ptr<Task> scrab = MakeScrabFlee())
    {
        return scrab;
    }
    // (AO: out in a window timed against the Slig's beat: its facing is read by the task, which goes back by it)
    if (InWindow())
    {
        return nullptr;
    }
    // A Slig awake right next to him on his floor, out in the open (he came down beside one that slept, and the
    // landing woke it): it takes a while to come round and shoot, enough to get off its floor if a way is at
    // hand (a well, a hoist). Chanting there is too slow: measured, he is shot 50 frames before it takes.
    // (One that waits before it shoots is run from too: the sneak he was at when it woke is not gone on with.)
    // (hung from the end of its floor he is not seen, and is not on it)
    // (not in a try that sneaks every step: that try is to get by the Slig unheard, and a run from it is heard)
    // (not at a boom machine: its noise turns the Slig, and the run off its screen that the task is at then is
    // the way out)
    // (nor with a grenade thrown from a shadow: the Slig it is for turns to its noise, and out of the shadow is
    // into its sight. The Barracks' path 7: shot as he left the shadow at 562 for this.)
    if (mAmbushes < 8 && !(mIsAe && mAbe.mFrame < mKeepOnUntil) && !mWorld.mInvisible && mAbe.mMove != Move::eHang && !(LookNow() && mVary == Lookahead::Way::eQuiet) && !dynamic_cast<const GetRocksTask*>(mTask.get()) && !dynamic_cast<const GrenadeSligTask*>(mTask.get()) && !IsThrowingAGrenadeByAnOrb(mTask.get()) &&
        !dynamic_cast<const SligCallTask*>(mTask.get()) && !(dynamic_cast<const SligLockTask*>(mTask.get()) && static_cast<const SligLockTask*>(mTask.get())->Luring()) &&
        // (arming a bomb for the Slig: up on its floor behind its back, timed to it, DisarmTask)
        !(dynamic_cast<const DisarmTask*>(mTask.get()) && static_cast<const DisarmTask*>(mTask.get())->Arming()) &&
        // (AO: on an errand to greet a Slig off its floor, timed by the Sligs' tracks: GreetOffTask::Exposed)
        !(dynamic_cast<const GreetOffTask*>(mTask.get()) && static_cast<const GreetOffTask*>(mTask.get())->Exposed()) &&
        !(dynamic_cast<const RideCarTask*>(mTask.get()) && static_cast<const RideCarTask*>(mTask.get())->Luring()) &&
        // (AE, saving them: up behind a Slig on its own floor to pull the lever that drops its drill on it, timed to its back)
        !(dynamic_cast<const HangDrillSligTask*>(mTask.get()) && static_cast<const HangDrillSligTask*>(mTask.get())->Exposed()))
    {
        const NavGraph& nav = mKnow->mNav;
        const s32 cam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
        const s32 node = AbeNode();
        // (or stood still in a cell that hides one who does: to run from there is to come out into its sight)
        const bool hidden = node >= 0 && (nav.Nodes()[node].mHidden || (nav.Nodes()[node].mHiddenStill && mAbe.mMove == Move::eIdle));
        // (AO: not while he is drawing one off its screen: on away from it at a run is the way. Turned back to the hoist by
        // it, he was shot: Zulag 2's path 10.)
        const bool luring = mTask && mTask->Name().rfind("Lure Slig#", 0) == 0;
        // (AO: nor while he takes over the Slig a lever has let out onto him, from behind it: its first shots go the other
        // way, and run from, it turned and shot him. Domain's SpawnedSligTakeOvers, the Rupture Farms return's path 4.)
        // (nor while he runs to the ledge a lever's spawner Slig walks under, to take it over from there as it comes: run off
        // its floor by the reflex, he stood at 465 watching the lift it came down on, and it shot him. The Rupture Farms
        // return's path 7, Domain::SpawnWalkOffCell.)
        const bool spawnTake = !mIsAe && (mTaskAction.find(" it lets out and shoot ") != std::string::npos || (!mWalkOffAction.empty() && mTaskAction == mWalkOffAction));
        for (const SligAt& slig : luring || spawnTake ? NoneOf<SligAt>() : mWorld.mSligs)
        {
            // (AO: or one level with him across a gap on his screen, facing him: it shoots across, and the way is off its
            // screen. The Stock Yards' way back, path 3: up on the ledge of 3587..3687,697 out of the Slog's reach, the Slig
            // of the ledge over the tunnel walks to the end of its beat at 3425 and shoots him from there: "Run to the right
            // before the Slig arrives to kill you". Walked to the screen's edge at 3687, he was shot at 3625 each time.)
            const s32 sligNode = !mIsAe && node >= 0 ? nav.NodeAt(slig.mX, slig.mY, slig.mHalf, 30) : -1;
            const bool across = sligNode >= 0 && nav.Nodes()[sligNode].mLine != nav.Nodes()[node].mLine && std::abs(slig.mY - mAbe.mY) <= 10 && slig.mFacingLeft == (mAbe.mX < slig.mX) &&
                                !Domain::WallBetween(nav, slig.mX, mAbe.mX, mAbe.mY, mAbe.mHalfScale);
            const s32 near = (mAbe.mHalfScale ? 100 : 200) * (across ? 2 : 1);
            // (AO: or one coming down onto his floor from just over it, falling in or on a lift: Zulag 2's path 2, the Slig
            // the lever of 2513 lets fall onto the lift beside him, shot him as it stopped. Motions 7, 41 and 48.)
            const bool coming = !mIsAe && slig.mY < mAbe.mY && mAbe.mY - slig.mY <= 150 && (slig.mMotion == 7 || slig.mMotion == 41 || slig.mMotion == 48);
            // (and he already off at a run from it: let be. Stopped for the hoist down beside him, he was shot.)
            if (coming && mAbe.mMove == Move::eRun)
            {
                continue;
            }
            // (AO: nor while he goes out by the exit a few cells along his floor the other way from it, Domain::ExitAway: out
            // is the way off. Rupture Farms' path 20: run from at 290 back to the hoist of 340, by the Slig of 590 that his
            // landing woke, with the exit at 240, he was shot.)
            const ExitTask* exiting = dynamic_cast<const ExitTask*>(mTask.get());
            if (!mIsAe && exiting && Domain::ExitAway(nav, node, slig.mX) == exiting->ExitIndex())
            {
                continue;
            }
            if (node < 0 || hidden || slig.mAsleep || slig.mPossessed || slig.mHalf != mAbe.mHalfScale || (std::abs(slig.mY - mAbe.mY) > (mAbe.mHalfScale ? 25 : 45) && !coming) || std::abs(slig.mX - mAbe.mX) >= near || nav.CameraOf(slig.mX, slig.mY - 5) != cam)
            {
                continue;
            }
            // (AO, saving them: nor one across a gap, farther off than one of his own floor is run from, while he is on his way
            // to swap floors with a Slig, SwapFloorsTask: that way goes down off its level a few cells on, and run from, the
            // way there waits on this one dead for the rest of the visit, Domain's crossings onto the floor of a Slig he has
            // run from. The Rupture Farms return's path 15, the Slig of 4354,212 across the gap from 4661,213 on the way down
            // to Slig#11006's ledge: gone on past it for the grenade (a task this is not for), 16 times of 16, it never shot.)
            // (nor the Slig he swaps floors with: it is to come after him, off its ledge. Come down onto the ledge beside it at
            // 4636,693, he was sent back up to 315 by this, and the way was shut for the visit.)
            const SequenceTask* sequence = dynamic_cast<const SequenceTask*>(mTask.get());
            const SwapFloorsTask* swapping = sequence ? dynamic_cast<const SwapFloorsTask*>(sequence->First()) : nullptr;
            if (!mIsAe && swapping && ((across && std::abs(slig.mX - mAbe.mX) >= near / 2) || (slig.mId != 0 && slig.mId == swapping->Slig())))
            {
                continue;
            }
            // (AE, saving them, the Brewery: nor, while he opens a Slig lock, the Slig it calls as it falls in past the end of
            // his floor, onto the floor under it. Zulag 4's path 19: the Slig of 938,544 seen at 937,600 next to him at
            // 887,640; run from, he went down onto its floor at 720 and was shot.)
            if (mIsAe && SavesMudokons() && mWorld.mBrewery && dynamic_cast<const SligLockTask*>(mTask.get()))
            {
                s32 x1 = 1 << 30;
                s32 x2 = -(1 << 30);
                for (const NavNode& n : nav.Nodes())
                {
                    if (n.mLine == nav.Nodes()[node].mLine)
                    {
                        x1 = std::min(x1, n.mX);
                        x2 = std::max(x2, n.mX);
                    }
                }
                const s32 margin = NavGraph::GridStep(mAbe.mHalfScale) / 2;
                if (slig.mX < x1 - margin || slig.mX > x2 + margin)
                {
                    continue;
                }
            }
            // (AE, saving them: nor where a teleporter has just let him out with the way on off that screen along its floor:
            // the run off its end that the step in hand makes is the way off. Secret 22's top floor: run from the Slig of 587
            // to an end of the fall from 787, the plates there took him round and round between it and 808,328.)
            // (nor for a while after that run began: off the end of that floor the plates under it take him on. Secret 22: down
            // on the plate of 862,460 by the Slig of 1012 he ran from it instead, round to 808,328 and the lever there.)
            if (mIsAe && SavesMudokons() && (TeleRunning() || (mTeleOffDoneAt != 0 && mAbe.mFrame >= mTeleOffDoneAt && mAbe.mFrame - mTeleOffDoneAt < 150)))
            {
                continue;
            }
            // (level with him: on the background a floor 41 under a Slig's is another floor, as 82 is in front. The
            // brewery's fourth Zulag: the lever's floor at 380 under the Sligs of 339 and 309.)
            // (not one that stands with its back to him: he has come up behind it on purpose, and a run from
            // there is what turns it round. The Barracks' path 7: at the boom machine, 150 behind the Slig that
            // stands at 462 for 120 frames each way.)
            // (unless he is in the next cell to it: that is not behind it for long, and his way is on past it. The
            // Barracks' path 1, the Slig that stands at 1962,1400 between the ledge he comes up at and the well:
            // sneaked up to from behind and on past its face, he was shot each time; at a run past it and into
            // the well he is not.)
            // (and the step of the plan in hand goes to where it stands or beyond, on its floor: one he has come
            // up behind to go the other way is left be. The Barracks' bombing range: up behind the Slig on the
            // ledge at 1162,399 and on into the tunnel over it, he ran from it instead and never got there.)
            bool past = false;
            {
                const std::size_t arrow = mTaskAction.rfind("->");
                const std::size_t comma = arrow == std::string::npos ? std::string::npos : mTaskAction.find(',', arrow);
                if (std::abs(slig.mX - mAbe.mX) <= 40 && mTaskAction.rfind("Cross ", 0) == 0 && comma != std::string::npos)
                {
                    const s32 toX = std::atoi(mTaskAction.substr(arrow + 2, comma - arrow - 2).c_str());
                    const s32 toY = std::atoi(mTaskAction.substr(comma + 1).c_str());
                    past = std::abs(toY - slig.mY) <= 45 && (toX - slig.mX) * (mAbe.mX - slig.mX) <= 0;
                }
            }
            // (one turning round, Motion_5_TurnAroundStanding, faces the way it turns to: the turn is how it goes off the
            // end of its beat, with its back to him. The Barracks' path 1: out of the shadow at 1587 as the Slig at 1662
            // turned to go, he ran from it past it and was shot.)
            const bool turning = mIsAe && slig.mMotion == 5;
            const bool facingLeft = turning ? !slig.mFacingLeft : slig.mFacingLeft;
            if (mIsAe && (slig.mMotion == 0 || turning) && facingLeft == (mAbe.mX > slig.mX) && !past)
            {
                continue;
            }
            // (AO: nor one the map has stand and listen, Slig::Brain_Idle, that stands with its back to him while he does not
            // run: it walks no beat and turns only to a noise. Paramonia's path 2, the Slig of 1464 by the mine of 1491:
            // "Sneak toward the Slig and crouch and roll a rock into the bomb"; sneaked up to 1364 behind it he was let be
            // (measured), run from, it chased him to the lift and shot him there over and over.)
            if (!mIsAe && slig.mMotion == 0 && slig.mFacingLeft == (mAbe.mX > slig.mX) && !past && mAbe.mMove != Move::eRun)
            {
                const Entity* standing = mWorld.Find(slig.mId);
                if (standing && standing->mKind == EntityKind::eSlig && standing->mInputs[6] == 1)
                {
                    continue;
                }
            }
            // (nor one beyond an open gate whose lever is by him on his side: the lever is what he is there for, and
            // it shuts the gate on it. FeeCo's Executive Offices: landed beside the lever with both Sligs at the
            // left side, he ran from them and never pulled it.)
            if (mIsAe)
            {
                bool gateBetween = false;
                for (const NavFeature& f : nav.Input().mFeatures)
                {
                    if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mBeam || f.mStartClosed || f.mSwitch <= 1 || f.mHalf != mAbe.mHalfScale || std::abs(f.mY1 - mAbe.mY) > 30 || mWorld.Switch(f.mSwitch) != 0)
                    {
                        continue;
                    }
                    const s32 gateX = (f.mX1 + f.mX2) / 2;
                    if ((slig.mX - gateX) * (mAbe.mX - gateX) >= 0)
                    {
                        continue;
                    }
                    for (const Entity& lever : mWorld.mEntities)
                    {
                        gateBetween = gateBetween || (lever.mKind == EntityKind::eLever && lever.mSwitch == f.mSwitch && std::abs(lever.mY2 - mAbe.mY) <= 30 && (lever.CentreX() - gateX) * (mAbe.mX - gateX) > 0 && std::abs(lever.CentreX() - mAbe.mX) <= 150);
                    }
                }
                if (gateBetween)
                {
                    continue;
                }
            }
            // (nor one that walks away from him on a screen with shadows, while he sneaks after it: that is the way
            // from one shadow to the next. FeeCo's Executive Offices: "Sneak behind the Slig to the shadow on the
            // right of the Glukkon transporter". Turned back from it at 1687, he was in its sight when it turned.)
            if (mIsAe && slig.mMotion == 2 && slig.mFacingLeft == (mAbe.mX > slig.mX) && mAbe.mMove != Move::eRun)
            {
                bool shadows = false;
                const s32 cam = nav.CameraOf(mAbe.mX, mAbe.mY - 5);
                for (const NavNode& n : nav.Nodes())
                {
                    shadows = shadows || (n.mHidden && n.mHalf == mAbe.mHalfScale && std::abs(n.mY - mAbe.mY) <= 30 && nav.CameraOf(n.mX, n.mY - 5) == cam);
                }
                if (shadows)
                {
                    continue;
                }
            }
            // (AE, saving them: nor one well behind him as he is about to go off its screen away from it, his floor going on
            // onto the next: on and off the screen, out of its sight. Necrum's path 5, secret 12: the lower Slig of 2762 woke as
            // he rolled out at 2637, and sent back into the shadow at 2687 he was shot there five times. "Wait until he goes
            // right again and sneak off the screen to the left.")
            if (mIsAe && SavesMudokons() && std::abs(slig.mX - mAbe.mX) >= 100)
            {
                const s32 away = mAbe.mX > slig.mX ? 1 : -1;
                const s32 camW = nav.Input().mCamW;
                const s32 edge = camW > 0 ? (mAbe.mX / camW + (away > 0 ? 1 : 0)) * camW : 0;
                if (camW > 0 && std::abs(edge - mAbe.mX) <= 50 && nav.NodeAt(edge + away * 37, mAbe.mY, mAbe.mHalfScale, 12) >= 0)
                {
                    continue;
                }
            }
            // (a shadow a cell or two from him on his floor, short of the Slig: into it, and he stands still there.
            // Zulag 9's sixth level: "drop and immediately sneak one step forward to the shadow"; sent back up the
            // hoist instead, in its sight, he was shot.)
            // (under a security orb, and one whose beat never leaves the screen, close by: no chanting it over, no
            // waiting it out, and no getting off its floor before it is on him. FeeCo's path 7, 187 off: his plan's
            // way down was the better.)
            bool orbHere = false;
            for (const Entity& o : mWorld.mEntities)
            {
                orbHere = orbHere || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && nav.CameraOf(o.mX1, o.mY1) == nav.CameraOf(mAbe.mX, mAbe.mY - 5));
            }
            // (and stood still in one already: he stays. Run for the hoist from the shadow by the Brew machine, Zulag
            // 9's sixth level, he went past the Slig and was shot.)
            if (mIsAe && orbHere && BeatStaysOnScreen(slig) && (nav.Nodes()[node].mHidden || nav.Nodes()[node].mHiddenStill) && mAbe.mMove == Move::eIdle)
            {
                continue;
            }
            if (mIsAe && orbHere && std::abs(slig.mX - mAbe.mX) <= 125 && BeatStaysOnScreen(slig) && !nav.Nodes()[node].mHidden && !nav.Nodes()[node].mHiddenStill)
            {
                const s32 cellW = NavGraph::GridStep(mAbe.mHalfScale);
                s32 shade = -1;
                for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                {
                    const NavNode& h = nav.Nodes()[n];
                    if ((h.mHidden || h.mHiddenStill) && h.mLine == nav.Nodes()[node].mLine && std::abs(h.mX - mAbe.mX) <= 2 * cellW && std::abs(h.mX - slig.mX) >= 50 &&
                        (shade < 0 || std::abs(h.mX - mAbe.mX) < std::abs(nav.Nodes()[shade].mX - mAbe.mX)))
                    {
                        shade = static_cast<s32>(n);
                    }
                }
                if (shade >= 0)
                {
                    mAmbushes++;
                    Log("a Slig is awake next to Abe at " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + ": into the shadow at " + std::to_string(nav.Nodes()[shade].mX) + " and still");
                    return std::make_unique<GoToTask>("into the shadow by the Slig", [shade](s32 n)
                                                      { return n == shade; });
                }
            }
            const NavGraph* graph = &nav;
            const s32 floorY = mAbe.mY;
            const auto away = [graph, floorY, across, cam](s32 n)
            {
                // (across a gap: off its screen only. Down off the ledge was onto the Slog's floor under it, and back over the
                // gap onto the Slig's own: the Stock Yards' way back, path 3.)
                return across ? graph->CameraOf(graph->Nodes()[n].mX, graph->Nodes()[n].mY - 5) != cam : std::abs(graph->Nodes()[n].mY - floorY) > 45;
            };
            std::vector<s32> way;
            // (as far as he runs in the time it takes to shoot: measured on the Mines' path 10, shot 96 frames
            // after it woke with the well ten cells on, which is 40 frames at a run)
            // (by the quick ways only: the nearest other floor may be down a hoist, which is no escape)
            const NavGraph::EdgeCost all = EdgeCostFn();
            // (looking ahead a door is one too: he is gone through it sooner than he is up a hoist, and the
            // tries find the moment. The Barracks' path 1: the door at 2037,380, a cell on from where he ran
            // back from the Slig at 2187 every time.)
            const bool doors = LookNow();
            // (a step off the end of the floor is the quickest of all: 6 frames and he is falling. Not one that
            // ends hung from a ledge or in a well. The Barracks' path 7: the Slig the lever at 400,860 calls
            // comes down a cell from him, and the walkthrough's "immediately run right to fall to the lower
            // level".)
            // (nor from the cell behind one that stands with its back to him: he has just come up there to get by
            // it, and a step back off the floor is where he came from. The Barracks' path 1: up behind the Slig
            // at 1962,1400 and off the ledge again five times over, with the well three cells on past it.)
            const bool behind = mIsAe && past && slig.mMotion == 0 && slig.mFacingLeft == (mAbe.mX > slig.mX);
            const bool aoSaves = !mIsAe && SavesMudokons();
            const World& worldNow = mWorld;
            const auto drop = [behind, aoSaves, &nav, &worldNow](const NavEdge& e)
            {
                // (AO, saving them: nor one that lands level with another awake Slig, which shoots him as he comes down. The Stock Yards' path 1,
                // Secret B: off the top floor at 5640 from the Slig that woke by him, and down in the line of the one on the floor below, shot at
                // 5692.)
                if (aoSaves && GoToTask::FallLandsInLine(nav, worldNow, e))
                {
                    return false;
                }
                // (nor one down a lift's shaft onto the lift below: that is past the Slig as often as not)
                return e.mKind == EdgeKind::eFall && !e.mHung && e.mWell < 0 && e.mShaft < 0 && !behind;
            };
            // (and a running jump up a hoist, which is quicker than the hoist: twenty frames from a stand three cells
            // from it. Bonewerkz' path 1: the Slig his landing wakes, and "run and jump to the middle platform".)
            const auto leap = [&nav](const NavEdge& e)
            {
                return e.mKind == EdgeKind::eRunJump && e.mFeature >= 0 && nav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist;
            };
            // (AO: down a hoist from where he stands, the first thing: Zulag 2's path 2, at the hoist of 2488 by the lever)
            const bool ao = !mIsAe;
            const auto hoistDown = [ao, node, across](const NavEdge& e)
            {
                return ao && !across && e.mKind == EdgeKind::eHoistDown && e.mFrom == node;
            };
            const NavGraph::EdgeCost quickOnly = [&all, doors, &drop, &leap, &hoistDown, coming](const NavEdge& e) -> s32
            {
                // (before any walk off: no turn first. The walk off the other way took a turn, and he was shot as it ended.)
                if (hoistDown(e))
                {
                    return all(e) < 0 ? -1 : 1;
                }
                // (nor the lift that Slig rides down on: waited for, he was shot. Zulag 2's path 2.)
                if (coming && e.mKind == EdgeKind::eLift)
                {
                    return -1;
                }
                if (leap(e))
                {
                    return all(e) < 0 ? -1 : 20;
                }
                // (a lift he stands on is the quickest of all: it takes him off the floor as he stands)
                if (e.mKind == EdgeKind::eLift)
                {
                    return all(e) < 0 ? -1 : 10;
                }
                // (and a lift he stands on: it takes him off the floor as he stands. "Hop ... to the middle of the lift when
                // the Slig faces left, and immediately go down.")
                return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eWell || e.mKind == EdgeKind::eHoistUp || e.mKind == EdgeKind::eLift || drop(e) || (doors && e.mKind == EdgeKind::eDoor) ? all(e) : -1;
            };
            // (cells are half as long at half scale)
            const std::size_t most = mAbe.mHalfScale ? 24 : 12;
            bool found = nav.FindPath(node, away, quickOnly, way);
            // (not one along its floor past it, under an orb: that is into its arms. Zulag 9's sixth level, from the
            // Brew machine at 687 to the hoist at 512 with the Slig at 542 between.)
            for (s32 idx : found && mIsAe && orbHere ? way : std::vector<s32>{})
            {
                const NavNode& a = nav.Nodes()[nav.Edges()[idx].mFrom];
                const NavNode& b = nav.Nodes()[nav.Edges()[idx].mTo];
                if (std::abs(a.mY - slig.mY) <= 45 && std::abs(b.mY - slig.mY) <= 45 && (a.mX - slig.mX) * (b.mX - slig.mX) <= 0)
                {
                    found = false;
                }
            }
            if (!found || way.size() > most)
            {
                if (mFleeWhy++ == 0)
                {
                    Log("a Slig is awake next to Abe at " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + " and there is no quick way off its floor (" + (found ? std::to_string(way.size()) + " steps" : std::string("none")) + ")");
                }
            }
            if (found && way.size() <= most)
            {
                bool quick = true;
                for (s32 edge : way)
                {
                    const EdgeKind kind = nav.Edges()[edge].mKind;
                    quick = quick && (kind == EdgeKind::eWalk || kind == EdgeKind::eWell || kind == EdgeKind::eHoistUp || kind == EdgeKind::eLift || drop(nav.Edges()[edge]) || leap(nav.Edges()[edge]) || hoistDown(nav.Edges()[edge]) || (doors && kind == EdgeKind::eDoor));
                }
                if (quick)
                {
                    mAmbushes++;
                    if (!mIsAe && slig.mId != 0)
                    {
                        mWorld.mSligsFled[slig.mId]++;
                    }
                    Log("a Slig is awake next to Abe at " + std::to_string(slig.mX) + "," + std::to_string(slig.mY) + ": off its floor before it shoots");
                    // (AO, one coming down onto his floor: walked straight on off its end the way he faces, at a run held
                    // all the way, which a GoTo aimed at the near cell made a walk. Zulag 2's path 2.)
                    bool straightOff = coming && !way.empty() && nav.Edges()[way.back()].mKind == EdgeKind::eFall;
                    for (s32 edge : way)
                    {
                        const NavEdge& e = nav.Edges()[edge];
                        straightOff = straightOff && (e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall) && e.mLeft == mAbe.mFacingLeft;
                    }
                    if (straightOff)
                    {
                        return MakeRunOffTask(mAbe.mFacingLeft);
                    }
                    // (to where that quick way ends: left to find any way off the floor, it took the hoist down
                    // behind him in the Barracks' first path, with the well three cells on past the guard)
                    const s32 end = nav.Edges()[way.back()].mTo;
                    // (or, where that is a cell by a screen's edge, a cell or two on along its floor: a stop there slides him
                    // over the edge and back, and he went to and fro over it for 24,000 frames. The Rupture Farms return's hub,
                    // from the Slig of 1364,316 to 2288 past the edge of 1639.)
                    const NavGraph* graph = &nav;
                    const bool edgeEnd = nav.AtScreenEdge(end);
                    auto go = std::make_unique<GoToTask>("off the floor of the Slig that woke", [end, edgeEnd, graph](s32 n)
                                                         {
                                                             // (the cell itself only where it is not by the edge: the way there is planned to the
                                                             // nearest goal, and a goal the walk only passes is never stopped at. Walked to 2288,
                                                             // he went on to 2313 and back, and over the edge again.)
                                                             if (!edgeEnd)
                                                             {
                                                                 return n == end;
                                                             }
                                                             const NavNode& a = graph->Nodes()[n];
                                                             const NavNode& b = graph->Nodes()[end];
                                                             return n != end && !graph->AtScreenEdge(n) && a.mLine == b.mLine && a.mHalf == b.mHalf && std::abs(a.mX - b.mX) <= 2 * NavGraph::GridStep(b.mHalf);
                                                         });
                    // (no creeping: it is awake already, and has him in a second or two)
                    go->SetHurry(true);
                    return go;
                }
            }
        }
    }
    return nullptr;
}

} // namespace BotAe
