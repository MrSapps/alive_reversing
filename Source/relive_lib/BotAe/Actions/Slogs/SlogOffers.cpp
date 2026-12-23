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

// AE, saving them, the Brewery's path 3 (Zulag 8): the Mudokons on the trap doors of the pens, which the flying Slig's pulls of
// the pen levers drop to the floor (Fliers), are gathered from the right and led to the portal together (eSickGroup,
// SickGroupTask), once each stretch of Slogs on that floor has had a flying Slig burst over it (Fliers, Key::PenSlogs): a
// chant at the portal lets out the Sloggies by it (switch 6). "As Abe, go back left, picking up Mudokons as you go, then chant
// all 4 free at the end." Their rescues one at a time, and their own pulls of the levers (they are scrubbing and don't), are
// left out.
void Domain::Builder::PenDrops()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    if (!mSaves || !nav.Input().mIsAe || !world.mBrewery || nav.Input().mPath != 3)
    {
        return;
    }
    PenGroup group;
    if (!Domain::PenDrops(d, world, group))
    {
        return;
    }
    DomainStep step;
    step.mKind = StepKind::eSickGroup;
    step.mEntity = group.mLead;
    step.mOther = group.mPortal;
    step.mGroup = group.mMuds;
    std::string names;
    for (const u32 id : group.mMuds)
    {
        names += " #" + std::to_string(id);
    }
    add("Lead the Mudokons" + names + " dropped from the pens to BirdPortal#" + std::to_string(group.mPortal) + " together", group.mPre, group.mGives, 1500, step);
}

s32 Domain::Builder::PenZone(s32 node) const
{
    const NavGraph& nav = mNav;
    if (!mSaves || !nav.Input().mIsAe || node < 0)
    {
        return -1;
    }
    const NavNode& at = nav.Nodes()[node];
    const s32 scale = at.mHalf ? 2 : 1;
    const NavFeature* best = nullptr;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        if (f.mKind != FeatureKind::eBarrier || !f.mSolid || f.mSwitch <= 1 || f.mHalf != at.mHalf || std::abs(f.mY2 - at.mY) * scale > 30)
        {
            continue;
        }
        // (and Mudokons to be had on that floor of its screen: that is what it is for)
        const s32 gx = (f.mX1 + f.mX2) / 2;
        const s32 cam = nav.CameraOf(gx, f.mY2 - 5);
        bool toggled = false;
        bool muds = false;
        for (const Entity& e : mWorld.mEntities)
        {
            toggled = toggled || (e.mKind == EntityKind::eLever && e.mSwitch == f.mSwitch && e.mOp == 2);
            muds = muds || (e.mKind == EntityKind::eMudokon && !e.mGone && e.mHalf == f.mHalf && std::abs(e.mY2 - f.mY2) * scale <= 30 && nav.CameraOf(e.CentreX(), e.mY2 - 5) == cam);
        }
        if (toggled && muds && (!best || std::abs(gx - at.mX) < std::abs((best->mX1 + best->mX2) / 2 - at.mX)))
        {
            best = &f;
        }
    }
    if (!best)
    {
        return -1;
    }
    const s32 cell = NavGraph::GridStep(best->mHalf);
    const s32 gx = (best->mX1 + best->mX2) / 2;
    const s32 side = at.mX < gx ? nav.NodeAt(best->mX1 - cell / 2, best->mY2, best->mHalf, 30) : nav.NodeAt(best->mX2 + cell / 2, best->mY2, best->mHalf, 30);
    return side >= 0 ? ScrabZone(nav, side) : -1;
}

