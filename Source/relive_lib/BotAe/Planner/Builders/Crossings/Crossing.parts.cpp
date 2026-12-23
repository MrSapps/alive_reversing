#include "../../../Domain.hpp"
#include "../../../Actions/TaskBase.hpp"
#include "../../../BeatWay.hpp"
#include "../../../FollowBelow.hpp"
#include "../../../FartFlight.hpp"
#include "../../../ZCrossing.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../DomainHelpers.hpp"

#include "Crossing.hpp"

namespace BotAe {

// The edge and the regions it joins: one inside a region, or one that cannot be used now, is left.
std::optional<CrossingVerdict> Domain::Builder::TakeTheEdgeIfItIsUsed(Crossing& crossing)
{
    const std::function<bool(s32 edge)>& edgeUsable = mEdgeUsable;
    const std::vector<NavEdge>& edges = mEdges;
    Domain& d = mD;
    const std::size_t& i = crossing.mI;

    crossing.mE = &edges[i];
    const NavEdge& e = *crossing.mE;
    crossing.mRf = d.mRegions[e.mFrom];
    const s32& rf = crossing.mRf;
    crossing.mRt = d.mRegions[e.mTo];
    const s32& rt = crossing.mRt;
    if (rf == rt || (edgeUsable && !edgeUsable(static_cast<s32>(i))))
    {
        return CrossingVerdict::eSkipThisEdge;
    }
    return std::nullopt;
}

// The condition the edge carries, if any (a gate, a trap door, a mine, an electric wall); not the cheapest of its
// kind between the two regions: left.
std::optional<CrossingVerdict> Domain::Builder::LeaveAllButTheCheapestWayOfEachKind(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    std::map<std::tuple<s32, s32, s32>, std::pair<s32, std::size_t>>& cheapest = mCheapest;
    const std::size_t& i = crossing.mI;
    const NavEdge& e = *crossing.mE;
    const s32& rf = crossing.mRf;
    const s32& rt = crossing.mRt;

    crossing.mCondSwitch = 0;
    s32& condSwitch = crossing.mCondSwitch;
    crossing.mCondValue = 0;
    s32& condValue = crossing.mCondValue;
    crossing.mBarrier = nav.Condition(e, &condSwitch, &condValue);
    const bool& barrier = crossing.mBarrier;
    if (cheapest[std::make_tuple(rf, rt, CheapestApart(e, barrier))].second != i)
    {
        return CrossingVerdict::eSkipThisEdge;
    }
    return std::nullopt;
}

// AO: nor down a lift's shaft with the lift standing at that stop now, nor where the way to it is that lift ridden
// down.
std::optional<CrossingVerdict> Domain::Builder::LeaveTheWayDownAShaftWhereTheLiftStandsInAo(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;

    // (AO: nor down a lift's shaft with the lift standing at that stop now: it stays where it was last ridden to, and
    // the way down is onto it, not past it. The Rupture Farms return's path 4: "fall 1389,675 -> 1414,774" with the lift
    // at 675, planned on, and the walk to it went round by the far screen into the Slig there.)
    if (nav.Input().mLiftsStay && e.mShaft >= 0)
    {
        const NavFeature& stop = nav.Input().mFeatures[static_cast<std::size_t>(e.mShaft)];
        if (world.LiftAtStop(stop.mX1, stop.mX2, stop.mY1, stop.mA != 0))
        {
            return CrossingVerdict::eSkipThisEdge;
        }
        // (nor where the way to it is that lift, ridden down to that stop: it is there then. Planned from its top stop
        // with the lift up there, the same fall.)
        std::vector<s32> way;
        if (mAbeNode >= 0 && mAbeNode != e.mFrom &&
            !nav.FindPath(mAbeNode, e.mFrom, [&nav, &stop](const NavEdge& w) -> s32
                          {
                              const s32 a = nav.Nodes()[w.mFrom].mLiftStop;
                              const s32 b = nav.Nodes()[w.mTo].mLiftStop;
                              const bool same = w.mKind == EdgeKind::eLift && ((a >= 0 && nav.Input().mFeatures[static_cast<std::size_t>(a)].mB == stop.mB) ||
                                                                               (b >= 0 && nav.Input().mFeatures[static_cast<std::size_t>(b)].mB == stop.mB));
                              return same ? -1 : w.mCost;
                          },
                          way))
        {
            return CrossingVerdict::eSkipThisEdge;
        }
    }
    return std::nullopt;
}

// What the crossing needs: to be in the region it starts from; AE, saving them: for a hop over a scrap of floor, the
// Mudokons of the floor it lands on saved.
std::optional<CrossingVerdict> Domain::Builder::NeedHisRegionAndTheMudokonsOfTheFloorAScrapHopLandsOnInAe(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;

    crossing.mPre = {regionFact(e.mFrom)};
    std::vector<Goap::Fact>& pre = crossing.mPre;
    // (AE, saving them: a hop over a scrap of floor, NavEdge::mOverScrap, once the Mudokons of the floor it lands on are
    // saved, as Bot's costs have it: till then they are chanted for from above. The Barracks' path 5, Secret 19's pair
    // at 3237,2300 under 3137,2180: planned as a way to them, the rescue found it refused and was given up, bk_v118.)
    for (const u32 id : nav.Input().mIsAe && mSaves ? OverScrapMudokons(nav, world, e) : std::vector<u32>{})
    {
        pre.push_back({Key::Mud(id), 1});
    }
    return std::nullopt;
}

// AO: on from the floor of a Slig that a timed mine by it can get, off the far side of it from that mine: with it
// dead first.
std::optional<CrossingVerdict> Domain::Builder::NeedTheSligByATimedMineDeadBeforeWalkingByItInAo(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;

    // (AO: on from the floor of a Slig that a timed mine by it can get, off the far side of it from that mine: with it
    // dead first. Walked by under its nose it wakes and shoots: the Rupture Farms return's path 4, the Slig of 3612 by
    // the mine of 3587, on the way to path 8 at 3687.)
    for (const Entity& slig : nav.Input().mIsAe ? NoneOf<Entity>() : world.mEntities)
    {
        s32 arm = -1;
        const Entity* mine = slig.mKind == EntityKind::eSlig && !d.mStart.Has({Key::Mud(slig.mId), 2}) ? TimedMineFor(nav, world, slig, &arm, nullptr) : nullptr;
        const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
        if (mine && nav.Nodes()[e.mFrom].mLine == nav.Nodes()[arm].mLine && nav.Nodes()[e.mTo].mLine != nav.Nodes()[arm].mLine &&
            (nav.Nodes()[e.mFrom].mX - sx) * (sx - mine->CentreX()) > 0)
        {
            pre.push_back({Key::Mud(slig.mId), 2});
        }
    }
    return std::nullopt;
}

// Onto the stop of a lift away: once it is brought there (AO: or there now); a lift ridden past a floor a Slig is
// awake on, the beast's bell, a Slig's floor ridden onto: with those Sligs dead.
std::optional<CrossingVerdict> Domain::Builder::NeedTheLiftOrTheBeastThereAndTheSligsOfTheRideDead(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;

    // (onto the stop of a lift away: once it is brought there)
    if (OntoLiftAway(nav, world, e))
    {
        pre.push_back({Key::LiftAt(nav.Nodes()[e.mTo].mLiftStop), 1});
    }
    // (AO, saving them: and onto the stop of one there now, while it still is: a way off another of its stops takes it away
    // (Key::LiftAt in the start, and given by the ways off its stops))
    else if (mSaves && nav.Input().mLiftsStay && e.mKind != EdgeKind::eLift && nav.Nodes()[e.mTo].mLiftStop >= 0 && nav.Nodes()[e.mFrom].mLiftStop < 0 &&
             d.mStart.Get(Key::LiftAt(nav.Nodes()[e.mTo].mLiftStop)) == 1)
    {
        pre.push_back({Key::LiftAt(nav.Nodes()[e.mTo].mLiftStop), 1});
    }
    // (onto the beast he rides where it comes once its bell is rung)
    // (AO: a lift ridden past a floor a Slig is awake on: with those Sligs dead)
    {
        std::vector<u32> past;
        LiftPastSligs(nav, world, e, &past);
        for (const u32 slig : past)
        {
            pre.push_back({Key::Mud(slig), 2});
        }
    }
    const s32 mountSwitch = e.mKind == EdgeKind::eMount ? MountFrom(nav, world, e.mFrom) : 0;
    if (mountSwitch > 0)
    {
        pre.push_back({Key::Switch(mountSwitch), 1});
    }
    // (ridden onto a Slig's floor: with it dead. Scrabania's path 1, the Slig of 1501..2599 the guide smashes with
    // the rock of the lever at 2577 before he rides by.)
    if (const u32 guard = RideOntoSlig(nav, world, e))
    {
        pre.push_back({Key::Mud(guard), 2});
    }
    return std::nullopt;
}

// The switch that shuts the way set, unless it goes by turns by itself (an angry worker's lever, a zone's trap doors
// in AE) or is a lift's mover.
std::optional<CrossingVerdict> Domain::Builder::NeedTheSwitchOfTheConditionTheEdgeCarries(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;
    s32& condSwitch = crossing.mCondSwitch;
    s32& condValue = crossing.mCondValue;
    const bool& barrier = crossing.mBarrier;
    std::vector<Goap::Fact>& pre = crossing.mPre;

    // (AE, saving them: trap doors that a zone over their screen opens and shuts by turns while he is on it: no
    // condition, the GoToTask crosses them as they shut and goes down with them as they open. Necrum's path 5.)
    const bool zoneTimed = barrier && mSaves && Domain::ZoneCycled(nav, condSwitch, nav.Nodes()[e.mFrom].mX, nav.Nodes()[e.mFrom].mY) &&
                           Domain::ZoneCycled(nav, condSwitch, nav.Nodes()[e.mTo].mX, nav.Nodes()[e.mTo].mY);
    if (barrier && !zoneTimed)
    {
        // (an electric wall whose lever an angry Mudokon keeps pulling is off by turns: crossed while he is at
        // it, when it is off (the GoToTask times it). Zulag 6: "Walk through the electric fences when turned
        // off. At least the pattern is predictable", two walls on floor 880 of switch 33, one on when the other
        // is off, and the angry worker at lever 33.)
        // (and so is a trap door of such a lever: open by turns, gone through when it is. Zulag 6's top floor:
        // "stand over the right edge of the trapdoors, so you'll drop down")
        const bool trapDoor = e.mFeature >= 0 && nav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eTrapDoor && nav.Input().mFeatures[e.mFeature].mSwitch == condSwitch;
        const auto worker = nav.BeamOf(e) >= 0 || trapDoor ? mCycledBy.find(condSwitch) : mCycledBy.end();
        if (worker != mCycledBy.end())
        {
            pre.push_back({Key::Calm(worker->second), 0});
        }
        else
        {
            // (onto a lift stop its mover brings it to with that switch on, which it is, the lift having been
            // ridden off since: with it brought back. Zulag 14: the Slig took it down to 880, 40 still on.)
            const s32 stop = nav.Nodes()[e.mTo].mLiftStop;
            const bool moverStop = stop >= 0 && nav.Nodes()[e.mFrom].mLiftStop < 0 && nav.Input().mFeatures[stop].mSwitch == condSwitch;
            const bool liftHere = moverStop && world.LiftAtStop(nav.Input().mFeatures[stop].mX1, nav.Input().mFeatures[stop].mX2, nav.Nodes()[e.mTo].mY, nav.Input().mFeatures[stop].mA != 0);
            // (AE, with lifts called back with their levers (World::mCallLifts, LiftCalls): the lift there or brought there, whichever
            // way the switch of its mover is)
            if (moverStop && nav.Input().mIsAe && world.mCallLifts)
            {
                if (!liftHere)
                {
                    pre.push_back({Key::LiftAt(stop), 1});
                }
            }
            else if (moverStop && world.Switch(condSwitch) == condValue && !liftHere)
            {
                pre.push_back({Key::LiftAt(stop), 1});
            }
            else
            {
                pre.push_back({Key::Switch(condSwitch), condValue});
            }
        }
    }
    return std::nullopt;
}

// An edge carries one condition: the other dangers on it (a Slog pen, a flier's stretch, several mines of a running
// jump, a mine an electric wall's beam reaches in AO) are needed gone too.
std::optional<CrossingVerdict> Domain::Builder::NeedTheOtherDangersTheEdgeCarriesGoneToo(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const NavEdge& e = *crossing.mE;
    s32& condSwitch = crossing.mCondSwitch;
    std::vector<Goap::Fact>& pre = crossing.mPre;

    // (an edge carries one condition: a fall through a trap door into a Slog pen or a flier's stretch has
    // that one's too, and it is the pen's that was lost)
    if (e.mClear >= 0 && nav.Input().mFeatures[e.mClear].mKind == FeatureKind::eDanger && nav.Input().mFeatures[e.mClear].mSwitch != condSwitch)
    {
        pre.push_back({Key::Switch(nav.Input().mFeatures[e.mClear].mSwitch), 1});
    }
    // (AO: a running jump over several mines of different switches needs each of them gone: NavEdge::mMoreClear)
    for (const s32 more : e.mMoreClear)
    {
        const Goap::Fact gone{Key::Switch(nav.Input().mFeatures[static_cast<std::size_t>(more)].mSwitch), 1};
        if (gone.mKey != Key::Switch(condSwitch) && std::find(pre.begin(), pre.end(), gone) == pre.end())
        {
            pre.push_back(gone);
        }
    }
    // (AO: and so does a step into a mine that an electric wall's beam reaches too: the wall's is the one it carries,
    // and the mine's was lost. The Boardroom's camera 4: the wall of 61 at 1552 and the mine of 1527..1551 in the cell
    // beside it; with the wall off, the walk from 1564 onto the mine was planned, six times, six deaths.)
    if (!nav.Input().mIsAe && e.mFence >= 0 && e.mClear >= 0 && nav.Input().mFeatures[e.mClear].mKind == FeatureKind::eHazard && nav.Input().mFeatures[e.mClear].mSwitch != condSwitch)
    {
        pre.push_back({Key::Switch(nav.Input().mFeatures[e.mClear].mSwitch), 1});
    }
    return std::nullopt;
}

// AO: onto the floor of a Slog kennel's trigger zone from outside it, with that kennel let out first.
std::optional<CrossingVerdict> Domain::Builder::NeedTheKennelOfTheZoneHeEntersLetOutInAo(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;
    s32& condSwitch = crossing.mCondSwitch;
    std::vector<Goap::Fact>& pre = crossing.mPre;

    // (AO: and onto the floor of a Slog kennel's trigger zone from outside it, with that kennel let out first, whatever the one
    // condition the edge carries: the Rupture Farms return's path 11, the hop 3412->3487 off the cell of a mine the ring had
    // blown up, into the zone of kennel 119 (3429..3704): its condition was the mine's, and the kennel's Slog and Slig had
    // him a dozen times)
    if (!nav.Input().mIsAe)
    {
        const NavNode& to = nav.Nodes()[e.mTo];
        const NavNode& from = nav.Nodes()[e.mFrom];
        for (const NavFeature& f : nav.Input().mFeatures)
        {
            const auto in = [&f](const NavNode& n)
            { return (f.mAnyScale || n.mHalf == f.mHalf) && n.mX >= f.mX1 && n.mX <= f.mX2 && n.mY >= f.mY1 && n.mY <= f.mY2; };
            const Goap::Fact kennel{Key::Switch(f.mSwitch), 1};
            // (a kennel's zone only, GameView's MarkAoKennels, or the zone that wakes a Slog asleep, MarkZoneSlogs: not every
            // danger. Zulag 3's Door #2, path 5: the walk 590->615 past the moving bomb by the screen's edge then also wanted
            // the other bomb's hazard, so the plan burst #1006 first and the second bomb killed him, 254 deaths.)
            bool zoneOf = f.mSwitch >= World::KennelSwitch(0) && f.mSwitch < World::KennelSwitch(world.mSlogSpawners.size());
            for (const Entity& slog : world.mAoSlogsAsleep)
            {
                zoneOf = zoneOf || World::HazardSwitch(slog.mId) == f.mSwitch;
            }
            if (zoneOf && f.mKind == FeatureKind::eDanger && f.mA == 1 && f.mSwitch > 1 && f.mSwitch != condSwitch && in(to) && !in(from) && std::find(pre.begin(), pre.end(), kennel) == pre.end())
            {
                pre.push_back(kennel);
            }
        }
    }
    return std::nullopt;
}

// A teleporter whose switch is made of others: those that nothing in it sets have to be on first.
std::optional<CrossingVerdict> Domain::Builder::NeedTheLocksOfATeleportersSwitchOnFirst(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;

    // A teleporter whose switch is made of others (the Mudanchee trial's last: on when three locks are slapped
    // and its plate is stood on): those that nothing in it sets have to be on first
    if (e.mKind == EdgeKind::eTeleport && e.mFeature >= 0)
    {
        const NavFeature& tele = nav.Input().mFeatures[e.mFeature];
        for (const Entity& logic : world.mEntities)
        {
            if (logic.mKind != EntityKind::eSwitchLogic || logic.mSwitch != tele.mSwitch || tele.mSwitch <= 1)
            {
                continue;
            }
            for (s32 in : logic.mInputs)
            {
                bool own = in <= 1;
                for (const Entity& plate : world.mEntities)
                {
                    own = own || (plate.mKind == EntityKind::eFootSwitch && plate.mSwitch == in && plate.CentreX() >= tele.mX1 && plate.CentreX() <= tele.mX2 && plate.mY2 >= tele.mY1 && plate.mY2 <= tele.mY2 + 12);
                }
                if (!own && std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(in), 1}) == pre.end())
                {
                    pre.push_back({Key::Switch(in), 1});
                }
            }
        }
    }
    return std::nullopt;
}

