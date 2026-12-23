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

namespace Bot {

bool Domain::PlanTogether(const NavGraph& nav, const World& world, const Entity& logic, Team& team, std::vector<Goap::Fact>& pre, const std::map<u32, s32>* ledDown)
{
    team = {};
    pre.clear();
    if (logic.mKind != EntityKind::eSwitchLogic)
    {
        return false;
    }
    std::vector<const Entity*> wheels;
    for (s32 input : logic.mInputs)
    {
        if (input <= 1)
        {
            continue;
        }
        // (or levers, where they only count pulled within a short while of each other: a Mudokon that listens pulls
        // the one it stands a cell from when told to work. Mudokon.cpp, Brain_ListeningToAbe_State_11; Bonewerkz'
        // first annex: "have him stand by the first lever. Hop across to the second lever, say Work and pull
        // your own lever at the same time".)
        const bool together = logic.mState > 0 && logic.mState <= kLeversTogether;
        const Entity* wheel = nullptr;
        for (const Entity& e : world.mEntities)
        {
            if ((e.mKind == EntityKind::eWorkWheel || (together && e.mKind == EntityKind::eLever)) && e.mSwitch == input)
            {
                wheel = &e;
            }
        }
        if (!wheel || UseNode(nav, *wheel, nullptr) < 0)
        {
            return false;
        }
        bool have = false;
        for (const Entity* w : wheels)
        {
            have = have || w == wheel;
        }
        if (!have)
        {
            wheels.push_back(wheel);
        }
    }
    if (wheels.size() < 2)
    {
        return false;
    }

    // The wheels a Mudokon stands at already are its own: it is in the team as it stands
    std::vector<const Entity*> manned;
    std::vector<const Entity*> free;
    for (const Entity* w : wheels)
    {
        const Entity* at = nullptr;
        for (const Entity& e : world.mEntities)
        {
            const s32 x = e.mLive ? e.mLiveX : e.CentreX();
            const s32 y = e.mLive ? e.mLiveY : e.mY2;
            const bool taken = std::find(manned.begin(), manned.end(), &e) != manned.end();
            const bool by = w->mKind == EntityKind::eLever ? std::abs(x - w->CentreX()) <= (w->mHalf ? 20 : 40) : x >= w->mX1 && x <= w->mX2;
            if (!at && !taken && e.mKind == EntityKind::eMudokon && !e.mGone && !e.mBlind && !SickForNow(nav, world, e) && by && std::abs(y - w->mY2) < 30)
            {
                at = &e;
            }
        }
        if (at)
        {
            manned.push_back(at);
        }
        else
        {
            free.push_back(w);
        }
        team.mWheels.push_back(w->mId);
    }

    // The rest but one are for Mudokons brought along: they walk, drop off ledges and ride a lift Abe works,
    // nothing more
    const NavGraph::EdgeCost mudCost = [](const NavEdge& e)
    {
        return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eLift ? e.mCost : -1;
    };
    struct Candidate final
    {
        const Entity* mMud;
        s32 mCost;
        std::vector<s32> mPath;
        // The gates shut now on its way
        s32 mShut = 0;
        // Brought from its portal's floor, once led down there (Key::LedDown)
        bool mLedDown = false;
    };
    std::vector<Candidate> candidates;
    const s32 firstWheel = UseNode(nav, free.empty() ? *wheels[0] : *free[0], nullptr);
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind != EntityKind::eMudokon || e.mGone || SickForNow(nav, world, e) || free.size() < 2 || std::find(manned.begin(), manned.end(), &e) != manned.end())
        {
            continue;
        }
        const s32 node = UseNode(nav, e, nullptr);
        Candidate c{&e, 0, {}};
        // (AE save_all: a blind one, to any free wheel it can walk to, as from its portal's floor below)
        const auto toAnyFree = [&](s32 from)
        {
            for (const Entity* w : free)
            {
                const s32 to = UseNode(nav, *w, nullptr);
                c.mPath.clear();
                c.mCost = 0;
                if (to >= 0 && nav.FindPath(from, to, mudCost, c.mPath, &c.mCost))
                {
                    return true;
                }
            }
            return false;
        };
        if (node >= 0 && (nav.FindPath(node, firstWheel, mudCost, c.mPath, &c.mCost)))
        {
            for (s32 edge : c.mPath)
            {
                s32 sw = 0;
                s32 value = 0;
                // (a game's switch: not a UXB to be turned off on the way, which is a thing of its own)
                c.mShut += nav.Condition(nav.Edges()[edge], &sw, &value) && sw < 256 && world.Switch(sw) != value ? 1 : 0;
            }
            candidates.push_back(std::move(c));
        }
        // (AE save_all: a blind one with no way there as it stands, from the floor of its portal it is led down to first. The
        // Mines' path 4, Secret 7: "Walk the three blind Mudokons from the previous secret left past the bird portal ... They
        // should stop in front of the wheels")
        else if (ledDown && e.mBlind && ledDown->count(e.mId) != 0)
        {
            // (to any free wheel it can walk to: the first of the switch logic's may be up a hoist, Abe's. Secret 7's top wheel
            // of 174 at 3287,880, over the three at 980.)
            if (toAnyFree(ledDown->at(e.mId)))
            {
                c.mLedDown = true;
                // (after the ones there already: a way of its own first)
                c.mShut += 1;
                candidates.push_back(std::move(c));
            }
        }
    }
    // (the ones with the fewest gates shut on the way first, then the nearest: the final Zulag's wheels of 13 and
    // 14 were planned with the angry worker of 1250,1380 behind the gate of 12, which only the far side of them
    // opens, and not with the one of 1550,980 that the guide brings down the lifts)
    std::stable_sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b)
                     { return a.mShut != b.mShut ? a.mShut < b.mShut : a.mCost < b.mCost; });
    if (candidates.size() + 1 < free.size())
    {
        return false;
    }
    candidates.resize(free.empty() ? 0 : free.size() - 1);

    // Where the ones brought come onto the wheels' floor: where they stand, or where the last drop or lift of
    // their way lets them off
    const Entity* abeWheel = free.empty() ? wheels[0] : free[0];
    team.mFromX = abeWheel->CentreX();
    if (!candidates.empty())
    {
        team.mFromX = candidates[0].mLedDown ? nav.Nodes()[ledDown->at(candidates[0].mMud->mId)].mX : candidates[0].mMud->CentreX();
        for (s32 edge : candidates[0].mPath)
        {
            const NavEdge& e = nav.Edges()[edge];
            team.mFromX = e.mKind == EdgeKind::eWalk ? team.mFromX : nav.Nodes()[e.mTo].mX;
        }
    }
    // Abe's wheel: the one furthest along their way, so they pass the others first: by the length of their way to it,
    // where they have one (as far as the floor goes that is the furthest in x; where one wheel is up a hoist from the
    // others it is the one they come round to the long way, if at all. The final Zulag: wheel 18 at 1437,1400, up
    // from the floor of wheel 17, "lead the Mudokon to the bottom wheel. Run and jump to the upper wheel".)
    const s32 mudFrom = candidates.empty() ? -1 : candidates[0].mLedDown ? ledDown->at(candidates[0].mMud->mId) : UseNode(nav, *candidates[0].mMud, nullptr);
    const auto mudWay = [&](const Entity* w)
    {
        std::vector<s32> way;
        s32 cost = 0;
        const s32 at = UseNode(nav, *w, nullptr);
        if (mudFrom < 0 || at < 0)
        {
            return std::abs(w->CentreX() - team.mFromX);
        }
        return nav.FindPath(mudFrom, at, mudCost, way, &cost) ? cost : 1000000;
    };
    s32 abeWay = -1;
    for (const Entity* w : free)
    {
        const s32 way = mudWay(w);
        if (way > abeWay)
        {
            abeWheel = w;
            abeWay = way;
        }
        team.mFree.push_back(w->mId);
    }
    for (const Entity* mud : manned)
    {
        team.mMuds.push_back(mud->mId);
        pre.push_back({Key::Mud(mud->mId), 0});
    }
    team.mAbeWheel = abeWheel->mId;
    // (and the way from his wheel to each of them: he goes to it to say "hello" and "work", and that way's gates are
    // wanted as well. The final Zulag: the three UXBs between wheel 205 and the Mudokon by wheel 204.)
    {
        const s32 from = UseNode(nav, *abeWheel, nullptr);
        const NavGraph::EdgeCost abeCost = [](const NavEdge& e)
        {
            return e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRoll || e.mKind == EdgeKind::eFall || e.mKind == EdgeKind::eHop ? e.mCost : -1;
        };
        std::vector<const Entity*> told = manned;
        for (const Candidate& c : candidates)
        {
            told.push_back(c.mMud);
        }
        for (const Entity* mud : told)
        {
            std::vector<s32> way;
            const s32 to = UseNode(nav, *mud, nullptr);
            if (from < 0 || to < 0 || !nav.FindPath(from, to, abeCost, way, nullptr))
            {
                continue;
            }
            for (s32 edge : way)
            {
                s32 sw = 0;
                s32 value = 0;
                if (nav.Condition(nav.Edges()[edge], &sw, &value))
                {
                    Goap::AddOnce(pre, {Key::Switch(sw), value});
                }
            }
        }
    }
    for (const Candidate& c : candidates)
    {
        team.mMuds.push_back(c.mMud->mId);
        pre.push_back({Key::Mud(c.mMud->mId), 0});
        if (c.mLedDown)
        {
            pre.push_back({Key::LedDown(c.mMud->mId), 1});
        }
        for (s32 edge : c.mPath)
        {
            const NavEdge& e = nav.Edges()[edge];
            s32 condSwitch = 0;
            s32 condValue = 0;
            // (and through a danger a switch stops, stopped: a Mudokon is not timed through drills as he is. The
            // final Zulag: "'Work' together, then get him to 'Follow me' again right past the drills to the lift",
            // the three of 210 at 1675..1799,980 that his wheels of 204 and 205 stop)
            bool danger = false;
            const NavNode& into = nav.Nodes()[e.mTo];
            for (const s32 sweep : {into.mSweep, into.mSweepHigh})
            {
                const NavFeature* f = sweep >= 0 ? &nav.Input().mFeatures[sweep] : nullptr;
                for (const Entity& drill : f && !danger ? world.mEntities : NoneOf<Entity>())
                {
                    // (a drill its switch turns on and off: Drill.cpp, one that starts on runs while that is off)
                    if (drill.mKind == EntityKind::eDrill && drill.mX1 == f->mX1 && drill.mY1 == f->mY1 && drill.mSwitch > 1 && drill.mInputs[0] == 1)
                    {
                        // (only where something here sets its switch that way: a lever either way, a wheel or what
                        // works together to on. Else it is timed, as Abe is: the final Zulag's at 1750,1380 of 3, which
                        // the hand stone at the start set for good, "Bring the Mudokon with you back to the left. Run
                        // under the drills.")
                        const s32 stopValue = drill.mInputs[1] ? 1 : 0;
                        bool settable = world.Switch(drill.mSwitch) == stopValue;
                        for (const Entity& by : world.mEntities)
                        {
                            settable = settable || (by.mSwitch == drill.mSwitch && (by.mKind == EntityKind::eLever || (stopValue == 1 && (by.mKind == EntityKind::eWorkWheel || by.mKind == EntityKind::eSwitchLogic))));
                        }
                        if (settable)
                        {
                            danger = true;
                            condSwitch = drill.mSwitch;
                            condValue = stopValue;
                        }
                    }
                }
            }
            if (danger || nav.Condition(e, &condSwitch, &condValue))
            {
                const Goap::Fact fact{Key::Switch(condSwitch), condValue};
                bool have = false;
                for (const Goap::Fact& p : pre)
                {
                    have = have || p == fact;
                }
                if (!have)
                {
                    pre.push_back(fact);
                }
            }
        }
    }
    // (a switch the way wants one way and then the other: a pen's lever that opens the one gate as it shuts the
    // other, pulled on the way with them in it (GoToTask, leading). Neither is wanted of it beforehand.)
    for (std::size_t i = 0; i < pre.size(); i++)
    {
        for (std::size_t j = i + 1; j < pre.size(); j++)
        {
            if (pre[i].mKey == pre[j].mKey && pre[i].mKey != Key::kRegion && pre[i].mValue != pre[j].mValue)
            {
                const u32 key = pre[i].mKey;
                pre.erase(std::remove_if(pre.begin(), pre.end(), [key](const Goap::Fact& f) { return f.mKey == key; }), pre.end());
                i = static_cast<std::size_t>(-1);
                break;
            }
        }
    }
    return true;
}
} // namespace Bot