// Slogs awake on a stretch of floor, in a level with bones
void Domain::Builder::SlogPens()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::map<u32, FleechLure>& lures = mLures;
    // Slogs that are awake on a stretch of floor, in a level with bones (GameView's MarkSlogPens): a bone thrown
    // onto it from a cell over it. From 50 or more over their floor: a Slog that can't get at him goes for a bone
    // at once, one he stands by has him first. Where the bone comes to lie is known before it is thrown (ThrowArc:
    // a bone flies as a rock does).
    {
        for (const World::SlogFloor& floor : world.mSlogFloors)
        {
            d.mStart.Set(Key::Switch(floor.mSwitch), world.Switch(floor.mSwitch));
        }
        // (AE, saving them, the Brewery: a stretch the Slogs of the screen next to it come along onto after him, on a floor
        // with no slam door, is shut until they are gone: a bone holds them only while he is on its screen (Slog::FindBone
        // looks on the screen shown), and no bone thrown there keeps them. Zulag 7's floor of 1760: fed from 1787,1660 and
        // rolled through to 1887, the three came after him onto the next screen and had him at 2003, 19 deaths a seed, p6/r2.
        // "Go back to the last lift and go all the way down, then chant to kill the Slogs. Roll through the tunnel".)
        std::set<s32> followed;
        for (const auto& onto : nav.Input().mIsAe && nav.Input().mSaves ? SlogsFollowOnto(nav, world) : std::vector<std::pair<s32, std::vector<u32>>>{})
        {
            d.mStart.Set(Key::Switch(onto.first), 0);
            followed.insert(onto.first);
        }
        // A stretch (x1..x2 of the floor at floorY) that is come onto along the floor only from some region: through
        // a tunnel, say. A bone thrown onto it from over it is no use from there: he would have to get down and
        // round to it, and the Slogs come out to where he is as well as he gets in. The bones are thrown away from
        // the stretch, onto the floor of the screen he stands on, from a cell out of their reach in that region or
        // in one with a way down into it; he waits by the way in while they eat, and goes as they start on the
        // last (FeedAwayTask). pen: its Slogs wait where the map put them until they are drawn out after him
        // first. Gives back the regions this is so for. (Terminal 4: "Go across the top into the cage on the left
        // to get the Sloggie to chase you back to the previous screen. Throw another bone and roll through the
        // tunnel".)
        // (the regions the last call made its actions for)
        std::set<s32> served;
        // (and whether the stretch it was for has any way down onto it from over it)
        bool overAny = false;
        const auto away = [&](s32 x1, s32 x2, s32 floorY, bool half, s32 eats, const std::vector<Goap::Fact>& gives, const Entity* pen)
        {
            std::set<s32> above;
            std::map<s32, s32> along;
            const auto on = [&](const NavNode& node)
            {
                return node.mHalf == half && node.mX >= x1 && node.mX <= x2 && std::abs(node.mY - floorY) <= 10;
            };
            for (std::size_t i = 0; i < nav.Edges().size(); i++)
            {
                const NavEdge& edge = nav.Edges()[i];
                const NavNode& to = nav.Nodes()[edge.mTo];
                const NavNode& fromNode = nav.Nodes()[edge.mFrom];
                if (!on(to) || on(fromNode) || fromNode.mHalf != half)
                {
                    continue;
                }
                if (fromNode.mY <= floorY - 50)
                {
                    above.insert(d.mRegions[edge.mFrom]);
                }
                else if (std::abs(fromNode.mY - floorY) <= 10 && d.mRegions[edge.mFrom] != d.mRegions[edge.mTo])
                {
                    along[d.mRegions[edge.mFrom]] = edge.mFrom;
                }
            }
            std::set<s32> round;
            served.clear();
            overAny = !above.empty();
            if (pen)
            {
                d.mStart.Set(Key::SlogsOut(pen->mId), world.SlogsOut(*pen) ? 1 : 0);
            }
            for (const auto& way : along)
            {
                if (above.count(way.first) != 0)
                {
                    continue;
                }
                // (the regions he can throw from: that one, and those with a way down into it)
                std::set<s32> stands{way.first};
                for (const NavEdge& edge : nav.Edges())
                {
                    if (d.mRegions[edge.mTo] == way.first && nav.Nodes()[edge.mFrom].mY <= nav.Nodes()[edge.mTo].mY - 50 && std::abs(nav.Nodes()[edge.mTo].mY - floorY) <= 10 && above.count(d.mRegions[edge.mFrom]) == 0)
                    {
                        stands.insert(d.mRegions[edge.mFrom]);
                    }
                }
                round.insert(stands.begin(), stands.end());
                const NavNode& in = nav.Nodes()[way.second];
                const s32 penCam = nav.CameraOf((x1 + x2) / 2, floorY - 5);
                const s32 camW = nav.Input().mCamW;
                s32 drawAt = -1;
                s32 throwAt = -1;
                s32 throwMargin = 0;
                u32 throwAim = 0;
                for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                {
                    const NavNode& node = nav.Nodes()[n];
                    if (stands.count(d.mRegions[n]) == 0 || node.mHalf != half || node.mHazard || node.mLow || node.mY > floorY - 50 || node.mY < floorY - 200)
                    {
                        continue;
                    }
                    // (drawn out from over their own screen: his voice reaches them there)
                    if (nav.CameraOf(node.mX, node.mY - 5) == penCam && (drawAt < 0 || std::abs(node.mX - in.mX) < std::abs(nav.Nodes()[drawAt].mX - in.mX)))
                    {
                        drawAt = static_cast<s32>(n);
                    }
                    // The bone as far from the way in as it goes on his screen, off the stretch: what he has is the
                    // time they take to it from under him, to eat it, and from it to the way in, less his own way
                    // there
                    const s32 left = camW > 0 ? (node.mX / camW) * camW : node.mX - 300;
                    for (s32 far = 300; far >= 100; far -= 50)
                    {
                        const auto off = [&](s32 downX)
                        {
                            return (downX < x1 - 30 || downX > x2 + 30) && std::abs(downX - in.mX) >= far;
                        };
                        u32 aim = 0;
                        s32 frames = 0;
                        s32 downX = 0;
                        if (BoneThrow(nav, static_cast<s32>(n), left, left + (camW > 0 ? camW - 1 : 600), floorY, aim, frames, &downX, off))
                        {
                            // (a Slog runs some six pixels a frame; his way is the graph's, off the stretch)
                            const s32 theirs = std::abs(downX - node.mX) / 6 + eats + std::abs(downX - in.mX) / 6;
                            std::vector<s32> route;
                            s32 his = 0;
                            const NavGraph::EdgeCost plain = [&](const NavEdge& e) -> s32
                            {
                                return on(nav.Nodes()[e.mTo]) ? -1 : std::max(1, e.mCost);
                            };
                            if (!nav.FindPath(static_cast<s32>(n), way.second, plain, route, &his))
                            {
                                break;
                            }
                            if (throwAt < 0 || theirs - his > throwMargin)
                            {
                                throwAt = static_cast<s32>(n);
                                throwMargin = theirs - his;
                                throwAim = aim;
                            }
                            break;
                        }
                    }
                }
                if ((pen && drawAt < 0) || throwAt < 0)
                {
                    continue;
                }
                const std::string where = " the Slogs' floor at " + std::to_string(x1) + ".." + std::to_string(x2) + "," + std::to_string(floorY);
                std::vector<Goap::Fact> pre{regionFact(throwAt)};
                if (pen)
                {
                    DomainStep draw;
                    draw.mKind = StepKind::eDrawSlogs;
                    draw.mEntity = pen->mId;
                    draw.mEdge = drawAt;
                    add("Draw the Slogs out of" + where + " from " + std::to_string(nav.Nodes()[drawAt].mX) + "," + std::to_string(nav.Nodes()[drawAt].mY), {regionFact(drawAt), {Key::SlogsOut(pen->mId), 0}}, {{Key::SlogsOut(pen->mId), 1}}, 150, draw);
                    pre.push_back({Key::SlogsOut(pen->mId), 1});
                }
                // Where he waits by the way in, on his feet and off the stretch: the cell the way in starts from, or
                // the first one back from it that he can stand in (a tunnel's own cells are low)
                s32 waitAt = way.second;
                for (s32 back = 0; back < 6 && nav.Nodes()[waitAt].mLow; back++)
                {
                    s32 next = -1;
                    for (s32 k = 0; k < nav.Nodes()[waitAt].mEdgeCount; k++)
                    {
                        const NavEdge& e = nav.Edges()[nav.Nodes()[waitAt].mFirstEdge + k];
                        const NavNode& to = nav.Nodes()[e.mTo];
                        if ((e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll) && std::abs(to.mY - floorY) <= 10 && std::abs(to.mX - (x1 + x2) / 2) > std::abs(nav.Nodes()[waitAt].mX - (x1 + x2) / 2))
                        {
                            next = e.mTo;
                        }
                    }
                    if (next < 0)
                    {
                        break;
                    }
                    waitAt = next;
                }
                DomainStep feed;
                feed.mKind = StepKind::eFeedAway;
                feed.mEntity = pen ? pen->mId : 0;
                feed.mEdge = throwAt;
                feed.mOther = throwAim | (static_cast<u32>(waitAt) << 8);
                add("Throw a bone away from" + where + " from " + std::to_string(nav.Nodes()[throwAt].mX) + "," + std::to_string(nav.Nodes()[throwAt].mY), pre, gives, 250, feed);
                served.insert(stands.begin(), stands.end());
                // (two of them: FeedAwayTask. On one, where one is all he has and a sack gives nothing until it is
                // gone: the dearer way.)
                d.mActions.back().mSpend = {Key::kRocks, 2};
                add("Throw a bone away from" + where + " from " + std::to_string(nav.Nodes()[throwAt].mX) + "," + std::to_string(nav.Nodes()[throwAt].mY) + " (the last)", pre, gives, 900, feed);
                d.mActions.back().mSpend = {Key::kRocks, 1};
            }
            return round;
        };
        std::set<std::pair<s32, s32>> pens;
        for (const Entity& slog : world.mEntities)
        {
            // (as things stand: a bone lies there, or the Slog is no more)
            if (slog.mKind == EntityKind::eSlog && world.Switch(slog.mSwitch) != 0)
            {
                d.mStart.Set(Key::Switch(slog.mSwitch), 1);
            }
            if (slog.mKind != EntityKind::eSlog || slog.mGone || slog.mInputs[3] <= slog.mInputs[2] || !pens.insert({slog.mInputs[2], slog.mInputs[4]}).second)
            {
                continue;
            }
            const s32 x1 = slog.mInputs[2];
            const s32 x2 = slog.mInputs[3];
            const s32 floorY = slog.mInputs[4];
            std::vector<Goap::Fact> fed;
            for (const Entity& other : world.mEntities)
            {
                if (other.mKind == EntityKind::eSlog && other.mInputs[2] == x1 && other.mInputs[3] == x2 && other.mInputs[4] == floorY)
                {
                    fed.push_back({Key::Switch(other.mSwitch), 1});
                }
            }
            struct Way final
            {
                s32 mFrames = 0;
                s32 mNode = -1;
                DomainStep mStep;
                std::string mWhere;
            };
            std::map<s32, Way> quickest;
            std::map<std::pair<u32, s32>, Way> lures;
            // The cells he goes down onto their floor from
            std::vector<s32> entries;
            for (const NavEdge& edge : nav.Edges())
            {
                const NavNode& to = nav.Nodes()[edge.mTo];
                const NavNode& fromNode = nav.Nodes()[edge.mFrom];
                if (to.mHalf == slog.mHalf && to.mX >= x1 && to.mX <= x2 && std::abs(to.mY - floorY) <= 10 && fromNode.mY <= floorY - 50)
                {
                    entries.push_back(edge.mFrom);
                }
            }
            const std::set<s32> roundRegions = away(x1, x2, floorY, slog.mHalf, slog.mInputs[0], fed, &slog);
            const std::set<s32> awayRegions = served;
            // (only a stretch with no way down onto it from anywhere: one with a ledge over it is fed from the ledge.
            // Terminal 4's long floor was thrown at from its own level otherwise, seven deaths.)
            const bool noLedge = !overAny;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                // From their own floor, a cell or two short of the stretch, where it is come onto along the floor only
                // and there is nowhere over it to draw them out from: the bone lies on their screen when he comes
                // onto it. (Bonewerkz' path 2, the three behind the slam door by the last door: "Throw down the
                // bone, then step on the pressure plate. Hurry up and go through the door before the Slogs finish
                // their snack.")
                const bool level = noLedge && roundRegions.count(d.mRegions[n]) != 0 && awayRegions.count(d.mRegions[n]) == 0 && node.mHalf == slog.mHalf && !node.mHazard && !node.mLow && std::abs(node.mY - floorY) <= 10 &&
                                   (node.mX < x1 || node.mX > x2) && node.mX >= x1 - 3 * NavGraph::GridStep(node.mHalf) && node.mX <= x2 + 3 * NavGraph::GridStep(node.mHalf);
                // (from the stretch's screen or the one next to it: a bone flies on over a screen's edge)
                if (!level && (node.mHalf != slog.mHalf || node.mHazard || node.mLow || node.mY > floorY - 50 || node.mY < floorY - 200 || node.mX < x1 - 100 || node.mX > x2 + 100))
                {
                    continue;
                }
                // (the Slogs come as near him as their stretch lets them)
                const s32 slogsAt = std::max(x1, std::min(x2, node.mX));
                // (and from there to where he goes down to them: the bone is not there for long)
                s32 walk = 0;
                if (!entries.empty())
                {
                    walk = 1000000;
                    for (const s32 entry : entries)
                    {
                        walk = d.mRegions[entry] == d.mRegions[n] ? std::min(walk, std::abs(nav.Nodes()[entry].mX - node.mX) / 3) : walk;
                    }
                    walk = walk == 1000000 ? 0 : walk;
                }
                u32 aim = 0;
                s32 frames = 0;
                // (not from a region that comes onto the stretch along the floor only: see above)
                const bool round = roundRegions.count(d.mRegions[n]) != 0;
                if (level ? BoneThrow(nav, static_cast<s32>(n), x1, x2, floorY, aim, frames, nullptr, nullptr, true, &world) : !round && BoneThrow(nav, static_cast<s32>(n), x1, x2, floorY, aim, frames, nullptr, nullptr, false, &world))
                {
                    DomainStep feed;
                    feed.mKind = StepKind::eFeedSlogs;
                    feed.mEntity = slog.mId;
                    feed.mEdge = static_cast<s32>(n);
                    feed.mOther = aim;
                    auto best = quickest.find(d.mRegions[n]);
                    if (best == quickest.end() || frames + walk < best->second.mFrames)
                    {
                        quickest[d.mRegions[n]] = {frames + walk, static_cast<s32>(n), feed, " the Slogs at " + std::to_string(x1) + ".." + std::to_string(x2) + "," + std::to_string(floorY) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY)};
                    }
                }
                // A plate on their floor that anything stepping on it sets, between where they are and where
                // the bone comes down: they go over it for the bone. (FeeCo's path 9: "Toss a bone through the
                // electric wall; the Sloggie will walk over the pressure plate that turns it off." A bone goes
                // through an electric wall.) The bone is eaten by the time he is there: this gives the plate's
                // switch, not the Slogs fed.
                for (const Entity& plate : world.mEntities)
                {
                    const s32 px = plate.CentreX();
                    if (plate.mKind != EntityKind::eFootSwitch || plate.mGone || plate.mInputs[0] != 1 || plate.mOp != 0 || plate.mSwitch <= 1 || world.Switch(plate.mSwitch) != 0 || plate.mHalf != slog.mHalf || px < x1 || px > x2 ||
                        std::abs(plate.mY2 - floorY) > 30 || std::abs(px - slogsAt) < 25)
                    {
                        continue;
                    }
                    const auto past = [px, slogsAt](s32 downX)
                    {
                        return (px - slogsAt) * (downX - px) > 0 && std::abs(downX - px) >= 25;
                    };
                    if (BoneThrow(nav, static_cast<s32>(n), x1, x2, floorY, aim, frames, nullptr, past))
                    {
                        DomainStep lure;
                        lure.mKind = StepKind::eFeedSlogs;
                        lure.mEntity = slog.mId;
                        lure.mEdge = static_cast<s32>(n);
                        lure.mOther = aim | (static_cast<u32>(plate.mSwitch) << 8);
                        auto was = lures.find({plate.mId, d.mRegions[n]});
                        if (was == lures.end() || frames < was->second.mFrames)
                        {
                            lures[{plate.mId, d.mRegions[n]}] = {frames, static_cast<s32>(n), lure, " the Slogs at " + std::to_string(x1) + ".." + std::to_string(x2) + "," + std::to_string(floorY) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY)};
                        }
                    }
                }
            }
            for (const auto& entry : quickest)
            {
                add("Throw a bone to" + entry.second.mWhere, {regionFact(entry.second.mNode)}, fed, 250, entry.second.mStep);
                // (with them after him he is not down there and back on one: another as he lands, and one more for
                // what he has to do there. "Throw another bone so that you'll have time to pull the lever and get
                // back up.")
                // (what he has, where that is less: "Throw down your last bone and run to the exit")
                d.mActions.back().mSpend = {Key::kRocks, world.SlogsOut(slog) ? std::max(1, std::min(3, world.mRocks)) : 1};
            }
            for (const auto& entry : lures)
            {
                const Entity* plate = world.Find(entry.first.first);
                const std::vector<Goap::Fact> gives{{Key::Switch(plate->mSwitch), 1}};
                add("Throw a bone past FootSwitch#" + std::to_string(plate->mId) + " sw" + std::to_string(plate->mSwitch) + " for" + entry.second.mWhere, {regionFact(entry.second.mNode), {Key::Switch(plate->mSwitch), 0}}, gives, 300, entry.second.mStep);
                d.mActions.back().mSpend = {Key::kRocks, 1};
            }
        }
        // The stretches no Slog starts on: with Slogs after him, come onto along the floor from their own stretch
        for (const World::SlogFloor& floor : world.mSlogFloors)
        {
            if (followed.count(floor.mSwitch) != 0)
            {
                continue;
            }
            // (its own only: he waits by the way onto it, which is no use for what he has to do elsewhere)
            const std::vector<Goap::Fact> gives{{Key::Switch(floor.mSwitch), 1}};
            away(floor.mX1, floor.mX2, floor.mFloorY, floor.mHalf, 55, gives, nullptr);
        }
    }
}