// AO: onto the floor of a motion detector whose alarm makes a Slig, with that Slig gone first; a way the flying mines
// leave no time for, with the moving bombs of its screen gone.
std::optional<CrossingVerdict> Domain::Builder::NeedTheSligOfAMotionDetectorAndTheMovingBombsOfTheScreenGoneInAo(Crossing& crossing)
{
    Ways& ways = *crossing.mWays;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const std::vector<std::pair<const Entity*, const BeamArea*>>& alarms = *ways.mAlarms;
    const std::size_t& i = crossing.mI;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;

    // (AO: onto the floor of a motion detector whose alarm makes a Slig, with that Slig gone first: AlarmSligs)
    for (const auto& alarm : alarms)
    {
        if (InBeamArea(nav.Nodes()[e.mTo], *alarm.second) && !InBeamArea(nav.Nodes()[e.mFrom], *alarm.second))
        {
            pre.push_back({Key::Switch(World::HazardSwitch(alarm.first->mId)), 1});
        }
    }
    // (AO: a way the flying mines leave no time for, with the moving bombs of its screen gone: World::mMineBlocked,
    // FlyingMineRocks)
    const auto mined = world.mMineBlocked.find(static_cast<s32>(i));
    for (const u32 id : mined != world.mMineBlocked.end() ? mined->second : std::vector<u32>{})
    {
        const Entity* bomb = world.Find(id);
        if (bomb)
        {
            pre.push_back({Key::Switch(bomb->mSwitch), 1});
        }
    }
    return std::nullopt;
}

