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

// Out of a path with a bag of bones he has none of, with them where that can be had.
std::optional<bool> Bot::LookForABagOfBonesWayOut(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const bool& keptOn = re.mKeptOn;

    // Is there a way out as things stand? Then nothing is done to a Mudokon that would leave none: some are
    // needed where they are (to turn a wheel, or because only rescuing them opens the door)
    // (out of a path with a bag of bones he has none of, with them where that can be had: a bag by a way out
    // is for what is behind it, and there is no coming back for it. Feeco's lobby: "Hit the Bone Sack and pick up
    // the bones. Enter the door.", and four Slogs behind the door.)
    Goap::Plan& withBones = re.mWithBones;
    for (const Entity& bag : mWorld.mEntities)
    {
        if (!keptOn && !withBones.mFound && bag.mKind == EntityKind::eRockSack && bag.mInputs[1] == 3 && !bag.mGone && mWorld.mRocks == 0)
        {
            withBones = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}, {Key::kRocks, bag.mInputs[0] > 0 ? bag.mInputs[0] : 5}}, actions);
        }
    }
    return std::nullopt;
}

// With the beast he rides about in this path: out on it if there is a way.
std::optional<bool> Bot::LookForAWayOutRiding(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const bool& keptOn = re.mKeptOn;

    // (with the beast he rides about in this path, or on it: out on it if there is a way, it is wanted further on.
    // Scrabania's path 4: left eating honey, he went on foot to path 6, whose way on is only ridden, and back by its
    // well, over and over. "Run to the left right past the Elum. The bees will swarm him until he loses his appetite.
    // Now he will follow you.")
    Goap::Plan& rideOut = re.mRideOut;
    if (!keptOn && mKnow && mWorld.mMount.mLive && (mWorld.mMount.mRidden || mWorld.mMount.mPath == mKnow->mNav.Input().mPath))
    {
        rideOut = Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}, {Key::kRodeOut, 1}}, actions);
        // (only on, to a path nearer the level's end or not been in: back the way he came with it is no way out of
        // its own. Scrabania's path 2: ridden back to path 1 and in again, over and over.)
        for (const s32 k : rideOut.mFound ? rideOut.mSteps : std::vector<s32>{})
        {
            const DomainStep& st = domain.mSteps[actions[k].mTag];
            if (st.mKind == StepKind::eExit && st.mEdge >= 0)
            {
                const NavFeature& f = mKnow->mNav.Input().mFeatures[mKnow->mNav.Exits()[st.mEdge].mFeature];
                // (nor the menu: Scrabania's paths 1 and 9 have ways out tagged as going there)
                std::set<s32> beenIn{static_cast<s32>(EReliveLevelIds::eMenu)};
                for (const auto& visited : mVisitedPaths)
                {
                    if (visited.first != mAbe.mLevel)
                    {
                        beenIn.insert(visited.first);
                    }
                }
                const s32 here = mLevel.DistanceOn(mAbe.mPath, beenIn);
                const s32 there = mLevel.DistanceOn(f.mDestPath, beenIn);
                const bool on = f.mDestLevel >= 0 && f.mDestLevel != mAbe.mLevel ? beenIn.count(f.mDestLevel) == 0
                                                                                  : (there >= 0 && (here < 0 || there < here)) || (there < 0 && mVisitedPaths.count({mAbe.mLevel, f.mDestPath}) == 0);
                if (!on)
                {
                    rideOut = Goap::Plan{};
                    break;
                }
            }
        }
    }
    return std::nullopt;
}

// With no way out on the beast yet: look into what is on foot first (fills lookFirst).
std::optional<bool> Bot::DecideToLookRoundBeforeLeavingWithTheBeast(Replanning& re)
{
    Goap::Plan& rideOut = re.mRideOut;

    // (and with no way out on it as things stand, not out without it either while there is what to look into first: what
    // is done here on foot may be what lets it on. Scrabania's path 6, ridden into: down its well back to path 4 over
    // and over, where the guide goes on foot to the right for a ring and Sligs, and comes back for the beast.)
    const bool withMount = mKnow && mWorld.mMount.mLive && (mWorld.mMount.mRidden || mWorld.mMount.mPath == mKnow->mNav.Input().mPath);
    // (AO: not for a beast on a background floor, at half size: nothing is ridden from there, and what is looked into on foot
    // first can take him where the way out no longer is. Paramonia's path 9, come in riding on the ledge of 245..323,266:
    // off it to look round, down the well to 1321, and the Slig of the ledge to be taken over from it was left behind.)
    const bool mountOnHalf = !mIsAe && withMount && mKnow->mNav.NodeAt(mWorld.mMount.mX, mWorld.mMount.mY, false, 8) < 0 && mKnow->mNav.NodeAt(mWorld.mMount.mX, mWorld.mMount.mY, true, 8) >= 0;
    re.mLookFirst = withMount && !mountOnHalf && !rideOut.mFound && mLookedForMount.count(mAbe.mLevel * 1000 + mAbe.mPath) == 0;
    return std::nullopt;
}

// AO: where the game ends comes before any way out.
std::optional<bool> Bot::LookForTheEndOfTheGame(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    const bool& keptOn = re.mKeptOn;

    // (AO: where the game ends, that before any way out: the Boardroom's only door goes back the way he came)
    re.mEndGame = mIsAe || keptOn ? Goap::Plan{} : Goap::Planner::Find(domain.mStart, {{Key::kGameEnded, 1}}, actions);
    return std::nullopt;
}