// A Slog on a stretch of floor that a gate (a slam door) opens onto, with a lever or ring of that gate's on the far
// side: whatever he does out there past the gate's own ways and lever is done with the gate shut behind him. A bone
// keeps a Slog a while only: then it comes after him, through the gate and on wherever he went. (Zulag 7: "pull the
// ring as soon as the Slog goes for the second bone, trapping him behind the slamdoor". Fed and left, the first
// came down the shaft of the lift at 1187 after him.)
void Domain::Builder::PenGates()
{
    const NavGraph& nav = mNav;
    Domain& d = mD;
    std::set<std::tuple<s32, s32, s32>> seen;
    for (const Entity& slog : mWorld.mEntities)
    {
        if (slog.mKind != EntityKind::eSlog || slog.mGone || slog.mInputs[3] <= slog.mInputs[2] || !seen.insert({slog.mInputs[2], slog.mInputs[3], slog.mInputs[4]}).second)
        {
            continue;
        }
        const s32 x1 = slog.mInputs[2];
        const s32 x2 = slog.mInputs[3];
        const s32 floorY = slog.mInputs[4];
        std::set<s32> inside;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& node = nav.Nodes()[n];
            if (node.mHalf == slog.mHalf && node.mX >= x1 && node.mX <= x2 && std::abs(node.mY - floorY) <= 10)
            {
                inside.insert(d.mRegions[n]);
            }
        }
        // The gates: barriers that are solid, of a switch, crossed from the stretch's regions
        const auto gateOf = [&nav](const NavEdge& e, s32& sw, s32& open)
        {
            if (!nav.Condition(e, &sw, &open) || sw <= 1)
            {
                return false;
            }
            for (const s32 f : {e.mFeature, e.mFence})
            {
                if (f >= 0 && nav.Input().mFeatures[f].mKind == FeatureKind::eBarrier && nav.Input().mFeatures[f].mSolid && !nav.Input().mFeatures[f].mBeam && nav.Input().mFeatures[f].mSwitch == sw)
                {
                    return true;
                }
            }
            return false;
        };
        std::map<s32, s32> gates;
        for (const NavEdge& e : mEdges)
        {
            s32 sw = 0;
            s32 open = 0;
            if (gateOf(e, sw, open) && (inside.count(d.mRegions[e.mFrom]) != 0 || inside.count(d.mRegions[e.mTo]) != 0) && d.mRegions[e.mFrom] != d.mRegions[e.mTo])
            {
                gates[sw] = open;
            }
        }
        for (const auto& gate : gates)
        {
            const s32 sw = gate.first;
            const Goap::Fact shut{Key::Switch(sw), gate.second == 0 ? 1 : 0};
            // (the regions out past it: by its own crossings only)
            std::set<s32> out;
            bool grew = true;
            while (grew)
            {
                grew = false;
                for (const NavEdge& e : mEdges)
                {
                    s32 esw = 0;
                    s32 open = 0;
                    const s32 from = d.mRegions[e.mFrom];
                    const s32 to = d.mRegions[e.mTo];
                    if (gateOf(e, esw, open) && esw == sw && (inside.count(from) != 0 || out.count(from) != 0) && inside.count(to) == 0 && out.insert(to).second)
                    {
                        grew = true;
                    }
                }
            }
            // (Brewery, save_all: and on from there by any way that does not go back up over the stretch's floor. Zulag
            // 7's third Slog screen: the door's crossing lands on the floor by it, the ring is pulled from the lift
            // beyond, and the lift goes on down to the next Slogs; the Slog comes after him down the shaft.)
            if (mWorld.mOpenGatesPen && !out.empty())
            {
                std::map<s32, s32> top;
                for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                {
                    const auto was = top.find(d.mRegions[n]);
                    if (was == top.end() || nav.Nodes()[n].mY < was->second)
                    {
                        top[d.mRegions[n]] = nav.Nodes()[n].mY;
                    }
                }
                grew = true;
                while (grew)
                {
                    grew = false;
                    for (const NavEdge& e : mEdges)
                    {
                        const s32 from = d.mRegions[e.mFrom];
                        const s32 to = d.mRegions[e.mTo];
                        if (out.count(from) != 0 && inside.count(to) == 0 && top[to] >= floorY - 10 && out.insert(to).second)
                        {
                            grew = true;
                        }
                    }
                }
            }
            // (shut from out there)
            bool lever = false;
            for (const Goap::Action& a : d.mActions)
            {
                const DomainStep& step = d.mSteps[a.mTag];
                lever = lever || (step.mKind == StepKind::eUse && std::find(a.mEffects.begin(), a.mEffects.end(), shut) != a.mEffects.end() &&
                                  std::any_of(a.mPre.begin(), a.mPre.end(), [&out](const Goap::Fact& f) { return f.mKey == Key::kRegion && out.count(f.mValue - 1) != 0; }));
            }
            if (!lever)
            {
                continue;
            }
            for (Goap::Action& a : d.mActions)
            {
                const DomainStep& step = d.mSteps[a.mTag];
                const bool there = std::any_of(a.mPre.begin(), a.mPre.end(), [&out](const Goap::Fact& f) { return f.mKey == Key::kRegion && out.count(f.mValue - 1) != 0; });
                const bool ofGate = std::any_of(a.mPre.begin(), a.mPre.end(), [sw](const Goap::Fact& f) { return f.mKey == Key::Switch(sw); }) ||
                                    std::any_of(a.mEffects.begin(), a.mEffects.end(), [sw](const Goap::Fact& f) { return f.mKey == Key::Switch(sw); });
                if (!there || ofGate)
                {
                    continue;
                }
                if (step.mKind == StepKind::eCross && step.mEdge >= 0 && step.mEdge < static_cast<s32>(mEdges.size()))
                {
                    s32 esw = 0;
                    s32 open = 0;
                    const NavEdge& e = mEdges[step.mEdge];
                    if (inside.count(d.mRegions[e.mTo]) != 0 || (gateOf(e, esw, open) && esw == sw))
                    {
                        continue;
                    }
                    // (Brewery, save_all: along the stretch's own floor is his way from the gate to its ring. Zulag 7's
                    // third screen: the ring is pulled from the lift a few steps past the door.)
                    if (mWorld.mOpenGatesPen && nav.Nodes()[e.mTo].mHalf == slog.mHalf && std::abs(nav.Nodes()[e.mTo].mY - floorY) <= 10)
                    {
                        continue;
                    }
                }
                a.mPre.push_back(shut);
            }
        }
    }
}

