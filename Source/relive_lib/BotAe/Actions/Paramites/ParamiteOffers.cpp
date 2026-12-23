#include "../../Domain.hpp"
#include "../TaskBase.hpp"
#include "../../BeatWay.hpp"
#include "../../FollowBelow.hpp"
#include "../../FartFlight.hpp"
#include "../../ZCrossing.hpp"
#include "../../ThrowArc.hpp"
#include "../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../Planner/DomainHelpers.hpp"

namespace BotAe {

// AE, saving them: a Paramite taken over to pull the rings it can get to, then walked to a screen of other Paramites to
// have them pull theirs by GameSpeak (ParamiteOrdersFrom), and let go there (ParamiteTourTask). From a cell of its own
// screen it is the nearest Paramite to, at either size. The Mudomo vault's path 14, Secret 16: Abe comes out of the well
// into the pit at 654,638 (half size), the Paramite of 687,700 pulls the ring of 462 that opens the pit's trap doors
// under him, climbs to the plate at 412,379 of camera 9, and there "All o' ya" and "Work" have the two of camera 9
// pull 171 and 172 (sw45: the Mudokons' floor), and "All o' ya", "Follow me", "Work" 173 and 174 (sw175).
void Domain::Builder::ParamiteOrderSteps()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (!mSaves || !nav.Input().mIsAe)
    {
        return;
    }
    for (const Entity& para : world.mEntities)
    {
        if (para.mKind != EntityKind::eParamite || para.mGone)
        {
            continue;
        }
        s32 px = para.CentreX();
        s32 py = para.mY2;
        bool down = para.mInputs[0] == 0;
        for (const ParamiteAt& live : world.mParamites)
        {
            if (live.mId == para.mId)
            {
                px = live.mX;
                py = live.mY;
                down = !live.Hidden() && !live.mPossessed;
            }
        }
        const s32 at = down ? nav.NodeAt(px, py, para.mHalf, 30) : -1;
        if (at < 0)
        {
            continue;
        }
        const s32 cam = nav.CameraOf(px, nav.Nodes()[at].mY - 5);
        ParamiteOrders orders;
        if (!ParamiteOrdersFrom(nav, world, para.mId, at, orders) || nav.CameraOf(nav.Nodes()[orders.mTalk].mX, nav.Nodes()[orders.mTalk].mY - 5) == cam)
        {
            continue;
        }
        bool watched = false;
        for (const Entity& o : world.mEntities)
        {
            watched = watched || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && nav.CameraOf(o.mX1, o.mY1) == cam);
        }
        if (watched)
        {
            continue;
        }
        // (its own round without the others' rings, then theirs)
        std::vector<u32> rings = ParamiteTour(nav, world, at);
        rings.erase(std::remove_if(rings.begin(), rings.end(), [&](u32 id)
                                   { return std::find(orders.mWork.begin(), orders.mWork.end(), id) != orders.mWork.end() || std::find(orders.mFollow.begin(), orders.mFollow.end(), id) != orders.mFollow.end(); }),
                    rings.end());
        rings.insert(rings.end(), orders.mWork.begin(), orders.mWork.end());
        rings.insert(rings.end(), orders.mFollow.begin(), orders.mFollow.end());
        std::vector<Goap::Fact> pre{regionFact(at), {Key::kInvisNow, 0}};
        std::vector<Goap::Fact> gives;
        std::string names;
        for (const u32 id : rings)
        {
            const Entity* r = world.Find(id);
            pre.push_back({Key::Switch(r->mSwitch), 0});
            gives.push_back({Key::Switch(r->mSwitch), 1});
            names += (names.empty() ? "PullRing#" : ", PullRing#") + std::to_string(id);
        }
        // (the chant takes the nearest on his screen: from where this one is the nearest)
        const auto nearest = [&](const NavNode& spot)
        {
            const auto far = [&](s32 x, s32 y)
            {
                return (x - spot.mX) * (x - spot.mX) + (y - spot.mY) * (y - spot.mY);
            };
            const s32 own = far(px, py);
            for (const ParamiteAt& o : world.mParamites)
            {
                if (o.mId != para.mId && !o.Hidden() && nav.CameraOf(o.mX, o.mY - 5) == cam && far(o.mX, o.mY) <= own)
                {
                    return false;
                }
            }
            return true;
        };
        std::set<s32> from;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& spot = nav.Nodes()[n];
            if (spot.mLow || spot.mHazard || nav.CameraOf(spot.mX, spot.mY - 5) != cam || (spot.mHalf == para.mHalf && std::abs(spot.mY - nav.Nodes()[at].mY) <= 45) || !nearest(spot) ||
                !from.insert(d.mRegions[n]).second)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eParamiteOrders;
            step.mOther = para.mId;
            step.mEdge = static_cast<s32>(n);
            pre[0] = regionFact(static_cast<s32>(n));
            add("Have Paramite#" + std::to_string(para.mId) + " pull " + names + ", the last by GameSpeak at " + std::to_string(nav.Nodes()[orders.mTalk].mX) + "," + std::to_string(nav.Nodes()[orders.mTalk].mY) + ", from " +
                    std::to_string(spot.mX) + "," + std::to_string(spot.mY),
                pre, gives, 600 + 100 * static_cast<s32>(rings.size()), step);
        }
    }
}

