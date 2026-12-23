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

// AE: in a path with orbs, invisibility is got and used at once when the step at hand wants him unseen; and levers
// one flying Slig is to pull one after the other: the one that lets another flying Slig out is pulled last.
std::optional<bool> Bot::PutTheLeverThatLetsAFlyingSligOutLast(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& best = re.mBest;

    // (in a path with orbs: got and used at once when the step at hand is the one that wants him unseen)
    if (!mInvisSaved)
    {
        for (std::size_t i = 0; i < best.mSteps.size(); i++)
        {
            const Goap::Action& a = actions[best.mSteps[i]];
            if (domain.mSteps[a.mTag].mKind == StepKind::eLogic)
            {
                continue;
            }
            if (std::find(a.mPre.begin(), a.mPre.end(), Goap::Fact{Key::kInvisNow, 1}) != a.mPre.end())
            {
                mInvisSaved = true;
                mInvisChantNow = true;
                mInvisChantSoon = true;
                mInvisAtOnce = true;
                mInvisCross = domain.mSteps[a.mTag].mKind == StepKind::eCross;
            }
            break;
        }
    }
    // Levers one flying Slig is to pull one after the other: the one that lets another flying Slig out last (it
    // comes out by that lever, and the one he flies is burst there with nothing more to do; pulled first, the
    // new one had it on its way to the next). The Barracks' path 14, the levers of 214 and 208: the
    // walkthrough's "pull the lever to ... release another flying Slig. Blow him and yourself up."
    {
        const auto lets = [&](s32 stepIdx)
        {
            for (const Goap::Fact& e : actions[stepIdx].mEffects)
            {
                for (const Entity& spawner : mWorld.mEntities)
                {
                    if (spawner.mKind == EntityKind::eFlierSpawner && spawner.mSwitch > 1 && e.mKey == Key::Switch(spawner.mSwitch))
                    {
                        return true;
                    }
                }
            }
            return false;
        };
        for (std::size_t i = 0; i + 1 < best.mSteps.size(); i++)
        {
            const DomainStep& a = domain.mSteps[actions[best.mSteps[i]].mTag];
            const DomainStep& b = domain.mSteps[actions[best.mSteps[i + 1]].mTag];
            // (but never past the burst by an orb, which is the end of it: Domain::Builder::Fliers)
            const Entity* bOther = b.mKind == StepKind::eFlierPull ? mWorld.Find(b.mOther) : nullptr;
            const bool bBurst = bOther && bOther->mKind == EntityKind::eSecurityOrb;
            if (a.mKind == StepKind::eFlierPull && b.mKind == StepKind::eFlierPull && a.mEntity == b.mEntity && lets(best.mSteps[i]) && !lets(best.mSteps[i + 1]) && !bBurst)
            {
                std::swap(best.mSteps[i], best.mSteps[i + 1]);
            }
        }
        // (AE, saving them, the Barracks: a lever of his own that lets a flying Slig out, pulled after the other levers of
        // his own that come straight after it, so that it is out only once he is on the way to take it over. The
        // Barracks' path 14: with the lever of 210 before the one of 208 at 1537, the flying Slig it let out was after
        // him there, and he hid from it in the invisible zone at 1662 for good.)
        if (IsAe() && SavesMudokons() && mWorld.mBarracks)
        {
            for (std::size_t i = 0; i + 1 < best.mSteps.size(); i++)
            {
                if (domain.mSteps[actions[best.mSteps[i]].mTag].mKind != StepKind::eUse || !lets(best.mSteps[i]))
                {
                    continue;
                }
                std::size_t j = i;
                while (j + 1 < best.mSteps.size() && domain.mSteps[actions[best.mSteps[j + 1]].mTag].mKind == StepKind::eUse && !lets(best.mSteps[j + 1]))
                {
                    j++;
                }
                if (j > i)
                {
                    Log("the lever that lets the flying Slig out, " + actions[best.mSteps[i]].mName + ", after the " + std::to_string(j - i) + " of his own that come after it");
                    std::rotate(best.mSteps.begin() + static_cast<std::ptrdiff_t>(i), best.mSteps.begin() + static_cast<std::ptrdiff_t>(i) + 1, best.mSteps.begin() + static_cast<std::ptrdiff_t>(j) + 1);
                    i = j;
                }
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