// AO: the dashes into a bird portal on the floor of a Slog that keeps to it (lure.mSlog), from a ledge over that floor: a hop edge from
// a cell off the stretch, at least 90 over it, down onto the stretch, and a portal edge whose cell is on the stretch's line on the way on
// from there. True if there is one (the stretch is then not counted as open).
bool Domain::Builder::SlogPortalDashes(const SlogMine& lure)
{
    const s32 scale = lure.mHalf ? 2 : 1;
    const NavGraph& nav = mNav;
    return SlogPortalDashesOn(lure.mSlog, lure.mHalf, [&](s32 n)
                              {
                                  const NavNode& c = nav.Nodes()[static_cast<std::size_t>(n)];
                                  return c.mHalf == lure.mHalf && c.mX >= lure.mX1 && c.mX <= lure.mX2 && std::abs(c.mY - lure.mFloorY) <= kGrenadeFloorY / scale;
                              });
}

// AO: the two running jumps that draw a Slog parked at slogX from the perch he is on to under the perch `to` (cell): off the one by a running
// jump down onto the Slog's floor (drawDown), on along it, and a running jump up from the floor onto the other (drawUp). Measured: he moves 16
// frames after landing, with a gap of 130 or more, and hangs at 40, and the Slog, starting 9 frames after he lands, is under him at 56. True
// with the edges in drawDown and drawUp when there are such and the Slog does not have him.
bool Domain::Builder::DrawSlog(s32 slogX, bool half, const std::function<bool(s32)>& onFloor, s32 to, s32& drawDown, s32& drawUp)
{
    const NavGraph& nav = mNav;
    if (mAbeNode < 0)
    {
        return false;
    }
    s32 bestCells = -1;
    for (std::size_t i = 0; i < nav.Edges().size(); i++)
    {
        const NavEdge& e1 = nav.Edges()[i];
        const NavNode& from = nav.Nodes()[e1.mFrom];
        const NavNode& land = nav.Nodes()[e1.mTo];
        // (a drop off the lip that goes the way: the running jump is made off the same lip and lands kRunJumpOut out, the edge's own landing is
        // nearer than that)
        const s32 landX = from.mX + (e1.mLeft ? -1 : 1) * kRunJumpOut;
        if ((e1.mKind != EdgeKind::eRunJump && e1.mKind != EdgeKind::eFall && e1.mKind != EdgeKind::eHop) || from.mHalf != half || onFloor(e1.mFrom) || !onFloor(e1.mTo) ||
            mD.mRegions[e1.mFrom] != mD.mRegions[static_cast<std::size_t>(mAbeNode)] || std::abs(landX - slogX) < kDrawGap)
        {
            continue;
        }
        const std::vector<bool> along = AoWalkedFrom(nav, e1.mTo);
        for (std::size_t k = 0; k < nav.Edges().size(); k++)
        {
            const NavEdge& e2 = nav.Edges()[k];
            const NavNode& up = nav.Nodes()[e2.mFrom];
            const NavNode& hang = nav.Nodes()[e2.mTo];
            if (e2.mKind != EdgeKind::eRunJump || !along[e2.mFrom] || mD.mRegions[e2.mTo] != mD.mRegions[static_cast<std::size_t>(to)] || e2.mLeft != e1.mLeft || (up.mX - landX) * (e1.mLeft ? -1 : 1) < 0)
            {
                continue;
            }
            const s32 cells = std::abs(up.mX - landX);
            if (Domain::DrawSlogInTime(landX, up.mX, hang.mX, slogX) && (bestCells < 0 || cells < bestCells))
            {
                bestCells = cells;
                drawDown = static_cast<s32>(i);
                drawUp = static_cast<s32>(k);
            }
        }
    }
    return bestCells >= 0;
}