// Paramites that team up over the way out
void Domain::Builder::ParamitePacks()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    s32& abeNode = mAbeNode;
    Domain& d = mD;
    std::vector<char>& packAt = mPackAt;
    // Paramites that team up over the way out, in a path that has meat and no lock that makes him invisible: meat
    // is thrown for them first (the walkthrough's way with the fifth Mudomo vault: "At the top, toss the meat up
    // to the right, then climb up left and run to the exit"). The way out is barred when no way to it keeps off
    // their level, from where he is or from where its part of the path is come into.
    {
        bool invisLock = false;
        s32 paramites = 0;
        for (const Entity& e : world.mEntities)
        {
            invisLock = invisLock || (e.mKind == EntityKind::eSlapLock && e.mInputs[0] > 0);
            paramites += e.mKind == EntityKind::eParamite && !e.mGone ? 1 : 0;
        }
        if (world.ThrowablesAreMeat() && !invisLock && paramites >= 2 && !world.mInvisible && !world.mInvisCharge)
        {
            packAt.resize(nav.Nodes().size(), 0);
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                packAt[n] = PackLevel(nav, world, static_cast<s32>(n)) ? 1 : 0;
            }
        }
        bool meatOut = false;
        if (abeNode >= 0)
        {
            const s32 cam = nav.CameraOf(nav.Nodes()[abeNode].mX, nav.Nodes()[abeNode].mY - 5);
            for (const RockAt& r : world.mRocksDown)
            {
                meatOut = meatOut || nav.CameraOf(r.mX, r.mY - 5) == cam;
            }
            for (const RockAt& r : world.mRocksFlying)
            {
                meatOut = meatOut || nav.CameraOf(r.mX, r.mY - 5) == cam;
            }
        }
        d.mStart.Set(Key::kPackFed, meatOut ? 1 : 0);
    }
    // AO: and a door or well out of his part of the path that is on their level: meat for them first too. The Paramonian
    // Temple's escape, cam 11: down off the ledge of 219 to the door at 440,319, between the two of 305 and 379. The
    // walkthrough: "throw BOTH pieces of meat to the right and jump down and enter the door". Measured: from 290,219 both
    // thrown up to the right came down at 565, the two ate there, and he hopped down from 340 and went in at 440.
    if (!packAt.empty() && !nav.Input().mIsAe)
    {
        std::set<s32> fed;
        const std::size_t count = d.mActions.size();
        for (std::size_t i = 0; i < count; i++)
        {
            const DomainStep s = d.mSteps[d.mActions[i].mTag];
            if (s.mKind != StepKind::eCross || s.mOther != 0 || s.mEdge < 0)
            {
                continue;
            }
            const NavEdge& e = nav.Edges()[s.mEdge];
            if ((e.mKind != EdgeKind::eDoor && e.mKind != EdgeKind::eWell) || !packAt[e.mFrom])
            {
                continue;
            }
            d.mActions[i].mPre.push_back({Key::kPackFed, 1});
            if (fed.insert(e.mFrom).second)
            {
                DomainStep feed;
                feed.mKind = StepKind::eMeatFeed;
                feed.mEdge = e.mFrom;
                // (the meat as a thing spent, not a fact wanted: Goap facts are equal or not, and the sack of cam 10 gives two)
                add("Throw meat for the Paramites on the way to the " + nav.EdgeName(e) + " at " + std::to_string(nav.Nodes()[e.mFrom].mX) + "," + std::to_string(nav.Nodes()[e.mFrom].mY),
                    {regionFact(e.mFrom)}, {{Key::kPackFed, 1}}, 300, feed);
                d.mActions.back().mSpend = {Key::kMeat, 1};
            }
        }
    }
}

