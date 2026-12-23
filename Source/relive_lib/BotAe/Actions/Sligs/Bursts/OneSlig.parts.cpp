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

#include "OneSlig.hpp"

namespace BotAe {

// Only the Slig asked for; one a spawner has made counts as any other; one shut in a kennel is lured out; one gone,
// in a kennel or dead already is skipped. Where it is: its place and screen.
std::optional<OneSligVerdict> Domain::Builder::LureTheSligOfAKennelOutAndSkipThoseNotToBeTakenOver(OneSlig& one)
{
    Bursts& bursts = *one.mBursts;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const u32& onlySlig = bursts.mOnlySlig;
    const Entity& slig = *one.mSlig;

    if (onlySlig != 0 && slig.mId != onlySlig)
    {
        return OneSligVerdict::eSkipThisSlig;
    }
    // (AO: one a spawner has made, there now: as any other. Zulag 3's path 7, the Slig the lever of 74 sends down on the
    // lift at 415: "OOPS! A Slig is on that elevator! ... chant and possess the Slig", taken over as it comes down.)
    one.mMade = !nav.Input().mIsAe && slig.mSwitch > 1 && slig.mLive && world.Switch(slig.mSwitch) != 0;
    const bool& made = one.mMade;
    if (slig.mKind == EntityKind::eSlig && !slig.mGone && slig.mSwitch > 1 && !made && !d.mStart.Has({Key::Mud(slig.mId), 2}))
    {
        KennelLure(slig);
    }
    if (slig.mKind != EntityKind::eSlig || slig.mGone || (slig.mSwitch > 1 && !made) || d.mStart.Has({Key::Mud(slig.mId), 2}))
    {
        return OneSligVerdict::eSkipThisSlig;
    }
    one.mSx = slig.mLive ? slig.mLiveX : slig.CentreX();
    const s32& sx = one.mSx;
    one.mSy = slig.mLive ? slig.mLiveY : slig.mY2;
    const s32& sy = one.mSy;
    one.mCam = nav.CameraOf(sx, sy - 5);
    return std::nullopt;
}

// Two Sligs on a screen: the other shoots the one taken over and is taken over next (AO, and FeeCo's lobby): the
// pair, if there are no more than two.
std::optional<OneSligVerdict> Domain::Builder::FindTheMateOfAPairOnItsScreen(OneSlig& one)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const s32& cam = one.mCam;
    bool& alone = one.mAlone;

    // (AO: two on a screen, the other shoots the one taken over, and is taken over next: "possess a Slig. When he gets
    // shot, possess the other and kill him", Zulag 3's Door #3, path 9's Sligs of 355 and 403 by the lever of 305)
    // (AE, saving them, in FeeCo as well: the lobby's Secret 26, "possess both Sligs from up here", the one taken over
    // first shot by the other. Measured from 1562,360 with both on 460.)
    one.mScreenMate = FeecoScreenMate(nav, world, mSaves, slig);
    const Entity*& screenMate = one.mScreenMate;
    one.mPair = 0;
    u32& pair = one.mPair;
    if (!alone && (!nav.Input().mIsAe || screenMate))
    {
        s32 others = 0;
        for (const Entity& other : world.mEntities)
        {
            if (other.mId != slig.mId && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf &&
                nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) == cam && !d.mStart.Has({Key::Mud(other.mId), 2}))
            {
                others++;
                pair = other.mId;
            }
        }
        pair = others == 1 && slig.mId < pair ? pair : 0;
        // (AO, saving them: not a pair with a Mudokon between them, AoPairShotCrossesMud: not taken over at all while both
        // are there; one is rid of another way first (a trap door, SligDrop). The guide: "whenever a Slig is possessed in
        // view of another Slig there will be some gunfire and we don't want our friend to eat a bullet. Eliminate one of
        // the Sligs by pulling the lever and dropping him through the trap door.")
        const Entity* mate = pair != 0 ? world.Find(pair) : nullptr;
        if (!nav.Input().mIsAe && nav.Input().mSaves && mate && AoPairShotCrossesMud(world, slig, *mate))
        {
            return OneSligVerdict::eSkipThisSlig;
        }
    }
    return std::nullopt;
}

