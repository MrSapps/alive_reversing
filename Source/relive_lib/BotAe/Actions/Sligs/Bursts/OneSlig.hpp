#pragma once

#include "../../../Planner/DomainHelpers.hpp"
#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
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
#include "../../../Planner/DomainHelpers.hpp"
#include "GuessCost.hpp"
#include "Bursts.hpp"

namespace BotAe {

// What a part of OfferEachSligTakenOverAndBurst says: nothing (the next part looks), or the end of this edge, or of all of them
enum class OneSligVerdict
{
    eSkipThisSlig,   // what is left of this edge is not looked at (a `continue`)
    eStopTheSligs,   // no edge after this one is looked at (a `break`)
};

// One Slig being offered: what the parts of OfferEachSligTakenOverAndBurst find out about it, in turn.
struct Domain::Builder::OneSlig final
{
    Bursts* mBursts;   // which Slig the offers are for
    const Entity* mSlig;   // the Slig

    bool mMade{};   // a Slig a spawner has made, there now (made by LureTheSligOfAKennelOutAndSkipThoseNotToBeTakenOver)
    s32 mSx{};   // where it is, across (made by LureTheSligOfAKennelOutAndSkipThoseNotToBeTakenOver)
    s32 mSy{};   // where it is, down (made by LureTheSligOfAKennelOutAndSkipThoseNotToBeTakenOver)
    s32 mCam{};   // the screen it is on (made by LureTheSligOfAKennelOutAndSkipThoseNotToBeTakenOver)
    SparesFn mSpares{};   // which Sligs of its screen spare a Slig taken over (made by FindTheSligsOnItsScreenThatWouldShootTheOneTakenOver)
    bool mAlone{};   // no other Slig of its floor and screen would shoot it (made by FindTheSligsOnItsScreenThatWouldShootTheOneTakenOver)
    std::vector<Goap::Fact> mOffFloorMates{};   // its screen's Sligs on a floor under it, that shoot it only as it comes down (made by FindTheSligsOnItsScreenThatWouldShootTheOneTakenOver)
    bool mOnlyOffFloor{};   // those are the only mates it has (made by FindTheSligsOnItsScreenThatWouldShootTheOneTakenOver)
    const Entity* mScreenMate{};   // FeeCo: the other Slig of its screen (made by FindTheMateOfAPairOnItsScreen)
    u32 mPair{};   // the other Slig of a pair, 0 for none (made by FindTheMateOfAPairOnItsScreen)
    std::vector<const Entity*> mZOthers{};   // the other Sligs of the chain (made by FindTheChainOfSligsInTheBackgroundThatShootFromACover)
    bool mZChain{};   // the Slig is one of a chain of Sligs in the background (made by FindTheChainOfSligsInTheBackgroundThatShootFromACover)
    bool mZLone{};   // it is alone in the background and shoots into the foreground (made by FindIfALoneSligInTheBackgroundShootsIntoTheForeground)
    std::vector<Goap::Fact> mOrbs{};   // the facts of the security orbs of its screen (made by LureTheSligOffItsScreenFromALedgeOverItsFloorUnderAClawInAo)
    bool mLured{};   // a lure of it off its screen is offered (made by LureTheSligOffItsScreenFromALedgeOverItsFloorUnderAClawInAo)
    bool mOtherScale{};   // it may be chanted at from the other scale too (made by WorkOutIfTheOtherScaleOrASwapOfFloorsDoes)
    SwapSpot mSwap{};   // the floors swapped with it (made by WorkOutIfTheOtherScaleOrASwapOfFloorsDoes)
    bool mSwaps{};   // floors are swapped with it (made by WorkOutIfTheOtherScaleOrASwapOfFloorsDoes)
    bool mSwapped{};   // it is down on the floor it comes down on (made by WorkOutIfTheOtherScaleOrASwapOfFloorsDoes)
    GuessCost mGuessCost{};   // the cost a guessed mate adds to every offer made for the Slig, when it goes out of the loop
};

} // namespace BotAe