bool Domain::Builder::SlogPortalDashesOn(u32 slogId, bool half, const std::function<bool(s32)>& onFloor, s32 slogX)
{
    const NavGraph& nav = mNav;
    if (nav.Input().mIsAe || !mSaves)
    {
        return false;
    }
    const s32 scale = half ? 2 : 1;
    bool any = false;
    for (std::size_t i = 0; i < nav.Edges().size(); i++)
    {
        const NavEdge& pe = nav.Edges()[i];
        if (pe.mKind != EdgeKind::ePortal || pe.mFeature < 0 || !onFloor(pe.mFrom))
        {
            continue;
        }
        const NavNode& at = nav.Nodes()[pe.mFrom];
        const NavFeature& portal = nav.Input().mFeatures[static_cast<std::size_t>(pe.mFeature)];
        const s32 px = (portal.mX1 + portal.mX2) / 2;
        const s32 portalCam = nav.CameraOf(px, portal.mY2 - 5);
        for (std::size_t k = 0; k < nav.Edges().size(); k++)
        {
            const NavEdge& h = nav.Edges()[k];
            const NavNode& top = nav.Nodes()[h.mFrom];
            const NavNode& land = nav.Nodes()[h.mTo];
            if (h.mKind != EdgeKind::eHop || onFloor(h.mFrom) || !onFloor(h.mTo) || (land.mY - top.mY) * scale < 90 || top.mHazard || top.mRide || (px - land.mX) * (at.mX - land.mX) <= 0)
            {
                continue;
            }
            // (where the portal is chanted open from: a cell of its screen, off the floor and 90 or more over it, in the perch's own region
            // the farthest from the landing, where the Slog parks under him; else the nearest to the portal)
            std::vector<bool> reach(nav.Nodes().size(), false);
            for (std::size_t n = 0; n < reach.size(); n++)
            {
                reach[n] = AbeReaches(static_cast<s32>(n));
            }
            const s32 chant = Domain::DashChantCell(nav, mD.mRegions, reach, onFloor, h.mFrom, h.mTo, px, portalCam, scale);
            if (chant < 0)
            {
                continue;
            }
            // (a Slog that is after him and parked at slogX, or to park: the dash is made with it behind him, or the portal between him and it.
            // Where it is to park: under him where he stands as it comes, at the perch's far cell, or on the lip. From a perch he is not on, it
            // is drawn there first: off the one he is on by a running jump onto the floor and on by another up onto this, with the Slog after
            // him all the way (measured, the Stock Yards' path 4, Secret E: left ledge 3387, down to 3512, up onto 3637, parked at 3624.)
            s32 drawDown = -1;
            s32 drawUp = -1;
            if (slogX != kNoParkX)
            {
                const bool here = mAbeNode >= 0 && mD.mRegions[static_cast<std::size_t>(mAbeNode)] == mD.mRegions[static_cast<std::size_t>(h.mFrom)];
                const s32 park = here ? slogX : (mD.mRegions[static_cast<std::size_t>(chant)] == mD.mRegions[static_cast<std::size_t>(h.mFrom)] ? nav.Nodes()[static_cast<std::size_t>(chant)].mX : top.mX);
                if (!Domain::DashSlogBehind(land.mX, px, park))
                {
                    continue;
                }
                if (!here && !DrawSlog(slogX, half, onFloor, h.mFrom, drawDown, drawUp))
                {
                    continue;
                }
            }
            DomainStep step;
            step.mRunIn = drawDown + 1;
            step.mRunFrom = drawUp + 1;
            step.mKind = StepKind::eSlogPortalDash;
            step.mEntity = slogId;
            step.mEdge = static_cast<s32>(i);
            step.mOther = static_cast<u32>(k);
            step.mTarget = static_cast<u32>(chant) + 1;
            add("Into the portal at " + std::to_string(at.mX) + "," + std::to_string(at.mY) + " past Slog#" + std::to_string(slogId) + " from " + std::to_string(top.mX) + "," + std::to_string(top.mY),
                {regionFact(drawDown >= 0 ? nav.Edges()[static_cast<std::size_t>(drawDown)].mFrom : h.mFrom)}, {regionFact(pe.mTo)}, drawDown >= 0 ? 700 : 600, step);
            any = true;
        }
    }
    return any;
}

// AO, saving them: a Slog that is after him and keeps to its floor (parked under the ledge he is on, once a refuge run has woken it): the way
// on past it is the dash into a bird portal on its floor, as with the one a mine lures (SlogMineLures). The Stock Yards' path 4, Secret F:
// Slog#9002 under the ledge of 2413, the exit portal at 365 on its floor, opened by a chant from the background floor.
void Domain::Builder::AwakeSlogDashes()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (nav.Input().mIsAe || !mSaves)
    {
        return;
    }
    for (const SlogAt& slog : world.mSlogs)
    {
        // (one that is after him, or one awake that stays where it parked under his ledge, within 400 of him: calmed down, but still there)
        if (slog.mAsleep || world.SlogFed(slog) || !Domain::AwakeSlogHolds(slog.mChasing, mAbeNode >= 0, mAbeNode >= 0 ? nav.Nodes()[static_cast<std::size_t>(mAbeNode)].mX : 0, slog.mX))
        {
            continue;
        }
        const s32 at = nav.NodeAt(slog.mX, slog.mY, slog.mHalf, 30);
        if (at < 0)
        {
            continue;
        }
        u32 id = 0;
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eSlog && !e.mGone && std::abs(e.CentreX() - slog.mX) <= 80 && std::abs(e.mY2 - slog.mY) <= 30)
            {
                id = e.mId;
            }
        }
        const std::vector<bool> floor = AoWalkedFrom(nav, at);
        SlogPortalDashesOn(id, slog.mHalf, [&floor](s32 n) { return floor[static_cast<std::size_t>(n)]; }, slog.mX);
    }
}

// A Slog lured onto a mine (SlogMines): the word from the end of its floor nearer the mine, on its screen, past where it
// is kept off from, and the jump over the mine from its side
void Domain::Builder::SlogMineLures()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (const SlogMine& lure : SlogMines(world, nav.Input().mIsAe))
    {
        const Entity* slog = LureSlog(world, lure.mSlog);
        const Entity* mine = world.Find(lure.mMine);
        if (!slog || !mine || d.mStart.Has({Key::Switch(World::HazardSwitch(lure.mSlog)), 1}))
        {
            continue;
        }
        const s32 bait = SlogMineBait(nav, world, lure);
        // (AO: no lure, but a bird portal on its floor that he gets into past it from a ledge over it: its floor stays shut, as the router
        // has it, and the way in is that dash alone. The Stock Yards' path 4, Slog#13003 awake at 5449,794 that keeps to its floor, by
        // portal 13000: chanted open from the left ledge, the Slog parks under him there, and a hop down and a run into the portal are
        // made before it comes.)
        if (bait < 0 && SlogPortalDashes(lure))
        {
            continue;
        }
        if (bait < 0)
        {
            // (no lure to be had: its floor isn't shut for it, GameView's MarkSlogMines, there being no way to open it. The
            // Rupture Farms return's path 18, the Slog after him and the mines of 1503..1554 a screen off: no cell to call it
            // from, and the way on over its floor shut for good.)
            d.mStart.Set(Key::Switch(World::HazardSwitch(lure.mSlog)), 1);
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eSlogMine;
        step.mEntity = lure.mSlog;
        step.mOther = lure.mMine;
        step.mEdge = bait;
        add("Lure Slog#" + std::to_string(lure.mSlog) + " onto Mine#" + std::to_string(lure.mMine) + " from " + std::to_string(nav.Nodes()[bait].mX) + "," + std::to_string(nav.Nodes()[bait].mY), {regionFact(bait)},
            {{Key::Switch(World::HazardSwitch(lure.mSlog)), 1}, {Key::Switch(mine->mSwitch), 1}}, 500, step);
    }
}

