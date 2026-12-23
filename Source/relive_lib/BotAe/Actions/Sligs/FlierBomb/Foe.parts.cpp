#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
#include "../SligLock.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Flying.hpp"

namespace BotAe {

// The grenade at the other flying Slig: seen gone, it is killed; held where it was thrown from while it comes down.
std::optional<TaskStep> FlierBombTask::NoteTheGrenadeAtTheOtherFlyingSligAndHoldWhereItWasThrownFrom(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const s32& bx = fly.mBx;

    // (thrown at another flying Slig: held where it threw from while the grenade comes down, and not thrown
    // again. Zulag 11: the one by the lever got by the first, it flew on into where the second came down.)
    fly.mNowFrame = static_cast<s32>(bot.Abe().mFrame);
    const s32& nowFrame = fly.mNowFrame;
    if (mFoeThrowAt > nowFrame)
    {
        mFoeThrowAt = -1000;
    }
    // (the foe a grenade was thrown at, seen gone within 90 frames of it, is killed: counted only then, from what the game shows
    // of it, and what is known of the throw logged. 36 grenades were thrown at Zulag 11's with no word of one that got it.)
    if (mFoeWatchAt > nowFrame)
    {
        mFoeWatchAt = -1000;
    }
    if (nowFrame - mFoeWatchAt < 90 && nowFrame - mFoeWatchAt >= 8)
    {
        bool there = false;
        for (const FlierAt& f : world.mFliers)
        {
            there = there || (mFoeWatchEntity != 0 ? f.mEntity == mFoeWatchEntity : (std::abs(f.mX - mFoeWatchX) <= 400 && std::abs(f.mY - mFoeWatchY) <= 250 && f.mX != bx));
        }
        if (!there)
        {
            bot.NoteFoeKilled(mFoeWatchEntity);
            mFoeWatchAt = -1000;
            bot.Log("the other flying Slig last seen at " + std::to_string(mFoeWatchX) + "," + std::to_string(mFoeWatchY) + " is gone " + std::to_string(nowFrame - mFoeThrowAt) + " frames after the grenade from " + std::to_string(mFoeThrowX) + "," + std::to_string(mFoeThrowY) + ": killed");
        }
    }
    if (mFoeCrossUntil > nowFrame + 100)
    {
        mFoeCrossUntil = 0;
    }
    if (nowFrame - mFoeThrowAt < kFoeGrenadeFrames)
    {
        return SteerTo(fly, mFoeThrowX, mFoeThrowY);
    }
    return std::nullopt;
}

// The other flying Slig on this screen that is in the way.
std::optional<TaskStep> FlierBombTask::FindTheOtherFlyingSligOnTheScreen(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const Entity*& orb = fly.mOrb;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;

    fly.mMyCam = nav.CameraOf(bx, by - 20);
    const s32& myCam = fly.mMyCam;
    fly.mFoe = nullptr;
    const FlierAt*& foe = fly.mFoe;
    for (const FlierAt& f : world.mFliers)
    {
        // (on the way to a lever, not one behind it: it is flown away from. The Barracks' path 14: the
        // one the lever of 214 lets out at 786, with the next lever the other way.)
        const s32 goal = orb ? orb->mX1 : lever ? lever->CentreX() : bx;
        // (but not one that faces this way at the lever's height: the way up to the lever is into its sight.
        // Zulag 11: the one at 2129,1140 by the lever at 1962,1200, "kill the flying Slig and pull the lever".)
        // (on the way to an orb the same, with no lever's height to mind: the Barracks' path 14, the one the lever of
        // 214 lets out at 846,1416, kept under for at the lever until it got the one he flew, five times running)
        const bool watches = lever && !orb && f.mFacingLeft == (bx < f.mX) && std::abs(f.mY - lever->mY2) < 90;
        // (AE, saving them, Zulag 2: #2005's, kept on from Lever#13000 to #2002, blows up the one on its round by #13000 though
        // it is behind it: left, its grenades got the cage's three as he chanted, z2/runs/f52_s1/s2. Its round goes from 2100 to
        // 2500 at 340: flown past it on the way to #2002, unbombed, it got this one, z2/runs/f53_s1)
        const bool cagePatrol = mOnToSecond && mSpawner == 2005 && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2 &&
                                f.mX >= 2050 && f.mX <= 2650 && f.mY >= 250 && f.mY <= 460;
        if ((lever || orb) && !watches && !cagePatrol && (f.mX - bx) * (goal - bx) < 0 && std::abs(f.mX - bx) > 60)
        {
            continue;
        }
        if (bot.FoeKilled(f.mEntity))
        {
            continue;
        }
        if (f.mHalf == flown.mHalf && nav.CameraOf(f.mX, f.mY - 20) == myCam &&
            (!foe || std::abs(f.mX - bx) + std::abs(f.mY - by) < std::abs(foe->mX - bx) + std::abs(foe->mY - by)))
        {
            foe = &f;
        }
    }
    return std::nullopt;
}

// The Barracks: on the way to an orb, another flying Slig on its screen: held on the screen before, out of its sight,
// until it is past.
std::optional<TaskStep> FlierBombTask::WaitOnTheScreenBeforeTheOrbInTheBarracks(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& orb = fly.mOrb;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const s32& myCam = fly.mMyCam;

    // (AE, saving them, the Barracks: on the way to an orb to burst by, another flying Slig on the orb's screen and none
    // there for it to be waited for from (FlierTask's next-screen wait found no place on this one): held on the screen
    // before, out of its sight (it sees only the screen shown), until it is past the orb going away from it, then straight
    // to the orb with no more heed of it. The Barracks' path 14: the one of 1186..1551 over portal #5002, met on its
    // screen it shot him at the orb of 1275,1360 every time.)
    if (orb && bot.IsAe() && bot.SavesMudokons() && world.mBarracks)
    {
        const s32 camW = nav.Input().mCamW;
        const s32 orbCam = nav.CameraOf(orb->mX1, orb->mY1);
        const FlierAt* guard = nullptr;
        for (const FlierAt& f : world.mFliers)
        {
            if (f.mHalf == flown.mHalf && (std::abs(f.mX - bx) > 20 || std::abs(f.mY - by) > 20) && nav.CameraOf(f.mX, f.mY - 20) == orbCam)
            {
                guard = &f;
            }
        }
        // (not while the chant is held at the orb for the other: that is what it is there for)
        if (mOrbDash && mBurstWait == 0 && ++mOrbDashFrames > 400)
        {
            mOrbDash = false;
        }
        if (guard && !mOrbDash && myCam != orbCam && std::abs(orb->mX1 / camW - bx / camW) == 1 && mOrbHold < 2400)
        {
            const s32 side = orb->mX1 - bx;
            const s32 past = guard->mX - orb->mX1;
            const bool away = past * side > 0 && std::abs(past) >= 150 && (guard->mVelX == 0 || (guard->mVelX > 0) == (past > 0));
            if (away)
            {
                mOrbDash = true;
                mOrbDashFrames = 0;
                mState = FlierStage::eFindTheWay;
                mLegFrames = 0;
                bot.Log("the other flying Slig at " + std::to_string(guard->mX) + "," + std::to_string(guard->mY) + " is past the orb going away: to the orb at once");
            }
            else
            {
                if (mOrbHold++ == 0)
                {
                    mOrbHoldX = bx;
                    mOrbHoldY = by;
                    bot.Log("another flying Slig at " + std::to_string(guard->mX) + "," + std::to_string(guard->mY) + " on the orb's screen: held at " + std::to_string(bx) + "," + std::to_string(by) + " out of its sight until it is past the orb going away");
                }
                mState = FlierStage::eFindTheWay;
                mLegFrames = 0;
                return SteerTo(fly, mOrbHoldX, mOrbHoldY);
            }
        }
    }
    return std::nullopt;
}

// A flying Slig of the map sitting on the lever's screen: held beside it until one of them is gone; 600 frames at
// most.
std::optional<TaskStep> FlierBombTask::HoldBesideTheLeverWhileAMapsFlyingSligSitsOnItsScreen(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const Entity*& orb = fly.mOrb;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const s32& myCam = fly.mMyCam;

    // (AE, saving them, the Brewery's path 9 (Zulag 11): on the way to the lever at 2008,1173, the other flying Slig on its round
    // over it (1950..2130 at 1120..1180) sees only the screen shown and bombs the one he flies as soon as it faces it there.
    // Met on its screen, under its height, it got the one he flew two times in two in the full run c41, and the pull of Lever#9005
    // was given up with the path's 6 Mudokons. As for the Barracks' orb above: held on the screen next to the lever's, out of its
    // sight, until it is 150 or more past the lever going away, then to the lever at once with no more heed of it.)
    // A flying Slig of the map (not a spawner's) that sits on the lever's screen while his flier is on it, and his flier can be made again
    // (a spawner's): met point-blank, held beside it until it or he is gone (its own grenade takes both), 600 frames at most; then he
    // counts as spent and the spawner's next one does the errand
    if (lever && !orb && bot.SavesMudokons() && mFromSpawner && !mLeverDash)
    {
        const s32 leverCamM = nav.CameraOf(lever->CentreX(), (lever->mY1 + lever->mY2) / 2);
        const FlierAt* sitter = nullptr;
        for (const FlierAt& f : world.mFliers)
        {
            if (f.mHalf == flown.mHalf && f.mEntity != 0 && (std::abs(f.mX - bx) > 20 || std::abs(f.mY - by) > 20) && nav.CameraOf(f.mX, f.mY - 20) == leverCamM)
            {
                sitter = &f;
            }
        }
        if (sitter && myCam == leverCamM)
        {
            if (std::abs(sitter->mX - mMeetSitX) <= 12 && std::abs(sitter->mY - mMeetSitY) <= 12)
            {
                mMeetSitFrames++;
            }
            else
            {
                mMeetSitX = sitter->mX;
                mMeetSitY = sitter->mY;
                mMeetSitFrames = 0;
            }
            if ((FlierFlight::FoeSits(0, mMeetSitFrames) || mMeetFrames > 0) && mMeetFrames < FlierFlight::kMeetFrames)
            {
                const std::pair<s32, s32> place = FlierFlight::MeetPlace(sitter->mX, sitter->mY, bx);
                if (mMeetFrames++ == 0)
                {
                    bot.Log("the other flying Slig sits at " + std::to_string(sitter->mX) + "," + std::to_string(sitter->mY) + ": met at " + std::to_string(place.first) + "," + std::to_string(place.second) + ", held there until one of the two is gone");
                }
                mState = FlierStage::eFindTheWay;
                mLegFrames = 0;
                return SteerTo(fly, place.first, place.second);
            }
        }
        else if (!sitter)
        {
            mMeetSitFrames = 0;
        }
    }
    return std::nullopt;
}

// Zulag 11 (AE, saving them): the lever's flying Slig on its round: dashed past to the lever.
std::optional<TaskStep> FlierBombTask::DashPastTheFlyingSligToTheLeverInZulagEleven(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const Entity*& orb = fly.mOrb;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const s32& myCam = fly.mMyCam;

    if (lever && !orb && bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mPath == 9)
    {
        const s32 camW = std::max(1, nav.Input().mCamW);
        const s32 camH = std::max(1, nav.Input().mCamH);
        const s32 leverX = lever->CentreX();
        const s32 leverY = (lever->mY1 + lever->mY2) / 2;
        const s32 leverCam = nav.CameraOf(leverX, leverY);
        const FlierAt* guard = nullptr;
        for (const FlierAt& f : world.mFliers)
        {
            if (f.mHalf == flown.mHalf && (std::abs(f.mX - bx) > 20 || std::abs(f.mY - by) > 20) && nav.CameraOf(f.mX, f.mY - 20) == leverCam)
            {
                guard = &f;
            }
        }
        if (mLeverDash && ++mLeverDashFrames > 400)
        {
            mLeverDash = false;
        }
        const bool next = std::abs(leverX / camW - bx / camW) <= 1 && std::abs(leverY / camH - (by - 20) / camH) <= 1;
        if (guard && !mLeverDash && myCam != leverCam && next && mLeverHold < 2400)
        {
            const s32 past = guard->mX - leverX;
            const bool away = std::abs(past) >= 150 && guard->mVelX != 0 && (guard->mVelX > 0) == (past > 0);
            if (away)
            {
                mLeverDash = true;
                mLeverDashFrames = 0;
                mState = FlierStage::eFindTheWay;
                mLegFrames = 0;
                bot.Log("the other flying Slig at " + std::to_string(guard->mX) + "," + std::to_string(guard->mY) + " is past the lever going away: to the lever at once");
            }
            else
            {
                if (mLeverHold++ == 0)
                {
                    mLeverHoldX = bx;
                    mLeverHoldY = by;
                    bot.Log("another flying Slig at " + std::to_string(guard->mX) + "," + std::to_string(guard->mY) + " on the lever's screen: held at " + std::to_string(bx) + "," + std::to_string(by) + " out of its sight until it is past the lever going away");
                }
                mState = FlierStage::eFindTheWay;
                mLegFrames = 0;
                return SteerTo(fly, mLeverHoldX, mLeverHoldY);
            }
        }
    }
    return std::nullopt;
}

// The dash hung for 500 frames or is not on: let go.
std::optional<TaskStep> FlierBombTask::LetGoOfTheDashHang(Flying& fly)
{
    if (mDashHang && (++mDashHangFrames > 500 || !mLeverDash))
    {
        mDashHang = false;
        mLeverDash = false;
    }
    return std::nullopt;
}

// On a dash to the orb or the lever: no heed of the other flying Slig.
std::optional<TaskStep> FlierBombTask::HeedNoFlyingSligInADash(Flying& fly)
{
    const FlierAt*& foe = fly.mFoe;

    if (mOrbDash || mLeverDash)
    {
        foe = nullptr;
    }
    return std::nullopt;
}

// Zulag 2 (AE, saving them): one waited for that never comes is let be after ten seconds, for twenty.
std::optional<TaskStep> FlierBombTask::LetBeAFlyingSligThatNeverComesInZulagTwo(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlierAt*& foe = fly.mFoe;

    // (AE, saving them, Zulag 2: one waited for that never comes is let be after ten seconds, for twenty. r18: the one
    // of #2005 at 1738,884, over the ceiling of 1600..1650,900 that the flying Slig taken over was held under at
    // 1614,922, out of reach of a grenade from there; waited for 14000 frames until the task gave up)
    if (bot.IsAe() && bot.SavesMudokons() && world.mBrewery && nav.Input().mZulag2)
    {
        if (mFoeIgnoreFrames > 0)
        {
            mFoeIgnoreFrames--;
            foe = nullptr;
        }
        else if (!foe)
        {
            mFoeWaitFrames = 0;
        }
        // (kept on from #13000, the one by it is waited for longer: it is to be got before the cage)
        else if (++mFoeWaitFrames > (mOnToSecond && mSpawner == 2005 ? 3000 : 600))
        {
            mFoeWaitFrames = 0;
            mFoeIgnoreFrames = 1200;
            bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + " waited for ten seconds: let be");
            foe = nullptr;
        }
    }
    return std::nullopt;
}