// Onto a floor whose Sligs electric walls are there to get: with those Sligs gone, or dearly (zapped).
std::optional<CrossingVerdict> Domain::Builder::FindTheSligsOnTheFloorElectricWallsGet(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    std::map<s32, std::vector<u32>>& zapLines = mZapLines;
    const NavEdge& e = *crossing.mE;

    // (onto a floor whose Sligs electric walls are there to get: with those Sligs gone, or dearly. Dearly and
    // not never: the walls may be ones he has no way to turn on, as in the Barracks' trophy room.)
    std::vector<Goap::Fact>& zapped = crossing.mZapped;
    {
        const auto zap = zapLines.find(nav.Nodes()[e.mTo].mLine);
        if (zap != zapLines.end())
        {
            for (const u32 id : zap->second)
            {
                zapped.push_back({Key::Mud(id), 2});
            }
        }
    }
    return std::nullopt;
}

// AO, saving them: through a bird portal of his own, the Sligs that walk into the reach of its doves dead, and a mine
// on the run-up to it blown.
std::optional<CrossingVerdict> Domain::Builder::NeedTheScarersAndTheMinesOfABirdPortalGoneInAo(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;

    // (AO, saving them: through a bird portal of his own whose doves an awake Slig of its screen walks into the reach of: with that
    // Slig dead, PortalScarers. RuptureFarms' return path 16: the portal of 3365,795, the only way out from under the floors of
    // 795, by the beat of Slig#9010 there; gone into for #10000, 15 to 23 deaths a seed on the way out and then stuck, back to the
    // path's first save with the rescues lost.)
    if (!nav.Input().mIsAe && mSaves && e.mKind == EdgeKind::ePortal)
    {
        for (const u32 id : PortalScarers(nav, world, e))
        {
            if (std::find(pre.begin(), pre.end(), Goap::Fact{Key::Mud(id), 2}) == pre.end())
            {
                pre.push_back({Key::Mud(id), 2});
            }
        }
    }
    // (AO, saving them: a bird portal gone into from cells before it, over a mine on the way to it: with that mine blown first,
    // PortalRunUpMines. The Stock Yards' path 3, "Cross portal 4511,795->290,314" over Mine#2008 at 4587: 12 deaths at 4561
    // every case before both portal edges were banned, and then the mine was blown and the portal gone into from 4561.)
    if (!nav.Input().mIsAe && mSaves && e.mKind == EdgeKind::ePortal)
    {
        for (const s32 sw : PortalRunUpMines(nav, world, e))
        {
            if (std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(sw), 1}) == pre.end())
            {
                pre.push_back({Key::Switch(sw), 1});
            }
        }
    }
    return std::nullopt;
}

// AO, saving them: a running jump over the beat of a Slig awake on its floor and screen, out of the shadows: with
// that Slig dead.
std::optional<CrossingVerdict> Domain::Builder::NeedTheSligOfTheBeatARunningJumpGoesOverDeadInAo(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;
    std::vector<Goap::Fact>& other = crossing.mOther;
    bool& both = crossing.mBoth;

    // (AO, saving them: a running jump whose run-up or flight goes over the beat of a Slig awake on its floor and screen, out of the
    // shadows: with that Slig dead, as the way onto that floor from the other side has it. RuptureFarms' return path 7: "Cross runjump
    // 3312,1275->4336,1274" over the mines, run along the beat of Slig#6008 with nothing in its needs, shot at 3575 three times on
    // every seed and given up; the grenade at it from the screen before was in the domain all along.)
    if (!nav.Input().mIsAe && mSaves && e.mKind == EdgeKind::eRunJump)
    {
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        const s32 lo = std::min({from.mX, e.mX, to.mX});
        const s32 hi = std::max({from.mX, e.mX, to.mX});
        for (const u32 id : BeatSligsOver(nav, world, d, from.mLine, from.mHalf, lo, hi, e.mFrom))
        {
            for (std::vector<Goap::Fact>* facts : {&pre, &other})
            {
                if ((facts == &pre || both) && std::find(facts->begin(), facts->end(), Goap::Fact{Key::kInvisNow, 1}) == facts->end() && std::find(facts->begin(), facts->end(), Goap::Fact{Key::Mud(id), 2}) == facts->end())
                {
                    facts->push_back({Key::Mud(id), 2});
                }
            }
        }
    }
    return std::nullopt;
}

// The step of the crossing; of the two ways, with the power to go unseen and with a gate, the one without the power
// comes first.
std::optional<CrossingVerdict> Domain::Builder::BeginTheStepAndPutTheWayThatDoesWithoutThePowerFirst(Crossing& crossing)
{
    const std::size_t& i = crossing.mI;
    std::vector<Goap::Fact>& pre = crossing.mPre;
    std::vector<Goap::Fact>& other = crossing.mOther;
    bool& both = crossing.mBoth;

    DomainStep& step = crossing.mStep;
    step.mKind = StepKind::eCross;
    step.mEdge = static_cast<s32>(i);
    // (the one that does without the power first: of two ways as good the planner takes the first it finds)
    if (both && UnseenCost(other) != 0)
    {
        std::swap(pre, other);
    }
    return std::nullopt;
}

