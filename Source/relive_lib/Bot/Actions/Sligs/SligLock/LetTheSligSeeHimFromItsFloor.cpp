#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../SligLock.hpp"
#include "../../Use/Use.hpp"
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

#include "Going.hpp"

namespace Bot {

// He is shown to the Slig from its floor: waits for it to see him, then runs on ahead so that it comes after him.
std::optional<TaskStep> SligLockTask::LetTheSligSeeHimFromItsFloor(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();

    if (mShow >= 0)
    {
        const AbeState& abe = bot.Abe();
        const s32 cam = nav.CameraOf(abe.mX, abe.mY - 5);
        // (seen: it says "Freeze!". Facing him is not enough: it was at the end of its beat, turning, and he
        // went before it had looked)
        bool seen = false;
        for (const SligAt& s : world.mSligs)
        {
            seen = seen || (!s.mPossessed && !s.mAsleep && s.mHalf == abe.mHalfScale && std::abs(s.mY - abe.mY) <= 45 && nav.CameraOf(s.mX, s.mY - 5) == cam && s.mFacingLeft == (s.mX > abe.mX) && s.mMotion == kSligFreeze);
        }
        // (or down on its floor behind it, with it to turn and see him there: on at once at a run, not to where
        // it sees him first and stood there in its sight till it has. The brewery's Zulag 4: "climb down behind
        // him and run left. He'll chase you"; walked to 762 first, he was shot there as he got to it.)
        const bool down = mShowDown && std::abs(abe.mY - nav.Nodes()[mShow].mY) <= 30 && abe.mHalfScale == nav.Nodes()[mShow].mHalf && abe.Settled();
        if (seen || down || mShowWaits > 900)
        {
            bot.Log(seen ? "the Slig has seen him: off to the ledge" : down ? "down on the Slig's floor: off to the ledge in its sight" : "the Slig never turned to him: off to the ledge");
            // (off its screen at once, at a run: it shoots 30 frames after it has said "Freeze!", and one
            // that has shot doesn't come after him. Zulag 14: the way to the ledge first waited 21 frames, then
            // walked, and he went off its screen as it fired.)
            mFleeCam = cam;
            mFleeRight = nav.Nodes()[mPerch].mX > abe.mX;
            mFleeFrames = 0;
            mFleeJumped = false;
            mShow = -1;
            mShowDown = false;
            mAtShow = false;
            mToShow.reset();
            const s32 perch = mPerch;
            mLure = std::make_unique<GoToTask>("to where the Slig is taken over from", [perch](s32 n)
                                               { return n == perch; });
            mLure->SetHurry(true);
            mWaits = -900;
        }
        else if (bot.AbeNode() != mShow && !mAtShow)
        {
            // (not down onto its floor by it: as it comes it walks on past, and he goes down behind it. The
            // brewery's Zulag 4, the Slig of the lever at 837,640: "When he passes right, climb down behind him and
            // run left". Down at once, he landed beside it and was shot.)
            // (and the one called has to be out first: it is let out a while after the lever)
            const NavNode& showAt = nav.Nodes()[mShow];
            bool near = false;
            bool any = false;
            for (const SligAt& s : world.mSligs)
            {
                const bool there = !s.mPossessed && !s.mAsleep && s.mHalf == showAt.mHalf && std::abs(s.mY - showAt.mY) <= 45;
                any = any || there;
                // (one that walks away from the way he is to go is behind him by the time he is down, with enough
                // of its beat still ahead of it, by the stretch it has been seen to walk: under him or not yet, as
                // he hangs from the ledge he is not on its floor. The brewery's Zulag 4: a beat of 837..937 under
                // the ledge at 887, down as it passed at 892, and it had turned 50 from him as he landed.)
                if (there && s.mMotion == kSligWalking)
                {
                    mShowLo = mShowLo > mShowHi ? s.mX : std::min(mShowLo, s.mX);
                    mShowHi = std::max(mShowHi, s.mX);
                }
                const bool perchLeft = nav.Nodes()[mPerch].mX < abe.mX;
                const s32 ahead = mShowLo > mShowHi ? kShowRoom : perchLeft ? mShowHi - s.mX : s.mX - mShowLo;
                const bool passed = s.mMotion == kSligWalking && ahead >= kShowRoom && (perchLeft ? !s.mFacingLeft : s.mFacingLeft);
                near = near || (there && !passed && std::abs(s.mX - abe.mX) < 200);
            }
            // (only while he stands up there: once on his way down, hung from the ledge, he is let go at once,
            // not held there in its sight. The brewery's Zulag 4: held hung under 887,640 for 48 frames as the
            // Slig turned at 937 and shot him.)
            if ((near || (!any && mShowNearWaits < 300)) && abe.mY < showAt.mY - 30 && abe.mMove == Move::eIdle && mShowNearWaits++ < 900)
            {
                mToShow.reset();
                mShowDown = false;
                return TaskStep::Do(Prim::Wait(1));
            }
            // (on his way down onto its floor, and on along it to where it sees him: that is the way off it, not a
            // run from it instead. The brewery's Zulag 4: down behind it as it walked away, he turned back past it
            // as it turned and was shot.)
            // (not when shown again, the Brewery, mShowAgains: he comes onto its floor off its screen, by the well, and
            // is to be seen at the cell first. Down by the well at 637,720 he ran back up it at once, unseen.)
            mShowDown = mShowAgains == 0;
            if (!mToShow)
            {
                const s32 show = mShow;
                mToShow = std::make_unique<GoToTask>("to where the Slig sees him", [show](s32 n)
                                                     { return n == show; });
                // (down when this says so, by the Slig's beat: held up there by the walk's own waits for the Slig
                // to leave, which it never does, he went down when they ran out, as it turned)
                mToShow->SetDropTimed();
            }
            const TaskStep step = mToShow->Next(bot, lastFailed);
            if (step.mKind == TaskStep::Kind::ePrim || step.mKind == TaskStep::Kind::eFailed)
            {
                return step;
            }
            mToShow.reset();
            return TaskStep::Do(Prim::Wait(1));
        }
        else
        {
            mAtShow = true;
            mShowWaits++;
            return TaskStep::Do(Prim::Wait(1));
        }
    }
    return std::nullopt;
}

} // namespace Bot
