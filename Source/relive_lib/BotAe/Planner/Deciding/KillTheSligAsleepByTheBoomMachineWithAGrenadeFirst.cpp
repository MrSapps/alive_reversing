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

// AO: with a grenade in hand, a Slig asleep by a boom machine is killed first with one thrown from a floor above (it
// never wakes, the machine is his then).
std::optional<bool> Bot::KillTheSligAsleepByTheBoomMachineWithAGrenadeFirst(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;
    std::string& bestGoal = re.mBestGoal;
    GoalId& bestGoalId = re.mBestGoalId;
    std::vector<Goap::Fact>& bestFacts = re.mBestFacts;

    // (AO: with a grenade in hand, a Slig asleep by a boom machine of the path (Domain's RockSackThing: the grenade coming out
    // wakes it) killed first with one thrown from a floor above it, before anything else: it never wakes, and the boom
    // machine is his then. Zulag 3's Door #3, path 7: "climb up the ledge on the right. Move to the right and turn and crouch
    // and throw a grenade after 4 beeps to kill the Slig". Come in with one, it went on the orb of 2007 instead, which woke
    // the Slig asleep at 1453 by the boom machine of 1404; taking it over from the ledge, or the boom machine with it
    // awake under him, killed him 540 and 241 times and he was stuck. Proven by hand: a lob from 1539,214 facing left,
    // held 40 frames, killed it asleep.)
    for (std::size_t k = 0; !mIsAe && mKnow && mWorld.mRocks > 0 && !bestGoalId.Is(GoalKind::eStockUp) && k < mWorld.mEntities.size() && k < mWorld.mTlvs.size(); k++)
    {
        const Entity& machine = mWorld.mEntities[k];
        if (machine.mKind != EntityKind::eRockSack || machine.mGone || static_cast<const relive::Path_TLV*>(mWorld.mTlvs[k])->mTlvType != ReliveTypes::eBoomMachine)
        {
            continue;
        }
        bool done = false;
        for (const Entity& slig : mWorld.mEntities)
        {
            const s32 sx = slig.mLive ? slig.mLiveX : slig.CentreX();
            const s32 sy = slig.mLive ? slig.mLiveY : slig.mY2;
            if (slig.mKind != EntityKind::eSlig || slig.mGone || slig.mSwitch > 1 || slig.mHalf != machine.mHalf || std::abs(sy - machine.mY2) > 40 ||
                std::abs(sx - machine.CentreX()) > 200 || domain.mStart.Has({Key::Mud(slig.mId), 2}))
            {
                continue;
            }
            // (asleep now, as the game has it)
            bool asleep = false;
            for (const SligAt& s : mWorld.mSligs)
            {
                asleep = asleep || (s.mId == slig.mId && s.mAsleep && !s.mPossessed);
            }
            if (!asleep)
            {
                continue;
            }
            // (only crossings and the grenade at it, thrown from another floor: a throw from its own floor is heard as it lands)
            std::vector<Goap::Action> only;
            for (const Goap::Action& a : actions)
            {
                const DomainStep& st = domain.mSteps[a.mTag];
                const bool toss = st.mKind == StepKind::eGrenade && st.mEntity == slig.mId && st.mEdge >= 0 && st.mEdge < static_cast<s32>(mKnow->mNav.Nodes().size()) &&
                                  std::abs(mKnow->mNav.Nodes()[st.mEdge].mY - sy) > 40;
                if (toss || st.mKind == StepKind::eCross)
                {
                    only.push_back(a);
                }
            }
            const std::vector<Goap::Fact> rid{{Key::Mud(slig.mId), 2}};
            const Goap::Plan first = Goap::Planner::Find(domain.mStart, rid, only);
            if (first.mFound && !first.mSteps.empty())
            {
                // (the plan's step numbers are of the actions it was found with: made those of all of them)
                Goap::Plan mapped = first;
                mapped.mSteps.clear();
                for (const s32 a : first.mSteps)
                {
                    for (std::size_t n = 0; n < actions.size(); n++)
                    {
                        if (actions[n].mTag == only[static_cast<std::size_t>(a)].mTag && actions[n].mName == only[static_cast<std::size_t>(a)].mName)
                        {
                            mapped.mSteps.push_back(static_cast<s32>(n));
                            break;
                        }
                    }
                }
                if (mapped.mSteps.size() != first.mSteps.size())
                {
                    continue;
                }
                best = mapped;
                bestGoal = "Kill the Slig asleep by the boom machine with a grenade first";
                bestGoalId = GoalId{};
                bestFacts = rid;
                done = true;
                break;
            }
        }
        if (done)
        {
            break;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