// AO: meat thrown to draw a Paramite off the corner of its floor (GameView's MarkParamiteCorners, World::ParamiteCornerSwitch):
// from a cell of that screen outside the corner, landing on its floor past the corner's inner end (away from it), so that
// it goes for the meat and eats it there (Paramite::Brain_5_SpottedMeat sees nothing else) while he is in the corner.
// FindMeat wants the meat on the screen shown, and under 100 off its height.
void Domain::Builder::ParamiteCorners()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (nav.Input().mIsAe || !world.ThrowablesAreMeat())
    {
        return;
    }
    for (const Entity& para : world.mEntities)
    {
        if (para.mKind != EntityKind::eParamite || para.mInputs[0] != 0 || para.mInputs[5] == 0)
        {
            continue;
        }
        const s32 floorY = para.mInputs[5];
        const s32 lo = para.mInputs[6];
        const s32 hi = para.mInputs[7];
        // (where it is now, or where the map puts it)
        s32 paraX = para.mX1;
        for (const ParamiteAt& p : world.mParamites)
        {
            paraX = p.mId == para.mId ? p.mX : paraX;
        }
        // (sides 0 and 1 its corners, 2 meat to keep it busy wherever it is: RollingBalls())
        for (s32 side = 0; side <= 2; side++)
        {
            const s32 sw = World::ParamiteCornerSwitch(para.mId, side);
            if (world.Switch(sw) != 0)
            {
                mD.mStart.Set(Key::Switch(sw), 1);
            }
            if (para.mGone || (side < 2 && para.mInputs[3 + side] == 0))
            {
                continue;
            }
            const s32 z1 = side == 0 ? lo : side == 1 ? para.mInputs[4] : paraX;
            const s32 z2 = side == 0 ? para.mInputs[3] : side == 1 ? hi : paraX - 1;
            // (its screen: that of the corner's cells, or its own; none, nothing to draw it off from)
            s32 cam = side == 2 ? nav.CameraOf(paraX, floorY - 5) : -1;
            for (const NavNode& c : nav.Nodes())
            {
                if (cam < 0 && c.mHalf == para.mHalf && !c.mRide && std::abs(c.mY - floorY) <= 10 && c.mX >= z1 && c.mX <= z2)
                {
                    cam = nav.CameraOf(c.mX, c.mY - 5);
                }
            }
            if (cam < 0)
            {
                continue;
            }
            std::map<s32, std::pair<s32, u32>> best;
            for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mRide || c.mHalf != para.mHalf || c.mHazard || c.mLow || mD.mRegions[n] < 0 || nav.CameraOf(c.mX, c.mY - 5) != cam || nav.AtScreenEdge(n) ||
                    (std::abs(c.mY - floorY) <= 10 && c.mX >= z1 && c.mX <= z2) || c.mY < floorY - 200 || c.mY > floorY + 10)
                {
                    continue;
                }
                for (s32 facing = 0; facing <= 1; facing++)
                {
                    const bool left = facing == 1;
                    u32 found = 0;
                    // (the lob first: measured, it comes down by him; thrown up facing left from 1614 it went on over the
                    // floor's end at 1502 and down to the floor under it)
                    for (const ThrowSpot::Kind kind : {ThrowSpot::eLob, ThrowSpot::eForward, ThrowSpot::eUp})
                    {
                        const ThrowArc::Flight flight = ThrowArc::Throw(nav, c.mX, c.mY, c.mHalf, left, kind);
                        for (const ThrowArc::Point& pt : flight.mPoints)
                        {
                            if (pt.mY < floorY - 12)
                            {
                                continue;
                            }
                            // (where it comes down: on the floor, on that screen. In the corner by it will do: measured at 1614,1279
                            // in the Paramonian Temple's path 2, meat lobbed up came down at 1515 by the Paramite at 1525, and he
                            // ran past them to the hoist at 1514 and down it. Thrown on to the right it went over the screen's
                            // edge and came down on the next.)
                            if (std::abs(pt.mY - floorY) <= 12 && pt.mX > lo && pt.mX < hi && nav.CameraOf(pt.mX, floorY - 5) == cam)
                            {
                                found = static_cast<u32>(kind) * 2 + (left ? 1 : 0) + 1;
                            }
                            break;
                        }
                        if (found)
                        {
                            break;
                        }
                    }
                    const s32 dist = std::abs(c.mX - (side == 0 ? z2 : z1));
                    auto was = best.find(mD.mRegions[n]);
                    if (found && (was == best.end() || dist < std::abs(nav.Nodes()[was->second.first].mX - (side == 0 ? z2 : z1))))
                    {
                        best[mD.mRegions[n]] = {n, found - 1};
                    }
                }
            }
            // (the meat a spend only: facts match by equality, and a pre of one piece fails him carrying two)
            // (and for a corner, the others of its floor dealt with first: one piece draws off one, and another driven along
            // the floor into the corner goes for him with it. The Paramonian Temple's path 2: the one of camera 9 backed
            // off ahead of him into camera 8, by the one at the door, flattened by the rock of 2398 first in the guide.)
            std::vector<Goap::Fact> pre;
            for (const Entity& q : side < 2 ? world.mEntities : NoneOf<Entity>())
            {
                // (where it is now: one follows him off its own floor. The Paramonian Temple's path 4, the one of 2577,818 came
                // down after him to the floor of 1757 by the chime.)
                s32 qx = q.mX1;
                s32 qy = q.mY2;
                for (const ParamiteAt& live : world.mParamites)
                {
                    qx = live.mId == q.mId ? live.mX : qx;
                    qy = live.mId == q.mId ? live.mY : qy;
                }
                // (and one whose own floor gets to the corner: the floor of the one by the door goes on over the gap at 3462..3556
                // that the others of cameras 11 and 12 stay on their side of, and keeping them busy for it had him go to and fro
                // for meat till the one of camera 11 came on into camera 12 and killed him by the plate)
                const bool reaches = q.mInputs[5] == 0 || std::abs(q.mInputs[5] - floorY) > 10 || (q.mInputs[6] <= z2 && q.mInputs[7] >= z1);
                if (&q != &para && q.mKind == EntityKind::eParamite && !q.mGone && q.mInputs[0] == 0 && q.mHalf == para.mHalf && std::abs(qy - floorY) <= 30 && qx >= lo && qx <= hi && reaches)
                {
                    pre.push_back({Key::Switch(World::ParamiteCornerSwitch(q.mId, 2)), 1});
                }
            }
            for (const auto& entry : best)
            {
                pre.push_back(regionFact(entry.second.first));
                DomainStep step;
                step.mKind = StepKind::eMeatCorner;
                step.mEntity = para.mId;
                step.mEdge = entry.second.first;
                step.mOther = entry.second.second | (static_cast<u32>(side) << 8);
                add((side == 2 ? "Throw meat to keep Paramite#" + std::to_string(para.mId) + " busy at " + std::to_string(paraX) + "," + std::to_string(floorY) :
                                 "Throw meat to draw Paramite#" + std::to_string(para.mId) + " off the corner at " + std::to_string(z1) + ".." + std::to_string(z2) + "," + std::to_string(floorY)) +
                        " from " +
                        std::to_string(nav.Nodes()[entry.second.first].mX) + "," + std::to_string(nav.Nodes()[entry.second.first].mY),
                    pre, {{Key::Switch(sw), 1}}, 250, step);
                mD.mActions.back().mSpend = {Key::kMeat, 1};
                pre.pop_back();
            }
        }
    }
    // Or the honey sack hung over it knocked down with meat: its bees come out after him and set upon the Paramite on their
    // way, and it is stung to death (as Domain's KnockSack for the beast at honey; KnockSackTask). Its corners and its
    // being busy are had for good then, so it is the cheaper way: meat thrown to draw it off left it eating by the hoist
    // up at 590, where the one that drops off its web at 546 joined it, and the two killed him on his way out. The Paramonian Temple's path 2, the torch lever's Paramite: "Throw the meat to knock
    // the bee hive down. The bees will swarm the Paramite as he devours the meat." Measured: thrown forward from the ledge at
    // 590,2156 facing left (a ledge a little over the sack's top), the meat knocked the sack of 326,2162 down, the Paramite at
    // 337 was stung to death and he was not.
    for (const Entity& sack : world.mEntities)
    {
        if (sack.mKind != EntityKind::eHoneySack || sack.mGone)
        {
            continue;
        }
        const s32 cam = nav.CameraOf(sack.mX1, sack.mY1);
        for (const Entity& para : world.mEntities)
        {
            if (para.mKind != EntityKind::eParamite || para.mGone || para.mInputs[0] != 0 || para.mInputs[5] == 0 || para.mHalf != sack.mHalf || std::abs(para.mX1 - sack.mX1) > 60 ||
                para.mInputs[5] < sack.mY1 || para.mInputs[5] - sack.mY1 > 150 || nav.CameraOf(para.mX1, para.mInputs[5] - 5) != cam)
            {
                continue;
            }
            s32 bestNode = -1;
            s32 bestThrow = 0;
            for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mRide || c.mHalf != sack.mHalf || c.mHazard || nav.CameraOf(c.mX, c.mY - 5) != cam || mD.mRegions[n] < 0 || std::abs(c.mX - sack.mX1) < 100 || std::abs(c.mX - sack.mX1) > 300 ||
                    c.mY < sack.mY1 - 60 || c.mY - sack.mY1 > 200 || (std::abs(c.mY - para.mInputs[5]) <= 10 && c.mX >= para.mInputs[6] && c.mX <= para.mInputs[7]) ||
                    (bestNode >= 0 && std::abs(c.mX - sack.mX1) >= std::abs(nav.Nodes()[bestNode].mX - sack.mX1)))
                {
                    continue;
                }
                const bool left = sack.mX1 < c.mX;
                for (const ThrowSpot::Kind kind : {ThrowSpot::eForward, ThrowSpot::eLob, ThrowSpot::eUp})
                {
                    const ThrowArc::Flight flight = ThrowArc::Throw(nav, c.mX, c.mY, c.mHalf, left, kind);
                    bool hit = false;
                    for (const ThrowArc::Point& pt : flight.mPoints)
                    {
                        hit = hit || (std::abs(pt.mX - sack.mX1) <= 14 && pt.mY >= sack.mY1 - 45 && pt.mY <= sack.mY1 + 2);
                    }
                    if (hit)
                    {
                        bestNode = n;
                        bestThrow = static_cast<s32>(kind) * 2 + (left ? 1 : 0);
                        break;
                    }
                }
            }
            if (bestNode < 0)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eKnockSack;
            step.mEntity = sack.mId;
            step.mEdge = bestNode;
            step.mOther = static_cast<u32>(bestThrow);
            add("Knock down HoneySack#" + std::to_string(sack.mId) + " onto Paramite#" + std::to_string(para.mId) + " from " + std::to_string(nav.Nodes()[bestNode].mX) + "," + std::to_string(nav.Nodes()[bestNode].mY),
                {regionFact(bestNode)},
                {{Key::Switch(World::ParamiteCornerSwitch(para.mId, 0)), 1}, {Key::Switch(World::ParamiteCornerSwitch(para.mId, 1)), 1}, {Key::Switch(World::ParamiteCornerSwitch(para.mId, 2)), 1}}, 200, step);
            mD.mActions.back().mSpend = {Key::kMeat, 1};
        }
    }
}

