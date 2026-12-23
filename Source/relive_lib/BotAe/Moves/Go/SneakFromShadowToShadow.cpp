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
#include "../../../MapWrapper.hpp"


namespace BotAe {

// AE: along a floor out of one shadow to the next: only when no Slig of the floor can see him on the way.
std::optional<TaskStep> GoToTask::SneakFromShadowToShadow(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // (AE, saving them, the Brewery's path 15, Secret 27: along the floor of 460 out of a shadow to the next one of his way,
    // or on to the last cell of his way on that floor, only when no Slig of the floor may see him on the way, whatever the
    // lengths of their pauses (FloorLegSeen); till then he stays in the shadow. "Drop off the ledge into the shadows while
    // the Slig's away. When he comes back, sneak along immediately behind him to the next screen, stopping in the first
    // shadow ... You may need to wait a while again for the patrol patterns to match up". Timed by the Sligs' backs alone,
    // he was seen out of the shadows of 862 and 1237 and shot 28 to 78 times, and the secret given up, b20.)
    // (or from a cell of that floor on a screen none of its Sligs can be on: back from 2037 for the ring, he ran on into the
    // sight of the Slig of 1355..1795 and was shot 8 times, and the trip given up, s27 build 7)
    const auto offTheirScreens = [&bot, &nav, cur]()
    {
        const NavNode& at = nav.Nodes()[cur];
        const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
        for (const SligAt& s : bot.GetWorld().mSligs)
        {
            s32 lo = s.mX;
            s32 hi = s.mX;
            if (s.mAsleep || s.mPossessed || s.mHalf != at.mHalf || std::abs(s.mY - at.mY) > 10)
            {
                continue;
            }
            if (!bot.BeatOf(s, lo, hi))
            {
                lo = hi = s.mX;
            }
            if (nav.CameraOf(s.mX, at.mY - 5) == cam || nav.CameraOf(lo, at.mY - 5) == cam || nav.CameraOf(hi, at.mY - 5) == cam)
            {
                return false;
            }
        }
        for (const Entity& ent : bot.GetWorld().mEntities)
        {
            if (ent.mKind == EntityKind::eSlig && !ent.mGone && !ent.mLive && ent.mHalf == at.mHalf && std::abs(ent.mY2 - at.mY) <= 10 && nav.CameraOf(ent.CentreX(), at.mY - 5) == cam)
            {
                return false;
            }
        }
        return true;
    };
    if (bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && abe.mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && nav.Input().mPath == 15 &&
        !bot.GetWorld().mInvisible && first.mKind == EdgeKind::eWalk && (nav.Nodes()[cur].mHidden || nav.Nodes()[cur].mHiddenStill || offTheirScreens()))
    {
        s32& floorWaits = bot.FloorWaits(abe.mLevel, nav.Input().mPath);
        // (stood still first: just stopped in the shadow of 862, the shadow rules below had him on out of it at once)
        if ((!abe.Settled() || !abe.mOnGround) && floorWaits < 12000)
        {
            floorWaits++;
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        const NavNode& here = nav.Nodes()[cur];
        s32 toX = here.mX;
        bool shade = false;
        for (const s32 idx : path)
        {
            const NavEdge& e = nav.Edges()[idx];
            const NavNode& stop = nav.Nodes()[e.mTo];
            if (e.mKind != EdgeKind::eWalk || stop.mLine != here.mLine)
            {
                break;
            }
            toX = stop.mX;
            if (stop.mHidden)
            {
                shade = true;
                break;
            }
        }
        std::vector<FloorSlig> sligs;
        std::string which;
        const auto addSlig = [&](const SligAt& s, bool unseen)
        {
            FloorSlig f;
            f.mSlig = s;
            f.mUnseen = unseen;
            s32 lo = 0;
            s32 hi = 0;
            // (one not seen: on the way it faces, as each one came on when he got onto the screen next to its own; the beats the
            // path's bounds give for them were wrong, 1067..1407 for both the one of 912..1262 and the one of 1312..1412)
            if (!unseen && bot.BeatOf(s, lo, hi) && hi - lo > 100)
            {
                // (Slig::Brain_21_Walking: it stands once it is two cells short of its bounds, as its walk lets it)
                f.mLeftSoon = lo + 50 - kSligStopMin;
                f.mLeftEnd = lo + 50 - kSligStopMax;
                f.mRightSoon = hi - 50 + kSligStopMin;
                f.mRightEnd = hi - 50 + kSligStopMax;
            }
            else if (unseen)
            {
                // (one not seen, whose beat isn't known: on the way it faces, 150 at least before it may turn)
                f.mLeftSoon = s.mX - 150;
                f.mLeftEnd = s.mX - 600;
                f.mRightSoon = s.mX + 150;
                f.mRightEnd = s.mX + 600;
            }
            else
            {
                f.mLeftSoon = f.mLeftEnd = s.mX;
                f.mRightSoon = f.mRightEnd = s.mX;
            }
            sligs.push_back(f);
            which += " " + std::to_string(s.mX) + (s.mFacingLeft ? "L" : "R") + "m" + std::to_string(s.mMotion) + "(" + std::to_string(f.mLeftEnd) + ".." + std::to_string(f.mRightEnd) + " p" + std::to_string(s.mPauseLeft) + "/" + std::to_string(s.mPauseRight) +
                     (unseen ? " unseen" : "") + ")";
        };
        for (const SligAt& s : bot.GetWorld().mSligs)
        {
            if (!s.mAsleep && !s.mPossessed && s.mHalf == here.mHalf && std::abs(s.mY - here.mY) <= 10)
            {
                addSlig(s, false);
            }
        }
        // (and those of the floor whose screens aren't loaded, where the map starts them: the one of 912..1262 comes on
        // as he gets onto its screen)
        for (const Entity& ent : bot.GetWorld().mEntities)
        {
            if (ent.mKind != EntityKind::eSlig || ent.mGone || ent.mLive || ent.mSwitch > 1 || ent.mHalf != here.mHalf || std::abs(ent.mY2 - here.mY) > 10)
            {
                continue;
            }
            bool seen = false;
            for (const SligAt& live : bot.GetWorld().mSligs)
            {
                seen = seen || live.mId == ent.mId;
            }
            if (!seen)
            {
                SligAt at;
                at.mX = ent.CentreX();
                at.mY = ent.mY2;
                at.mHalf = ent.mHalf;
                at.mFacingLeft = ent.mOp == 1;
                at.mSeen = false;
                at.mId = ent.mId;
                addSlig(at, true);
            }
        }
        if (toX != here.mX && !sligs.empty())
        {
            FloorLeg leg;
            leg.mFromX = here.mX;
            leg.mToX = toX;
            // (sneaking, which makes no noise, to a shadow; on at a run, which makes none either, to the end of his way on the floor)
            leg.mSpeed100 = shade ? 250 : 625;
            leg.mStart = shade ? 4 : 8;
            leg.mAfter = shade ? 0 : 40;
            // (saving them: the cell he walks to is the one he stands at for the task, hello and ring 140 frames: the floor's Sligs
            // are to leave him unseen there that long, not for the 40 after the walk. nec/f_m11: hello said at 1337 with the floor's
            // Slig 70 off coming back)
            if (!shade && bot.SavesMudokons() && bot.GoalStandFrames() > 0 && !path.empty() && toX == nav.Nodes()[nav.Edges()[path.back()].mTo].mX)
            {
                leg.mAfter = FloorLegAfter(leg.mAfter, bot.GoalStandFrames());
            }
            const s32 y = here.mY;
            const auto camOf = [&nav, y](s32 x) { return nav.CameraOf(x, y - 5); };
            // (a run is heard by the Sligs of his screen, and the one he runs up behind turns to him: back from 2037 for the
            // ring, at a run behind the Slig of 1205..1420, he was shot at 1428 and 1337 six times a seed, s27 build 21.
            // Walked, he is heard as well: sneaked to the last cell, unless a run is unheard and unseen.)
            leg.mNoisy = !shade;
            s32 seenAt = FloorLegSeen(sligs, leg, camOf);
            bool run = !shade;
            if (seenAt >= 0 && !shade)
            {
                FloorLeg quiet = leg;
                quiet.mSpeed100 = 250;
                quiet.mStart = 4;
                quiet.mNoisy = false;
                const s32 quietSeen = FloorLegSeen(sligs, quiet, camOf);
                if (quietSeen < 0)
                {
                    seenAt = -1;
                    run = false;
                }
            }
            // (to a shadow out of the open: at a run when a sneak would be seen, if no Slig of his screen hears it)
            if (seenAt >= 0 && shade && !here.mHidden && !here.mHiddenStill)
            {
                FloorLeg fast = leg;
                fast.mSpeed100 = 625;
                fast.mStart = 8;
                fast.mNoisy = true;
                const s32 fastSeen = FloorLegSeen(sligs, fast, camOf);
                if (fastSeen < 0)
                {
                    seenAt = -1;
                    run = true;
                }
            }
            // (or at a run as far as the last cell of his way on no screen a Slig of the floor can be on, and on from there
            // sneaking: from 2037 to the shadow of 1387 a sneak all the way was always seen and a run all the way heard by
            // the Slig of 1205..1420 as he came onto its screen, and he waited 8000 frames at 2037, s27 build 22)
            if (seenAt >= 0)
            {
                s32 stopX = here.mX;
                for (const s32 idx : path)
                {
                    const NavEdge& e = nav.Edges()[idx];
                    const NavNode& stop = nav.Nodes()[e.mTo];
                    if (e.mKind != EdgeKind::eWalk || stop.mLine != here.mLine || stop.mX == toX)
                    {
                        break;
                    }
                    const s32 cam = camOf(stop.mX);
                    bool theirs = false;
                    for (const FloorSlig& f : sligs)
                    {
                        const s32 lo = camOf(std::min(f.mLeftEnd, f.mSlig.mX));
                        const s32 hi = camOf(std::max(f.mRightEnd, f.mSlig.mX));
                        theirs = theirs || (cam >= std::min(lo, hi) && cam <= std::max(lo, hi));
                    }
                    if (theirs)
                    {
                        break;
                    }
                    stopX = stop.mX;
                }
                if (stopX != here.mX)
                {
                    FloorLeg part = leg;
                    part.mToX = stopX;
                    part.mSpeed100 = 625;
                    part.mStart = 8;
                    part.mAfter = 40;
                    part.mNoisy = true;
                    if (FloorLegSeen(sligs, part, camOf) < 0)
                    {
                        bot.Log("out of the shadow at " + std::to_string(here.mX) + "," + std::to_string(here.mY) + " at a run to " + std::to_string(stopX) + ", the last cell of his way to " + std::to_string(toX) +
                                " off the screens of the floor's Sligs:" + which);
                        floorWaits++;
                        return TaskStep::Do(Prim::MoveTo(stopX, Gait::eRun));
                    }
                }
            }
            // (not for ever: a step failed, which is given up on in time, and the path with it)
            if (seenAt >= 0 && floorWaits >= 12000)
            {
                return TaskStep::Failed("no way along the floor to " + std::to_string(toX) + " out of the sight of its Sligs");
            }
            if (seenAt >= 0)
            {
                if (floorWaits % 2000 == 0)
                {
                    bot.Log("in the shadow at " + std::to_string(here.mX) + "," + std::to_string(here.mY) + ": on to " + std::to_string(toX) + " when no Slig of the floor can see him on the way (seen " +
                            std::to_string(seenAt) + " frames on now):" + which);
                }
                floorWaits++;
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log("out of the shadow at " + std::to_string(here.mX) + "," + std::to_string(here.mY) + " to " + std::to_string(toX) + (shade ? " (a shadow)" : "") + (run ? " at a run" : "") + " after " + std::to_string(floorWaits) +
                    " frames: no Slig of the floor sees him on the way:" + which);
            floorWaits++;
            return TaskStep::Do(Prim::MoveTo(toX, run ? Gait::eRun : Gait::eSneak));
        }
    }
    return std::nullopt;
}

} // namespace BotAe
