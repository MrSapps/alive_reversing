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

// AE: a path off the way worth the detour before the way on, wherever he is in this path.
std::optional<bool> Bot::LookForASideTripWayOut(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    std::vector<std::pair<s32, std::size_t>>& order = re.mOrder;
    Goap::Plan& withBones = re.mWithBones;
    Goap::Plan& rideOut = re.mRideOut;
    const bool& lookFirst = re.mLookFirst;
    const Goap::Plan& endGame = re.mEndGame;
    const bool& keptOn = re.mKeptOn;

    // (AE, saving them: a path off the way worth the detour before the way on, wherever in this path he is. Its cheap way
    // out only won where it was nearer than the way on: the Mines' path 1 was left for path 2 by the wheels of sw109 from
    // the far end, and path 7's 12 Mudokons, behind the door at 862,1758, were never gone for. The ways on are kept
    // out of the plan by wanting it done already, so the plan's steps still index the actions.)
    Goap::Plan& sideTrip = re.mSideTrip;
    if (mIsAe && SavesMudokons() && !keptOn && !lookFirst && !endGame.mFound && !rideOut.mFound && !withBones.mFound && !mSideTripExits.empty())
    {
        std::vector<Goap::Action> sideOnly = actions;
        for (Goap::Action& a : sideOnly)
        {
            if (domain.mSteps[a.mTag].mKind == StepKind::eExit && mSideTripExits.count(a.mName) == 0)
            {
                a.mPre.push_back({Key::kExited, 1});
            }
        }
        // (AE, saving them, the Brewery's path 20: a longer search for it. Secret 27's door (path 15) is 20 steps off from the
        // wheel at 2837,880: the bottom floor's slam doors by their foot switches, the well up and the mines)
        const bool longTrip = mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 20;
        // (200,000: at 40,000 it was not found from the same cell, 2762,880, once Zulag 13's rescues had gone otherwise, and
        // the run left for path 25 without the secret, s27 build 14)
        sideTrip = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, sideOnly, longTrip ? 200000 : 5000);
        // (and once more at 1,500,000 where 200,000 gave up, not again for 1500 frames: with the pair of Zulag 2 saved, the
        // full run's foot switches of the bottom floor stood otherwise on the way back, it was not found from 2487,1260, and
        // the run left for path 25 with the Shrykull and without Secret 27's three, nec/c69_full)
        if (longTrip && !sideTrip.mFound && sideTrip.mGaveUp)
        {
            static constexpr u32 kSideTripKey = 0xFFFFFFF0u;
            const auto failed = mLongSearchFailed.find(kSideTripKey);
            if (failed == mLongSearchFailed.end() || mAbe.mFrame < failed->second || mAbe.mFrame - failed->second > 1500)
            {
                sideTrip = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, sideOnly, 1500000);
                Log(std::string("a path off the way: the longer search ") + (sideTrip.mFound ? "found it, " + std::to_string(sideTrip.mSteps.size()) + " steps" : "didn't find it either: " + sideTrip.mMiss));
                if (sideTrip.mFound)
                {
                    mLongSearchFailed.erase(kSideTripKey);
                }
                else
                {
                    mLongSearchFailed[kSideTripKey] = mAbe.mFrame;
                }
            }
        }
        if (longTrip && !sideTrip.mFound)
        {
            Log("no plan for a path off the way from here (" + std::to_string(mSideTripExits.size()) + " ways into one): " + sideTrip.mMiss);
        }
        // (and before this path's own Mudokons, while it can be got to: what is done here first can shut the way back
        // to it. The Mines' path 1: up by the lift and door 5037 (sw66) for #6001, and the Slig spawner on the 1400 floor
        // put sw66 back; the only way down left was the run-jump at 3637,1400, which lands short. The guide does "Secret
        // #1" from the first screen too.)
        // (the Brewery: not before the ones here that can be had now. Its "way back" is any way on out of the other path,
        // not one back to them: Zulag 9's office 2, Lever#10001 pulled by the Slig, out to path 21 first by door 1787,1500,
        // and path 21's way on came back into path 17 at 1212,1920, where #10008 and #10014 were "can't be had from here"
        // for the rest of the run, s22/brew/z9h85 and z9h86. The guide does the office first.)
        if (sideTrip.mFound && !order.empty() && mWorld.mBrewery)
        {
            Log("no path off the way first: the " + std::to_string(order.size()) + " Mudokons here first");
            sideTrip = Goap::Plan{};
        }
        if (sideTrip.mFound && !order.empty())
        {
            Log("a path off the way first, before the " + std::to_string(order.size()) + " Mudokons here");
            order.clear();
        }
    }
    return std::nullopt;
}

} // namespace BotAe
