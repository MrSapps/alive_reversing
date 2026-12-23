#include <cmath>
#include "../../TaskBase.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../ScrabWary.hpp"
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

namespace BotAe {

// Since when the Mudokon led over the floor is seen following: the 150 idle frames before it gives up run from the
// last word.
std::optional<TaskStep> ScrabWaryTask::NoteWhetherTheMudokonToldToFollowIsFollowing(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const bool& t6x = waiting.mT6x;

    // ("follow me" last: said while the Scrab is at the near end of its beat, the go some 60 frames on; Mudokon::Brain_10
    // forgets it after 150 idle frames)
    if (mSayMud != 0 && !t6x)
    {
        // (since when it is seen following: the 150 idle frames before it gives up run from the last word, which may be the plan's own tell)
        const Entity* seen = world.Find(mSayMud);
        if (seen && seen->mLive && seen->mFollowing)
        {
            mFollowSeenAt = mFollowSeenAt < 0 ? static_cast<s32>(abe.mFrame) : mFollowSeenAt;
        }
        else
        {
            mFollowSeenAt = -1;
        }
    }
    return std::nullopt;
}

// The go has not come inside its limit: the Mudokon is told again with the next walk of the Scrab.
std::optional<TaskStep> ScrabWaryTask::TellItAgainWhenTheGoDidNotComeInTime(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const AbeState& abe = bot.Abe();
    const bool& t6x = waiting.mT6x;

    if (!t6x && mSayMud != 0 && mSaidFollow && !mSay && static_cast<s32>(abe.mFrame) - mSaidAt > 140)
    {
        // (the go has not come inside its limit: told again with the next walk of the Scrab)
        mSaidFollow = false;
    }
    return std::nullopt;
}

// Told again only when it is seen no longer following: a go between the hello and the follow me leaves it listening,
// not following.
std::optional<TaskStep> ScrabWaryTask::TellItAgainOnlyWhenItIsNoLongerFollowing(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();

    if (mSayMud != 0 && mSaidFollow && !mSay && static_cast<s32>(abe.mFrame) - mSaidAt > 40)
    {
        // (told again only when it is seen no longer following: a tell is a hello that stops it to listen, then the follow me, and a go
        // between them leaves it listening, not following)
        const Entity* told = world.Find(mSayMud);
        if (told && told->mLive && !told->mFollowing)
        {
            mSaidFollow = false;
        }
    }
    return std::nullopt;
}

// "Follow me" to the Mudokon, as the Scrab walks away and about 60 frames of its walk short of the go (it forgets it
// after 150 idle frames); no moment is taken while it is said.
std::optional<TaskStep> ScrabWaryTask::SayFollowMeToTheMudokonJustBeforeTheGo(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();
    const std::vector<char>& hot = waiting.mHot;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;
    bool& moment = waiting.mMoment;
    const NavEdge& dropEdge = nav.Edges()[stint.mPath[0]];
    const s32& goalOnFloor = waiting.mGoalOnFloor;
    const bool& t6x = waiting.mT6x;

    if (mSayMud != 0 && !mSaidFollow)
    {
        // (the Scrab walking away and about 60 frames of its walk short of the go: the Mudokon forgets it after 150 idle frames)
        // (a tell is about 64 frames and the Mudokon, standing at its floor's end where it can't walk, gives up 150 idle frames after it: the
        // tell is begun as the Scrab turns at the near end of its beat, the go then comes some 60 frames on, inside the limit)
        const s32 goalX = goalOnFloor;
        bool nearEnd = !t6x ? GoMoment(bot, dropEdge, hot, goalX, nullptr, 400, 36, true) : (mWaits >= 400 || GoMoment(bot, dropEdge, hot, goalX, nullptr, 150));
        // (the race's own clock when the race decides: not the Scrab's turn at the end of its beat)
        if (mChaseDecides)
        {
            nearEnd = mWordNow;
        }
        const Entity* followed = world.Find(mSayMud);
        if (!t6x && !mSay && nearEnd && followed && followed->mLive && followed->mFollowing && mFollowSeenAt >= 0 && static_cast<s32>(abe.mFrame) - mFollowSeenAt < 80)
        {
            // (already following: not told again, a hello would stop it to listen and the go might come between the hello and the follow me)
            mSaidFollow = true;
            mSaidAt = static_cast<s32>(abe.mFrame);
        }
        else if (!t6x && !mSay && nearEnd && followed && followed->mLive && followed->mFollowing)
        {
            // (following, but its 150 idle frames run from the last word: "follow me" once more, no hello that would stop it to listen)
            mSaidFollow = true;
            mSaidAt = static_cast<s32>(abe.mFrame);
            mFollowSeenAt = mSaidAt;
            bot.Log("follow me said again: it follows, the last word was long ago");
            return TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
        }
        else if (!mSay && nearEnd)
        {
            auto talk = std::make_unique<RecruitTask>(mSayMud);
            talk->SetRemote(true);
            mSay = std::move(talk);
            bot.Log("follow me said now, with the go not far off");
        }
        if (mSay)
        {
            const TaskStep said = mSay->Next(bot, "");
            if (said.mKind == TaskStep::Kind::ePrim)
            {
                return said;
            }
            mSay.reset();
            if (said.mKind == TaskStep::Kind::eFailed)
            {
                // (another Mudokon is nearer to him: its hello goes to that one, the plan is made again for it)
                return said;
            }
            mSaidFollow = true;
            mSaidAt = static_cast<s32>(abe.mFrame);
        }
        moment = false;
    }
    return std::nullopt;
}

} // namespace BotAe
