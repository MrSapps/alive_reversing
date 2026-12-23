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

#include "OneCell.hpp"

namespace BotAe {

// The cell; the other of the pair is no pair from a hung rim whose beat leaves the screen (HangRimWindow).
std::optional<OneCellVerdict> Domain::Builder::TakeTheCellAndLoseTheMateAHungRimWaitsFor(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    u32& pair = one.mPair;
    const std::vector<std::size_t>& cellOrder = *cell.mCellOrder;
    const u32& pairAll = cell.mPairAll;
    const std::size_t& k = cell.mK;

    cell.mN = cellOrder[k];
    const std::size_t& n = cell.mN;
    cell.mNode = &nav.Nodes()[n];
    // (AO, saving them: the pair's other Slig, the one level with a hung rim whose beat leaves the screen, is no pair from there:
    // the rim is waited at hung for its window and the Slig taken over alone, HangRimWindow)
    pair = pairAll;
    if (pairAll != 0 && !nav.Input().mIsAe && mSaves)
    {
        const std::vector<u32> level = ChantLevelSligs(nav, world, d, static_cast<s32>(n), slig.mId, 0);
        if (level.size() == 1 && level[0] == pairAll && HangRimWindow(nav, world, slig.mId, static_cast<s32>(n), level))
        {
            pair = 0;
        }
    }
    return std::nullopt;
}

// Whether it is at a screen's edge or in its void, on a screen of the Slig's beat, with an orb or claw of its own, or
// by an electric wall.
std::optional<OneCellVerdict> Domain::Builder::NoteWhereTheCellIsOnItsScreenAndWhatIsBesideIt(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const Entity& slig = *one.mSlig;
    const s32& sy = one.mSy;
    const s32& cam = one.mCam;
    const std::size_t& n = cell.mN;
    const NavNode& node = *cell.mNode;

    // (nor a cell by a screen's edge where the floor goes on far off: stopped at, the stop slides him over onto
    // the other screen, and back for it he goes over again. Monsaic Lines' path 1, the take-over from 9456,1172.)
    // (AO: nor a cell in a screen's void, past its first or last cell he can stand in: told to stop there, he stops
    // short of it and the task waits for him to be on it for good. Paramonia's path 9, the take-over from 245,266, 11
    // into the void of the ledge of 245..323 and the way back to path 8: stood at 258, "too many steps", twice.)
    const s32 nodeLocal = node.mX - (node.mX >= 0 ? node.mX / 1024 : (node.mX - 1023) / 1024) * 1024;
    cell.mAtEdge = nav.AtScreenEdge(n) || (!nav.Input().mIsAe && (nodeLocal < 256 || nodeLocal > 624));
    // (AO: or a screen the rest of its beat takes it onto, where it comes by under him: the Rupture Farms return's
    // path 18, the Slig of 2305..3651 seen first off on the right, taken over from the ledge of 2363,215 on the left)
    cell.mNodeCam = nav.CameraOf(node.mX, node.mY - 5);
    const s32& nodeCam = cell.mNodeCam;
    cell.mBeatCam = !nav.Input().mIsAe && slig.mBeatMax > slig.mBeatMin && std::abs(sy - node.mY) <= 150 &&
                         (nodeCam == nav.CameraOf(slig.mBeatMin, sy - 5) || nodeCam == nav.CameraOf(slig.mBeatMax, sy - 5));
    // (and not from a screen of its beat with an orb or claw of its own, unless that is gone: the orbs looked at
    // are those of the Slig's screen. Zulag 2's path 10: drawn off onto the next screen, it was to be taken over
    // from the ledge by the lever again, under the claw of 4401.)
    cell.mNodeOrb = false;
    bool& nodeOrb = cell.mNodeOrb;
    for (const Entity& e : nodeCam != cam ? world.mEntities : NoneOf<Entity>())
    {
        nodeOrb = nodeOrb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == nodeCam);
    }
    // (AO: nor by an electric wall, which the chant's arms reach: Zulag 3's first path, burnt chanting at 365,694 by
    // the wall of 390)
    cell.mByWall = false;
    bool& byWall = cell.mByWall;
    for (const NavFeature& f : nav.Input().mIsAe ? NoneOf<NavFeature>() : nav.Input().mFeatures)
    {
        byWall = byWall || (f.mKind == FeatureKind::eBarrier && f.mBeam && f.mHalf == node.mHalf && node.mX >= f.mX1 - 40 && node.mX <= f.mX2 + 40 && node.mY >= f.mY1 && node.mY - 40 <= f.mY2);
    }
    return std::nullopt;
}