// AO: a Paramite on its own flattened by the thing a lever drops (FallingItem): meat thrown from by the lever to come down
// under it, and the lever pulled as it eats there (Paramite::Brain_5_SpottedMeat sees nothing else). The Paramonian
// Temple's path 2, camera 9: "The lever drops a rock which can be used to smash the Paramite. Toss some meat so it lands
// where the boulder will land and while the Paramite is eating you can flatten him." Left be, that one backed off ahead of
// him into camera 8, and with the one by the door there they went for him together.
void Domain::Builder::ParamiteSmashes()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (nav.Input().mIsAe || !world.ThrowablesAreMeat())
    {
        return;
    }
    for (const Entity& drop : world.mEntities)
    {
        if (drop.mKind != EntityKind::eDropper || drop.mGone || drop.mSwitch <= 1 || world.Switch(drop.mSwitch) != 0)
        {
            continue;
        }
        // (where it lands: the first floor under it)
        s32 floorY = 0;
        s32 landLine = -1;
        for (const NavNode& n : nav.Nodes())
        {
            if (!n.mRide && n.mHalf == drop.mHalf && std::abs(n.mX - drop.CentreX()) <= NavGraph::GridStep(drop.mHalf) && n.mY > drop.mY1 && (landLine < 0 || n.mY < floorY))
            {
                landLine = n.mLine;
                floorY = n.mY;
            }
        }
        if (landLine < 0)
        {
            continue;
        }
        const s32 dropX = drop.CentreX();
        for (const Entity& para : world.mEntities)
        {
            // (the one of the dropper's screen: a floor that goes on over the screens has others on it, which this is not for)
            if (para.mKind != EntityKind::eParamite || para.mGone || para.mInputs[0] != 0 || para.mInputs[5] == 0 || para.mHalf != drop.mHalf || std::abs(para.mInputs[5] - floorY) > 10 ||
                dropX < para.mInputs[6] || dropX > para.mInputs[7] || nav.CameraOf(para.mX1, para.mY2 - 5) != nav.CameraOf(dropX, floorY - 5))
            {
                continue;
            }
            for (const Entity& lever : world.mEntities)
            {
                const s32 use = lever.mKind == EntityKind::eLever && !lever.mGone && lever.mSwitch == drop.mSwitch ? UseNode(nav, lever, nullptr) : -1;
                if (use < 0 || mD.mRegions[use] < 0)
                {
                    continue;
                }
                const NavNode& at = nav.Nodes()[use];
                const bool left = dropX < at.mX;
                u32 found = 0;
                for (const ThrowSpot::Kind kind : {ThrowSpot::eForward, ThrowSpot::eLob, ThrowSpot::eUp})
                {
                    const ThrowArc::Flight flight = ThrowArc::Throw(nav, at.mX, at.mY, at.mHalf, left, kind);
                    for (const ThrowArc::Point& pt : flight.mPoints)
                    {
                        if (pt.mY < floorY - 12)
                        {
                            continue;
                        }
                        if (std::abs(pt.mY - floorY) <= 12 && std::abs(pt.mX - dropX) <= 15)
                        {
                            found = static_cast<u32>(kind) * 2 + (left ? 1 : 0) + 1;
                        }
                        break;
                    }
                    if (found)
                    {
                        break;
                    }
                }
                if (!found)
                {
                    continue;
                }
                // (cheaper than meat to keep it busy, which is had for a while only: this is for good, and the meat is left
                // lying by the rock to be picked up again. Measured: the meat at 2390 picked up from 2413 after it.)
                DomainStep step;
                step.mKind = StepKind::eSmashParamite;
                step.mEntity = lever.mId;
                step.mEdge = use;
                step.mOther = (found - 1) | (para.mId << 8);
                add("Drop Dropper#" + std::to_string(drop.mId) + " on Paramite#" + std::to_string(para.mId) + " at meat, with Lever#" + std::to_string(lever.mId) + " from " + std::to_string(at.mX) + "," +
                        std::to_string(at.mY),
                    {regionFact(use)},
                    {{Key::Switch(World::ParamiteCornerSwitch(para.mId, 0)), 1}, {Key::Switch(World::ParamiteCornerSwitch(para.mId, 1)), 1}, {Key::Switch(World::ParamiteCornerSwitch(para.mId, 2)), 1}, {Key::Switch(drop.mSwitch), 1}}, 200, step);
                mD.mActions.back().mSpend = {Key::kMeat, 1};
            }
        }
    }
}