// AO: onto the floor of a Slig he has run from this visit, near it, or of a spawner's Slig that is out after him:
// with it dead (landGuards, spawnGuards).
std::optional<CrossingVerdict> Domain::Builder::NeedTheSligsHeHasRunFromOrThatAreOutAfterHimDeadInAo(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const NavEdge& e = *crossing.mE;

    // Down onto a floor right by a Slig awake on it, out of the shadows, where there are Brews to fart it with:
    // with it dead. It turns to the landing and shoots. (Zulag 9: "fly your farts up the shaft to destroy all of
    // the Sligs"; let down at 487,1239 by the one of level 4 at 512, he was shot.)
    // (or unseen: it doesn't see him land. The Mudanchee trial: down at 1787,460 into the short beat of the Slig
    // at 1762, the way to the teleporter the ghost locks turn on, "turn invisible ... go down and use the
    // teleporter"; wanted dead as well as unseen, there was no way out.)
    std::vector<Goap::Fact>& landGuards = crossing.mLandGuards;
    // (AO: onto the floor of a Slig he has run from this visit, near it: with it dead. The way past it that the plan had
    // was run from each time, and taken again, with no end: paramonia_temple path 7, the runjump at 2638 past the Sligs
    // of 2427 and 2503 woke them at each go, and the take-over from the ledge of 3487 was never planned as the way along
    // costs less. With it, that take-over is the way, as the walkthrough has it: "Possess the Slig and have him kill his
    // partner before exploding." From the first run: from the second, the Slig chasing him had turned back for home by
    // the time he chanted, and walked off the screen before it was had.)
    // (AO, saving them: from a floor a spawner's Slig that is out after him is seen awake on, or one level with it on its
    // screen with nothing between, and he not on its floor: with it dead. There is no getting by it on its own floor, and
    // it shoots across. The Rupture Farms return's path 15, the walk west from 4336,213 across the platform of Slig#3009:
    // planned as it stood there, he came up beside it three times and was shot; and back from the east along 4749..4661,213
    // across the gaps from it, shot eleven times. It was only ever passed with it drawn down off the platform by chance.)
    for (const SligAt& at : mSaves && !nav.Input().mIsAe ? world.mSligs : NoneOf<SligAt>())
    {
        const Entity* slig = at.mId != 0 ? world.Find(at.mId) : nullptr;
        const s32 on = nav.NodeAt(at.mX, at.mY, at.mHalf, 30);
        const Goap::Fact dead{Key::Mud(at.mId), 2};
        const NavNode& off = nav.Nodes()[e.mFrom];
        const bool inSight = on >= 0 && off.mHalf == at.mHalf && std::abs(off.mY - at.mY) <= 30 && nav.CameraOf(off.mX, off.mY - 5) == nav.CameraOf(at.mX, at.mY - 5) &&
                             !WallBetween(nav, off.mX, at.mX, off.mY, off.mHalf);
        if (slig && slig->mKind == EntityKind::eSlig && slig->mSwitch > 1 && slig->mInputs[0] == 1 && !at.mAsleep && !at.mPossessed && on >= 0 && (nav.Nodes()[on].mLine == off.mLine || inSight) &&
            (mAbeNode < 0 || nav.Nodes()[mAbeNode].mLine != nav.Nodes()[on].mLine) && !d.mStart.Has(dead) && std::find(landGuards.begin(), landGuards.end(), dead) == landGuards.end())
        {
            landGuards.push_back(dead);
        }
    }
    for (const std::pair<const u32, s32>& fled : world.mSligsFled)
    {
        const Entity* slig = world.Find(fled.first);
        const NavNode& onto = nav.Nodes()[e.mTo];
        if (nav.Input().mIsAe || fled.second < 1 || !slig || slig->mKind != EntityKind::eSlig || slig->mGone || slig->mHalf != onto.mHalf || d.mStart.Has({Key::Mud(slig->mId), 2}))
        {
            continue;
        }
        const s32 sx = slig->mLive ? slig->mLiveX : slig->CentreX();
        const s32 sy = slig->mLive ? slig->mLiveY : slig->mY2;
        // (nor where the path's exit is a few cells on from the landing, away from it (ExitAway): run from there, it
        // was the way on that the run broke off. Rupture Farms' path 20, down at 340,715 by the Slig of 590.)
        if (std::abs(onto.mY - sy) <= 45 && std::abs(onto.mX - sx) <= 450 && ExitAway(nav, e.mTo, sx) < 0)
        {
            landGuards.push_back({Key::Mud(slig->mId), 2});
        }
    }
    return std::nullopt;
}

// Down onto a floor right by a Slig awake on it, out of the shadows, where there are Brews to fart it with (or a
// narrow beat, a bomb, a smashable Slig): with it dead.
std::optional<CrossingVerdict> Domain::Builder::NeedTheSligOfALandingDeadWhereBrewsLetHimFartIt(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& landGuards = crossing.mLandGuards;

    // (hung from the end of its floor he is no landing by it: not level with it, he is not seen)
    if (e.mHung)
    {
        return std::nullopt;
    }
    {
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        bool brews = false;
        for (const Entity& b : world.mEntities)
        {
            brews = brews || (b.mKind == EntityKind::eBrew && !b.mGone);
        }
        // (not beside a shadow: let down as it turns away, he steps into that, GoToTask::HoistDownStep. Zulag 9's
        // second level: "Lower yourself over the edge when the Slig is facing right, drop and immediately sneak
        // one step forward to the shadow.")
        bool beside = false;
        for (const NavNode& h : nav.Nodes())
        {
            beside = beside || ((h.mHidden || h.mHiddenStill) && h.mLine == to.mLine && std::abs(h.mX - to.mX) <= 2 * NavGraph::GridStep(to.mHalf));
        }
        for (const Entity& slig : to.mY > from.mY + 30 || e.mKind == EdgeKind::eWell ? world.mEntities : NoneOf<Entity>())
        {
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mState == 1 || slig.mHalf != to.mHalf)
            {
                continue;
            }
            // (with no Brews, where its beat is so short that he lands in it wherever it is: NarrowBeatLanding)
            // (or a bomb in its beat to be armed for it: Scrabania's path 1, down from the bell onto the floor of
            // the Slig at 3387 that turns to the landing, "arm the bomb ... The Slig will eventually trip the bomb")
            // (or, in AO, one that a thing dropped from the ceiling smashes (SligSmashes), down into its beat: the
            // Scrabanian Temple's path 3, down at 1464,1295 into the beat 1280..1553 of the Slig that shoots on
            // sight, under the orb, shot 240 times. "Sneak to the left and pull the lever to crush the foreground
            // Slig when he approaches the X-crack.")
            const bool smash = !nav.Input().mIsAe && SmashableSlig(nav, world, slig) && std::abs(slig.mY2 - to.mY) <= 30 && to.mX >= slig.mBeatMin && to.mX <= slig.mBeatMax;
            if (!brews && NarrowBeatLanding(nav, world, e) != slig.mId && !ArmableFor(nav, world, slig) && !smash)
            {
                continue;
            }
            const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
            const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
            const s32 at = nav.NodeAt(sx, sy, slig.mHalf, 30);
            // (or a fall from just over its floor down past it close by, there being no stop on that floor at the
            // fall's column: the tunnel down the shaft's left side from 462,1140, past level 4's Slig at 512. Not
            // one from far up: the first fall down the whole shaft is the guide's way past it.)
            const bool past = e.mKind == EdgeKind::eFall && sy > from.mY + 30 && sy - from.mY <= 150 && sy < to.mY - 30 && std::abs(sx - from.mX) <= 60;
            const bool by = !beside && !to.mHidden && !to.mHiddenStill && at >= 0 && nav.Nodes()[at].mLine == to.mLine && std::abs(sx - to.mX) <= 75;
            if ((by || past || smash) && std::find(landGuards.begin(), landGuards.end(), Goap::Fact{Key::Mud(slig.mId), 2}) == landGuards.end())
            {
                landGuards.push_back({Key::Mud(slig.mId), 2});
            }
        }
    }
    return std::nullopt;
}