// FeeCo's pair: off the floor of each; from the top one's once it is let down its trap door.
std::optional<OneCellVerdict> Domain::Builder::KeepOffTheFloorOfTheMateOfAFeecoPair(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    const Entity& slig = *one.mSlig;
    const s32& sy = one.mSy;
    const Entity*& screenMate = one.mScreenMate;
    u32& pair = one.mPair;
    const NavNode& node = *cell.mNode;

    // (FeeCo's pair: off the floor of each. The two on two floors: from the top one's, once it is let down its
    // trap door onto the other's (TrapDoorSligs), over the other by more than its floor.)
    cell.mOffPair = true;
    bool& offPair = cell.mOffPair;
    cell.mPairTop = 0;
    s32& pairTop = cell.mPairTop;
    if (screenMate && pair != 0)
    {
        const s32 py = screenMate->mLive ? screenMate->mLiveY : screenMate->mY2;
        offPair = std::abs(node.mY - py) > 40;
        if (std::abs(py - sy) > 40)
        {
            pairTop = static_cast<s32>(py < sy ? pair : slig.mId);
            offPair = node.mY < std::max(py, sy) - 40;
        }
    }
    return std::nullopt;
}

// AO: not a cell level with the other of the pair, or with one that spares a Slig taken over, on that one's screen
// with no wall between: it shoots him before the chant takes.
std::optional<OneCellVerdict> Domain::Builder::KeepOutOfSightOfTheMatesThatWouldShoot(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const s32& cam = one.mCam;
    const SparesFn& spares = one.mSpares;
    bool& alone = one.mAlone;
    u32& pair = one.mPair;
    const NavNode& node = *cell.mNode;
    const s32& nodeCam = cell.mNodeCam;

    // (AO, saving them: nor a cell level with the other of the pair on that one's screen with no wall between: it
    // shoots him long before the chant takes (Abe::Motion_150_Chant, 90 frames and 30; its shoot_on_sight_delay
    // 60). The Stock Yards' path 1, Secret Area B: from 4386,1278 where the portal lets him out, the Slig of
    // 4722,1283 facing him over the pit; dead 68 frames on, twice, a5.)
    cell.mInMateSight = false;
    bool& inMateSight = cell.mInMateSight;
    if (!nav.Input().mIsAe && mSaves && pair != 0)
    {
        const Entity* other = world.Find(pair);
        const s32 my = other ? (other->mLive ? other->mLiveY : other->mY2) : 0;
        const s32 mx = other ? (other->mLive ? other->mLiveX : other->CentreX()) : 0;
        const s32 nearX = other && other->mBeatMax > other->mBeatMin ? std::clamp(node.mX, other->mBeatMin, other->mBeatMax) : mx;
        // (hidden or not: a shadow is no cover while he chants, Domain::ChantLevelSligs)
        inMateSight = other && std::abs(my - node.mY) <= 40 && nav.CameraOf(nearX, my - 5) == nodeCam &&
                      !Domain::WallBetween(nav, nearX, node.mX, node.mY, node.mHalf);
    }
    // (nor level with one that spares a Slig taken over, spares(): it shoots Abe)
    for (const Entity& other : !alone || pair != 0 ? NoneOf<Entity>() : world.mEntities)
    {
        if (other.mId == slig.mId || other.mKind != EntityKind::eSlig || other.mGone || other.mSwitch > 1 || other.mHalf != slig.mHalf || !spares(other) ||
            d.mStart.Has({Key::Mud(other.mId), 2}) || nav.CameraOf(other.mLive ? other.mLiveX : other.CentreX(), (other.mLive ? other.mLiveY : other.mY2) - 5) != cam)
        {
            continue;
        }
        const s32 my = other.mLive ? other.mLiveY : other.mY2;
        const s32 mx = other.mLive ? other.mLiveX : other.CentreX();
        const s32 nearX = other.mBeatMax > other.mBeatMin ? std::clamp(node.mX, other.mBeatMin, other.mBeatMax) : mx;
        inMateSight = inMateSight || (!node.mHidden && std::abs(my - node.mY) <= 40 && nav.CameraOf(nearX, my - 5) == nodeCam &&
                                      !Domain::WallBetween(nav, nearX, node.mX, node.mY, node.mHalf));
    }
    return std::nullopt;
}

