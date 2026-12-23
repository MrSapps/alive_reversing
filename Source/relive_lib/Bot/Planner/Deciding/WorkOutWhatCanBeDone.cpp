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

namespace Bot {

// Builds the domain (what exists and what each action does) and the actions he can use now (fills domain, actions).
std::optional<bool> Bot::BuildWhatCanBeDone(Replanning& re)
{
    BaseMap& map = re.mMap;
    const PathKnowledge*& know = re.mKnow;
    const s32& abeNode = re.mAbeNode;

    re.mDomain = BuildDomain(know, abeNode);
    Domain& domain = re.mDomain;
    StuckGoalsAgain(domain);
    re.mActions = UsableActions(map, domain);
    mRockReserveOn = false;
    return std::nullopt;
}

// Waits for the rocks held back for later to be put back (see RockReserve).
std::optional<bool> Bot::WaitForTheRockReserve(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;

    if (RockReserve(domain, actions))
    {
        mPilot.Start(Prim::Wait(10), mAbe);
        mPilotActive = true;
        mPilotForTask = false;
        return true;
    }
    return std::nullopt;
}

// AE: a Mudokon given up on is tried again when Mudokons were rescued on its screen.
std::optional<bool> Bot::TryAGivenUpMudokonAgainWhenOthersWereRescuedNearIt(Replanning& re)
{
    return std::nullopt;
}

// AO: rescues that failed with ways ruled out: those ways allowed again and the rescues tried once more before
// leaving.
std::optional<bool> Bot::TryTheFailedRescuesAgainBeforeLeaving(Replanning& re)
{
    BaseMap& map = re.mMap;
    const PathKnowledge*& know = re.mKnow;
    const s32& abeNode = re.mAbeNode;
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;

    // (AO, saving them: none left here that can be gone for, but some whose rescue was tried and failed, with ways of the path
    // ruled out: those ways allowed again and the rescues tried once more before the way out is gone for. RuptureFarms' path 15:
    // walk 5535->5510 of the 794 floor ruled out after 900 frames' wait for the drill of 5493..5517 while #11012 was fetched,
    // and #11005 beside it then had no way to it; left behind at the way out, killed 1 on all four seeds of sy3g1.)
    if (SavesMudokons() && mKnow && !mKnow->mBannedEdges.empty() && mGiveUpRetries[mAbe.mLevel * 1000 + mAbe.mPath] < kAoLeaveRetries &&
        (mGiveUpRetryFrame.count(mAbe.mLevel * 1000 + mAbe.mPath) == 0 || mAbe.mFrame > mGiveUpRetryFrame[mAbe.mLevel * 1000 + mAbe.mPath] + 5000))
    {
        const s32 here = mAbe.mLevel * 1000 + mAbe.mPath;
        bool anyGoable = false;
        const auto goable = [&](u32 id)
        {
            if (domain.mStart.Has({Key::Mud(id), 1}) || mSecretsGivenUp.count({here, id}) != 0)
            {
                return true;
            }
            const bool can = mGoalsGivenUp.count({here, "Save Mudokon#" + std::to_string(id)}) == 0 && Goap::Planner::Short(domain.mStart, {{Key::Mud(id), 1}}, actions) >= 0;
            anyGoable = anyGoable || can;
            return can;
        };
        const std::vector<u32> left = AoFailedRescuesLeft(mWorld, mFailedActions, goable);
        if (!anyGoable && !left.empty())
        {
            const s32 round = ++mGiveUpRetries[here];
            mGiveUpRetryFrame[here] = mAbe.mFrame;
            std::string ids;
            for (const u32 id : left)
            {
                const std::string tag = "Mudokon#" + std::to_string(id);
                ids += " " + tag;
                mGoalsGivenUp.erase({here, "Save " + tag});
                for (auto it = mFailedActions.begin(); it != mFailedActions.end();)
                {
                    const std::size_t at = it->first.find(tag);
                    const std::size_t end = at + tag.size();
                    const bool his = at != std::string::npos && (end >= it->first.size() || !std::isdigit(static_cast<unsigned char>(it->first[end])));
                    it = his ? mFailedActions.erase(it) : std::next(it);
                }
            }
            Log("the Mudokons left here had their rescues fail:" + ids + ": tried again before leaving, with the " + std::to_string(mKnow->mBannedEdges.size()) + " ways ruled out here allowed again (" +
                std::to_string(round) + " of " + std::to_string(kAoLeaveRetries) + ")");
            mKnow->mBannedEdges.clear();
            domain = BuildDomain(know, abeNode);
            StuckGoalsAgain(domain);
            actions = UsableActions(map, domain);
        }
    }
    return std::nullopt;
}

// AE: remember how many Mudokons are left on this path and the switches as they are, for a return later.
std::optional<bool> Bot::NoteHowManyMudokonsAreLeftHere(Replanning& re)
{
    return std::nullopt;
}

// AE, Barracks: a flying Slig was let out on his screen and the plan has one to take over: no Mudokon first (fills
// flierFirst).
std::optional<bool> Bot::LookForAFlyingSligLetOutOnHisScreen(Replanning& re)
{
    std::vector<Goap::Action>& actions = re.mActions;

    re.mFlierFirst = false;
    bool& flierFirst = re.mFlierFirst;
    return std::nullopt;
}

} // namespace Bot
