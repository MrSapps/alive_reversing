#include <cmath>
#include "../../../World/WorldView.hpp"
#include "../../TaskBase.hpp"
#include "../../Items/Disarm.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Recruit.hpp"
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

namespace Bot {

// AE, saving them: the follow me when a thing that falls over and over is between it and him, timed for it to come
// under that just after it lands (Bonewerkz' path 3). Said from afar: not done.
std::optional<TaskStep> RecruitTask::TimeTheFollowMeToPassAThingThatFalls(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const AbeState& abe = bot.Abe();
    const bool& listening = talking.mListening;

    // (AE, saving them: the follow me when a thing that falls over and over is between it and him, timed for it to come
    // under that just after it lands. Measured at Bonewerkz' path 3, #12015 at 1649,149 told from 1597 with the crates of
    // 1618..1642 between: begun 4 to 16 frames before a crate lands it passed under unhurt, sooner or later it was
    // crushed. From further off it is that much sooner, at 1.5 a frame.)
    if (listening && bot.IsAe() && bot.SavesMudokons() && !mRemote && mud->mLive && std::abs(abe.mY - mud->mLiveY) <= 10)
    {
        const RockAt* r = GoToTask::FallerBetween(bot.GetWorld(), abe.mX, mud->mLiveX, mud->mLiveY, mud->mHalf);
        // (where it waits up top: seen there, not first seen on its way down)
        if (r && r->mFallIn > 0)
        {
            mFallerTop = r->mY;
        }
        if (r && mFallerTop < 0 && mFallerLearnWaits < 600)
        {
            mFallerLearnWaits++;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (r)
        {
            // (it set off 49 frames after the follow me at #11007, 43 at #12015: told when it comes past them all
            // between their landings either way. Given up on finding that after a while: the middle of it only.)
            // (and the others that hear it with it: #11008 beside #11007 comes too)
            bool clear = true;
            bool middle = mFallerTalkWaits >= 300;
            for (const Entity& e : bot.GetWorld().mEntities)
            {
                if (e.mKind == EntityKind::eMudokon && e.mLive && (e.mId == mMud || (!e.mFollowing && e.mState / 100 == 4 && e.mHalf == mud->mHalf && std::abs(e.mLiveY - mud->mLiveY) <= 10 && std::abs(e.mLiveX - mud->mLiveX) < 60)))
                {
                    clear = clear && GoToTask::FollowMeClear(bot.GetWorld(), e.mLiveX, e.mLiveY, abe.mX, e.mHalf, mFallerTop, 41, 51);
                    middle = middle && GoToTask::FollowMeClear(bot.GetWorld(), e.mLiveX, e.mLiveY, abe.mX, e.mHalf, mFallerTop, 44, 48);
                }
            }
            if (mFallerTalkWaits % 20 == 1)
            {
                bot.Log("(timed follow me: lands in " + std::to_string(GoToTask::FramesToSmash(*r, mFallerTop, mud->mLiveY)) + ", top " + std::to_string(mFallerTop) + ", in " + std::to_string(r->mFallIn) + ", y " + std::to_string(r->mY) + ")");
            }
            if ((mFallerTalkWaits < 80 || (!clear && !middle)) && mFallerTalkWaits < 600)
            {
                if (mFallerTalkWaits++ == 0)
                {
                    bot.Log("a thing that falls between Mudokon#" + std::to_string(mMud) + " and him: the follow me timed to pass it between landings");
                }
                return TaskStep::Do(Prim::Wait(1));
            }
            bot.Log("(timed follow me: " + std::string(clear ? "clear" : middle ? "clear for the middle" : "not clear, waited long enough") + ", lands in " + std::to_string(GoToTask::FramesToSmash(*r, mFallerTop, mud->mLiveY)) + ")");
        }
    }
    return std::nullopt;
}

} // namespace Bot