// AO: a hidden cell on the Slig's own floor behind an enemy stopper is fine; a cell he only gets to over its floor,
// through its beat, is not.
std::optional<OneCellVerdict> Domain::Builder::NoteTheCellOnTheSligsOwnFloorHiddenAndTheWayToItOverTheFloor(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const s32& sx = one.mSx;
    const s32& sy = one.mSy;
    const s32& cam = one.mCam;
    u32& pair = one.mPair;
    const std::size_t& n = cell.mN;
    const NavNode& node = *cell.mNode;
    const bool& atEdge = cell.mAtEdge;
    const s32& nodeCam = cell.mNodeCam;
    bool& offPair = cell.mOffPair;
    s32& pairTop = cell.mPairTop;
    bool& inMateSight = cell.mInMateSight;

    // (AO, saving them: or a cell level with it, where he is hidden stood and it can't come: an enemy stopper that
    // stops it between them. It sees nothing in the shadow (Slig::Brain_Walking), it turns at the stopper
    // (HandleEnemyStopper), and chanted at with its back turned it panics (ToPanic) and never shoots into a shadow
    // (Brain_PanicRunning) for its panic_timeout, which has to outlast the chant: 100 frames once it is found
    // (Abe::Motion_150_Chant). The Stock Yards' path 2, Secret Area C: Slig#9003 penned in 5460..5560 by the stopper
    // of 5376..5449, he in the zone of 5329..5434 at 5385,213 with his way down past it; "never left a way" x40, a10.)
    cell.mOwnFloorHidden = !nav.Input().mIsAe && mSaves && pair == 0 && pairTop == 0 && std::abs(node.mY - sy) <= 40 && node.mHidden &&
                                slig.mInputs[kSligPanicTimeout] >= 200 && StopperKeepsOff(world, sx, node.mX, sy, slig.mHalf);
    const bool& ownFloorHidden = cell.mOwnFloorHidden;
    // (AO, saving them: nor a cell of the region he is in that he only gets to over the Slig's own floor, through
    // its beat and out of any shadow: he is shot on the way to the chant. The Stock Yards' path 2: Slig#9003's spot
    // of 5660,317 from 4486,319, the way over the top floor through 5460..5560; 148 deaths, a11.)
    cell.mOverItsFloor = false;
    bool& overItsFloor = cell.mOverItsFloor;
    if (!nav.Input().mIsAe && mSaves && !ownFloorHidden && mAbeNode >= 0 && d.mRegions[mAbeNode] == d.mRegions[n] && std::abs(node.mY - sy) > 40 &&
        node.mHalf == slig.mHalf && !node.mRide && !node.mHazard && !node.mLow && !atEdge && nodeCam == cam && offPair && !inMateSight)
    {
        const s32 lo = (slig.mBeatMax > slig.mBeatMin ? slig.mBeatMin : sx) - 25;
        const s32 hi = (slig.mBeatMax > slig.mBeatMin ? slig.mBeatMax : sx) + 25;
        const auto onBeat = [&](s32 at)
        {
            const NavNode& c = nav.Nodes()[at];
            return c.mHalf == slig.mHalf && !c.mHidden && std::abs(c.mY - sy) <= 40 && c.mX >= lo && c.mX <= hi;
        };
        std::vector<s32> way;
        overItsFloor = !onBeat(mAbeNode) && !nav.FindPath(mAbeNode, static_cast<s32>(n), [&](const NavEdge& e)
                                                          { return onBeat(e.mTo) ? -1 : e.mCost; }, way);
    }
    return std::nullopt;
}