// AE, the Barracks: Sligs in the background, two or more on a screen, taken over one at a time from a cover, the
// nearest first.
std::optional<OneSligVerdict> Domain::Builder::FindTheChainOfSligsInTheBackgroundThatShootFromACover(OneSlig& one)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const s32& cam = one.mCam;
    bool& alone = one.mAlone;
    u32& pair = one.mPair;

    // (AE, saving them, the Barracks: Sligs in the background, two or more on a screen: taken over one at a time from
    // a cover he stands in, where they can't shoot him as he chants, the nearest first (Abe::FindObjectToPossess takes
    // the nearest), each burst before the next. Block 1, path 10's first screen: the two of 1933..1959,339 and
    // 2102..2154,399 over the boom machine, never both looking away for the 80 frames out from under it and up.)
    std::vector<const Entity*>& zOthers = one.mZOthers;
    one.mZChain = false;
    bool& zChain = one.mZChain;
    if (!alone && pair == 0 && nav.Input().mIsAe && mSaves && world.mBarracks && slig.mHalf)
    {
        const SligAt* self = LiveSligAt(world, slig);
        zChain = self && self->mZShoot && !self->mPossessed && !self->mAsleep;
        for (const Entity& other : world.mEntities)
        {
            if (zChain && other.mId != slig.mId && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf &&
                nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) == cam && !d.mStart.Has({Key::Mud(other.mId), 2}))
            {
                const SligAt* live = LiveSligAt(world, other);
                zChain = live && live->mZShoot && !live->mPossessed && !live->mAsleep;
                zOthers.push_back(&other);
            }
        }
    }
    return std::nullopt;
}

// AO: skip a Slig whose sleeping mate has a Mudokon between them (its chant wakes it); where the only mates are on
// other floors it counts as alone; with mates and no way to take them on, skip it.
std::optional<OneSligVerdict> Domain::Builder::DecideWhetherTheSligsMatesLeaveItAloneOrSkipIt(OneSlig& one)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const s32& cam = one.mCam;
    bool& alone = one.mAlone;
    std::vector<Goap::Fact>& offFloorMates = one.mOffFloorMates;
    bool& onlyOffFloor = one.mOnlyOffFloor;
    u32& pair = one.mPair;
    bool& zChain = one.mZChain;

    // (AO, saving them: nor one with another asleep of its floor and screen and a Mudokon between where they are, AoMudBetween:
    // the chant wakes the sleeper, and a Slig taken over in its sight draws its fire. The Rupture Farms return's
    // path 16: Slig#10016 asleep at 3587,1276 taken over and burst from 3562,1174, Slig#10002 asleep at 3412 woke, and #10005 at
    // 3462 between them was killed four times out of four.)
    bool crossfire = false;
    for (const Entity& other : !nav.Input().mIsAe && mSaves ? world.mEntities : NoneOf<Entity>())
    {
        crossfire = crossfire || (other.mId != slig.mId && other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf == slig.mHalf &&
                                  !d.mStart.Has({Key::Mud(other.mId), 2}) && nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) == cam &&
                                  other.mState == 1 && AoMudBetween(world, slig, other));
    }
    if (crossfire)
    {
        return OneSligVerdict::eSkipThisSlig;
    }
    if (!alone && pair == 0 && !zChain && !offFloorMates.empty() && onlyOffFloor)
    {
        alone = true;
    }
    else
    {
        offFloorMates.clear();
    }
    if (!alone && pair == 0 && !zChain)
    {
        return OneSligVerdict::eSkipThisSlig;
    }
    return std::nullopt;
}

