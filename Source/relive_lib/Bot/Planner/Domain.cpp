#include "../Domain.hpp"
#include "../Actions/TaskBase.hpp"
#include "../BeatWay.hpp"
#include "../FollowBelow.hpp"
#include "../FartFlight.hpp"
#include "../ZCrossing.hpp"
#include "../ThrowArc.hpp"
#include "../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "DomainHelpers.hpp"

namespace Bot {

s32 Domain::MountFrom(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& at = nav.Nodes()[node];
    const World::MountAt& mount = world.mMount;
    if (at.mRide || at.mHalf || at.mTwin < 0 || nav.AtScreenEdge(node))
    {
        return -1;
    }
    if (mount.mLive)
    {
        // (on a lift's platform with it, at whichever of its stops: the lift carries it as it does him)
        if (!mount.mRidden && mount.mPath == nav.Input().mPath && at.mLiftStop >= 0)
        {
            const NavFeature& stop = nav.Input().mFeatures[at.mLiftStop];
            if (mount.mX >= stop.mX1 && mount.mX <= stop.mX2)
            {
                return 0;
            }
            // (AO: or on a floor just over the platform, whose end is over it: told to follow him there, it walks off that end
            // and comes down onto the platform by him. Paramonia's path 5: "lower the elevator to the bottom. Call your Elum
            // and head to the top"; measured, from the lift at 8707,2247 the Elum at 8757,2150 came down to 8707,2246.)
            const s32 drop = at.mY - mount.mY;
            if (drop > 40 && drop <= 150 && nav.CameraOf(at.mX, at.mY - 5) == nav.CameraOf(mount.mX, mount.mY - 5) &&
                std::abs(mount.mX - (stop.mX1 + stop.mX2) / 2) <= 125)
            {
                // (the ends of its own floor: the line of the cell nearest it, not another at that height across the shaft. The
                // floor of 8315..8619,2152 on the far side of the shaft had the ends of 8746..9001,2150 taken for 8557..8957.)
                s32 near = -1;
                for (std::size_t i = 0; i < nav.Nodes().size(); i++)
                {
                    const NavNode& n = nav.Nodes()[i];
                    if (!n.mRide && !n.mHalf && std::abs(n.mY - mount.mY) <= 12 && (near < 0 || std::abs(n.mX - mount.mX) < std::abs(nav.Nodes()[near].mX - mount.mX)))
                    {
                        near = static_cast<s32>(i);
                    }
                }
                s32 lo = 1000000;
                s32 hi = -1000000;
                for (const NavNode& n : nav.Nodes())
                {
                    if (near >= 0 && !n.mRide && n.mLine == nav.Nodes()[near].mLine)
                    {
                        lo = std::min(lo, n.mX);
                        hi = std::max(hi, n.mX);
                    }
                }
                const s32 step = NavGraph::GridStep(false);
                const bool overLeftEnd = lo <= hi && lo - step <= stop.mX2 && lo - step >= stop.mX1 - step;
                const bool overRightEnd = lo <= hi && hi + step >= stop.mX1 && hi + step <= stop.mX2 + step;
                if (overLeftEnd || overRightEnd)
                {
                    return 0;
                }
            }
        }
        if (mount.mRidden || mount.mPath != nav.Input().mPath || nav.CameraOf(at.mX, at.mY - 5) != nav.CameraOf(mount.mX, mount.mY - 5) || std::abs(at.mY - mount.mY) > 12)
        {
            return -1;
        }
        // (on its floor: the floor of the cell nearest it)
        s32 best = -1;
        for (std::size_t i = 0; i < nav.Nodes().size(); i++)
        {
            const NavNode& n = nav.Nodes()[i];
            if (!n.mRide && !n.mHalf && std::abs(n.mY - mount.mY) <= 12 && (best < 0 || std::abs(n.mX - mount.mX) < std::abs(nav.Nodes()[best].mX - mount.mX)))
            {
                best = static_cast<s32>(i);
            }
        }
        if (best < 0 || nav.Nodes()[best].mLine != at.mLine)
        {
            return -1;
        }
        // (eating honey: not until it is off it, its honey's switch)
        for (const Entity& honey : world.mEntities)
        {
            if (mount.mEating && honey.mKind == EntityKind::eHoney && world.Switch(honey.mSwitch) == 0)
            {
                return honey.mSwitch;
            }
        }
        return 0;
    }
    // (BellHammer.cpp: it comes in at the left of the screen, some 450 below where he is as the bell is rung, and falls
    // to the floor there)
    for (const Entity& bell : mount.mSwitch > 1 ? world.mEntities : NoneOf<Entity>())
    {
        if (bell.mKind == EntityKind::eMountBell && bell.mSwitch == mount.mSwitch && at.mX / nav.Input().mCamW == bell.CentreX() / nav.Input().mCamW && at.mY >= bell.mY1 + 400)
        {
            return mount.mSwitch;
        }
    }
    return -1;
}

s32 Domain::LureLanding(const NavGraph& nav, s32 top)
{
    const NavNode& t = nav.Nodes()[top];
    const s32 step = NavGraph::GridStep(t.mHalf);
    const auto onLine = [&](s32 x)
    {
        const s32 at = nav.NodeAt(x, t.mY, t.mHalf, 5);
        return at >= 0 && nav.Nodes()[at].mLine == t.mLine;
    };
    const bool left = onLine(t.mX - step);
    const bool right = onLine(t.mX + step);
    if (left == right)
    {
        return -1;
    }
    const s32 dir = left ? 1 : -1;
    // Floor within three cells at its height: it jumps (Scrab::Brain_ChasingEnemy_State_2_Running)
    for (s32 k = 1; k <= 3; k++)
    {
        if (nav.NodeAt(t.mX + dir * k * step, t.mY, t.mHalf, 10) >= 0)
        {
            return -1;
        }
    }
    // A wall there knocks it back
    for (const NavLine& line : nav.Input().mLines)
    {
        const bool wall = t.mHalf ? (line.mType == 5 || line.mType == 6) : (line.mType == 1 || line.mType == 2);
        if (wall && line.mX1 == line.mX2 && (line.mX1 - t.mX) * dir > 0 && (line.mX1 - t.mX) * dir <= 2 * step && std::min(line.mY1, line.mY2) <= t.mY - 5 && std::max(line.mY1, line.mY2) >= t.mY - 20 / (t.mHalf ? 2 : 1))
        {
            return -1;
        }
    }
    // What is under where it leaves the floor
    s32 best = -1;
    for (std::size_t i = 0; i < nav.Nodes().size(); i++)
    {
        const NavNode& n = nav.Nodes()[i];
        // (the nearest floor below, and of its cells the one under where it goes over)
        const s32 over = t.mX + dir * step;
        if (n.mHalf == t.mHalf && std::abs(n.mX - over) <= step && n.mY > t.mY + 20 && (best < 0 || n.mY < nav.Nodes()[best].mY || (n.mY == nav.Nodes()[best].mY && std::abs(n.mX - over) < std::abs(nav.Nodes()[best].mX - over))))
        {
            best = static_cast<s32>(i);
        }
    }
    return best;
}

std::vector<Goap::Action> Domain::WithoutGrenadeFetches(const std::vector<Goap::Action>& actions, const std::vector<DomainStep>& steps)
{
    std::vector<Goap::Action> out = actions;
    for (Goap::Action& a : out)
    {
        if (a.mTag >= 0 && static_cast<std::size_t>(a.mTag) < steps.size() && steps[static_cast<std::size_t>(a.mTag)].mKind == StepKind::eGrenadeFetch)
        {
            a.mPre.push_back({Key::kRegion, -1});
        }
    }
    return out;
}

bool Domain::StrandsSavesWithoutErrands(const Goap::State& start, const Goap::Plan& plan, const std::vector<Goap::Action>& actions, const std::vector<DomainStep>& steps,
                                        const std::vector<std::vector<Goap::Fact>>& others)
{
    const std::vector<Goap::Action> without = WithoutGrenadeFetches(actions, steps);
    return StrandsSaves(start, plan, actions, others, &without);
}

// A cell a Slig is lured off its screen from. (AO, saving them: not one in the open under a Slig of the background that shoots whatever is in
// front of it: he waits there for the Slig below to turn its back, and is shot first. The Scrabania temple's path 3, dead at 1514,1175 three
// times in four.)
bool Domain::LureCellOk(const NavGraph& nav, const World& world, s32 node)
{
    const NavNode& n = nav.Nodes()[static_cast<std::size_t>(node)];
    if (n.mHalf)
    {
        return true;
    }
    // (the one test of a stand under Sligs of the background, ZCrossing::IsStop: his box in a cover that pins none of them, or a screen none reaches; the Sligs the
    // map has but the game has not made yet count)
    const std::vector<SligAt> sligs = world.Threats();
    return ZCrossing::IsStop(nav, ZCrossing::Shooters(nav, sligs, nullptr), n);
}

Domain::ShrykullGroup Domain::ShrykullGroupOf(const NavGraph& nav, const World& world, const Domain& d, const Entity& portal, s32 pnode, std::size_t count)
{
    ShrykullGroup group;
    // (each unsaved one's cheapest rescue through it, led there: not one chanted for from elsewhere)
    for (std::size_t i = 0; i < count && i < d.mActions.size(); i++)
    {
        const Goap::Action& a = d.mActions[i];
        if (a.mTag < 0 || a.mTag >= static_cast<s32>(d.mSteps.size()))
        {
            continue;
        }
        const DomainStep& st = d.mSteps[a.mTag];
        if (st.mKind != StepKind::eRescue || st.mOther != portal.mId || st.mEdge >= 0 || d.mStart.Get(Key::Mud(st.mEntity)) != 0)
        {
            continue;
        }
        const auto it = group.mRescueOf.find(st.mEntity);
        if (it == group.mRescueOf.end() || a.mCost < d.mActions[it->second].mCost)
        {
            group.mRescueOf[st.mEntity] = i;
        }
    }
    // (and the ones that run to it alone at the chant, there already)
    for (const Entity& mud : world.mEntities)
    {
        if (mud.mKind != EntityKind::eMudokon || mud.mGone || d.mStart.Get(Key::Mud(mud.mId)) != 0)
        {
            continue;
        }
        s32 mx = 0;
        s32 my = 0;
        MudAt(mud, mx, my);
        const bool alone = mud.mHalf == portal.mHalf && pnode >= 0 && AoRunsToPortalAlone(mx, my, portal.CentreX(), nav.Nodes()[pnode].mY);
        if (alone)
        {
            group.mThere.insert(mud.mId);
        }
        // (not one whose way to it is a lift ride: led onto a lift with others to wait for, it wanders off. The Rupture Farms
        // return's path 7, the three for portal 10001 by the lift: "the Mudokon keeps wandering off", the lift brought and
        // the group planned again for 50,000 frames)
        if (!alone && group.mRescueOf.count(mud.mId) != 0 && AoWayNeedsLift(nav, mx, my, mud.mHalf, pnode))
        {
            group.mRescueOf.erase(mud.mId);
            group.mLifted.insert(mud.mId);
        }
        if (alone || group.mRescueOf.count(mud.mId) != 0)
        {
            group.mMembers.push_back(mud.mId);
        }
    }
    return group;
}

bool Domain::CoversBeat(s32 landX, s32 beatMin, s32 beatMax, s32 fromX, bool half, s32 slack)
{
    const s32 scale = half ? 2 : 1;
    const s32 reach = ThrowArc::kGrenadeKillX / scale;
    return beatMax > beatMin && landX - reach <= beatMin + slack && landX + reach >= beatMax - slack && std::abs(landX - fromX) >= (60 + 13 + 4) / scale;
}

} // namespace Bot