// AO: a Slig a spawner makes when a Slog kennel's trigger zone is walked into: into the zone as far as the first cell of it a
// running jump goes from up onto a ledge over its floor, and up there at once; the Slig taken over from the ledge, the Slog
// under it shot first, and the kennel let out from where it stands (ClearSligTask's ambush, KennelGoing). The Rupture Farms
// return's path 11, camera 3: "Run onto this screen and turn just as you come out from under the ledge and run back left with a
// Slog and a Slig on your tail. Jump to the left ledge and pull up to safety. Chant to possess the Slig then shoot the Slog. Go
// back to the right and kill a much smaller group of Slogs as they charge out of their kennel." Measured by hand
// (rf/exp/br_k10.txt): walked from under the ledge of 3362,215 to 3437, turned, a running jump from there caught it 26 frames
// after the zone was walked into, up held; the Slog was under the ledge 28 frames later, the Slig at 3612. Taken over by a
// chant of 200 frames, walked to 3362 and fired at the Slog, then at the kennel of 3709: all 33 were shot, none got to it.
void Domain::Builder::KennelLure(const Entity& slig)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    if (nav.Input().mIsAe || world.Switch(slig.mSwitch) != 0)
    {
        return;
    }
    // (the kennel the same switch lets out, and its zone)
    s32 kennel = -1;
    for (std::size_t i = 0; i < world.mSlogSpawners.size(); i++)
    {
        const std::array<s32, 4>& sp = world.mSlogSpawners[i];
        if (sp[2] == slig.mSwitch && sp[3] > 1 && std::abs(sp[1] - slig.mY2) <= 40)
        {
            kennel = static_cast<s32>(i);
        }
    }
    const NavFeature* zone = nullptr;
    for (const NavFeature& f : nav.Input().mFeatures)
    {
        zone = f.mKind == FeatureKind::eSwitchZone && f.mSwitch == slig.mSwitch && f.mA == 0 && f.mHalf == slig.mHalf ? &f : zone;
    }
    if (kennel < 0 || !zone)
    {
        return;
    }
    // (a running jump from a cell of the zone's floor in it up onto a ledge out of it: the one that goes in least)
    s32 best = -1;
    s32 bestIn = 0;
    for (std::size_t i = 0; i < nav.Edges().size(); i++)
    {
        const NavEdge& e = nav.Edges()[i];
        const NavNode& t = nav.Nodes()[e.mFrom];
        const NavNode& l = nav.Nodes()[e.mTo];
        const bool inZone = t.mHalf == zone->mHalf && t.mX >= zone->mX1 && t.mX <= zone->mX2 && std::abs(t.mY - zone->mY2) <= 30;
        if (e.mKind != EdgeKind::eRunJump || !inZone || l.mY > t.mY - 40 || (l.mX >= zone->mX1 && l.mX <= zone->mX2) || l.mHazard || l.mLow)
        {
            continue;
        }
        const s32 in = std::min(t.mX - zone->mX1, zone->mX2 - t.mX);
        if (best < 0 || in < bestIn)
        {
            best = static_cast<s32>(i);
            bestIn = in;
        }
    }
    if (best < 0)
    {
        return;
    }
    const NavEdge& jump = nav.Edges()[best];
    DomainStep step;
    step.mKind = StepKind::eBurstSlig;
    step.mEntity = slig.mId;
    step.mEdge = jump.mTo;
    step.mLure = jump.mFrom + 1;
    // (and what the way down from the ledge to the zone waits on: the mines between, there till the ring's power has blown them
    // up. Wanted only the ledge, it was planned first of all, from the start of the path, and gone for over the floor of the
    // Slig that is to be taken over first; and with the mines still there no way at all.)
    std::vector<Goap::Fact> pre{regionFact(jump.mTo), {Key::Mud(slig.mId), 0}, {Key::Switch(slig.mSwitch), 0}};
    std::vector<s32> way;
    if (!nav.FindPath(jump.mTo, jump.mFrom, [](const NavEdge& e) -> s32
                      { return e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop ? -1 : e.mCost; },
                      way))
    {
        return;
    }
    for (const s32 i : way)
    {
        s32 sw = 0;
        s32 value = 0;
        if (nav.Condition(nav.Edges()[i], &sw, &value))
        {
            bool kennelDanger = false;
            for (const NavFeature& f : nav.Input().mFeatures)
            {
                kennelDanger = kennelDanger || (f.mKind == FeatureKind::eDanger && f.mA == 1 && f.mSwitch == sw);
            }
            const Goap::Fact need{Key::Switch(sw), value};
            if (!kennelDanger && std::find(pre.begin(), pre.end(), need) == pre.end())
            {
                pre.push_back(need);
            }
        }
    }
    add("Set off the kennel of switch " + std::to_string(slig.mSwitch) + " at " + std::to_string(nav.Nodes()[jump.mFrom].mX) + ", back up to " + std::to_string(nav.Nodes()[jump.mTo].mX) + "," +
            std::to_string(nav.Nodes()[jump.mTo].mY) + " and take over Slig#" + std::to_string(slig.mId) + " from there",
        pre,
        {{Key::Mud(slig.mId), 2}, {Key::Switch(slig.mSwitch), 1}, {Key::Switch(World::KennelSwitch(static_cast<std::size_t>(kennel))), 1}}, 1200, step);
}

// AO: a Slog the map has asleep that an invisible switch on its floor wakes (its anger switch, GameView's MarkZoneSlogs: that
// zone's floor waits on it dead): from the last cell short of the zone, between it and the Slog, crouched, a grenade held 64
// frames (four beeps) and rolled at the Slog, then a roll away from it through the zone. The Rupture Farms return's path 8, the
// Slog of 291 and the zone of 406..507 by the door of 390: "Crouch and roll a grenade after 4 beeps to the left to kill the
// sleeping Slog in the kennel while you roll to the right." Measured by hand (rf/exp/z4v_k2): from 390, the grenade came back
// off the Slog to 353 and went off there as he rolled; it died, he got to 540. Staying crouched at 390 the blast had him.
void Domain::Builder::ZoneSlogs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    for (const Entity& slog : world.mAoSlogsAsleep)
    {
        if (nav.Input().mIsAe || slog.mGone || slog.mInputs[5] <= 1 || d.mStart.Has({Key::Switch(World::HazardSwitch(slog.mId)), 1}))
        {
            continue;
        }
        // (its zone walked into already, the Slog not up yet: only the run to a refuge is left to make, ZoneSlogRunIns)
        const bool zoneWalked = world.Switch(slog.mInputs[5], true) != 0;
        const s32 sx = slog.CentreX();
        for (const NavFeature& z : nav.Input().mFeatures)
        {
            if (z.mKind != FeatureKind::eSwitchZone || z.mSwitch != slog.mInputs[5] || z.mA != 0 || !(z.mAnyScale || z.mHalf == slog.mHalf) || z.mY1 > slog.mY2 + 20 ||
                z.mY2 < slog.mY2 - 20 || (sx >= z.mX1 && sx <= z.mX2))
            {
                continue;
            }
            ZoneSlogRunIns(slog, z);
            if (zoneWalked)
            {
                continue;
            }
            // (the cell of its floor nearest the zone on the Slog's side of it, 75..150 from the Slog)
            const s32 toZone = z.mX1 > sx ? 1 : -1;
            s32 best = -1;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                const s32 off = (c.mX - sx) * toZone;
                const bool inZone = c.mX >= z.mX1 && c.mX <= z.mX2;
                if (c.mRide || c.mHalf != slog.mHalf || std::abs(c.mY - slog.mY2) > 20 || inZone || off < 75 || off > 150 || d.mRegions[n] < 0 ||
                    (best >= 0 && off <= (nav.Nodes()[best].mX - sx) * toZone))
                {
                    continue;
                }
                best = static_cast<s32>(n);
            }
            if (best < 0)
            {
                continue;
            }
            DomainStep step;
            step.mKind = StepKind::eZoneSlog;
            step.mEntity = slog.mId;
            step.mEdge = best;
            step.mOther = 64;
            add("Roll a grenade at Slog#" + std::to_string(slog.mId) + " asleep from " + std::to_string(nav.Nodes()[best].mX) + "," + std::to_string(nav.Nodes()[best].mY) + " and roll away",
                {regionFact(best)}, {{Key::Switch(World::HazardSwitch(slog.mId)), 1}}, 300, step);
            d.mActions.back().mSpend = {Key::kRocks, 1};
            break;
        }
    }
    // (and any the map has asleep, from a cell of its floor by the edge of its screen: rolled at it held 48 frames (three
    // beeps) and off that screen at a roll, where the blast gets it as it comes. The Rupture Farms return's path 8: "Another
    // Slog is sleeping so get a grenade ready and crouch and roll it right after 3 beeps while you back to the previous
    // screen". Measured by hand (rf/exp/z4v_m2, m3): from 1314 at the Slog of 1417, back to 590 on the screen before; it woke,
    // came for the grenade and was gone when he went back in.)
    // (held 40, not 48: the grenade stops short of the Slog, its bounce wakes it, it runs on the way it faces and turns back
    // for the grenade, and the blast is to get it on the way back. Held 48 it went off too soon for that, and a Slog that ran
    // further first lived to chase him down: Zulag 4's path 8, rolled from 3337 at the Slog of 3449, 25 of 32 tries killed
    // it, and from 2338 at the Slog of 2440, 24 of 32. Held 36, 40 or 44 every one of 32 did (z48/t, a wait of 2..95
    // frames before each), and 52..60 fewer than 48.)
    for (const Entity& slog : world.mAoSlogsAsleep)
    {
        if (nav.Input().mIsAe || slog.mGone || d.mStart.Has({Key::Switch(World::HazardSwitch(slog.mId)), 1}))
        {
            continue;
        }
        const s32 sx = slog.CentreX();
        s32 best = -1;
        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
        {
            const NavNode& c = nav.Nodes()[n];
            const s32 off = std::abs(c.mX - sx);
            const s32 camX = (c.mX / nav.Input().mCamW) * nav.Input().mCamW;
            const s32 away = c.mX < sx ? -1 : 1;
            const s32 toEdge = away < 0 ? c.mX - (camX + 240) : camX + 615 - c.mX;
            if (c.mRide || c.mHalf != slog.mHalf || std::abs(c.mY - slog.mY2) > 20 || off < 75 || off > 150 || toEdge < 0 || toEdge > 60 || d.mRegions[n] < 0 ||
                nav.CameraOf(c.mX, c.mY - 5) != nav.CameraOf(sx, slog.mY2 - 5) || (best >= 0 && std::abs(off - 100) >= std::abs(std::abs(nav.Nodes()[best].mX - sx) - 100)))
            {
                continue;
            }
            best = static_cast<s32>(n);
        }
        if (best < 0)
        {
            continue;
        }
        DomainStep step;
        step.mKind = StepKind::eZoneSlog;
        step.mEntity = slog.mId;
        step.mEdge = best;
        step.mOther = 40;
        add("Roll a grenade at Slog#" + std::to_string(slog.mId) + " asleep from " + std::to_string(nav.Nodes()[best].mX) + "," + std::to_string(nav.Nodes()[best].mY) + " and roll off its screen",
            {regionFact(best)}, {{Key::Switch(World::HazardSwitch(slog.mId)), 1}}, 400, step);
        d.mActions.back().mSpend = {Key::kRocks, 1};
    }
}