// Down in front of a Slig awake that faces where he lands: with it dead, or unseen (facingGuards, facing).
std::optional<CrossingVerdict> Domain::Builder::NeedTheSligsFacingWhereHeLandsDeadOrUnseen(Crossing& crossing)
{
    // Down in front of a Slig awake that faces where he lands (LandsBySlig, which GoToTask keeps off): with it dead,
    // or unseen. (AO's Monsaic Lines' path 1: the way down at 8432,1278 in front of the Slig at 8658, which is
    // taken over and burst from the ledge, "possess the Slig, go left and kill the other Slig".)
    // (a way of its own with it dead, and dearer as it is: GoToTask waits for the Slig to face away, which may never
    // come right where its beat is short, and it is a way all the same where it does)
    return std::nullopt;
}

// AO: up a hoist from another screen in front of one the map has face it; down into the zone of spawners' Sligs or
// onto their floor: with them dead.
std::optional<CrossingVerdict> Domain::Builder::NeedTheSligsAHoistUpOrASpawnersZoneLandsHimByDeadInAo(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& landGuards = crossing.mLandGuards;
    std::vector<Goap::Fact>& spawnGuards = crossing.mSpawnGuards;
    std::vector<Goap::Fact>& facingGuards = crossing.mFacingGuards;
    std::vector<u32>& facing = crossing.mFacing;

    {
        if (LandsBySlig(nav, world, e, &facing, true))
        {
            for (u32 id : facing)
            {
                if (id != 0 && std::find(facingGuards.begin(), facingGuards.end(), Goap::Fact{Key::Mud(id), 2}) == facingGuards.end())
                {
                    facingGuards.push_back({Key::Mud(id), 2});
                }
            }
        }
    }
    // (AO: up a hoist from another screen in front of one the map has face it, HoistsUpBySlig: with it dead, as it faces him
    // every time he comes in)
    {
        std::vector<u32> upFacing;
        if (!nav.Input().mIsAe && HoistsUpBySlig(nav, world, e, &upFacing))
        {
            for (u32 id : upFacing)
            {
                if (!d.mStart.Has({Key::Mud(id), 2}) && std::find(landGuards.begin(), landGuards.end(), Goap::Fact{Key::Mud(id), 2}) == landGuards.end())
                {
                    landGuards.push_back({Key::Mud(id), 2});
                }
            }
        }
    }
    // (AO, saving them: down into the zone that lets out spawners' Sligs which walk no chase, or onto their floor once they are out
    // (SpawnedSligsLevel): with them dead, as they drop by him and shoot at once. The Rupture Farms return's path 15, the fall from
    // 5610,792 to 5685,1175 in the zone of switch 60: "Four other Sligs fall from the sky and kill you".)
    // (or along their floor into the zone, or in onto their screen: those of where he comes to that are not yet those of where he is)
    for (const u32 id : SpawnGuards(nav, world, e))
    {
        if (!d.mStart.Has({Key::Mud(id), 2}) && std::find(landGuards.begin(), landGuards.end(), Goap::Fact{Key::Mud(id), 2}) == landGuards.end())
        {
            landGuards.push_back({Key::Mud(id), 2});
            spawnGuards.push_back({Key::Mud(id), 2});
        }
    }
    return std::nullopt;
}

// From or onto a floor Sligs watch with no shadow to go by: unseen, or with those Sligs dead (sligFloor).
std::optional<CrossingVerdict> Domain::Builder::GoUnseenOrWithTheWatchersDeadFromOrOntoAFloorSligsWatch(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;
    bool& both = crossing.mBoth;
    DomainStep& step = crossing.mStep;
    std::vector<Goap::Fact>& landGuards = crossing.mLandGuards;

    // From or onto a floor Sligs watch with no shadow to go by (SligWatched): unseen, or with those Sligs dead
    crossing.mSligFloor = false;
    bool& sligFloor = crossing.mSligFloor;
    {
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        std::vector<u32> watchers;
        bool anon = false;
        const bool wf = SligWatched(nav, world, from.mX, from.mY, from.mHalf, &watchers, &anon);
        const bool wt = SligWatched(nav, world, to.mX, to.mY, to.mHalf, &watchers, &anon);
        if ((wf || wt) && UnseenCost(pre) == 0 && !both)
        {
            sligFloor = true;
            if (!anon && !watchers.empty())
            {
                std::vector<Goap::Fact> dead = pre;
                for (const Goap::Fact& f : landGuards)
                {
                    dead.push_back(f);
                }
                for (u32 id : watchers)
                {
                    if (std::find(dead.begin(), dead.end(), Goap::Fact{Key::Mud(id), 2}) == dead.end())
                    {
                        dead.push_back({Key::Mud(id), 2});
                    }
                }
                add("Cross " + nav.EdgeName(e) + " " + std::to_string(from.mX) + "," + std::to_string(from.mY) + "->" + std::to_string(to.mX) + "," + std::to_string(to.mY), dead, {regionFact(e.mTo)}, 100 + e.mCost, step);
            }
            pre.push_back({Key::kInvisNow, 1});
        }
    }
    return std::nullopt;
}

// The ways past the Sligs it lands by: with the Sligs it lands in front of dead, or unseen; dearer in over a screen's
// edge.
std::optional<CrossingVerdict> Domain::Builder::MakeTheWaysWithTheSligsItLandsByDeadOrUnseen(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;
    std::vector<Goap::Fact>& other = crossing.mOther;
    bool& both = crossing.mBoth;
    DomainStep& step = crossing.mStep;
    std::vector<Goap::Fact>& landGuards = crossing.mLandGuards;
    std::vector<Goap::Fact>& spawnGuards = crossing.mSpawnGuards;
    std::vector<Goap::Fact>& facingGuards = crossing.mFacingGuards;
    bool& sligFloor = crossing.mSligFloor;

    // (seen there, with the Sligs it lands by dead; or unseen, past them)
    if (!facingGuards.empty() && !sligFloor)
    {
        std::vector<Goap::Fact> dead = pre;
        dead.insert(dead.end(), facingGuards.begin(), facingGuards.end());
        // (and with the spawners' Sligs of where it lands dead, as the way with no one facing has it)
        for (const Goap::Fact& f : spawnGuards)
        {
            if (std::find(dead.begin(), dead.end(), f) == dead.end())
            {
                dead.push_back(f);
            }
        }
        // (AO, saving them: under a name of its own, so that the plain way given up, Bot's mFailedActions, does not take
        // this one along. The Rupture Farms return's path 15: "Cross fall 4536,795->4611,1172" refused where it was
        // planned, twice, and the way with Slig#12004 dead was gone with it.)
        add("Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) +
                (mSaves && !nav.Input().mIsAe ? ", the Slig it lands by dead first" : ""),
            dead, {regionFact(e.mTo)}, 100 + e.mCost, step);
    }
    // (AO: in over a screen's edge in front of one, twice that: it has him in its sight as soon as he has it in his, and
    // a way down off its floor elsewhere is the better. The Rupture Farms return's path 4: in at 2313,675 in front of the
    // Slig of 2651 across the claw's gap, shot over and over, with the floor of 774 under it the guide's way on.)
    crossing.mOverEdge = !facingGuards.empty() && !nav.Input().mIsAe && !LandsBySlig(nav, world, e);
    const bool& overEdge = crossing.mOverEdge;
    crossing.mFacingCost = facingGuards.empty() || sligFloor ? 0 : overEdge ? 2 * kFacingLandCost : kFacingLandCost;
    if (!landGuards.empty() && !sligFloor)
    {
        std::vector<Goap::Fact> unseenPre = pre;
        unseenPre.push_back({Key::kInvisNow, 1});
        add("Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY),
            unseenPre, {regionFact(e.mTo)}, 100 + e.mCost + UnseenCost(unseenPre), step);
        pre.insert(pre.end(), landGuards.begin(), landGuards.end());
        if (both)
        {
            other.insert(other.end(), landGuards.begin(), landGuards.end());
        }
    }
    if (both)
    {
        add("Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY),
            other, {regionFact(e.mTo)}, 100 + e.mCost + UnseenCost(other), step);
    }
    return std::nullopt;
}