// AO: the other Slig awake level with the cell on its screen (taken from in the end, it wants that one dead first); a
// rim hung from is waited at while their beats leave the screen.
std::optional<OneCellVerdict> Domain::Builder::NoteTheOtherSligsLevelWithTheCellAndWaitAtAHungRimForThem(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    u32& pair = one.mPair;
    const bool& dirty = cell.mDirty;
    const std::size_t& n = cell.mN;
    const bool& ownFloorHidden = cell.mOwnFloorHidden;

    // (AO, saving them: nor, while there is another way, a cell level with another Slig awake on its screen: Domain::
    // ChantLevelSligs. Taken from in the end, it wants that one dead first.)
    cell.mLevelSligs = !nav.Input().mIsAe && mSaves && !ownFloorHidden ? ChantLevelSligs(nav, world, d, static_cast<s32>(n), slig.mId, pair) : std::vector<u32>{};
    std::vector<u32>& levelSligs = cell.mLevelSligs;
    // (AO, saving them: but the rim a hop over a gap hangs from, while each of those Sligs' beats leaves this screen: waited for
    // hung, up and chanted at when none of them is in sight, DomainStep::mWindow, BeatWayTask::Window. The Stock Yards' path 1,
    // Secret B: Slig#8006 from the rim of 4536,1278 with Slig#8007 off on its way to 5509.)
    cell.mHopFrom = -1;
    s32& hopFrom = cell.mHopFrom;
    cell.mWindowStand = !levelSligs.empty() && pair == 0 && HangRimWindow(nav, world, slig.mId, static_cast<s32>(n), levelSligs, &hopFrom);
    const bool& windowStand = cell.mWindowStand;
    if (windowStand)
    {
        levelSligs.clear();
    }
    if (levelSligs.empty() == dirty)
    {
        return OneCellVerdict::eSkipThisCell;
    }
    return std::nullopt;
}