// AO: meat thrown from the screen before, over its edge, onto the floor of the Paramites by a hoist up, and at a run past
// them as they eat to that hoist and up it (Paramite::Brain_5_SpottedMeat sees nothing else; they spot it once its screen is
// shown, as he comes onto it). The Paramonian Temple's path 4, camera 6: "throw the meat to the left to occupy the
// remaining Paramites as you run to the left and jump to the ledge". Measured (d23/e4.txt): thrown forward facing left from
// 2313,1760 on camera 7 it came over the gap and down by the wall at 1378; the one that had followed him there and the one of
// 1456 both ate at 1389, under the hoist, from 4930 to 4978; at a run from 2313 he was at its foot at 4950 and hung from the
// ledge at 4970 (a run of 250 from the screen's edge). Gone along the floor, the two went for him together, six deaths.
void Domain::Builder::MeatDashes()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (nav.Input().mIsAe || !world.ThrowablesAreMeat())
    {
        return;
    }
    for (s32 i = 0; i < static_cast<s32>(nav.Edges().size()); i++)
    {
        const NavEdge& up = nav.Edges()[i];
        if (up.mKind != EdgeKind::eHoistUp)
        {
            continue;
        }
        const NavNode& foot = nav.Nodes()[up.mFrom];
        // (the foot is in the corner of their floor, and so most often one region with the ledge: the way into it along the
        // floor is what waits on them)
        if (foot.mRide || mD.mRegions[up.mFrom] < 0 || mD.mRegions[up.mTo] < 0)
        {
            continue;
        }
        // (only where it is their corner that bars the way: up there by the hoist, and along the floor into the stretch of its foot. The
        // Paramonian Temple's path 2: the hoist up at 2513,1278 by the bee hole, gone up as meat was eaten, stung to death six
        // times)
        const auto corner = [&nav](s32 clear)
        {
            const NavFeature* f = clear >= 0 ? &nav.Input().mFeatures[clear] : nullptr;
            return f && f->mKind == FeatureKind::eDanger && f->mSwitch >= World::ParamiteCornerSwitch(0, 0) && f->mSwitch < 800000;
        };
        if (up.mClear >= 0 && !corner(up.mClear))
        {
            continue;
        }
        bool barred = false;
        for (const NavEdge& e : nav.Edges())
        {
            const NavNode& to = nav.Nodes()[e.mTo];
            barred = barred || (to.mHalf == foot.mHalf && std::abs(to.mY - foot.mY) <= 10 && std::abs(nav.Nodes()[e.mFrom].mY - foot.mY) <= 10 &&
                                std::abs(to.mX - foot.mX) <= 6 * NavGraph::GridStep(foot.mHalf) && corner(e.mClear));
        }
        if (!barred)
        {
            continue;
        }
        // (and a short run from the screen's edge he comes in at: they eat for some fifty frames)
        const s32 local = foot.mX - (foot.mX >= 0 ? foot.mX / 1024 : (foot.mX - 1023) / 1024) * 1024;
        // (a floor that Paramites patrol)
        bool paramites = false;
        for (const Entity& para : world.mEntities)
        {
            paramites = paramites || (para.mKind == EntityKind::eParamite && !para.mGone && para.mInputs[0] == 0 && para.mInputs[5] != 0 && para.mHalf == foot.mHalf &&
                                      std::abs(para.mInputs[5] - foot.mY) <= 10 && foot.mX >= para.mInputs[6] && foot.mX <= para.mInputs[7]);
        }
        if (!paramites)
        {
            continue;
        }
        const s32 footCam = nav.CameraOf(foot.mX, foot.mY - 5);
        const s32 near = 3 * NavGraph::GridStep(foot.mHalf);
        s32 bestNode = -1;
        u32 bestThrow = 0;
        for (s32 n = 0; n < static_cast<s32>(nav.Nodes().size()); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            if (c.mRide || c.mHalf != foot.mHalf || c.mHazard || c.mLow || mD.mRegions[n] < 0 || mD.mRegions[n] == mD.mRegions[up.mTo] || std::abs(c.mY - foot.mY) > 10 || std::abs(c.mX - foot.mX) > 1500 ||
                nav.CameraOf(c.mX, c.mY - 5) == footCam || nav.AtScreenEdge(n) || (bestNode >= 0 && std::abs(c.mX - foot.mX) >= std::abs(nav.Nodes()[bestNode].mX - foot.mX)))
            {
                continue;
            }
            const bool left = c.mX > foot.mX;
            if ((left ? 615 - local : local - 240) > 300)
            {
                continue;
            }
            u32 found = 0;
            for (const ThrowSpot::Kind kind : {ThrowSpot::eForward, ThrowSpot::eUp, ThrowSpot::eLob})
            {
                const ThrowArc::Flight flight = ThrowArc::Throw(nav, c.mX, c.mY, c.mHalf, left, kind);
                for (const ThrowArc::Point& pt : flight.mPoints)
                {
                    if (pt.mY < foot.mY - 12)
                    {
                        continue;
                    }
                    if (std::abs(pt.mY - foot.mY) <= 12 && std::abs(pt.mX - foot.mX) <= near && nav.CameraOf(pt.mX, foot.mY - 5) == footCam)
                    {
                        found = static_cast<u32>(kind) * 2 + (left ? 1 : 0) + 1;
                    }
                    break;
                }
                if (found)
                {
                    break;
                }
            }
            if (found)
            {
                bestNode = n;
                bestThrow = found - 1;
            }
        }
        if (bestNode < 0)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eMeatDash;
        step.mEdge = i;
        step.mOther = bestThrow | (static_cast<u32>(bestNode) << 8);
        add("Throw meat over to the Paramites by the hoist at " + std::to_string(foot.mX) + "," + std::to_string(foot.mY) + " from " + std::to_string(nav.Nodes()[bestNode].mX) + "," +
                std::to_string(nav.Nodes()[bestNode].mY) + " and run up it as they eat",
            {regionFact(bestNode)}, {regionFact(up.mTo)}, 400, step);
        mD.mActions.back().mSpend = {Key::kMeat, 1};
    }
}