// Onto the floor a Slig walks, from off it: dearer; AE: and onto a floor with Slogs up on it.
std::optional<CrossingVerdict> Domain::Builder::PriceALandingOnTheBeatOfASligOrWithSlogsUpOn(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;
    bool& sligFloor = crossing.mSligFloor;

    // (onto the floor a Slig walks, from off it: dearer, so that a way round it is taken where there is one)
    crossing.mBeatTo = sligFloor ? -1 : SligBeat(nav, world, e.mTo);
    // (and onto a floor with Slogs up on it: dear, so that a way over it is taken where there is one. The
    // brewery's fourth Zulag: back from the far side of the pit at 1599..1701,720 the plan went by the pit's
    // floor, with five Slogs awake on it, and not by the jump over it.)
    crossing.mSlogFloor = 0;
    s32& slogFloor = crossing.mSlogFloor;
    if (nav.Input().mIsAe)
    {
        const NavNode& onto = nav.Nodes()[e.mTo];
        for (const SlogAt& slog : world.mSlogs)
        {
            if (!slog.mAsleep && slog.mChasing && !world.SlogFed(slog) && std::abs(slog.mY - onto.mY) <= 30 && std::abs(slog.mX - onto.mX) < 700 && !WallBetween(nav, slog.mX, onto.mX, onto.mY, onto.mHalf) && !GateBetween(nav, world, slog.mX, onto.mX, onto.mY, onto.mHalf))
            {
                slogFloor = 3000;
            }
        }
    }
    return std::nullopt;
}

// Riding or landing into the waking reach of a Slig asleep at his level on its screen: with it dead; dearly woken
// where there may be no getting at it.
std::optional<CrossingVerdict> Domain::Builder::NeedTheSligAsleepAtHisLevelDeadBeforeHeLandsOrRidesInItsReach(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;

    // (riding into the waking reach of a Slig asleep at his level on its screen: with it dead. The beast's steps are a
    // noise that wakes it, Slig::Brain_Sleeping, and it shoots. Scrabania's path 8, the one at 1528,301 the beast
    // can't get past, taken over from the background by the well and burst first: "Possess the Slig and have him head
    // to the right ... Explode your host then return through the well and reunite with your Elum.")
    crossing.mWokenBy = 0;
    s32& wokenBy = crossing.mWokenBy;
    {
        const s32 sleeper = SleeperWoken(nav, world, e.mTo);
        if (sleeper != 0 && !d.mStart.Has({Key::Mud(static_cast<u32>(sleeper)), 2}) && std::find(pre.begin(), pre.end(), Goap::Fact{Key::Mud(static_cast<u32>(sleeper)), 2}) == pre.end())
        {
            pre.push_back({Key::Mud(static_cast<u32>(sleeper)), 2});
        }
        // (AO, on foot: and coming down in its waking reach, the same: with it dead first, a grenade from above as it
        // sleeps. Zulag 3's Door #2, path 5: "Throw a grenade at Slig#2006 from 1312,694", then down.)
        // (or, dearly, woken: there may be no getting at it, and the way on is to wake it and keep out of its sight. The
        // Stock Yards' path 1, the running jump from 4711 over the bomb by the Slig asleep at 4461: "Jump the bomb and fall
        // into the pit ... Wait for the Slig (who woke up when you jumped) to leave the screen". With it dead the only
        // way, there was no plan from the path's start at all.)
        // (but not where the Slig woken can walk down to where he lands: it chases him there and shoots. Rupture Farms'
        // path 15, Secret Area A: down to 1464,1278 by the Slig asleep at 1589,1173, it woke, walked off its ledge after
        // him and shot him on the way to his chant. "stand on the left of the platform you land on and jump left. Drop
        // down and sneak 1 step to the right, crouch, arm the grenade, and throw it to the right".)
        const s32 landsBy = SleeperWokenLanding(nav, world, e);
        if (landsBy != 0 && !d.mStart.Has({Key::Mud(static_cast<u32>(landsBy)), 2}) && std::find(pre.begin(), pre.end(), Goap::Fact{Key::Mud(static_cast<u32>(landsBy)), 2}) == pre.end())
        {
            if (WokenSligComesTo(nav, world, static_cast<u32>(landsBy), e.mTo))
            {
                pre.push_back({Key::Mud(static_cast<u32>(landsBy)), 2});
            }
            else
            {
                wokenBy = landsBy;
            }
        }
    }
    return std::nullopt;
}

// The cost of the beats and the Slogs, and the way with the Sligs electric walls get dead.
std::optional<CrossingVerdict> Domain::Builder::MakeTheWayWithTheSligsElectricWallsGetDead(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;
    bool& both = crossing.mBoth;
    const bool& chasedDrop = crossing.mChasedDrop;
    std::vector<Goap::Fact>& zapped = crossing.mZapped;
    DomainStep& step = crossing.mStep;
    const s32& beatTo = crossing.mBeatTo;
    s32& slogFloor = crossing.mSlogFloor;
    s32& wokenBy = crossing.mWokenBy;

    crossing.mBeat = (beatTo >= 0 && beatTo != SligBeat(nav, world, e.mFrom) ? kSligBeatCost : 0) + slogFloor + (chasedDrop ? kChasedSlogDropCost : 0);
    const s32& beat = crossing.mBeat;
    if (!zapped.empty())
    {
        std::vector<Goap::Fact> gone = pre;
        gone.insert(gone.end(), zapped.begin(), zapped.end());
        if (wokenBy != 0)
        {
            gone.push_back({Key::Mud(static_cast<u32>(wokenBy)), 2});
        }
        add("Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY),
            gone, {regionFact(e.mTo)}, 100 + e.mCost + (both ? UnseenCost(pre) : 0) + beat, step);
    }
    return std::nullopt;
}

// What the crossing gives: the region it lands in; AO, saving them: the switch of a zone that shuts a way, if he goes
// into one.
std::optional<CrossingVerdict> Domain::Builder::GiveTheRegionHeLandsInAndTheSwitchOfAZoneThatShutsAWayInAo(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const NavEdge& e = *crossing.mE;

    // (got off the beast he rides: it is left standing there, and got on again there, by the way back onto it. Without that,
    // a way that is got off for and back on after has no plan: Scrabania's path 8, off for the Slig taken over from the
    // background and back on to ride by where it slept.)
    crossing.mGives = {regionFact(e.mTo)};
    std::vector<Goap::Fact>& gives = crossing.mGives;
    // (AO, saving them: into a zone that shuts a way, its switch set, ShuttingZones)
    if (const s32 zoneSwitch = IntoShuttingZone(nav, mShutZones, e))
    {
        gives.push_back({Key::Switch(zoneSwitch), 1});
    }
    return std::nullopt;
}

// AE, a run that saves Mudokons: off a lift at a stop its mover brings it to, the lift is there, for the walk back
// onto it.
std::optional<CrossingVerdict> Domain::Builder::GiveTheLiftHeLeavesAtItsStopInAe(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& gives = crossing.mGives;

    // (AE, a run that saves Mudokons: off a lift at a stop its mover brings it to, the lift is there, for the walk back
    // onto it (Key::LiftAt). The Mines' path 4: up the lift of 161 from 1920 and off at 462,1500 for the portal at
    // 1812,1500; the way out after is back onto that stop, and as the lift was planned it stayed at 1920: "the way out
    // needs it as it is" for every Mudokon there.)
    if (mSaves && nav.Input().mIsAe && e.mKind != EdgeKind::eLift && nav.Nodes()[e.mFrom].mLiftStop >= 0 && nav.Nodes()[e.mTo].mLiftStop < 0 &&
        nav.Input().mFeatures[nav.Nodes()[e.mFrom].mLiftStop].mSwitch > 1)
    {
        gives.push_back({Key::LiftAt(nav.Nodes()[e.mFrom].mLiftStop), 1});
    }
    return std::nullopt;
}

