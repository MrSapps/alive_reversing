#include "../../../Domain.hpp"
#include "../../../Actions/TaskBase.hpp"
#include "../../../BeatWay.hpp"
#include "../../../FollowBelow.hpp"
#include "../../../FartFlight.hpp"
#include "../../../ZCrossing.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../DomainHelpers.hpp"

#include "Crossing.hpp"

namespace BotAe {

// Onto a floor a loose Scrab can get at him on (off one is fine): only unseen, or with a gate shut between them; the
// second way is made apart (other, both).
std::optional<CrossingVerdict> Domain::Builder::GoUnseenOrBehindAGateOntoAFloorALooseScrabReaches(Crossing& crossing)
{
    Ways& ways = *crossing.mWays;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const std::vector<AoScrabLift>& scrabLifts = *ways.mScrabLifts;
    const NavEdge& e = *crossing.mE;
    s32& condSwitch = crossing.mCondSwitch;
    s32& condValue = crossing.mCondValue;
    const bool& barrier = crossing.mBarrier;
    std::vector<Goap::Fact>& pre = crossing.mPre;

    // Onto a floor a loose Scrab can get at him on (off one is fine): only unseen, or with a gate shut
    // between them. And onto one that only a shut gate keeps a Scrab from: with that gate still shut, or unseen.
    std::vector<Goap::Fact>& other = crossing.mOther;
    crossing.mBoth = false;
    bool& both = crossing.mBoth;
    {
        const NavNode& from = nav.Nodes()[e.mFrom];
        const NavNode& to = nav.Nodes()[e.mTo];
        std::vector<Goap::Fact> keep;
        std::vector<Goap::Fact> shut;
        bool canShut = false;
        const bool toNow = ScrabReaches(nav, world, to.mX, to.mY, to.mHalf, false, &keep, &shut, &canShut);
        const bool fromNow = ScrabReaches(nav, world, from.mX, from.mY, from.mHalf, false);
        const auto fits = [&](const std::vector<Goap::Fact>& facts)
        {
            bool ok = !facts.empty();
            for (const Goap::Fact& f : facts)
            {
                ok = ok && !(barrier && f.mKey == Key::Switch(condSwitch) && f.mValue != condValue);
            }
            return ok;
        };
        // (AO: or with the Scrab sent away on the lift it stands on, AoScrabLifts: door 8's alcove at 4636, out of it
        // onto the lift's top with the Scrab on it)
        s32 liftZone = -1;
        for (const AoScrabLift& l : toNow && !fromNow ? scrabLifts : NoneOf<AoScrabLift>())
        {
            liftZone = l.mZone == ScrabZone(nav, e.mTo) ? l.mZone : liftZone;
        }
        // (AO has no going unseen: there the plain way stays, timed by ScrabWaryTask or run without a stop, the Scrabs'
        // nest's fall at 6559,698)
        const bool unseen = nav.Input().mIsAe;
        if (toNow && !fromNow && liftZone >= 0)
        {
            other = pre;
            if (unseen)
            {
                pre.push_back({Key::kInvisNow, 1});
            }
            other.push_back({Key::ScrabClear(liftZone), 1});
            both = true;
        }
        else if (toNow && !fromNow)
        {
            other = pre;
            if (unseen)
            {
                pre.push_back({Key::kInvisNow, 1});
            }
            keep.insert(keep.end(), shut.begin(), shut.end());
            both = canShut && fits(keep);
            // (AE, saving them: or with the Scrabs shut in behind a gate on that floor, PenZone)
            const s32 pen = both ? -1 : PenZone(e.mTo);
            if (pen >= 0)
            {
                keep = {{Key::ScrabClear(pen), 1}};
                both = true;
            }
            other.insert(other.end(), keep.begin(), keep.end());
        }
        else if (!toNow && !fromNow && !keep.empty())
        {
            other = pre;
            other.push_back({Key::kInvisNow, 1});
            if (fits(keep))
            {
                both = true;
                pre.insert(pre.end(), keep.begin(), keep.end());
            }
            else
            {
                pre = other;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
