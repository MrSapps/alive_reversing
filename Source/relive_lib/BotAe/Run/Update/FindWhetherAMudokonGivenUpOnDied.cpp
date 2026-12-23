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
#include "../../Actions/Sligs/Hide.hpp"
#include "../../NavGraph.hpp"
#include "../../BombCycle.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../BotHelpers.hpp"
#include "../../World/NavGraphHelpers.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

#include "UpdateNotes.hpp"

namespace BotAe {

// AE, saving Mudokons: a Mudokon given up on that dies (by Fleeches, or off his screen in a fight of Mudokons) is no
// failure to go back from.
void Bot::FindWhetherAMudokonGivenUpOnDied(UpdateNotes& notes)
{
    // (AE, saving them: a Mudokon given up on that dies (by Fleeches let out in a secret left to them) is no failure:
    // going back for it led to the same each time, for good. The Mudanchee hub's Secret 13.)
    bool givenUpDied = false;
    if (mIsAe && SavesMudokons() && mWorld.mKilled > mLastKilled)
    {
        const s32 path = mAbe.mLevel * 1000 + mAbe.mPath;
        bool other = false;
        for (const Entity& e : mWorld.mEntities)
        {
            if (e.mKind != EntityKind::eMudokon || !e.mGone || mMudsAlivePath != path || mMudsAlive.count(e.mId) == 0)
            {
                continue;
            }
            // (FeeCo: not one that died as he was at its rescue, given up on or not: gone back for)
            const bool rescuing = mWorld.mFeeco && mTaskAction.rfind("Rescue Mudokon#" + std::to_string(e.mId) + " ", 0) == 0;
            const bool gaveUp = !rescuing && (mSecretsGivenUp.count({path, e.mId}) != 0 || mGoalsGivenUp.count({path, "Save Mudokon#" + std::to_string(e.mId)}) != 0);
            givenUpDied = givenUpDied || gaveUp;
            other = other || !gaveUp;
        }
        givenUpDied = givenUpDied && !other;
        if (givenUpDied)
        {
            Log("a Mudokon given up on died (killed " + std::to_string(mWorld.mKilled) + "): no going back for it");
        }
        // (the Brewery: nor one that died off his screen in the slapping of Mudokons (Listening, brain 4, or its work, not following
        // him), which goes on once he has left them, so going back led to the same: Zulag 6's five under the shower of
        // sw30, the full run's STUCK at 862,460. Taken as killed till they are led away after it.)
        bool fightDied = false;
        bool notFight = false;
        for (const auto& seen : mMudsSeen)
        {
            const Entity* e = mWorld.Find(seen.first);
            if (!mWorld.mBrewery || !e || (e->mLive && !e->mGone) || seen.second.mLastSeen == mAbe.mFrame)
            {
                continue;
            }
            const bool offScreen = seen.second.mX / 375 != mAbe.mX / 375 || (seen.second.mY - 5) / 260 != (mAbe.mY - 5) / 260;
            // (in it, or back at its work between the slaps: it is in brain 4 only while it answers one, and went
            // back to its scrubbing (2) or chiselling (1) in between. Zulag 6's last slap found it crouched in 2. Or in
            // brain 6 (Escape) for a frame: a portal opened anywhere (Abe's chant for #9000 at 8002) puts them all in it,
            // and one too far from it is back in 4 at once; the last one seen of #1002 was that. And
            // another upset Mudokon by it, the one that slapped it: seen as late or later, as the dead one's object is
            // marked dead a frame before it is destroyed and counted, while the others are seen on.)
            const s32 brain = seen.second.mState / 100;
            bool by = false;
            for (const auto& other : mMudsSeen)
            {
                by = by || (other.first != seen.first && other.second.mLastSeen >= seen.second.mLastSeen && other.second.mUpset && std::abs(other.second.mX - seen.second.mX) <= 60 && std::abs(other.second.mY - seen.second.mY) <= 10);
            }
            // (both upset: a worker shot by a Slig, or caught by a drill, next to a calm mate is not this, and is gone back for)
            const bool fight = offScreen && !seen.second.mFollowing && seen.second.mUpset && (brain == 4 || brain == 2 || brain == 1 || brain == 6) && by;
            fightDied = fightDied || fight;
            notFight = notFight || !fight;
            Log("  (a Mudokon gone: " + std::to_string(seen.first) + " last seen f=" + std::to_string(seen.second.mLastSeen) + " at " + std::to_string(seen.second.mX) + "," + std::to_string(seen.second.mY) + " state " + std::to_string(seen.second.mState) + (seen.second.mFollowing ? " following" : "") + (seen.second.mUpset ? " upset" : "") + (by ? " by another" : "") + (offScreen ? " off his screen" : "") + (fight ? ": a fight" : ": not a fight") + ")");
        }
        if (!givenUpDied && fightDied && !notFight)
        {
            givenUpDied = true;
            Log("a Mudokon died off his screen in a fight of Mudokons (killed " + std::to_string(mWorld.mKilled) + "): no going back for it");
        }
        // (the ones gone are counted now: not again with the next)
        for (auto it = mMudsSeen.begin(); it != mMudsSeen.end();)
        {
            const Entity* e = mWorld.Find(it->first);
            it = mWorld.mBrewery && (!e || !e->mLive || e->mGone) && it->second.mLastSeen != mAbe.mFrame ? mMudsSeen.erase(it) : std::next(it);
        }
    }

    notes.mGivenUpDied = givenUpDied;
}

} // namespace BotAe
