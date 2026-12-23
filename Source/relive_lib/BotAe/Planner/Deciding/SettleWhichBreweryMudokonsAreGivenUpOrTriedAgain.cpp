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

// AE, Brewery: the first path's two angry workers are left once their rescue is spent (out by the way a run to the
// ending takes); where none is left to go for but some could be with the rules eased, a few more tries (every 5,000
// frames at most) before the way out.
std::optional<bool> Bot::SettleWhichBreweryMudokonsAreGivenUpOrTriedAgain(Replanning& re)
{
    BaseMap& map = re.mMap;
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;

    // (AE, saving them, the Brewery: Zulag 1's two angry workers, once their rescue is spent (GiveUpZulagOne), are left, and
    // the path is got out of as a run to the ending does it, by the Glukkon to the exit. Their rescue needs the guide's three
    // Glukkons, the lift and a Slig at the lever of 157; planned for with no bound, they had him die hundreds of times and end
    // STUCK in the path.)
    const bool zulagOneForNow = mZulagOneGivenUp && mIsAe && SavesMudokons() && mWorld.mBrewery && mAbe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && mAbe.mPath == 1;
    if (zulagOneForNow)
    {
        bool first = false;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind == EntityKind::eMudokon && !e.mGone)
            {
                first = mGoalsGivenUp.insert({mAbe.mLevel * 1000 + mAbe.mPath, "Save Mudokon#" + std::to_string(e.mId)}).second || first;
            }
        }
        if (first && !mZulagOneSaid)
        {
            mZulagOneSaid = true;
            Log("Zulag 1: its Mudokons are left for now, out by the way a run to the ending takes");
        }
    }
    // (AE, saving them, the Brewery: none left here that can be gone for, given up on or their rescues ruled out, but some
    // that could be with those allowed again: tried again, a few times over, before the way out is gone for. The way out
    // shuts the hub door on them: each rescue failure was a Mudokon lost. Zulag 4's path 19: the rescues of the three cured
    // ones failed twice each on twenty presses, and he turned the exit wheel.)
    // (a round at most every 5,000 frames: rounds one after another as a crossing fails use them all up for nothing)
    if (mIsAe && SavesMudokons() && mWorld.mBrewery && !zulagOneForNow && mGiveUpRetries[mAbe.mLevel * 1000 + mAbe.mPath] < 3 &&
        (mGiveUpRetryFrame.count(mAbe.mLevel * 1000 + mAbe.mPath) == 0 || mAbe.mFrame > mGiveUpRetryFrame[mAbe.mLevel * 1000 + mAbe.mPath] + 5000))
    {
        const s32 here = mAbe.mLevel * 1000 + mAbe.mPath;
        bool goable = false;
        std::vector<u32> blocked;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind != EntityKind::eMudokon || e.mGone || e.mRingGiver || mWorld.CantCure(e) || mSecretsGivenUp.count({here, e.mId}) != 0 || domain.mStart.Has({Key::Mud(e.mId), 1}))
            {
                continue;
            }
            const std::vector<Goap::Fact> goal{{Key::Mud(e.mId), 1}};
            const bool givenUp = mGoalsGivenUp.count({here, "Save Mudokon#" + std::to_string(e.mId)}) != 0;
            if (!givenUp && Goap::Planner::Short(domain.mStart, goal, actions) >= 0)
            {
                goable = true;
                break;
            }
            if (Goap::Planner::Short(domain.mStart, goal, domain.mActions) >= 0)
            {
                blocked.push_back(e.mId);
            }
        }
        if (!goable && !blocked.empty())
        {
            const s32 round = ++mGiveUpRetries[here];
            mGiveUpRetryFrame[here] = mAbe.mFrame;
            std::string ids;
            for (const u32 id : blocked)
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
            Log("the Mudokons left here were all given up on or their rescues ruled out:" + ids + ": tried again before leaving (" + std::to_string(round) + " of 3)");
            actions = UsableActions(map, domain);
        }
    }
    return std::nullopt;
}

} // namespace BotAe