// Picks the way out: end the game, riding, bones, side trip, or none (fills leave, wayOut).
std::optional<bool> Bot::ChooseTheWayOut(Replanning& re)
{
    Domain& domain = re.mDomain;
    std::vector<Goap::Action>& actions = re.mActions;
    Goap::Plan& withBones = re.mWithBones;
    Goap::Plan& rideOut = re.mRideOut;
    const bool& lookFirst = re.mLookFirst;
    const Goap::Plan& endGame = re.mEndGame;
    Goap::Plan& sideTrip = re.mSideTrip;
    const bool& keptOn = re.mKeptOn;

    re.mLeave = keptOn || lookFirst ? Goap::Plan{} : endGame.mFound ? endGame : rideOut.mFound ? rideOut : withBones.mFound ? withBones : sideTrip.mFound ? sideTrip : Goap::Planner::Find(domain.mStart, {{Key::kExited, 1}}, actions);
    const Goap::Plan& leave = re.mLeave;
    re.mWayOut = leave.mFound;
    return std::nullopt;
}

// No way out as things stand: look for one with Sligs taken over from a floor of the other size.
std::optional<bool> Bot::TryTheWayOutWithSligsTakenOverFromOtherScales(Replanning& re)
{
    BaseMap& map = re.mMap;
    const PathKnowledge*& know = re.mKnow;
    const s32& abeNode = re.mAbeNode;
    const bool& wayOut = re.mWayOut;
    const bool& keptOn = re.mKeptOn;

    // No way out as things stand, and there is one with Sligs taken over from a floor of the other scale: that is
    // how this path is gone through. Found here, before anything is explored: Scrabania's path 1, where the Slig of
    // the floor under the bell is to be armed a bomb for before he goes up to the bell, and where an exploration up
    // there was a trap. (Only then: offered where there is a way without, it changes the plans of the AE run.)
    if (!keptOn && !wayOut && mKnow && !mKnow->mAcrossScales)
    {
        mKnow->mAcrossScales = true;
        mWorld.mTakeOverAcross = true;
        const Domain across = BuildDomain(know, abeNode);
        if (Goap::Planner::Find(across.mStart, {{Key::kExited, 1}}, UsableActions(map, across)).mFound)
        {
            Log("a way out with Sligs taken over from the other scale: so through this path");
            return ThinkAgain();
        }
        mKnow->mAcrossScales = false;
        mWorld.mTakeOverAcross = false;
    }
    return std::nullopt;
}

// AE: no way out after Abe was killed into giving something up: look for one with a lift called back by its lever.
std::optional<bool> Bot::TryTheWayOutWithLiftsCalledBack(Replanning& re)
{
    BaseMap& map = re.mMap;
    const PathKnowledge*& know = re.mKnow;
    const s32& abeNode = re.mAbeNode;
    Domain& domain = re.mDomain;
    const bool& wayOut = re.mWayOut;
    const bool& keptOn = re.mKeptOn;

    // AE: no way out as things stand, after Abe has been killed into giving something up here, and there is one with a lift
    // that is away called back with the lever of its mover (off and on again): that way. Zulag 10 (Brewery path 10), the lift
    // at 1962: sent back up by a rewind (the mover's speed is restored as it was), its switch 74 still on, the walk onto it at
    // 1987,1500 wanted it brought back, and only the wheels' Mudokon was known to work its lever: the hoist at 2287 tried
    // until it was the end. (Only then: offered sooner, it changes the plans of the AE run, which got by without it.)
    // (AE, saving them: and with Mudokons of this path still to rescue, killed or not. Bonewerkz' path 3 after Secret 24,
    // done with no death: lift 6 left at the top (sw5 on), its stop at 1946,379 wanted for #13005/#13009/#13010, and the
    // run stuck at 1933,439; given up after deaths at the secret's hop, the same lever call got him there.)
    bool mudsLeft = false;
    for (const DomainStep& step : mIsAe && SavesMudokons() ? domain.mSteps : NoneOf<DomainStep>())
    {
        mudsLeft = mudsLeft || step.mKind == StepKind::eRescue;
    }
    if (mIsAe && !keptOn && !wayOut && mKnow && (mKnow->mDeathGiveUp || mudsLeft) && !mKnow->mCallLifts)
    {
        mKnow->mCallLifts = true;
        mWorld.mCallLifts = true;
        const Domain calls = BuildDomain(know, abeNode);
        const std::vector<Goap::Action> callActions = UsableActions(map, calls);
        const Goap::Plan callOut = Goap::Planner::Find(calls.mStart, {{Key::kExited, 1}}, callActions);
        bool leverCall = false;
        for (const s32 a : callOut.mFound ? callOut.mSteps : std::vector<s32>{})
        {
            const DomainStep& step = calls.mSteps[callActions[static_cast<std::size_t>(a)].mTag];
            const Entity* lever = step.mKind == StepKind::eLiftCall ? mWorld.Find(step.mEntity) : nullptr;
            leverCall = leverCall || (lever && lever->mKind == EntityKind::eLever);
        }
        if (leverCall)
        {
            Log("a way out with a lift away called back with its lever: so through this path");
            return ThinkAgain();
        }
        mKnow->mCallLifts = false;
        mWorld.mCallLifts = false;
    }
    return std::nullopt;
}

} // namespace BotAe