// AO: one alone in the background that shoots into the foreground is taken over from a cover in the foreground
// (zLone).
std::optional<OneSligVerdict> Domain::Builder::FindIfALoneSligInTheBackgroundShootsIntoTheForeground(OneSlig& one)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const Entity& slig = *one.mSlig;
    bool& alone = one.mAlone;
    u32& pair = one.mPair;

    // (AO, saving them: one alone in the background that shoots into the foreground, taken over from a cover in the
    // foreground, where its shots can't get him as he chants (the chant takes one of either scale: Abe::FindObjectToPossess).
    // The guide, RuptureFarms: "Before you crouch and roll under the wall you had better chant and explode that tiny Slig
    // in the background". Without, the rescues past the wall waited by the cover for its back to be turned long enough,
    // "too many steps" four times, a36.)
    const SligAt* zSelf = !nav.Input().mIsAe && mSaves && alone && pair == 0 && slig.mHalf ? LiveSligAt(world, slig) : nullptr;
    // (and one not seen now, its screen not loaded, as the map has it: a lead that wants it gone is planned from other screens too. The Rupture Farms
    // return's path 18: #10022's rescue is planned from the other side of the level, where Slig#10005 is not loaded.)
    one.mZLone = (zSelf && zSelf->mZShoot && !zSelf->mPossessed && !zSelf->mAsleep) ||
                       (!nav.Input().mIsAe && mSaves && alone && pair == 0 && slig.mHalf && !slig.mLive && slig.mInputs[7] == 1 && slig.mState != 1 && LiveSligAt(world, slig) == nullptr);
    return std::nullopt;
}

// Whether the chant may take it from the other scale, and (AO) whether floors are swapped with it: hung under a
// ledge's end until it walks off, then up onto it.
std::optional<OneSligVerdict> Domain::Builder::WorkOutIfTheOtherScaleOrASwapOfFloorsDoes(OneSlig& one)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const s32& cam = one.mCam;
    u32& pair = one.mPair;
    bool& zChain = one.mZChain;
    const bool& zLone = one.mZLone;

    // (from the other scale too, only where there is no cell of its own scale on its screen to do it from, and no
    // Slig of the other scale there for the chant to go to first: the chant takes one of either
    // (Abe::FindObjectToPossess; AE's would sooner have one of his scale). Scrabania's path 1: "You are now in the
    // background and can possess the Slig in the foreground".)
    one.mOtherScale = world.mTakeOverAcross || zChain || zLone;
    bool& otherScale = one.mOtherScale;
    for (const Entity& other : world.mEntities)
    {
        otherScale = otherScale && !(other.mKind == EntityKind::eSlig && !other.mGone && other.mSwitch <= 1 && other.mHalf != slig.mHalf &&
                                     nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) == cam);
    }
    // (AO, saving them: floors swapped with one that comes after him, SwapSpotOf: hung under the end of its ledge until it has
    // walked off it onto the floor below, which it can't come back up from, and up onto the ledge, where it is taken over
    // from. The Rupture Farms return's path 15, Slig#11006 on the ledge of 694: "jump to the left to avoid the Slig. Run to
    // the right and jump to the ledge where the Slig used to be. Now that you switched places go ahead and possess him".)
    // (one action with the take-over, DomainStep::mSwap: between the two the floor it is down on is no place for anything
    // else of the plan, and he is taken to be where the jump starts from, which is one region with the ledge's end)
    SwapSpot& swap = one.mSwap;
    one.mSwaps = !nav.Input().mIsAe && mSaves && pair == 0 && SwapSpotOf(nav, world, slig, swap) &&
                       d.mRegions[nav.Edges()[static_cast<std::size_t>(swap.mEdge)].mFrom] == d.mRegions[swap.mTop];
    const bool& swaps = one.mSwaps;
    // (down there now: seen on a floor it comes down on)
    one.mSwapped = false;
    bool& swapped = one.mSwapped;
    for (const SligAt& at : swaps ? world.mSligs : NoneOf<SligAt>())
    {
        swapped = swapped || (at.mId == slig.mId && !at.mPossessed && at.mY > nav.Nodes()[swap.mTop].mY + 40);
    }
    return std::nullopt;
}

} // namespace BotAe
