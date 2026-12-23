#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Sligs/TrapSlig.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../Actions/TaskHelpers.hpp"


namespace BotAe {

// AE, leading: not out of cover into the open while a Slig in the background will face him there.
std::optional<TaskStep> GoToTask::LeadOutOfCoverOnlyWhenTheBackgroundSligLooksAway(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const bool& atGoal = going.mAtGoal;
    const bool& windowOwnsCrossing = going.mWindowOwnsCrossing;
    const bool& stepInCover = going.mStepInCover;

    if (!atGoal && !stepInCover && !(mLeadGoUntil >= 0 && static_cast<s32>(abe.mFrame) < mLeadGoUntil) && bot.IsAe() && bot.SavesMudokons() && (windowOwnsCrossing || (bot.GetWorld().mBrewery && nav.Input().mPath == 9)) && !path.empty() && abe.Settled() && nav.Nodes()[cur].mZCover &&
        ZShooterAbout(nav, bot.GetWorld(), abe.mX, abe.mY))
    {
        const World& world = bot.GetWorld();
        s32 side = 0;
        for (const Entity& m : world.mEntities)
        {
            if (m.mKind == EntityKind::eMudokon && !m.mGone && m.mLive && m.mFollowing && std::abs(m.mLiveX - abe.mX) <= 150 && std::abs(m.mLiveY - abe.mY) <= 130)
            {
                side = m.mLiveX < abe.mX ? -1 : m.mLiveX > abe.mX ? 1 : (abe.mFacingLeft ? 1 : -1);
            }
        }
        // (the open stretch ahead: walks and lift rides from here to the next cover, where he is on each frame of it)
        std::vector<std::pair<s32, bool>> track;
        s32 endNode = cur;
        bool legEndsInCover = false;
        s32 x = nav.Nodes()[cur].mX;
        for (std::size_t k = 0; side != 0 && k < path.size() && k < 8; k++)
        {
            const NavEdge& e = nav.Edges()[path[k]];
            const NavNode& from = nav.Nodes()[e.mFrom];
            const NavNode& to = nav.Nodes()[e.mTo];
            endNode = e.mTo;
            if (e.mKind == EdgeKind::eLift)
            {
                for (s32 f = 0; f < 8 + std::abs(to.mY - from.mY) / 4; f++)
                {
                    track.push_back({x, true});
                }
            }
            else if (e.mKind == EdgeKind::eWalk)
            {
                const s32 n = 2 + std::abs(to.mX - from.mX) * 10 / 25;
                for (s32 f = 0; f < n; f++)
                {
                    track.push_back({from.mX + (to.mX - from.mX) * f / n, !to.mZCover});
                }
                x = to.mX;
            }
            else
            {
                break;
            }
            // (to the first cover after the open: a walk of several cells is one move, and the cells of a cover on the
            // way are not stopped in. From the fall's landing at 487,480, 512 is in the cover of 375..548 and the walk
            // went on to 587 through the open of 549..579.)
            bool opened = false;
            for (const auto& t : track)
            {
                opened = opened || t.second;
            }
            if (to.mZCover && (opened || e.mKind == EdgeKind::eLift))
            {
                legEndsInCover = true;
                break;
            }
        }
        bool open = false;
        for (const auto& t : track)
        {
            open = open || t.second;
        }
        const s32 now = static_cast<s32>(abe.mFrame);
        if (windowOwnsCrossing)
        {
            // ONE owner of the crossing. A leg goes only when it is certain that no Slig of the background can look at it
            // before it is over (ZWindow: from what each is seen to be doing, never from a period), as the short run when that fits
            // and the walk does not; once begun it is the leg to its end (nothing holds it, no ZWatched times it); in the cover he holds
            // and says "follow me" now and then. The walk-out's own answer (ZWatched) is not asked for it, nor SligCycle's gate.
            if (open && legEndsInCover)
            {
                s32 xa = 1 << 20;
                s32 xb = -(1 << 20);
                const bool lift = nav.Edges()[path[0]].mKind == EdgeKind::eLift;
                for (const auto& t : track)
                {
                    // (his box is in the open from the first x it is not wholly in a cover: the cells of a cover on the way, walked from, are not)
                    if (t.second && (lift || !nav.ZCovered(t.first, nav.Nodes()[cur].mY, -13, 13, 53)))
                    {
                        xa = std::min(xa, t.first);
                        xb = std::max(xb, t.first);
                    }
                }
                if (xa > xb)
                {
                    xa = abe.mX;
                    xb = abe.mX;
                }
                const NavNode& endN = nav.Nodes()[endNode];
                const s32 dist = std::abs(endN.mX - nav.Nodes()[cur].mX);
                const s32 walkFrames = lift ? static_cast<s32>(track.size()) : LeadWalkFrames(dist);
                // (the short run: held 6 frames it carries him 100 px and he is at rest 22 frames after the first. It is to a stop of the way whose whole
                // box is in a cover, exactly 100 px on (held 5 frames it still carries him 100: a leg ends only where his whole box is in one cover))
                s32 runDist = 0;
                if (!lift && legEndsInCover)
                {
                    for (std::size_t k = 0; k < path.size() && k < 8; k++)
                    {
                        const NavEdge& re = nav.Edges()[path[k]];
                        const NavNode& rn = nav.Nodes()[re.mTo];
                        if (re.mKind != EdgeKind::eWalk || rn.mY != nav.Nodes()[cur].mY)
                        {
                            break;
                        }
                        const s32 d = std::abs(rn.mX - nav.Nodes()[cur].mX);
                        if (LeadRunStop(nav, rn.mX, rn.mY, d))
                        {
                            runDist = d;
                            mLeadRunStopX = rn.mX;
                        }
                    }
                }
                const s32 runFrames = runDist > 0 ? LeadRunFrames(runDist) : -1;
                mLeadRunHeldNow = (runDist * 6 + 50) / 100;
                const s32 camA = nav.CameraOf(abe.mX, abe.mY - 5);
                const s32 camB = nav.CameraOf(endN.mX, endN.mY - 5);
                std::vector<ZWindow::Slig> sligs;
                for (const SligAt& sl : bot.GetWorld().mSligs)
                {
                    if (sl.mZShoot && !sl.mPossessed && !sl.mAsleep)
                    {
                        const s32 c = nav.CameraOf(sl.mX, sl.mY - 5);
                        if (c == camA || c == camB)
                        {
                            ZWindow::Slig z = ZWindow::From(sl, true, sl.mMotion == 0 ? bot.StoodNowOf(sl) : -1);
                            z.mLeastStand = bot.LeastStandOf(sl);
                            sligs.push_back(z);
                        }
                    }
                }
                const s32 lo = std::min(abe.mX, endN.mX) / 375 * 375;
                const s32 hi = std::max(abe.mX, endN.mX) / 375 * 375 + 374;
                const ZWindow::Leg leg{xa - 13, xb + 26, lo, hi};
                // (the Slig's speed the measured 1.5 px a frame at the most, the bot's 1.6 was the margin of a model: a window of 12 frames fits one)
                ZWindow::Params zp = ZWindow::ParamsFor(true);
                zp.mSpeed100 = 150;
                const s32 certain = ZWindow::FramesCertain(sligs, leg, zp);
                const s32 choice = LeadChoose(certain, runFrames, walkFrames);
                if (choice == 0)
                {
                    if (mLeadZSince < 0)
                    {
                        mLeadZSince = now;
                        bot.Log("leading Mudokons out of the cover at " + std::to_string(abe.mX) + ": the Sligs in the background cannot be certain not to look for " + std::to_string(walkFrames) +
                                " frames (run " + std::to_string(runFrames) + ") to the next cover: certain " + std::to_string(certain) + " frames now, held for the window");
                    }
                    mLeadBest = std::max(mLeadBest, certain);
                    if ((now - mLeadZSince) % 500 < 2)
                    {
                        std::string each;
                        for (const ZWindow::Slig& z : sligs)
                        {
                            each += " [" + std::to_string(z.mX) + (z.mFacingLeft ? "L" : "R") + " phase " + std::to_string(static_cast<s32>(z.mPhase)) + " beat " + std::to_string(z.mLeftEnd) + ".." + std::to_string(z.mRightEnd) +
                                    " pauses " + std::to_string(z.mPauseLeft) + "/" + std::to_string(z.mPauseRight) + " least stand " + std::to_string(z.mLeastStand) + " certain " + std::to_string(ZWindow::FramesCertain(z, leg, zp)) + "]";
                        }
                        bot.Log("holding at " + std::to_string(abe.mX) + " for " + std::to_string(now - mLeadZSince) + " frames, the Sligs:" + each);
                    }
                    if (now - mLeadZSince > kLeadLaps * 1100)
                    {
                        mLeadZSince = -1;
                        const s32 best = mLeadBest;
                        mLeadBest = 0;
                        return TaskStep::Failed("no window for the crossing at " + std::to_string(abe.mX) + " in " + std::to_string(kLeadLaps * 1100) + " frames (the most certain: " + std::to_string(best) + ", " + std::to_string(walkFrames + kLeadMargin) + " needed)", FailWhy::eOther, 0u);
                    }
                    mLastEdge = -1;
                    mSteps--;
                    // (a hold with a follower is stood, never crouched: crouched he says no word and the follower, who stops listening after 540 frames of
                    // its own idle, is gone; the word is owed by the follower's idle frames: the first soon after the hold begins, then every 250)
                    if (LeadWordDue(now, mLeadZSince, mLeadWordAt))
                    {
                        if (abe.mMove == Move::eCrouch)
                        {
                            return TaskStep::Do(Prim::Press(Btn::eUp));
                        }
                        if (abe.mMove == Move::eIdle)
                        {
                            mLeadWordAt = now;
                            return TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
                        }
                    }
                    return TaskStep::Do(Prim::Wait(1));
                }
                bot.Log("leading Mudokons: a window for the " + std::string(choice == 2 ? "run" : "walk") + " to the next cover after " + std::to_string(mLeadZSince < 0 ? 0 : now - mLeadZSince) +
                        " frames (certain " + std::to_string(certain) + ", " + std::to_string(choice == 2 ? runFrames : walkFrames) + " needed)");
                mLeadZSince = -1;
                if (choice == 2)
                {
                    mLeadRunFrom = now;
                    mLeadRunUntil = now + runFrames;
                    mLeadRunBits = static_cast<u32>(mLeadRunStopX < abe.mX ? Btn::eLeft : Btn::eRight) | static_cast<u32>(Btn::eRun);
                    mSteps--;
                    return TaskStep::Do(Prim::Wait(1, mLeadRunBits));
                }
                if (legEndsInCover)
                {
                    mLeadGoUntil = now + walkFrames + 10;
                    mLeadGoFrom = now;
                }
            }
        }
        else
        {
        const SligCycle& cycle = bot.GetSligCycle();
        if (open && mLeadZSince >= 0 && now - mLeadZSince > 3000)
        {
            open = false;
        }
        // (the Brewery's Zulag 11: Sligs of no beat known, as the one of 1365..1417 there, are timed by ZLeap, for him and the
        // ones a few steps behind him; waited on here, it was 3000 frames and out regardless, and shot)
        if (open && !cycle.Known() && bot.GetWorld().mBrewery)
        {
            open = false;
        }
        bool clear = open && cycle.Known();
        for (s32 t = 0; clear && t < static_cast<s32>(track.size()); t++)
        {
            if (!track[t].second)
            {
                continue;
            }
            // (a few frames either side: the walk's steps and the stops between them are not exact)
            for (s32 dt = -4; clear && dt <= 4; dt += 4)
            {
                const u32 seen = cycle.SeenBy(track[t].first, std::max(0, t + dt));
                for (s32 i = 0; clear && i < cycle.Count() && i < 5; i++)
                {
                    clear = !((seen >> i) & 1u) || (cycle.Ahead(i, std::max(0, t + dt)).mX - track[t].first) * side <= 0;
                }
            }
        }
        if (open && !clear)
        {
            if (mLeadZSince < 0)
            {
                mLeadZSince = now;
                bot.Log("leading Mudokons out of the cover at " + std::to_string(abe.mX) + ": waiting till no Slig in the background on their side will face him on the " +
                        std::to_string(track.size()) + " frames to the next cover");
            }
            mLastEdge = -1;
            mSteps--;
            // (and "follow me" again now and then: a follower that stands idle for 540 frames loses interest
            // (Mudokon's FollowingIdle, field_17C_stand_idle_timer), and #6027 sat down at the lift at f=302,833 and was
            // left there)
            if (now - mLeadZSince >= 250 && (now - mLeadZSince) % 250 < 2 && abe.mMove == Move::eIdle)
            {
                return TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
            }
            return TaskStep::Do(Prim::Wait(1));
        }
        if (open && mLeadZSince >= 0)
        {
            bot.Log("leading Mudokons: the way to the next cover is clear of the Sligs on their side after " + std::to_string(now - mLeadZSince) + " frames");
            mLeadZSince = -1;
        }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