// The cells he cannot chant from (a swap's floor, the wrong scale, a ride, a hazard, the edge, off the screen, a
// Slig's own floor...) are skipped; a chain's cells need a cover; the others are noted.
std::optional<OneCellVerdict> Domain::Builder::RefuseTheCellsHeCannotChantFromAndNoteTheRestOfTheirRegion(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const s32& sy = one.mSy;
    const s32& cam = one.mCam;
    bool& zChain = one.mZChain;
    const bool& zLone = one.mZLone;
    SwapSpot& swap = one.mSwap;
    const bool& swaps = one.mSwaps;
    bool& swapped = one.mSwapped;
    const s32& pass = cell.mPass;
    std::set<s32>& regions = *cell.mRegions;
    std::set<s32>& hiddenRegions = *cell.mHiddenRegions;
    bool& any = *cell.mAny;
    const std::size_t& n = cell.mN;
    const NavNode& node = *cell.mNode;
    const bool& atEdge = cell.mAtEdge;
    const s32& nodeCam = cell.mNodeCam;
    const bool& beatCam = cell.mBeatCam;
    bool& nodeOrb = cell.mNodeOrb;
    bool& byWall = cell.mByWall;
    bool& offPair = cell.mOffPair;
    s32& pairTop = cell.mPairTop;
    bool& inMateSight = cell.mInMateSight;
    const bool& ownFloorHidden = cell.mOwnFloorHidden;
    bool& overItsFloor = cell.mOverItsFloor;
    const bool& windowStand = cell.mWindowStand;

    std::set<s32>& seen = ownFloorHidden ? hiddenRegions : regions;
    // (AO, saving them, one floors are swapped with: from the end of its ledge with it down, and from no cell of the
    // floor it comes down on while it is up: the chant brings it down onto that floor long before it takes. The
    // Rupture Farms return's path 15: chanting at 4386,795, Slig#11006 was off its ledge and down at 4511 46 frames
    // on and shot him 20 after that, 66 into a chant of some 120.)
    cell.mSwapStand = swaps && static_cast<s32>(n) == swap.mTop;
    const bool& swapStand = cell.mSwapStand;
    if (swaps && !swapStand && (node.mLine == nav.Nodes()[swap.mTop].mLine || (!swapped && std::find(swap.mDrops.begin(), swap.mDrops.end(), node.mLine) != swap.mDrops.end())))
    {
        return OneCellVerdict::eSkipThisCell;
    }
    if ((node.mHalf != slig.mHalf) != (pass == 1) || node.mRide || node.mHazard || node.mLow || atEdge || (nodeCam != cam && !beatCam) || nodeOrb || byWall ||
        (std::abs(node.mY - sy) <= 40 && pairTop == 0 && !ownFloorHidden && !swapStand) || !offPair || inMateSight || overItsFloor || (!swapStand && !windowStand && !seen.insert(d.mRegions[n]).second))
    {
        return OneCellVerdict::eSkipThisCell;
    }
    // (the chain: from a cover he stands in, with each of the others nearer to it than this one burst first; and
    // the lone one in the background from a cover as well, when taken over from the foreground: from its own scale
    // it is as before, Scrabania temple's path 3, #4006 taken over from 271,1152 to pull the lever of 4009)
    if ((zChain && (!node.mZCover || node.mHalf)) || (zLone && pass == 1 && !node.mZCover))
    {
        regions.erase(d.mRegions[n]);
        return OneCellVerdict::eSkipThisCell;
    }
    any = true;
    return std::nullopt;
}

// With a pair: taken over for the other to shoot it, then that one; the second sets a Slog on another Slig; and the
// pair's shot on.
std::optional<OneCellVerdict> Domain::Builder::OfferTheTakeOverAsOneOfAPair(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    const World& world = mWorld;
    const Entity& slig = *one.mSlig;
    u32& pair = one.mPair;
    const NavNode& node = *cell.mNode;
    s32& pairTop = cell.mPairTop;
    std::vector<Goap::Fact>& pre = cell.mPre;
    DomainStep& step = cell.mStep;

    if (pair != 0)
    {
        step.mPair = pair + 1;
        pre.push_back({Key::Mud(pair), 0});
        if (pairTop != 0)
        {
            pre.push_back({Key::Switch(World::HazardSwitch(static_cast<u32>(pairTop))), 1});
        }
        add("Take over Slig#" + std::to_string(slig.mId) + " for Slig#" + std::to_string(pair) + " to shoot, then that one, from " + std::to_string(node.mX) + "," + std::to_string(node.mY), pre,
            {{Key::Mud(slig.mId), 2}, {Key::Mud(pair), 2}}, 900, step);
        // (AO: or the second of the pair sets a Slog on another Slig, as below)
        SetSlogsOnAnotherSlig(cell, *world.Find(pair), "Take over Slig#" + std::to_string(slig.mId) + " for Slig#" + std::to_string(pair) + " to shoot, then that one, from " + std::to_string(node.mX) + "," +
                     std::to_string(node.mY),
                 {{Key::Mud(slig.mId), 2}, {Key::Mud(pair), 2}}, 1000);
        PairShootsOn(slig, pair, node, pre, step);
        return OneCellVerdict::eSkipThisCell;
    }
    return std::nullopt;
}

