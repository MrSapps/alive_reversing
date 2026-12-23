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

// The screen of a point.
std::optional<TaskStep> FlierBombTask::TakeTheScreenOfAPoint(Flying& fly)
{
    const NavGraph& nav = *fly.mNav;

    fly.mCamOf = [&nav](s32 x, s32 y)
    {
        return nav.CameraOf(x, y);
    };
    return std::nullopt;
}

// A Slig of the background on a screen near: the crossing owns the moves.
std::optional<TaskStep> FlierBombTask::NoteWhetherASligOfTheBackgroundIsNearHere(Flying& fly)
{
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;

    // (a Slig of the background on a screen near: the crossing owns the moves, FlierFlight::ZCross)
    fly.mZNearHere = false;
    bool& zNearHere = fly.mZNearHere;
    for (const Entity& e : world.mEntities)
    {
        zNearHere = zNearHere || (e.mKind == EntityKind::eSlig && !e.mGone && e.mHalf != flown.mHalf && std::abs(e.CentreX() - bx) <= nav.Input().mCamW + 100 && std::abs(e.mY2 - by) <= nav.Input().mCamH + 100);
    }
    return std::nullopt;
}

// The lines, the bounds of the Sligs, the Mudokons, the size of a screen.
std::optional<TaskStep> FlierBombTask::NoteTheLinesTheSligsBoundsAndTheMudokons(Flying& fly)
{
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;

    fly.mAllLines = nav.Input().mLines;
    std::vector<std::pair<std::pair<s32, s32>, std::pair<s32, s32>>>& bounds = fly.mBounds;
    for (const World::Box& box : world.mSligBounds)
    {
        bounds.push_back({{box.mX1, box.mY1}, {box.mX2, box.mY2}});
    }
    std::vector<std::pair<s32, s32>>& muds = fly.mMuds;
    for (const Entity& e : world.mEntities)
    {
        if (e.mKind == EntityKind::eMudokon && !e.mGone && e.mLive)
        {
            muds.push_back({e.mLiveX, e.mLiveY});
        }
    }
    fly.mCamWRound = std::max<s32>(1, nav.Input().mCamW);
    fly.mCamHRound = std::max<s32>(1, nav.Input().mCamH);
    return std::nullopt;
}

// The other flying Slig on its round, on this screen or one next to it, and its track.
std::optional<TaskStep> FlierBombTask::FindTheFlyingSligOnItsRound(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const std::vector<NavLine>& allLines = fly.mAllLines;
    std::vector<std::pair<std::pair<s32, s32>, std::pair<s32, s32>>>& bounds = fly.mBounds;
    const s32& camWRound = fly.mCamWRound;
    const s32& camHRound = fly.mCamHRound;

    // (the one on its round that is about: its track closed and unbounded)
    fly.mRound = nullptr;
    const FlierAt*& round = fly.mRound;
    bool otherFlier = false;
    for (const FlierAt& f : world.mFliers)
    {
        if (f.mEntity == 0 || bot.FoeKilled(f.mEntity) || f.mHalf != flown.mHalf)
        {
            continue;
        }
        // (only one on a screen next to his: the one on the errand's way, not the next errand's)
        if (std::abs(f.mX / camWRound - bx / camWRound) > 1 || std::abs(f.mY / camHRound - by / camHRound) > 1)
        {
            continue;
        }
        const std::vector<NavLine> track = FlierFlight::FoeTrack(allLines, f.mX, f.mY);
        if (f.mBrain == FlierBrain::eRound && !FlierFlight::TrackBounded(track, bounds, f.mHalf))
        {
            round = &f;
        }
        else
        {
            otherFlier = true;
        }
    }
    return std::nullopt;
}

// The way to a place by the gates, a corner at a time.
std::optional<TaskStep> FlierBombTask::MakeTheWayToAPlaceOfTheRound(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;

    fly.mGatesRound = FartFlight::Gates(nav.Input(), flown.mHalf, &world);
    const std::vector<NavLine>& gatesRound = fly.mGatesRound;
    fly.mReachableRound = [&](s32 tx, s32 ty)
    {
        std::vector<std::pair<s32, s32>> cornersRound;
        return Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, tx, ty, &gatesRound, cornersRound, &bot.GetWorld());
    };
    // (along the way FlierWay gives, a corner at a time: the one he is flying to is kept until he is within 10 of it, and the way
    // from where he is begins at his own point, so the corners within 10 of him are not flown to: else he hangs between two)
    fly.mFlyTo = [&](s32 tx, s32 ty)
    {
        if (mRoundFlyValid && mRoundFlyDestX == tx && mRoundFlyDestY == ty && std::abs(mRoundFlyX - bx) + std::abs(mRoundFlyY - by) > 10)
        {
            return SteerTo(fly, mRoundFlyX, mRoundFlyY);
        }
        std::vector<std::pair<s32, s32>> cornersRound;
        Domain::FlierWay(nav.Input(), flown.mHalf, bx, by, tx, ty, &gatesRound, cornersRound, &bot.GetWorld());
        mRoundFlyValid = true;
        mRoundFlyDestX = tx;
        mRoundFlyDestY = ty;
        mRoundFlyX = tx;
        mRoundFlyY = ty;
        for (const auto& corner : cornersRound)
        {
            if (std::abs(corner.first - bx) + std::abs(corner.second - by) > 10)
            {
                mRoundFlyX = corner.first;
                mRoundFlyY = corner.second;
                break;
            }
        }
        return SteerTo(fly, mRoundFlyX, mRoundFlyY);
    };
    return std::nullopt;
}