void Domain::Builder::ZoneSlogRunIns(const Entity& slog, const NavFeature& z)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const s32 sx = slog.CentreX();
    const s32 slogNode = nav.NodeAt(sx, slog.mY2, slog.mHalf, 30);
    if (slogNode < 0)
    {
        return;
    }
    const s32 hazard = World::HazardSwitch(slog.mId);
    const auto inZone = [&z](const NavNode& c) { return c.mX >= z.mX1 && c.mX <= z.mX2 && c.mY - 5 >= z.mY1 - 30 && c.mY - 5 <= z.mY2 + 30; };
    // (the last cell short of the zone between it and the Slog: the run starts there, and the Slog wakes as he is past it)
    const s32 toZone = z.mX1 > sx ? 1 : -1;
    const s32 zoneNear = toZone > 0 ? z.mX1 : z.mX2;
    s32 from = -1;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& c = nav.Nodes()[n];
        if (c.mRide || c.mHazard || c.mHalf != slog.mHalf || std::abs(c.mY - slog.mY2) > 20 || inZone(c) || (c.mX - sx) * toZone <= 0 || (zoneNear - c.mX) * toZone <= 0 ||
            d.mRegions[n] < 0 || (from >= 0 && (c.mX - sx) * toZone <= (nav.Nodes()[from].mX - sx) * toZone))
        {
            continue;
        }
        from = static_cast<s32>(n);
    }
    // (its zone walked into already, as by coming in by a portal onto it: the run is made from where he stands, not from back where the zone
    // begins, which is a walk toward the Slog)
    if (mAbeNode >= 0 && (world.Switch(z.mSwitch, true) != 0 || inZone(nav.Nodes()[static_cast<std::size_t>(mAbeNode)])))
    {
        const NavNode& here = nav.Nodes()[static_cast<std::size_t>(mAbeNode)];
        if (!here.mRide && !here.mHazard && here.mHalf == slog.mHalf && std::abs(here.mY - slog.mY2) <= 20 && (here.mX - sx) * toZone > 0 && d.mRegions[static_cast<std::size_t>(mAbeNode)] >= 0)
        {
            from = mAbeNode;
        }
    }
    if (from < 0)
    {
        return;
    }
    // (the run, and the Slog's after him: plain walks along floors and over screen edges, a cell an edge)
    const NavGraph::EdgeCost walks = [](const NavEdge& e) -> s32 { return e.mKind == EdgeKind::eWalk ? 1 : -1; };
    // (awake Sligs: none on a floor of the run)
    std::vector<s32> sligLines;
    for (const SligAt& s : world.mSligs)
    {
        const s32 at = !s.mAsleep && !s.mPossessed ? nav.NodeAt(s.mX, s.mY, s.mHalf, 30) : -1;
        if (at >= 0)
        {
            sligLines.push_back(nav.Nodes()[at].mLine);
        }
    }
    const s32 cell = NavGraph::GridStep(slog.mHalf);
    // (and with no take-over at all: the run up to a ledge out of its reach, 90 or more over its floor, a refuge. It wakes, runs
    // under the ledge and stays there; it is not dead, so its floor stays shut. The Stock Yards' path 4, Secret F: in by portal 2006
    // beside Slog#9002 asleep, its switch 225 at 330..404: "take off running as soon as you appear ... keep running and jump to
    // the ledge". Measured by hand: the zone entered 23 frames in, the Slog running at 60, he is hanging at 2413 at 151.)
    {
        s32 jump = -1;
        std::vector<s32> run;
        s32 runCells = 0;
        // (with its zone not yet walked into; or walked into already, as by coming in by a portal onto it, with the Slog not up yet: it wakes
        // 57 frames later, so the run is still to be made, and made at once. The Stock Yards' path 4, in by portal 2006 at 340,1276.)
        std::vector<Goap::Fact> runPre{regionFact(from)};
        if (world.Switch(slog.mInputs[5]) == 0)
        {
            runPre.push_back({Key::Switch(slog.mInputs[5]), 0});
        }
        for (std::size_t i = 0; i < nav.Edges().size(); i++)
        {
            const NavEdge& e = nav.Edges()[i];
            const NavNode& t = nav.Nodes()[e.mFrom];
            const NavNode& l = nav.Nodes()[e.mTo];
            if (e.mKind != EdgeKind::eRunJump || l.mHalf != t.mHalf || (t.mY - l.mY) * (t.mHalf ? 2 : 1) < 90 || l.mHazard || l.mLow || d.mRegions[e.mTo] < 0 || std::abs(t.mY - slog.mY2) > 20)
            {
                continue;
            }
            std::vector<s32> way;
            std::vector<s32> none;
            s32 cells = 0;
            s32 slogCells = 0;
            if (!nav.FindPath(from, e.mFrom, walks, way, &cells) || (jump >= 0 && cells >= runCells) || nav.FindPath(e.mFrom, e.mTo, walks, none) || !nav.FindPath(slogNode, e.mFrom, walks, none, &slogCells))
            {
                continue;
            }
            bool through = false;
            bool clear = true;
            std::vector<Goap::Fact> pre = runPre;
            for (const s32 w : way)
            {
                const NavEdge& we = nav.Edges()[static_cast<std::size_t>(w)];
                const NavNode& c = nav.Nodes()[we.mTo];
                through = through || inZone(c);
                clear = clear && !c.mHazard && std::find(sligLines.begin(), sligLines.end(), c.mLine) == sligLines.end();
                s32 sw = 0;
                s32 value = 0;
                if (nav.Condition(we, &sw, &value) && sw != hazard && sw != slog.mInputs[5])
                {
                    const Goap::Fact want{Key::Switch(sw), value};
                    if (std::find(pre.begin(), pre.end(), want) == pre.end())
                    {
                        pre.push_back(want);
                    }
                }
            }
            // (from a stand: in the zone by 23 frames, and the Slog running 37 after that: 60, against kSlogWake's 11 from a cell
            // beside the zone. Measured by hand, stock_yards 4 path: the Slog under the ledge 58 frames after he hung from it.)
            const double abeFrames = cells * cell / kAoAbeRun + kRunJumpHang;
            const double slogFrames = slogCells * cell / kAoSlogRun + kSlogWakeFromStand;
            if (!through || !clear || slogFrames - abeFrames < kPullUpLead)
            {
                continue;
            }
            jump = static_cast<s32>(i);
            run = way;
            runCells = cells;
            runPre = pre;
        }
        if (jump >= 0)
        {
            const NavEdge& up = nav.Edges()[static_cast<std::size_t>(jump)];
            DomainStep step;
            step.mKind = StepKind::eZone;
            step.mRunIn = jump + 1;
            step.mRunSlog = slog.mId;
            step.mRunFrom = from + 1;
            add("Run from Slog#" + std::to_string(slog.mId) + " through its zone to " + std::to_string(nav.Nodes()[up.mFrom].mX) + "," + std::to_string(nav.Nodes()[up.mFrom].mY) + ", up to a refuge at " +
                    std::to_string(nav.Nodes()[up.mTo].mX) + "," + std::to_string(nav.Nodes()[up.mTo].mY),
                runPre, {regionFact(up.mTo), {Key::Switch(slog.mInputs[5]), 1}}, 400, step);
            // (and with it loose, nothing is crossed onto its floor but by a dash past it: the crossings into that floor's cells want its
            // zone not yet walked into. The floor is where it runs by walks from where it lies, as Domain::AoZoneSlogFloor has it.)
            const std::vector<bool> floor = AoWalkedFrom(nav, slogNode);
            SlogPortalDashesOn(slog.mId, slog.mHalf, [&floor](s32 n) { return floor[static_cast<std::size_t>(n)]; });
            for (Goap::Action& action : d.mActions)
            {
                const DomainStep& st = d.mSteps[static_cast<std::size_t>(action.mTag)];
                if (st.mKind != StepKind::eCross || st.mEdge < 0 || st.mOther != 0)
                {
                    continue;
                }
                const NavEdge& e = nav.Edges()[static_cast<std::size_t>(st.mEdge)];
                const Goap::Fact before{Key::Switch(slog.mInputs[5]), 0};
                if ((floor[static_cast<std::size_t>(e.mTo)] || floor[static_cast<std::size_t>(e.mFrom)]) && std::find(action.mPre.begin(), action.mPre.end(), before) == action.mPre.end())
                {
                    action.mPre.push_back(before);
                }
            }
        }
    }
    const std::size_t count = d.mActions.size();
    for (std::size_t a = 0; a < count; a++)
    {
        // (a copy: add() grows the list)
        const Goap::Action take = d.mActions[a];
        if (take.mTag < 0 || take.mTag >= static_cast<s32>(d.mSteps.size()))
        {
            continue;
        }
        const DomainStep zoneStep = d.mSteps[static_cast<std::size_t>(take.mTag)];
        if (zoneStep.mKind != StepKind::eZone || zoneStep.mTarget == 0 || zoneStep.mEntity != 0 || zoneStep.mRunIn != 0 || zoneStep.mEdge < 0)
        {
            continue;
        }
        const s32 region = d.mRegions[static_cast<std::size_t>(zoneStep.mEdge)];
        // (where the Slig it lets out comes down: the floor the run is along, for the Slog to come to it)
        s32 landing = -1;
        for (const Entity& spawner : world.mEntities)
        {
            if (spawner.mKind != EntityKind::eSlig || spawner.mGone || spawner.mLive || spawner.mSwitch != static_cast<s32>(zoneStep.mOther))
            {
                continue;
            }
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& c = nav.Nodes()[n];
                if (c.mHalf == spawner.mHalf && std::abs(c.mY - spawner.mY2) <= 30 && std::abs(c.mX - spawner.CentreX()) <= 2 * NavGraph::GridStep(c.mHalf) &&
                    (landing < 0 || std::abs(c.mX - spawner.CentreX()) < std::abs(nav.Nodes()[landing].mX - spawner.CentreX())))
                {
                    landing = static_cast<s32>(n);
                }
            }
        }
        if (region < 0 || landing < 0)
        {
            continue;
        }
        // (the running jump up into the take-over's region: the first along the run)
        s32 jump = -1;
        std::vector<s32> run;
        s32 runCells = 0;
        for (std::size_t i = 0; i < nav.Edges().size(); i++)
        {
            const NavEdge& e = nav.Edges()[i];
            const NavNode& t = nav.Nodes()[e.mFrom];
            const NavNode& l = nav.Nodes()[e.mTo];
            if (e.mKind != EdgeKind::eRunJump || l.mY > t.mY - 40 || l.mHazard || l.mLow || d.mRegions[e.mTo] != region)
            {
                continue;
            }
            std::vector<s32> way;
            s32 cells = 0;
            std::vector<s32> none;
            // (a ledge the Slog's floor doesn't walk to, and a Slig that comes down where the Slog comes)
            if (!nav.FindPath(from, e.mFrom, walks, way, &cells) || (jump >= 0 && cells >= runCells) || nav.FindPath(e.mFrom, e.mTo, walks, none) ||
                !nav.FindPath(e.mFrom, landing, walks, none))
            {
                continue;
            }
            jump = static_cast<s32>(i);
            run = way;
            runCells = cells;
        }
        if (jump < 0)
        {
            continue;
        }
        const NavEdge& up = nav.Edges()[static_cast<std::size_t>(jump)];
        std::vector<s32> slogWay;
        s32 slogCells = 0;
        if (!nav.FindPath(slogNode, up.mFrom, walks, slogWay, &slogCells))
        {
            continue;
        }
        // (through the zone, with nothing on the way: no awake Slig's floor, no hazard; what its edges wait on (a trap door shut)
        // wanted, but for the Slog's own zone)
        std::vector<Goap::Fact> pre{regionFact(from), {Key::Switch(slog.mInputs[5]), 0}};
        bool through = false;
        bool clear = true;
        for (const s32 i : run)
        {
            const NavEdge& e = nav.Edges()[static_cast<std::size_t>(i)];
            const NavNode& c = nav.Nodes()[e.mTo];
            through = through || inZone(c);
            clear = clear && !c.mHazard && std::find(sligLines.begin(), sligLines.end(), c.mLine) == sligLines.end();
            s32 sw = 0;
            s32 value = 0;
            if (nav.Condition(e, &sw, &value) && sw != hazard && sw != slog.mInputs[5])
            {
                const Goap::Fact want{Key::Switch(sw), value};
                if (std::find(pre.begin(), pre.end(), want) == pre.end())
                {
                    pre.push_back(want);
                }
            }
        }
        // (the lead: the Slog's frames to the take-off, woken, against his there and up to hanging; the pull up is what it has to
        // leave him)
        const double abeFrames = runCells * cell / kAoAbeRun + kRunJumpHang;
        const double slogFrames = slogCells * cell / kAoSlogRun + kSlogWake;
        if (!through || !clear || slogFrames - abeFrames < kPullUpLead)
        {
            continue;
        }
        for (const Goap::Fact& f : take.mPre)
        {
            if (f.mKey != Key::kRegion && std::find(pre.begin(), pre.end(), f) == pre.end())
            {
                pre.push_back(f);
            }
        }
        std::vector<Goap::Fact> gives{{Key::kRegion, region + 1}, {Key::Switch(hazard), 1}, {Key::Switch(slog.mInputs[5]), 1}};
        for (const Goap::Fact& f : take.mEffects)
        {
            if (f.mKey != Key::kRegion && std::find(gives.begin(), gives.end(), f) == gives.end())
            {
                gives.push_back(f);
            }
        }
        DomainStep step = zoneStep;
        step.mRunIn = jump + 1;
        step.mRunSlog = slog.mId;
        step.mRunFrom = from + 1;
        add("Run from Slog#" + std::to_string(slog.mId) + " through its zone to " + std::to_string(nav.Nodes()[up.mFrom].mX) + "," + std::to_string(nav.Nodes()[up.mFrom].mY) + ", up to " +
                std::to_string(nav.Nodes()[up.mTo].mX) + "," + std::to_string(nav.Nodes()[up.mTo].mY) + "; " + take.mName,
            pre, gives, take.mCost + 300, step);
    }
}