// AO, where a lift stays where it is ridden to: off it at a stop, it is there and at none of its shaft's other stops.
std::optional<CrossingVerdict> Domain::Builder::GiveTheLiftHeLeavesAtItsStopAndTakeItFromItsOtherStopsInAo(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& other = crossing.mOther;
    std::vector<Goap::Fact>& gives = crossing.mGives;

    // (AO, where a lift stays where it is ridden to (NavInput::mLiftsStay): off it at a stop, it is there and at none of its
    // shaft's other stops. The lift's stops are one region, so a way that rides it is no step of the plan: the Rupture Farms
    // return's path 7, the rescue of #5005 by the lift's bottom stop at 1274 was planned as "Bring the lift from 415,314 to
    // 415,1274", then off it at the top, 390,314->365,314, and round to it from above: the lift was at the top again, and
    // the Mudokon led to the bottom stop had no way on, "the Mudokon keeps wandering off", every try.)
    if (mSaves && nav.Input().mLiftsStay && e.mKind != EdgeKind::eLift && nav.Nodes()[e.mFrom].mLiftStop >= 0 && nav.Nodes()[e.mTo].mLiftStop < 0)
    {
        const s32 at = nav.Nodes()[e.mFrom].mLiftStop;
        gives.push_back({Key::LiftAt(at), 1});
        for (s32 f = 0; f < static_cast<s32>(nav.Input().mFeatures.size()); f++)
        {
            const NavFeature& other = nav.Input().mFeatures[static_cast<std::size_t>(f)];
            if (f != at && other.mKind == FeatureKind::eLiftStop && NavGraph::SameShaft(other, nav.Input().mFeatures[static_cast<std::size_t>(at)]))
            {
                gives.push_back({Key::LiftAt(f), 0});
            }
        }
    }
    return std::nullopt;
}

// Off the beast he rides: it is left standing there, and got on again by the way back onto it.
std::optional<CrossingVerdict> Domain::Builder::GiveTheBeastLeftStandingAndTheWayBackOntoItWhenHeGetsOffIt(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const std::vector<NavEdge>& edges = mEdges;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& gives = crossing.mGives;

    if (e.mKind == EdgeKind::eDismount && world.mMount.mRidden)
    {
        gives.push_back({Key::BeastLeft(e.mTo), 1});
        for (std::size_t k = 0; k < edges.size(); k++)
        {
            if (edges[k].mKind == EdgeKind::eMount && edges[k].mFrom == e.mTo && edges[k].mTo == e.mFrom)
            {
                DomainStep back;
                back.mKind = StepKind::eCross;
                back.mEdge = static_cast<s32>(k);
                add("Cross " + nav.EdgeName(edges[k]) + " " + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + "->" + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY),
                    {regionFact(e.mTo), {Key::BeastLeft(e.mTo), 1}}, {regionFact(e.mFrom)}, 100 + edges[k].mCost, back);
            }
        }
    }
    return std::nullopt;
}

// AE, saving them all: onto another floor where a Paramite has too little of it behind it to back off from him:
// unseen, or dearly as he is.
std::optional<CrossingVerdict> Domain::Builder::KeepOffAFloorWhereAParamiteIsCorneredUnlessUnseenInAe(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;

    // AE, saving them all: onto another floor where a Paramite has too little of it behind it to back off from him
    // (ParamiteCornered): unseen, or dearly as he is. The Mudomo vault's path 12 on the way back from path 11: up the
    // hoist to 687,960 and the hop onto the narrow ledge of 612,940 with the Paramite of 612 on it, the power from
    // the lock of 1380 spent on the Fleeches of 1500 and run out by then: dead 17 times. The walkthrough: "slap the
    // Ghost Lock to get the invisibility ring. Chant, then climb past the Paramite, and hop across the three narrow
    // ledges". (As the way out's rule, Exits.)
    std::vector<Goap::Fact>& seenPre = crossing.mSeenPre;
    crossing.mParaCornered = mSaves && UnseenCost(pre) == 0 && OntoCorneredParamite(nav, world, e);
    const bool& paraCornered = crossing.mParaCornered;
    if (paraCornered)
    {
        seenPre = pre;
        pre.push_back({Key::kInvisNow, 1});
    }
    return std::nullopt;
}

// AO, saving them: a bird portal out onto the floor of a pack that is up, which carries meat: the corner's own
// condition is not asked of it.
std::optional<CrossingVerdict> Domain::Builder::TakeTheCornerOfAPackOutOfTheNeedsOfABirdPortalInAo(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;

    // (AO, saving them: not a bird portal out onto the floor of a pack that is up, which carries a piece of meat to spend: its arrival
    // throw takes the Paramite of the corner with the rest, so the corner's own condition is not asked of it, PackCornerOf)
    if (mSaves && !nav.Input().mIsAe && e.mKind == EdgeKind::ePortal && e.mClear >= 0 && nav.Input().mFeatures[e.mClear].mKind == FeatureKind::eDanger &&
        PackCornerOf(nav, world, e.mTo, nav.Input().mFeatures[e.mClear].mSwitch))
    {
        const Goap::Fact corner{Key::Switch(nav.Input().mFeatures[e.mClear].mSwitch), 1};
        pre.erase(std::remove(pre.begin(), pre.end(), corner), pre.end());
    }
    return std::nullopt;
}

// What the crossing costs, with everything above added, and its name.
std::optional<CrossingVerdict> Domain::Builder::PriceAndNameTheCrossing(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;
    s32& throughGate = crossing.mThroughGate;
    bool& both = crossing.mBoth;
    std::vector<Goap::Fact>& zapped = crossing.mZapped;
    const s32& facingCost = crossing.mFacingCost;
    const s32& beat = crossing.mBeat;

    crossing.mCrossCost = 100 + e.mCost + (both ? UnseenCost(pre) : 0) + beat + (zapped.empty() ? 0 : kZapFloorCost) + throughGate + facingCost + (IntoZSight(nav, mZSights, e) ? 3000 : 0) + DismountBySleeper(nav, world, e) +
                          // (AO: and off the beast where a Slig in the background sees him: getting off is some 75 frames stood still.
                          // Paramonia's path 2, off at 4586,317 under the Slig of 4532 he was shot each time; ridden on without a stop
                          // to the next screen he was not (measured): "Don't stop or even pause or you will be dead")
                          (e.mKind == EdgeKind::eDismount && (InZSight(nav, mZSights, e.mTo) || ZShotScreen(nav, world, e.mTo)) ? 3000 : 0);
    crossing.mCrossName = "Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY);
    return std::nullopt;
}