// Fleeches on a floor a Paramite walks
void Domain::Builder::ParamiteFleeches()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::vector<Goap::Fact>& eatenAll = mEatenAll;
    std::set<s32>& linesAll = mLinesAll;
    // Fleeches loose on a floor a Paramite walks, with no ring for it to pull: it is taken over and made to eat
    // them (the walkthrough of the second Mudomo vault: "Possess him, then go right to get the other Paramite.
    // Have him follow and attack all of the Fleeches, then bring him all the way back to the right"). Until then
    // nothing is done on those floors and no way is taken onto them.
    for (const ParamiteAt& live : world.mParamites)
    {
        const s32 at = live.mPossessed || live.Hidden() || live.mId == 0 ? -1 : nav.NodeAt(live.mX, live.mY, live.mHalf, 30);
        if (at < 0 || !ParamiteTour(nav, world, at).empty())
        {
            continue;
        }
        std::vector<Goap::Fact> eaten;
        std::vector<Goap::Fact> behind;
        std::vector<Goap::Fact> behindOpen;
        std::set<s32> lines;
        for (const Entity& f : world.mEntities)
        {
            if (f.mKind != EntityKind::eFleech || f.mGone || f.mInputs[1] != 0 || f.mHalf != live.mHalf || world.mFleechKilled.count(f.mId) != 0)
            {
                continue;
            }
            const s32 on = nav.NodeAt(f.CentreX(), f.mY2, f.mHalf, 30);
            // (by the ways it walks and hops along its floors, not a hop onto a web: the Mudomo vault's path 12, the
            // Paramite of 637,1100 reached the Fleeches of 1500 only by the web at 625, so every way down onto their
            // floor waited for it to eat them, and from 487,1380, where it can't be taken over, there was no plan)
            if (on >= 0 && ParamiteRoute(nav, world, at, on, nullptr, nullptr, false))
            {
                eaten.push_back({Key::Mud(f.mId), 2});
                lines.insert(nav.Nodes()[on].mLine);
            }
            else if (on >= 0 && nav.Nodes()[on].mLine == nav.Nodes()[at].mLine)
            {
                // (along its floor behind gates that are shut now: eaten too with them open first. The second
                // Mudomo vault: "pulling both levers along the way", then the Paramite. Sent before the lever of
                // 106, it could not get to the four in the locks' rooms, and he was eaten there by them.)
                bool walled = WallBetween(nav, live.mX, f.CentreX(), live.mY, live.mHalf);
                std::vector<Goap::Fact> open;
                for (const NavFeature& g : nav.Input().mFeatures)
                {
                    const s32 gx = (g.mX1 + g.mX2) / 2;
                    if (g.mKind != FeatureKind::eBarrier || !g.mSolid || g.mHalf != live.mHalf || std::abs(g.mY2 - nav.Nodes()[at].mY) * (live.mHalf ? 2 : 1) > 30 || gx <= std::min(live.mX, f.CentreX()) || gx >= std::max(live.mX, f.CentreX()))
                    {
                        continue;
                    }
                    walled = walled || g.mSwitch <= 1;
                    const Goap::Fact o{Key::Switch(g.mSwitch), g.mStartClosed ? 1 : 0};
                    if (std::find(open.begin(), open.end(), o) == open.end())
                    {
                        open.push_back(o);
                    }
                }
                if (!walled && !open.empty())
                {
                    behind.push_back({Key::Mud(f.mId), 2});
                    for (const Goap::Fact& o : open)
                    {
                        if (std::find(behindOpen.begin(), behindOpen.end(), o) == behindOpen.end())
                        {
                            behindOpen.push_back(o);
                        }
                    }
                }
            }
        }
        if (eaten.empty())
        {
            continue;
        }
        // (with the gates open: all of them)
        std::vector<Goap::Fact> eatenOpen = eaten;
        eatenOpen.insert(eatenOpen.end(), behind.begin(), behind.end());
        for (const Goap::Fact& f : behind)
        {
            if (std::find(eatenAll.begin(), eatenAll.end(), f) == eatenAll.end())
            {
                eatenAll.push_back(f);
            }
        }
        for (const Goap::Fact& f : eaten)
        {
            if (std::find(eatenAll.begin(), eatenAll.end(), f) == eatenAll.end())
            {
                eatenAll.push_back(f);
            }
        }
        linesAll.insert(lines.begin(), lines.end());
        const s32 cam = nav.CameraOf(live.mX, live.mY - 5);
        bool watched = false;
        for (const Entity& o : world.mEntities)
        {
            watched = watched || (o.mKind == EntityKind::eSecurityOrb && !o.mGone && nav.CameraOf(o.mX1, o.mY1) == cam);
        }
        std::set<s32> from;
        for (std::size_t n = 0; !watched && n < nav.Nodes().size(); n++)
        {
            const NavNode& spot = nav.Nodes()[n];
            // (from a place on its screen that is not on its floors, and that it is the nearest Paramite to)
            if (spot.mLow || spot.mHazard || nav.CameraOf(spot.mX, spot.mY - 5) != cam || lines.count(spot.mLine) != 0 || (spot.mHalf == live.mHalf && std::abs(spot.mY - live.mY) * (spot.mHalf ? 2 : 1) <= 45))
            {
                continue;
            }
            bool nearest = true;
            for (const ParamiteAt& other : world.mParamites)
            {
                const auto far = [&](const ParamiteAt& p)
                {
                    return (p.mX - spot.mX) * (p.mX - spot.mX) + (p.mY - spot.mY) * (p.mY - spot.mY);
                };
                nearest = nearest && (&other == &live || other.Hidden() || nav.CameraOf(other.mX, other.mY - 5) != cam || far(other) > far(live));
            }
            if (!nearest || !from.insert(d.mRegions[n]).second)
            {
                continue;
            }
            DomainStep clear;
            clear.mKind = StepKind::eParamiteClear;
            clear.mOther = live.mId;
            clear.mEdge = static_cast<s32>(n);
            add("Have Paramite#" + std::to_string(live.mId) + " eat the Fleeches of its floor from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY), {regionFact(static_cast<s32>(n)), {Key::kInvisNow, 0}}, eaten, 900, clear);
            if (!behind.empty())
            {
                std::vector<Goap::Fact> pre{regionFact(static_cast<s32>(n)), {Key::kInvisNow, 0}};
                pre.insert(pre.end(), behindOpen.begin(), behindOpen.end());
                add("Have Paramite#" + std::to_string(live.mId) + " eat the Fleeches of its floor from " + std::to_string(spot.mX) + "," + std::to_string(spot.mY) + " with its gates open", pre, eatenOpen, 900, clear);
            }
        }
    }
    // What is done on those floors, and the ways onto them, wait for that
    if (!eatenAll.empty())
    {
        // (AE, saving them all: a way onto them is taken unseen as well, dearly: the Mudomo vault's path 12 back from path
        // 15, down from 487,1380 onto the Fleeches of 1500 with the Paramite of 637 able to walk to them by then, and none
        // to be taken over from there; the lock of 1380 by it gives the power, "a crowd after him" the first time down)
        std::vector<Goap::Action> unseenWays;
        for (Goap::Action& a : d.mActions)
        {
            const DomainStep& s = d.mSteps[a.mTag];
            s32 where = -1;
            if (s.mKind == StepKind::eUse)
            {
                const Entity* e = world.Find(s.mEntity);
                where = e ? UseNode(nav, *e, nullptr) : -1;
            }
            else if (s.mKind == StepKind::eCross && s.mEdge >= 0 && linesAll.count(nav.Nodes()[nav.Edges()[s.mEdge].mFrom].mLine) == 0)
            {
                where = nav.Edges()[s.mEdge].mTo;
            }
            if (where >= 0 && linesAll.count(nav.Nodes()[where].mLine) != 0)
            {
                if (mSaves && nav.Input().mIsAe && s.mKind == StepKind::eCross && std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kInvisNow, 0}) == a.mPre.end())
                {
                    Goap::Action unseen = a;
                    if (std::find(unseen.mPre.begin(), unseen.mPre.end(), Goap::Fact{Key::kInvisNow, 1}) == unseen.mPre.end())
                    {
                        unseen.mPre.push_back({Key::kInvisNow, 1});
                    }
                    unseen.mCost += 1000;
                    unseenWays.push_back(unseen);
                }
                a.mPre.insert(a.mPre.end(), eatenAll.begin(), eatenAll.end());
            }
        }
        d.mActions.insert(d.mActions.end(), unseenWays.begin(), unseenWays.end());
    }
}

} // namespace BotAe
