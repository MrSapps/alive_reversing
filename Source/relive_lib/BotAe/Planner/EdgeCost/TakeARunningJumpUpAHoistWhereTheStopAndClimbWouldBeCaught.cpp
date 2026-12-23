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
#include "../../Moves/GoTo.hpp"
#include "../../Run/BotHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

#include "EdgeRules.hpp"

namespace BotAe {

// A running jump up a hoist is cheap (20) when bats, a timed way, Slogs, a Scrab, a Slig, a Fleech or Paramites would
// catch him in the stop and the climb.
std::optional<s32> EdgeRules::TakeARunningJumpUpAHoistWhereTheStopAndClimbWouldBeCaught(EdgeAsk& ask)
{
    const NavEdge& e = *ask.mEdge;
    const auto& know = ask.mSituation.mKnow;
    const auto& world = ask.mSituation.mWorld;
    const auto& timedRun = ask.mSituation.mTimedRun;
    const auto& abeX = ask.mSituation.mAbeX;
    const auto& unseenRun = ask.mSituation.mUnseenRun;
    const NavNode& from = *ask.mFrom;
    const NavNode& to = *ask.mTo;

    if (e.mKind == EdgeKind::eRunJump && e.mCost != NavGraph::kStandJumpCost && e.mFeature >= 0 && know->mNav.Input().mFeatures[e.mFeature].mKind == FeatureKind::eHoist)
    {
        // (AO: up a hoist where bats fly, without the stop under it: they come at whoever is in their way, and the
        // stop and the climb are twice the jump. The Scrabanian Temple's path 5, the hoist at 2613.)
        // (from its own run-up, not from far back along the floor: from the first cell of a screen he can't be
        // stood to set off, Scrabania's temple path 5 at 2313)
        if (!know->mNav.Input().mIsAe && know->mNav.InBats(to.mX, to.mY) && e.mCost <= 402)
        {
            return 20;
        }
        // (and through something that shuts by itself: the jump and the pull up are some 40 frames, the
        // stop under the hoist and the climb twice that)
        if (timedRun)
        {
            return 20;
        }
        // (unseen on a floor Sligs watch: the power runs out, and the jump is quicker than the stop and the
        // climb. Feeco's path 3, up the block at 1312,2020.)
        if (unseenRun && Domain::SligWatched(know->mNav, *world, from.mX, from.mY, from.mHalf))
        {
            return 20;
        }
        // (or over a pit with Slogs awake in it, to the ledge of its far side: the other way is down among
        // them. The brewery's fourth Zulag: "You can jump across the gap by running for the one step you
        // have, and hoist up without touching the floor". He hopped down to the hoist's foot, twelve times.)
        if (std::abs(to.mY - from.mY) <= 10)
        {
            for (const SlogAt& slog : world->mSlogs)
            {
                if (!slog.mAsleep && slog.mY > from.mY + 20 && slog.mY < from.mY + 250 && std::abs(slog.mX - from.mX) < 700)
                {
                    return 20;
                }
            }
        }
        for (const ScrabAt& scrab : world->mScrabs)
        {
            // (AO: or on a ledge over it, which it comes down off after him: the Scrabanian Temple's door 8, up to the
            // lever of 6002 by the hoist at 6509, caught as he climbed by the one that had jumped down behind him)
            const bool overHead = !know->mNav.Input().mIsAe && scrab.mY < from.mY - 30 && from.mY - scrab.mY <= 150;
            // (AO: not a run-up that starts back at or past the Scrab, from where he is: that runs him into it. The
            // Scrabanian Temple's path 5, the Scrabs lured down off the ledge at 4586,1181: from under its hoist he ran back
            // to the jump from 4511 as one came down there, where the hoist was the way up, six times.)
            const bool atScrab = !know->mNav.Input().mIsAe && from.mX != abeX && scrab.mY - from.mY <= 30 && from.mY - scrab.mY <= 150 && (scrab.mX - abeX) * (scrab.mX - from.mX) <= 0;
            // (that one follows him along its ledge from far off: it was 2000 off as the way was worked out)
            if (!atScrab && !scrab.mPossessed && scrab.mHalf == from.mHalf && (std::abs(scrab.mY - from.mY) <= 30 || overHead) && std::abs(scrab.mX - from.mX) < (overHead ? 2500 : 700))
            {
                return 20;
            }
        }
        // (or with a Slig that shoots along his floor, or drops onto it from a spawner to do that: the walk to
        // the hoist and the climb are what its first shot catches him at. The Barracks' war room, the lever at
        // 912,1240: "Pull the lever from the right side, then run, jump and hoist to the upper level".)
        for (const SligAt& slig : world->mSligs)
        {
            // (not with that Slig between him and where the jump starts: Phleg's office, the one woken at 237
            // with him at 287 under the hoist, and the jump's run-up at 212)
            const bool between = std::abs(slig.mY - from.mY) <= 30 && (slig.mX - abeX) * (slig.mX - from.mX) <= 0;
            if (!between && slig.mShootsNow && !slig.mPossessed && !world->mInvisible && slig.mHalf == from.mHalf && slig.mY <= from.mY + 30 && slig.mY >= from.mY - 260 && std::abs(slig.mX - from.mX) < 450)
            {
                return 20;
            }
        }
        // (or with Fleeches awake and after him: the climb they would catch him on is the slow way. Unseen
        // nothing is after him.)
        for (const RockAt& f : world->mFleechesAwake)
        {
            if (!world->mInvisible && f.mHalf == from.mHalf && std::abs(f.mX - from.mX) <= 750 && std::abs(f.mY - from.mY) <= 260)
            {
                return 20;
            }
        }
        // (or with Paramites on his floor: two together run him down, faster than he runs, and the stop to
        // climb is where they get him. Measured in the Mudomo hub at 2137,460.)
        for (const ParamiteAt& para : world->mParamites)
        {
            // (unseen as well: the power runs out, and the climb is what there is no time for. The Mudomo
            // vaults' path 10.)
            // (AO: two together only, Domain::ParamitePack. One on its own backs off from him and is no matter to a
            // climb: with that rule the Paramonian Temple's path 4 went to and fro under the hoist of 2438,1760 for the
            // run-up to a jump, the one Paramite of that floor eating at 2263.)
            if (!para.mPossessed && !para.Hidden() && para.mHalf == from.mHalf && std::abs(para.mY - from.mY) <= 40 && std::abs(para.mX - from.mX) < 700 &&
                (know->mNav.Input().mIsAe || Domain::ParamitePack(know->mNav, *world, from.mX, from.mY, from.mHalf)))
            {
                return 20;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