// The crossing itself, unless a Slig faces the landing and never turns; AO: a bird portal onto a pack that is awake
// is come out of with a piece of meat in hand.
std::optional<CrossingVerdict> Domain::Builder::MakeTheCrossingUnlessASligThatNeverTurnsFacesTheLanding(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const NavEdge& e = *crossing.mE;
    std::vector<Goap::Fact>& pre = crossing.mPre;
    DomainStep& step = crossing.mStep;
    std::vector<u32>& facing = crossing.mFacing;
    bool& sligFloor = crossing.mSligFloor;
    const bool& overEdge = crossing.mOverEdge;
    s32& wokenBy = crossing.mWokenBy;
    std::vector<Goap::Fact>& gives = crossing.mGives;
    const s32& crossCost = crossing.mCrossCost;
    const std::string& crossName = crossing.mCrossName;

    // (AO, saving them: not down in front of a Slig that faced where he lands and never turned: with it dead, above)
    // (nor in over a screen's edge in front of one the map puts there facing that edge, FacesEdgeAsPlaced: it faces him each
    // time he comes in, and shoots before any wait for it to turn is over. The Rupture Farms return's path 15: in at 5735,214
    // by the walk from 6384 in front of Slig#4008 at 5485 facing right, shot some 80 frames later, 121 times in a run. The
    // guide goes by the floor under it.)
    bool neverTurns = false;
    for (const u32 id : mSaves && !nav.Input().mIsAe && !sligFloor ? facing : std::vector<u32>())
    {
        neverTurns = neverTurns || world.mSligNeverTurns.count(id) != 0 || (overEdge && FacesEdgeAsPlaced(nav, world, e, id));
        // (nor down onto another screen in front of one the map has face the landing: its screen is not loaded while he
        // stands at the take-off, so the map's facing is all there is to see from there, and GoToTask's wait for it to
        // turn never ends. The Rupture Farms return's path 15: the fall 4536,795->4611,1172 in front of Slig#12004.)
        neverTurns = neverTurns || (!overEdge && FacesLandingBelowAsPlaced(nav, world, e, id));
    }
    if (!neverTurns)
    {
        add(crossName, pre, gives, crossCost + (wokenBy != 0 ? kSleeperWokenCost : 0), step);
        // (AO, saving them: a bird portal out onto the floor of Paramites that team up, up and about (a pack a rescue fed and left: not one still to be woken
        // on the first trip) is come out of with a piece of meat in hand,
        // thrown at once to the right as he lands, GoToTask::ArrivalFeedStep, and he rolls past them as they go for it. The
        // Paramonian Temple's path 2, Secret A: "This time when you enter immediately throw the meat to your right and drop and
        // roll, passing the Paramites as they charge towards the meat", each of the three trips in. Without, they have him at once.)
        if (mSaves && !nav.Input().mIsAe && e.mKind == EdgeKind::ePortal && PackAwakeNear(nav, world, e.mTo) && d.mActions.back().mSpend.mKey == 0)
        {
            d.mActions.back().mSpend = {Key::kMeat, 1};
            d.mActions.back().mEffects.push_back({Key::kPackArrival, 1});
        }
    }
    return std::nullopt;
}

// With the Paramite cornered: the way as it is, dearly; with the sleeper woken: the way with it dead.
std::optional<CrossingVerdict> Domain::Builder::MakeTheWaysPastACorneredParamiteAndASleeper(Crossing& crossing)
{
    std::vector<Goap::Fact>& pre = crossing.mPre;
    DomainStep& step = crossing.mStep;
    s32& wokenBy = crossing.mWokenBy;
    std::vector<Goap::Fact>& gives = crossing.mGives;
    std::vector<Goap::Fact>& seenPre = crossing.mSeenPre;
    const bool& paraCornered = crossing.mParaCornered;
    const s32& crossCost = crossing.mCrossCost;
    const std::string& crossName = crossing.mCrossName;

    if (paraCornered)
    {
        add(crossName, seenPre, gives, crossCost + 3000, step);
    }
    if (wokenBy != 0)
    {
        std::vector<Goap::Fact> dead = pre;
        dead.push_back({Key::Mud(static_cast<u32>(wokenBy)), 2});
        add(crossName, dead, gives, crossCost, step);
    }
    return std::nullopt;
}

// AO: onto the stretch of a pair of Sligs awake on one floor of one screen, dearly, with them alive.
std::optional<CrossingVerdict> Domain::Builder::MakeTheWayThroughAPairOfSligsDearlyInAo(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& condSwitch = crossing.mCondSwitch;
    s32& condValue = crossing.mCondValue;
    const bool& barrier = crossing.mBarrier;
    std::vector<Goap::Fact>& pre = crossing.mPre;
    DomainStep& step = crossing.mStep;
    std::vector<Goap::Fact>& gives = crossing.mGives;
    const s32& crossCost = crossing.mCrossCost;
    const std::string& crossName = crossing.mCrossName;

    // (AO: and onto the stretch of a pair of Sligs awake on one floor of one screen (GameView's MarkAoSligPairs), dearly, with
    // them alive: their take-overs may be from past that stretch only. The Stock Yards' path 1: the pair of 1289..1639,796,
    // taken over from 1389,698 past it, on the only way to the exit; with them dead first there was no plan, and walked
    // through, as in the runs before the pairs, he went on.)
    if (!nav.Input().mIsAe && barrier && condValue == 1 && condSwitch > 1)
    {
        const Entity* first = nullptr;
        for (const Entity& s : world.mEntities)
        {
            first = s.mKind == EntityKind::eSlig && !s.mGone && World::HazardSwitch(s.mId) == condSwitch ? &s : first;
        }
        bool pair = false;
        for (const Entity& s : first ? world.mEntities : NoneOf<Entity>())
        {
            pair = pair || (&s != first && s.mKind == EntityKind::eSlig && !s.mGone && s.mSwitch <= 1 && s.mHalf == first->mHalf && std::abs(s.mY2 - first->mY2) <= 10 &&
                            s.CentreX() / nav.Input().mCamW == first->CentreX() / nav.Input().mCamW && s.mY2 / nav.Input().mCamH == first->mY2 / nav.Input().mCamH);
        }
        if (pair)
        {
            std::vector<Goap::Fact> alive;
            for (const Goap::Fact& f : pre)
            {
                if (!(f == Goap::Fact{Key::Switch(condSwitch), 1}))
                {
                    alive.push_back(f);
                }
            }
            add(crossName, alive, gives, crossCost + kSligPairWalkCost, step);
        }
    }
    return std::nullopt;
}

// Past a moving bomb that waits where it is put, once its switch has set it going round its track: timed against it
// as it goes (AO: also where that bomb is the edge's second condition).
std::optional<CrossingVerdict> Domain::Builder::MakeTheWayPastAMovingBombTimedAgainstIt(Crossing& crossing)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const NavEdge& e = *crossing.mE;
    s32& condSwitch = crossing.mCondSwitch;
    s32& condValue = crossing.mCondValue;
    const bool& barrier = crossing.mBarrier;
    std::vector<Goap::Fact>& pre = crossing.mPre;
    DomainStep& step = crossing.mStep;

    // Or past a moving bomb that waits where it is put, once its switch has set it going round its track: timed
    // against it as it goes (GoToTask's flying mines). Scrabania's path 7: "flip the lever. Climb up to avoid the mine
    // you just activated and get back on your Elum. Wait until the mine is on the right then jump the gap".
    if (barrier && world.GoingFrom(condSwitch) > 1 && condValue == 1)
    {
        std::vector<Goap::Fact> going;
        for (const Goap::Fact& f : pre)
        {
            going.push_back(f == Goap::Fact{Key::Switch(condSwitch), 1} ? Goap::Fact{Key::Switch(world.GoingFrom(condSwitch)), 1} : f);
        }
        add("Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + " past the moving bomb",
            going, {regionFact(e.mTo)}, 400 + e.mCost, step);
    }
    // (AO: and where that bomb's place is the edge's second condition, an electric wall's beam its first: the wall's
    // kept, the bomb's swapped the same way. Zulag 3's Door #2, path 5: the lever of 329 turns off the wall at 580 and
    // sets #1006 going off the far ledge for good, round the gap under it; "Wait for the mine on the right to go down
    // then jump the gap". With only the grenade for it, he came in with one, needed two more, and had no plan.)
    else if (!nav.Input().mIsAe && e.mClear >= 0 && nav.Input().mFeatures[e.mClear].mSwitch != condSwitch && world.GoingFrom(nav.Input().mFeatures[e.mClear].mSwitch) > 1 &&
             std::find(pre.begin(), pre.end(), Goap::Fact{Key::Switch(nav.Input().mFeatures[e.mClear].mSwitch), 1}) != pre.end())
    {
        const s32 hazard = nav.Input().mFeatures[e.mClear].mSwitch;
        const Goap::Fact started{Key::Switch(world.GoingFrom(hazard)), 1};
        std::vector<Goap::Fact> going;
        for (const Goap::Fact& f : pre)
        {
            const Goap::Fact g = f == Goap::Fact{Key::Switch(hazard), 1} ? started : f;
            if (std::find(going.begin(), going.end(), g) == going.end())
            {
                going.push_back(g);
            }
        }
        add("Cross " + nav.EdgeName(e) + " " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY) + "->" + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY) + " past the moving bomb",
            going, {regionFact(e.mTo)}, 400 + e.mCost, step);
    }
    return std::nullopt;
}

} // namespace BotAe
