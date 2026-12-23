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
#include "../../../data_conversion/relive_tlvs.hpp"


namespace BotAe {

// (and one that stands with a hand on its floor, near it: the hands are picked by where they are as the domain is
// built, and another may be picked next time. Zulag 10's three of 1587..1737,1180: #16005, led on first, followed him
// to the lift and was left there ("goal cells 0"); the next domain's hands were #16005 and #16004, so #16003 was "no
// longer wanted as it is" and saved, then #16004, and the wheels had no hands, nec/smg35. The walkthrough: "For the
// last 3, you have to take them right to the wheels first and Work them all at once".)
bool Bot::WithHand(const Goap::Fact& hand, const Goap::Fact& goal)
{
    const Entity* h = hand.mKey > Key::Mud(0) && hand.mValue == 0 ? mWorld.Find(hand.mKey - Key::Mud(0)) : nullptr;
    const Entity* g = goal.mKey > Key::Mud(0) ? mWorld.Find(goal.mKey - Key::Mud(0)) : nullptr;
    return h && g && h != g && h->mKind == EntityKind::eMudokon && g->mKind == EntityKind::eMudokon && !h->mGone && !g->mGone && h->mHalf == g->mHalf &&
           std::abs((h->mLive ? h->mLiveY : h->mY2) - (g->mLive ? g->mLiveY : g->mY2)) <= 10 && std::abs((h->mLive ? h->mLiveX : h->CentreX()) - (g->mLive ? g->mLiveX : g->CentreX())) <= 250;
}

// Whether a Mudokon is kept as it is for a switch that a way out of the path needs
bool Bot::HandForExit(const Domain& domain, const Goap::Fact& goal)
{
// (AE, saving them, the Brewery: a hand of the wheels whose switch a way out of the path needs, while that switch is
// still off, is kept as it is whatever else seems to give that switch: by all of the path's actions, kept out of the
// plan or not. Zulag 10: the only way out is door 2037,1180, which needs sw205, the wheels of SwitchLogic#15009,
// worked with #16003 and #16004, or with #16005 and #11000 with sw62 off, whose Lever#4000 is under its own drill
// ("the drill leaves no time to get through"). #16003 and #16004 were saved first, the wheels could no longer be
// worked, STUCK at 512,880, nec/smg33. The walkthrough: "take them right to the wheels first and Work them all at
// once, then bring them back down the lift and right to the bird portal".)
    const bool brewHands = mIsAe && SavesMudokons() && mWorld.mBrewery;
    const Goap::Fact asItIs{goal.mKey, 0};
    for (const Goap::Action& a : brewHands ? domain.mActions : NoneOf<Goap::Action>())
    {
        // (not its own rescue, which may set a switch too)
        bool hand = std::find(a.mPre.begin(), a.mPre.end(), asItIs) != a.mPre.end();
        for (const Goap::Fact& p : hand || a.mName.rfind("Work together ", 0) != 0 ? NoneOf<Goap::Fact>() : a.mPre)
        {
            hand = hand || WithHand(p, goal);
        }
        if (!hand || std::find(a.mEffects.begin(), a.mEffects.end(), goal) != a.mEffects.end())
        {
            continue;
        }
        for (const Goap::Fact& e : a.mEffects)
        {
            if (e.mKey < Key::Switch(2) || e.mKey >= Key::Switch(1000) || e.mValue != 1 || domain.mStart.Has(e))
            {
                continue;
            }
            for (const Goap::Action& x : domain.mActions)
            {
                if (domain.mSteps[x.mTag].mKind == StepKind::eExit && std::find(x.mPre.begin(), x.mPre.end(), e) != x.mPre.end())
                {
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace BotAe