// A place the other can hit from is left for the nearest one it cannot.
std::optional<TaskStep> FlierBombTask::GoToAPlaceClearOfTheOtherFlyingSligsReach(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const FlierAt*& foe = fly.mFoe;

    // (AE, saving them, a lever's errand: never at rest where the other flying Slig can hit him. Where it goes to throw at him
    // is a place of its track by his point (FoeStandOff), and a place the port says it can hit him from is left for the nearest
    // one it cannot, 20 clear of it, back along the way he came first: every branch below then waits, turns and throws from a
    // clear place. A place it was lost at counts as one it can hit from. Zulag 2's Lever#13000: waited at 2285,329 at the
    // tunnel's mouth, it threw from over him 13 frames after he came in; all eight tries, nec/f_pm7)
    if (foe && bot.SavesMudokons() && FireRulesApplyTo(mLever != 0 || mLeverAfter != 0, mFromSpawner, mOrb != 0) && static_cast<s32>(bot.Abe().mFrame) >= mFoeCrossUntil)
    {
        const std::vector<NavLine> trackClear = FlierFlight::FoeTrack(nav.Input().mLines, foe->mX, foe->mY);
        const std::vector<std::pair<s32, s32>>& lostAtsClear = bot.FlierLostAts();
        const auto lostClear = [&](s32 tx, s32 ty)
        {
            return Bot::PlaceWasLost(lostAtsClear, tx, ty);
        };
        const bool atHangPlace = mFoeHangFound && mFoeHangSet && std::abs(mFoeHangPlaceX - bx) + std::abs(mFoeHangPlaceY - by) <= 12;
        if (!atHangPlace && (FlierFlight::FoeCanHit(trackClear, bx, by) || lostClear(bx, by)))
        {
            const std::vector<NavLine> gatesClear = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
            const auto reachableClear = [&](s32 tx, s32 ty)
            {
                std::vector<std::pair<s32, s32>> cornersClear;
                return Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, tx, ty, &gatesClear, cornersClear, &bot.GetWorld());
            };
            s32 cx = bx;
            s32 cy = by;
            // (on another screen than its own where there is one to be had: it sees only the one shown, and one it does not see
            // goes back to its round)
            const s32 foeCam = nav.CameraOf(foe->mX, foe->mY - 20);
            const auto reachableOut = [&](s32 tx, s32 ty)
            {
                return nav.CameraOf(tx, ty - 20) != foeCam && reachableClear(tx, ty);
            };
            if (FlierFlight::FoeClearPlace(trackClear, bx, by, foe->mX, reachableOut, cx, cy, lostClear) || FlierFlight::FoeClearPlace(trackClear, bx, by, foe->mX, reachableClear, cx, cy, lostClear))
            {
                mFoeBackOff = nav.CameraOf(cx, cy - 20) != foeCam;
                mFoeBackX = cx;
                mFoeBackY = cy;
                mFoeBackFrames = 0;
                std::vector<std::pair<s32, s32>> corners;
                Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, cx, cy, &gatesClear, corners, &bot.GetWorld());
                if (mFoeClearSaid != 1)
                {
                    mFoeClearSaid = 1;
                    bot.Log("another flying Slig at " + std::to_string(foe->mX) + "," + std::to_string(foe->mY) + " could hit him at " + std::to_string(bx) + "," + std::to_string(by) + ": out of its reach at " + std::to_string(cx) + "," + std::to_string(cy));
                }
                mState = FlierStage::eFindTheWay;
                mLegFrames = 0;
                return corners.empty() ? SteerTo(fly, cx, cy) : SteerTo(fly, corners[0].first, corners[0].second);
            }
        }
    }
    return std::nullopt;
}