// Taken over and burst from the cell.
std::optional<OneCellVerdict> Domain::Builder::OfferToTakeOverAndBurstIt(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const std::size_t& n = cell.mN;
    const NavNode& node = *cell.mNode;
    const bool& ownFloorHidden = cell.mOwnFloorHidden;
    s32& hopFrom = cell.mHopFrom;
    const bool& windowStand = cell.mWindowStand;
    std::vector<Goap::Fact>& pre = cell.mPre;
    DomainStep& step = cell.mStep;

    std::vector<Goap::Fact> burstGives{{Key::Mud(slig.mId), 2}};
    if (windowStand && hopFrom >= 0)
    {
        burstGives.push_back(regionFact(static_cast<s32>(n)));
    }
    add("Take over Slig#" + std::to_string(slig.mId) + " and burst it from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + (ownFloorHidden ? ", hidden on its floor" : ""), pre,
        burstGives, ownFloorHidden ? 580 : 600, step);
    cell.mBurst = d.mActions.size() - 1;
    return std::nullopt;
}

// AO, saving them: or walked first into the trigger zone of Slog kennels on a floor it can get to, past a hazard Abe
// can clear first, to shoot what they let out.
std::optional<OneCellVerdict> Domain::Builder::OfferToWalkIntoTheTriggerZoneOfSlogKennelsInAo(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const s32& sx = one.mSx;
    const s32& sy = one.mSy;
    const std::size_t& k = cell.mK;
    const NavNode& node = *cell.mNode;
    std::vector<Goap::Fact>& pre = cell.mPre;
    DomainStep& step = cell.mStep;

    // (AO, saving them: or walked first into the trigger zone of Slog kennels on a floor it can get to, past a hazard
    // Abe can clear first (a UXB turned off), and stood there between them to shoot what they let out, ClearSligTask's
    // ambush: the kennels' floor is open after. The Scrabanian Temple's path 1, Secret Area A: "Chant to possess the
    // Slig ... Run into the next room and stand exactly in the middle of the screen ... A Slog will charge from the
    // left. Kill it with a SINGLE shot then turn to the right and kill the Slog charging from that side", Slig#7000
    // past UXB#7005 into the zone of 428..625.)
    cell.mZoneFrom = !nav.Input().mIsAe && mSaves ? nav.NodeAt(sx, sy, slig.mHalf, 30) : -1;
    const s32& zoneFrom = cell.mZoneFrom;
    for (const NavFeature& zone : zoneFrom >= 0 ? nav.Input().mFeatures : NoneOf<NavFeature>())
    {
        std::vector<s32> clears;
        std::vector<std::size_t> kennels;
        const s32 into = AoKennelZoneWalk(nav, world, zoneFrom, zone, &clears, &kennels);
        std::vector<Goap::Fact> zonePre = pre;
        std::vector<Goap::Fact> zoneGives{{Key::Mud(slig.mId), 2}};
        for (const std::size_t k : kennels)
        {
            if (!d.mStart.Has({Key::Switch(World::KennelSwitch(k)), 1}))
            {
                zoneGives.push_back({Key::Switch(World::KennelSwitch(k)), 1});
            }
        }
        // (a hazard on its way that Abe can clear is a precondition: the UXB turned off first, DisarmTask's slap window on the
        // beat of the Slig that guards it. The Scrabanian Temple's path 1, UXB#7005 under the patrol of Slig#7000)
        if (into < 0 || zoneGives.size() < 2)
        {
            continue;
        }
        for (const s32 sw : clears)
        {
            if (std::find(zonePre.begin(), zonePre.end(), Goap::Fact{Key::Switch(sw), 1}) == zonePre.end())
            {
                zonePre.push_back({Key::Switch(sw), 1});
            }
        }
        DomainStep walkIn = step;
        walkIn.mZone = into + 1;
        for (const std::size_t k : kennels)
        {
            walkIn.mKennels.push_back(static_cast<s32>(k));
        }
        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and walk it into the zone of the Slog kennels at " +
                std::to_string(nav.Nodes()[static_cast<std::size_t>(into)].mX) + "," + std::to_string(nav.Nodes()[static_cast<std::size_t>(into)].mY),
            zonePre, zoneGives, 1500, walkIn);
    }
    return std::nullopt;
}