// Drills over Slogs asleep
void Domain::Builder::DrillSlogs()
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    // Drills that a switch sets going, over Slogs the map has put to sleep: on, they kill them where they lie; off
    // again, their cells can be crossed onto (GameView: MarkDrilledSlogs). One thing to do, at the lever of that
    // switch: on, until the Slogs are dead, and off. (Bonewerkz' Executive Office: "Stand beside the lever and
    // pull it twice, once to drill the Slogs and once to turn the drills back off.")
    {
        std::map<s32, std::vector<Goap::Fact>> drilled;
        std::map<s32, s32> offValue;
        for (const Entity& drill : world.mEntities)
        {
            if (drill.mKind != EntityKind::eDrill || drill.mInputs[0] != 1 || drill.mSwitch <= 1)
            {
                continue;
            }
            const s32 dead = World::HazardSwitch(drill.mId);
            d.mStart.Set(Key::Switch(dead), world.Switch(dead));
            if (world.SlogsAsleepUnder(drill) > 0)
            {
                drilled[drill.mSwitch].push_back({Key::Switch(dead), 1});
                offValue[drill.mSwitch] = drill.mInputs[1] ? 1 : 0;
            }
        }
        for (const Entity& lever : world.mEntities)
        {
            const auto found = drilled.find(lever.mSwitch);
            if (lever.mKind != EntityKind::eLever || lever.mGone || lever.mOp != 2 || found == drilled.end())
            {
                continue;
            }
            const s32 node = UseNode(nav, lever, nullptr);
            if (node < 0)
            {
                continue;
            }
            DomainStep twice;
            twice.mKind = StepKind::eDrillSlogs;
            twice.mEntity = lever.mId;
            add("Drill the Slogs asleep under the drills of switch " + std::to_string(lever.mSwitch) + " with Lever#" + std::to_string(lever.mId), {regionFact(node), {Key::Switch(lever.mSwitch), offValue[lever.mSwitch]}}, found->second, 300, twice);
        }
    }
}

} // namespace BotAe
