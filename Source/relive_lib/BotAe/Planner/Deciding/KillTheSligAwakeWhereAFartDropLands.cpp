#include "../../Bot.hpp"
#include "../../OpenPiece.hpp"
#include "../../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../../ThrowArc.hpp"
#include "../../../BaseMap.hpp"
#include "../../../GameType.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../../Actions/Items/BlowMine.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Run/BotHelpers.hpp"

#include "Replanning.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

namespace BotAe {

// AE, Brewery: at a Brew machine the plan farts from, a Brew left over goes on a Slig awake by where a drop lands (a
// drop the walk will not take): added to the plan as a step.
std::optional<bool> Bot::KillTheSligAwakeWhereAFartDropLands(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;

    // (AE, saving them, in the brewery: at a Brew machine the plan farts from, a Brew left over goes on a Slig awake
    // that stands by where a drop lands, as the guide does: "fly your farts up the shaft on the left
    // to destroy all of the Sligs EXCEPT THE ONE ON LEVEL 3". Such a drop is one GoToTask won't take (the Slig turns to
    // the landing and shoots), and the drop may be inside a region, so no plan asks for that Slig dead. Zulag 9: the one
    // of level 5 at 537,980 under the ledge of 462..512,880, the way down the left tunnel after the executive offices,
    // when the machine is out of reach. Not one on the floor of a lever: the guide keeps level 3's for lever 5003.)
    if (mIsAe && SavesMudokons() && mWorld.mBrewery && mKnow && best.mFound && !best.mSteps.empty())
    {
        const NavGraph& nav = mKnow->mNav;
        std::string guardWhy;
        const auto guards = [&](const Entity& slig)
        {
            guardWhy.clear();
            const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
            const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
            const s32 cam = nav.CameraOf(sx, sy - 5);
            // (a lever that sets a switch: TLVs the world keeps no Entity kind for, as an enemy stopper, are left with
            // the default, eLever, and no switch. Zulag 9: "lever#3018", the stopper at 500..525,980, kept #3005.)
            for (const Entity& lever : mWorld.mEntities)
            {
                if (lever.mKind == EntityKind::eLever && lever.mSwitch > 1 && !lever.mGone && lever.mHalf == slig.mHalf && std::abs(lever.mY2 - sy) <= 30 && nav.CameraOf(lever.CentreX(), lever.mY2 - 5) == cam)
                {
                    guardWhy = " lever#" + std::to_string(lever.mId);
                    return false;
                }
            }
            for (const NavEdge& e : nav.Edges())
            {
                const NavNode& from = nav.Nodes()[e.mFrom];
                const NavNode& to = nav.Nodes()[e.mTo];
                if (std::abs(to.mY - sy) <= 60 && std::abs(to.mX - sx) <= 150 && guardWhy.size() < 300)
                {
                    guardWhy += std::string(" ") + EdgeKindName(e.mKind) + " " + std::to_string(from.mX) + "," + std::to_string(from.mY) + "->" + std::to_string(to.mX) + "," + std::to_string(to.mY) +
                                (to.mHidden ? " hidden" : "") + (to.mHiddenStill ? " still" : "") + (to.mHalf ? " half" : "");
                }
                if ((e.mKind != EdgeKind::eFall && e.mKind != EdgeKind::eHoistDown) || to.mY <= from.mY + 30 || to.mHidden || to.mHiddenStill || to.mHalf != slig.mHalf ||
                    std::abs(to.mY - sy) > 30 || std::abs(to.mX - sx) > 75)
                {
                    continue;
                }
                // (beside a shadow or not: one that stands there turns to the landing and shoots before he is in
                // it, and GoToTask keeps off it (LandsBySlig, and the Brewery's stand-turner rule). Zulag 9's level 5,
                // the shadow of the left tunnel by 512,980: "guards no drop" here, s22/brew/z9h66.)
                return true;
            }
            guardWhy = " at " + std::to_string(sx) + "," + std::to_string(sy) + (slig.mLive ? " live" : "") + (slig.mHalf ? " half" : "") + ":" + guardWhy;
            return false;
        };
        const Goap::Action& first = actions[best.mSteps[0]];
        std::string whyNot;
        bool added = true;
        for (s32 round = 0; added && round < 4; round++)
        {
            added = false;
            // (after the plan's last fart from a machine, or first where he can fart from one now)
            for (s32 at = static_cast<s32>(best.mSteps.size()); at >= 0 && !added; at--)
            {
                const std::string prev = at > 0 ? actions[best.mSteps[at - 1]].mName : std::string();
                const std::size_t brewAt = prev.find(" to ");
                if (at > 0 && (prev.rfind("Fly a fart from Brew#", 0) != 0 || brewAt == std::string::npos))
                {
                    continue;
                }
                const std::string prefix = at > 0 ? prev.substr(0, brewAt) + " to Slig#" : std::string("Fly a fart from Brew#");
                Goap::State state = domain.mStart;
                for (s32 j = 0; j < at; j++)
                {
                    Goap::Planner::Do(state, actions[best.mSteps[j]]);
                }
                for (std::size_t c = 0; c < actions.size() && !added; c++)
                {
                    const Goap::Action& cand = actions[c];
                    const DomainStep& step = domain.mSteps[cand.mTag];
                    const Entity* slig = mWorld.Find(step.mEntity);
                    if (step.mKind != StepKind::eFartBomb || cand.mName.rfind(prefix, 0) != 0 || cand.mName.find(" to Slig#") == std::string::npos || !slig ||
                        slig->mKind != EntityKind::eSlig || slig->mGone || slig->mSwitch > 1 || slig->mState == 1 || state.Has({Key::Mud(slig->mId), 2}))
                    {
                        continue;
                    }
                    const bool failedBefore = mFailedActions.count(cand.mName) != 0 && mFailedActions.at(cand.mName) >= 2;
                    const bool can = Goap::Planner::Can(state, cand);
                    const bool guarding = guards(*slig);
                    if (failedBefore || !can || !guarding)
                    {
                        if (first.mName != mTaskAction && whyNot.find(cand.mName) == std::string::npos)
                        {
                            whyNot += " " + cand.mName + (failedBefore ? " (failed)" : "") + (can ? "" : " (not then)") + (guarding ? "" : " (guards no drop" + guardWhy + ")");
                        }
                        continue;
                    }
                    // (and the rest of the plan still done, with the machine's next Brew for each of its own)
                    Goap::State then = state;
                    Goap::Planner::Do(then, cand);
                    std::vector<s32> rest(best.mSteps.begin() + at, best.mSteps.end());
                    bool ok = true;
                    for (std::size_t j = 0; j < rest.size() && ok; j++)
                    {
                        if (!Goap::Planner::Can(then, actions[rest[j]]))
                        {
                            ok = false;
                            for (std::size_t k = 0; k < actions.size() && !ok; k++)
                            {
                                if (actions[k].mName == actions[rest[j]].mName && Goap::Planner::Can(then, actions[k]))
                                {
                                    rest[j] = static_cast<s32>(k);
                                    ok = true;
                                }
                            }
                        }
                        if (ok)
                        {
                            Goap::Planner::Do(then, actions[rest[j]]);
                        }
                    }
                    if (!ok || !then.HasAll(bestFacts))
                    {
                        if (first.mName != mTaskAction)
                        {
                            whyNot += " " + cand.mName + (ok ? " (goal not kept)" : " (rest of the plan not done)");
                        }
                        continue;
                    }
                    best.mSteps.resize(static_cast<std::size_t>(at));
                    best.mSteps.push_back(static_cast<s32>(c));
                    best.mSteps.insert(best.mSteps.end(), rest.begin(), rest.end());
                    added = true;
                    if (first.mName != mTaskAction)
                    {
                        Log("a Brew left at the machine for " + cand.mName + ": it stands by a drop GoToTask won't take");
                    }
                }
            }
        }
        if (!whyNot.empty())
        {
            Log("no Brew left over for:" + whyNot);
        }
    }
    return std::nullopt;
}

} // namespace BotAe