// One the map has that is not made yet, for its screen has not been shown.
std::optional<TaskStep> FlierBombTask::FindARoundThatIsNotMadeYet(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const FlownAt& flown = *fly.mFlown;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const std::vector<NavLine>& allLines = fly.mAllLines;
    std::vector<std::pair<std::pair<s32, s32>, std::pair<s32, s32>>>& bounds = fly.mBounds;
    const s32& camWRound = fly.mCamWRound;
    const s32& camHRound = fly.mCamHRound;
    const FlierAt*& round = fly.mRound;

    // (and one the map has that is not made yet, for its screen has not been shown: to a place on it. Only one on a screen next to
    // his: the next errand's is not his now)
    fly.mUnmade = nullptr;
    const Entity*& unmade = fly.mUnmade;
    if (!round)
    {
        for (const Entity& e : world.mEntities)
        {
            if (e.mKind == EntityKind::eFlier && !e.mGone && !bot.FoeKilled(e.mId) && e.mHalf == flown.mHalf && std::abs(e.mX1 / camWRound - bx / camWRound) <= 1 && std::abs(e.mY1 / camHRound - by / camHRound) <= 1)
            {
                const std::vector<NavLine> track = FlierFlight::FoeTrack(allLines, e.mX1, e.mY1 + FlierFlight::kBody);
                std::vector<FlierFlight::FoePose> probe;
                if (!track.empty() && !FlierFlight::TrackBounded(track, bounds, e.mHalf) && FlierFlight::FoeRound(allLines, e.mX1, e.mY1 + FlierFlight::kBody, 6 * 256, 0, false, 6, 400, probe))
                {
                    unmade = &e;
                }
            }
        }
    }
    return std::nullopt;
}

// None to be had: what was kept of it is reset.
std::optional<TaskStep> FlierBombTask::ForgetTheRoundWhenThereIsNone(Flying& fly)
{
    const FlierAt*& round = fly.mRound;
    const Entity*& unmade = fly.mUnmade;

    if (!round && !unmade)
    {
        mRoundSince = -1;
        mRoundHold = false;
        mRoundNoHold = false;
        mRoundLogged = false;
        mRoundGoUntil = -1;
        mRoundSaid = 0;
    }
    return std::nullopt;
}

// The frame it was first met; given up after 1500.
std::optional<TaskStep> FlierBombTask::GiveUpTheRoundAfter1500Frames(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    const s32& nowFrame = fly.mNowFrame;
    const FlierAt*& round = fly.mRound;
    const Entity*& unmade = fly.mUnmade;

    if (round || unmade)
    {
        if (mRoundSince < 0 || mRoundSince > nowFrame)
        {
            mRoundSince = nowFrame;
            mRoundHold = false;
        }
        // (a foe not thrown at in 1500 frames is left to the rest of the errand)
        if (nowFrame - mRoundSince > 1500)
        {
            bot.Log("the flying Slig on its round: no throw in 1500 frames, left to the other ways");
            mRoundNoneUntil = nowFrame + 3000;
            mRoundSince = -1;
            return SteerTo(fly, bx, by);
        }
    }
    return std::nullopt;
}

// To a place on the screen of one not made yet, out of its sight.
std::optional<TaskStep> FlierBombTask::GoToTheScreenOfARoundNotMadeYet(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const NavGraph& nav = *fly.mNav;
    const s32& bx = fly.mBx;
    const s32& by = fly.mBy;
    bool& zNearHere = fly.mZNearHere;
    const std::vector<NavLine>& allLines = fly.mAllLines;
    const FlierAt*& round = fly.mRound;
    const std::function<bool(s32, s32)>& reachableRound = fly.mReachableRound;
    const std::function<TaskStep(s32, s32)>& flyTo = fly.mFlyTo;
    const Entity*& unmade = fly.mUnmade;

    if (unmade && !round && !zNearHere)
    {
        // (the nearest place on its screen, one with no stand-off of its track if there is one)
        const std::vector<NavLine> track = FlierFlight::FoeTrack(allLines, unmade->mX1, unmade->mY1 + FlierFlight::kBody);
        const s32 cam = nav.CameraOf(unmade->mX1, unmade->mY1);
        if (nav.CameraOf(bx, by - FlierFlight::kBody) != cam)
        {
            s32 bestCost = -1;
            s32 sx = 0;
            s32 sy = 0;
            for (s32 dy = -300; dy <= 300; dy += 20)
            {
                for (s32 dx = -300; dx <= 300; dx += 20)
                {
                    const s32 cx = bx + dx;
                    const s32 cy = by + dy;
                    const s32 cost = std::abs(dx) + std::abs(dy) + (FlierFlight::FoeStandOff(track, cx, cy, nullptr) ? 150 : 0);
                    if ((bestCost < 0 || cost < bestCost) && nav.CameraOf(cx, cy - FlierFlight::kBody) == cam && reachableRound(cx, cy))
                    {
                        bestCost = cost;
                        sx = cx;
                        sy = cy;
                    }
                }
            }
            if (bestCost >= 0)
            {
                if (mRoundSaid != 1)
                {
                    mRoundSaid = 1;
                    bot.Log("the flying Slig of #" + std::to_string(unmade->mId) + " is not made until its screen is shown: to " + std::to_string(sx) + "," + std::to_string(sy));
                }
                return flyTo(sx, sy);
            }
        }
        else
        {
            // (on its screen, and not there yet: a frame for it)
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    return std::nullopt;
}

} // namespace BotAe