// AO, saving them: or walked into the zone of an invisible switch that lets out spawners' Sligs which walk no chase:
// they drop and shoot it.
std::optional<OneCellVerdict> Domain::Builder::OfferToWalkIntoTheZoneThatLetsOutSpawnersSligsInAo(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const NavNode& node = *cell.mNode;
    std::vector<Goap::Fact>& pre = cell.mPre;
    DomainStep& step = cell.mStep;
    const s32& zoneFrom = cell.mZoneFrom;

    // (AO, saving them: or walked into the zone of an invisible switch that lets out spawners' Sligs which walk no chase
    // (SpawnZoneWalk): they drop and shoot it, the switch is on for good, and they stay on their floor to be thrown at from the
    // screen over it (GrenadeTarget::mLetOut). The Slig taken over is the price. The Rupture Farms return's path 15, Slig#17008
    // off the end of the floor of 792 into the zone of switch 60 at 5573..5745,1175, whose four Sligs keep #18022 and
    // #18023's portal: "Possess the Slig below you and have him drop down one level ... Four other Sligs fall from the sky
    // and kill you. Now drop down and stand about in the middle of the ledge and start throwing grenades down the hole".)
    std::set<s32> sprung;
    for (const NavFeature& zone : zoneFrom >= 0 ? nav.Input().mFeatures : NoneOf<NavFeature>())
    {
        const s32 into = SpawnZoneWalk(nav, world, zoneFrom, zone);
        if (into < 0 || d.mStart.Has({Key::Switch(zone.mSwitch), 1}) || !sprung.insert(zone.mSwitch).second)
        {
            continue;
        }
        DomainStep walkIn = step;
        walkIn.mZone = into + 1;
        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and walk it into the zone of switch " + std::to_string(zone.mSwitch) + " at " +
                std::to_string(nav.Nodes()[static_cast<std::size_t>(into)].mX) + "," + std::to_string(nav.Nodes()[static_cast<std::size_t>(into)].mY),
            pre, {{Key::Mud(slig.mId), 2}, {Key::Switch(zone.mSwitch), 1}}, 1500, walkIn);
    }
    return std::nullopt;
}

// AE, saving them: or walked onto a mine on a floor it can get to, which blows up with it, where nothing else clears
// that mine.
std::optional<OneCellVerdict> Domain::Builder::OfferToWalkOntoAMineThatNothingElseClearsInAe(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const s32& sx = one.mSx;
    const s32& sy = one.mSy;
    const NavNode& node = *cell.mNode;
    std::vector<Goap::Fact>& pre = cell.mPre;
    DomainStep& step = cell.mStep;

    // AE, for a run that saves Mudokons: or walked onto a mine on a floor it can get to first, which blows up with it,
    // where nothing else clears that mine. The Mines' path 2, Secret 4: "possess the Slig below and walk him onto
    // the mine below him", the mine of 3511,1740 in front of the door the Mudokons are behind, with no rocks there.
    // (Measured: run off the end of its floor at 3524,1680 it came down past the mine, at 3481,1740, and walked back
    // right onto it, the two went up together, and he was back by his chant at 3485,1621.)
    const s32 sligNode = nav.Input().mIsAe && mSaves ? nav.NodeAt(sx, sy, slig.mHalf, 30) : -1;
    for (const Entity& mine : sligNode >= 0 ? world.mEntities : NoneOf<Entity>())
    {
        if (mine.mKind != EntityKind::eMine || mine.mGone || mine.mSwitch <= 1 || mine.mHalf != slig.mHalf || d.mStart.Has({Key::Switch(mine.mSwitch), 1}))
        {
            continue;
        }
        const s32 mineNode = nav.NodeAt(mine.CentreX(), mine.mY2, mine.mHalf, 30);
        std::vector<s32> way;
        if (mineNode < 0 || mineNode == sligNode || !nav.FindPath(sligNode, mineNode, SligWaysOnto(nav, world, mineNode), way))
        {
            continue;
        }
        DomainStep onto = step;
        onto.mOnto = mine.mId + 1;
        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and walk it onto Mine#" + std::to_string(mine.mId), pre,
            {{Key::Mud(slig.mId), 2}, {Key::Switch(mine.mSwitch), 1}}, 700, onto);
    }
    return std::nullopt;
}