// A lever's errand: backed off out of the other's sight, kept there while it is about, 900 frames at most.
std::optional<TaskStep> FlierBombTask::BackOffOutOfTheOthersSight(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const Entity*& lever = fly.mLever;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;

    // (AE, saving them, a lever's errand: backed off out of the other's sight, he stays there while it is still about the stretch
    // of its stand-offs ahead, for no more than 900 frames: it neither chases nor throws at one it does not see, and goes back to
    // its round. Let go, the stretch is crossed with no more heed of its reach for 100 frames, at full speed)
    if (mFoeBackOff && bot.SavesMudokons() && FireRulesApplyTo(mLever != 0 || mLeverAfter != 0, mFromSpawner, mOrb != 0))
    {
        const s32 dirOn = lever ? (lever->CentreX() >= bx ? 1 : -1) : 1;
        bool about = false;
        for (const FlierAt& f : world.mFliers)
        {
            if (f.mHalf != flown.mHalf || (std::abs(f.mX - bx) <= 20 && std::abs(f.mY - by) <= 20))
            {
                continue;
            }
            const std::vector<NavLine> trackAhead = FlierFlight::FoeTrack(nav.Input().mLines, f.mX, f.mY);
            for (s32 off = 0; off <= 160 && !about; off += 10)
            {
                for (const s32 dy : {0, 20})
                {
                    std::vector<std::pair<s32, s32>> places;
                    FlierFlight::FoeStandOff(trackAhead, bx + dirOn * off, by + dy, &places);
                    for (const auto& s : places)
                    {
                        about = about || (std::abs(f.mX - s.first) <= 70 && std::abs(f.mY - (s.second + FlierFlight::kBody)) <= 50);
                    }
                }
            }
        }
        if (about && ++mFoeBackFrames <= 900)
        {
            std::vector<std::pair<s32, s32>> corners;
            const std::vector<NavLine> gatesBack = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
            Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, mFoeBackX, mFoeBackY, &gatesBack, corners, &bot.GetWorld());
            mState = FlierStage::eFindTheWay;
            mLegFrames = 0;
            return corners.empty() ? SteerTo(fly, mFoeBackX, mFoeBackY) : SteerTo(fly, corners[0].first, corners[0].second);
        }
        mFoeBackOff = false;
        mFoeCrossUntil = static_cast<s32>(bot.Abe().mFrame) + 100;
        bot.Log("out of its sight he waited for the other flying Slig to go from the stretch ahead " + std::string(about ? "(not gone after 900 frames)" : "(gone)") + ": on, crossed at once");
    }
    return std::nullopt;
}

// None on the screen: what was said and done about it is reset.
std::optional<TaskStep> FlierBombTask::ForgetWhatWasDoneAboutTheOtherFlyingSlig(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const bool& still = fly.mStill;

    mFoeSaid = 0;
    mFoeHung = 0;
    mFoeHangSet = false;
    mFoeHangOver = false;
    mFoeClearSaid = 0;
    if (!mFoeRound)
    {
        mSafeX = bx;
        mSafeY = by;
        mHasSafe = true;
    }
    else
    {
        // Off its screen: along to the column just behind where it was, and on from there
        const s32 column = mFoeX + (mFoeLeft ? 3 : -3);
        std::vector<std::pair<s32, s32>> corners;
        const std::vector<NavLine> gatesNow = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
        if (++mFoeRoundFrames > 400 || (std::abs(column - bx) <= 4 && still) || !Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, column, mSafeY, &gatesNow, corners, &bot.GetWorld()))
        {
            mFoeRound = false;
            mState = FlierStage::eFindTheWay;
            mLegFrames = 0;
        }
        else
        {
            return corners.empty() ? SteerTo(fly, column, mSafeY) : SteerTo(fly, corners[0].first, corners[0].second);
        }
    }
    return std::nullopt;
}

} // namespace BotAe