// A Slog set on another Slig it cannot shoot; AO: on a floor a Slog is loose on, it shoots that first, and on to
// another Slig after.
std::optional<OneCellVerdict> Domain::Builder::OfferToSetSlogsAndToShootTheSlogLooseOnItsFloor(OneCell& cell)
{
    OneSlig& one = *cell.mOne;
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    const Entity& slig = *one.mSlig;
    const s32& sx = one.mSx;
    const s32& sy = one.mSy;
    const NavNode& node = *cell.mNode;
    std::vector<Goap::Fact>& pre = cell.mPre;
    DomainStep& step = cell.mStep;

    SetSlogsOnAnotherSlig(cell, slig, "Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY), {{Key::Mud(slig.mId), 2}}, 700);
    // (AO: on a floor a Slog is loose on, it shoots that first, ClearSligTask's ambush: the Slog dealt with too.
    // Zulag 2's path 10: "possess the Slig and command the Slog to follow you", from the hidden ledge of
    // 1464,216 with the Slog after him below.)
    const s32 sligAt = !nav.Input().mIsAe ? nav.NodeAt(sx, sy, slig.mHalf, 30) : -1;
    if (sligAt >= 0 && mLooseLines.count(nav.Nodes()[sligAt].mLine) != 0)
    {
        add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and shoot the Slogs of its floor with it", pre,
            {{Key::Mud(slig.mId), 2}, {Key::kSlogLoose, 0}}, 650, step);
        // (and on to another Slig it can get to after, shot too: the Slog was to have got that one. Zulag 2's path
        // 10: "Have him attack the other Slig before you kill him and yourself", the Slig of 2577.)
        for (const Entity& other : nav.Input().mSligsPullLevers ? world.mEntities : NoneOf<Entity>())
        {
            if (other.mKind != EntityKind::eSlig || other.mId == slig.mId || other.mGone || other.mSwitch > 1 || other.mHalf != slig.mHalf || d.mStart.Has({Key::Mud(other.mId), 2}))
            {
                continue;
            }
            const s32 tx = other.mLive ? other.mLiveX : other.CentreX();
            const s32 ty = other.mLive ? other.mLiveY : other.mY2;
            const s32 tcam = nav.CameraOf(tx, ty - 5);
            std::vector<s32> way;
            if (!nav.FindPath(sligAt, [&nav, tx, ty, tcam, &other](s32 x)
                              { const NavNode& c = nav.Nodes()[x];
                                return std::abs(c.mY - ty) <= 30 && std::abs(c.mX - tx) <= 200 && std::abs(c.mX - tx) >= 50 && nav.CameraOf(c.mX, c.mY - 5) == tcam &&
                                       !WallBetween(nav, c.mX, tx, c.mY, other.mHalf); },
                              SligWays(nav, world, false), way))
            {
                continue;
            }
            DomainStep both = step;
            both.mTarget = other.mId + 1;
            add("Take over Slig#" + std::to_string(slig.mId) + " from " + std::to_string(node.mX) + "," + std::to_string(node.mY) + " and shoot the Slogs of its floor and Slig#" + std::to_string(other.mId) + " with it", pre,
                {{Key::Mud(slig.mId), 2}, {Key::kSlogLoose, 0}, {Key::Mud(other.mId), 2}}, 640, both);
        }
    }
    return std::nullopt;
}

} // namespace BotAe
