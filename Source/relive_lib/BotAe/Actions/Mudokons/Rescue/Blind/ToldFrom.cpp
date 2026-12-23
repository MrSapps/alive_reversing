#include <cmath>
#include "../../../TaskBase.hpp"
#include "../../../../Moves/GoTo.hpp"
#include "../../Recruit.hpp"
#include "../../Rescue.hpp"
#include "../../../Use/Use.hpp"
#include "../../../../BeatWay.hpp"
#include "../../../../ZWindow.hpp"
#include "../../../../Bot.hpp"
#include "../../../../Domain.hpp"
#include "../../../../ThrowArc.hpp"
#include "../../../../FartFlight.hpp"
#include "../../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../TaskHelpers.hpp"

namespace BotAe {

// The walk there: its steps are given until it is done.
std::optional<bool> RescueTask::GoOnWithTheWalkToTheSpot(LeadingBlind& leadingBlind)
{
    TaskStep& step = leadingBlind.mStep;
    Bot& bot = leadingBlind.mBot;
    const std::string& lastFailed = leadingBlind.mLastFailed;

    if (mGo)
    {
        step = mGo->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return false;
        }
        mGo.reset();
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return false;
        }
    }
    return std::nullopt;
}

// A lift brought to its stop: back to working out where to lead it next.
std::optional<bool> RescueTask::EndTheLiftBringingWhenItIsAtItsStop(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;

    if (mBlindPhase == eBlindBringingALift)
    {
        mBlindPhase = eBlindWhereToNext;
        return LeadBlind(bot, mud, portal, lastFailed, step);
    }
    return std::nullopt;
}

// AE, saving them: from where it is told, it hears the hello only in the line of Abe's voice (a cell on its screen);
// with none, a better place is looked for.
std::optional<bool> RescueTask::CheckThatItHearsTheHelloFromThere(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32& mudX = leadingBlind.mMudX;

    // (AE, saving them: where another Mudokon of its screen would answer a hello said from here, the nearest he faces
    // that isn't listening to him yet (Domain::HelloReaches), the hello is said from a cell where it answers, and the
    // follow me from here after it: every one that listens follows. Seen once he is here, its screen loaded. The
    // Mines' path 4, the three blind ones of the ledge of 3412..3462,580: told from 3512,720, #17003 of 3437 and the
    // one beside it at 3462 both followed, and that one walked on into the gap at 3487 and the drill under it.)
    if (bot.IsAe() && bot.SavesMudokons() && !mBlindHelloChecked && mBlindHello < 0 && mBlindTalk >= 0 && !mBlindTalkAll && mud.mLive && !mud.mFollowing && mud.mState / 100 != 4)
    {
        const Domain::Hearer me{mud.mLiveX, mud.mLiveY, mud.mLiveFacingLeft};
        const s32 mudCam = nav.CameraOf(mudX, mud.mLiveY - 5);
        const auto heard = [&nav, &world, &mud, &me](s32 n)
        {
            const NavNode& node = nav.Nodes()[n];
            const s32 cam = nav.CameraOf(node.mX, node.mY - 5);
            std::vector<Domain::Hearer> others;
            for (const Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eMudokon && e.mId != mud.mId && e.mLive && !e.mGone && e.mHalf == mud.mHalf && e.mState / 100 != 4 && nav.CameraOf(e.mLiveX, e.mLiveY - 5) == cam)
                {
                    others.push_back(Domain::Hearer{e.mLiveX, e.mLiveY, e.mLiveFacingLeft});
                }
            }
            return Domain::HelloReaches(node.mX, node.mY, Domain::FaceForHello(node.mX, me), me, others);
        };
        if (!heard(mBlindTalk))
        {
            std::vector<char> got(nav.Nodes().size(), 0);
            std::vector<s32> path;
            nav.FindPath(bot.AbeNode(), [&got](s32 n)
                         {
                             got[n] = 1;
                             return false;
                         }, bot.EdgeCostFn(), path);
            const NavNode& talk = nav.Nodes()[mBlindTalk];
            s32 best = 0;
            for (std::size_t n = 0; n < nav.Nodes().size(); n++)
            {
                const NavNode& node = nav.Nodes()[n];
                const s32 miss = std::abs(node.mX - talk.mX) + std::abs(node.mY - talk.mY);
                if (got[n] && !node.mHazard && !node.mLow && node.mHalf == mud.mHalf && nav.CameraOf(node.mX, node.mY - 5) == mudCam && (mBlindHello < 0 || miss < best) && heard(static_cast<s32>(n)))
                {
                    mBlindHello = static_cast<s32>(n);
                    best = miss;
                }
            }
            if (mBlindHello >= 0)
            {
                mGo = GoToNode(mBlindHello);
                bot.Log("another Mudokon would answer a hello from " + std::to_string(talk.mX) + "," + std::to_string(talk.mY) + ": said from " + std::to_string(nav.Nodes()[mBlindHello].mX) + "," + std::to_string(nav.Nodes()[mBlindHello].mY));
            }
        }
    }
    return std::nullopt;
}

// The walk to where the hello is said from: its steps are given until it is done.
std::optional<bool> RescueTask::GoOnWithTheWalkToTheCellItIsHelloedFrom(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;

    if (mGo)
    {
        return LeadBlind(bot, mud, portal, lastFailed, step);
    }
    return std::nullopt;
}

// AE, saving them, the Brewery's Zulag 7: a group at the lift: all listening and facing their way first.
std::optional<bool> RescueTask::WaitForTheGroupToListenAndFaceTheirWay(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    TaskStep& step = leadingBlind.mStep;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    const World& world = bot.GetWorld();
    const s32& cell = leadingBlind.mCell;

    // (AE, saving them, the Brewery's Zulag 7: all o' ya led onto a lift to be ridden together, the follow me only once
    // every blind one by it listens and faces the way they go, so that they set off together. c46: #1000 and #3003
    // both at 1537,1500, #3003 facing away; it turned at the follow me and set off 60 frames behind, the wait said as
    // #1000 came onto the lift of 1625..1701 left it at 1562, and each follow me after that walked the one on the
    // lift back off it towards him, the two swapping places until they were given up)
    if (ZulagSevenGroupRide(bot) && BlindGroupBy(world, mud, 4 * cell).size() >= 2)
    {
        std::vector<const Entity*> group = BlindGroupBy(world, mud, 4 * cell);
        bool deaf = false;
        bool ready = true;
        for (const Entity* e : group)
        {
            deaf = deaf || e->mState / 100 != 4;
            ready = ready && e->mState / 100 == 4 && !e->mLiveMoving && e->mLiveFacingLeft == (mBlindDir < 0);
        }
        if (deaf && mBlindFaceHellos < 3)
        {
            mBlindFaceHellos++;
            bot.Log("all o' ya, said to the " + std::to_string(group.size()) + " blind Mudokons by the lift before the follow me");
            mRecruit = std::make_unique<RecruitTask>(mMud);
            mRecruit->SetSide(mBlindDir);
            mRecruit->SetRemote(true);
            mRecruit->SetAll(true);
            mRecruit->SetHelloOnly(true);
            mBlindHelloing = true;
            mBlindPhase = eBlindBeingTold;
            mBlindAhead = false;
            return LeadBlind(bot, mud, portal, lastFailed, step);
        }
        if (!ready && ++mBlindFaceWaits < 150)
        {
            step = TaskStep::Do(Prim::Wait(1));
            return false;
        }
        bot.Log("the " + std::to_string(group.size()) + " blind Mudokons by the lift " + (ready ? "listen, facing their way" : "not all facing their way") + ": follow me (" + std::to_string(mBlindFaceWaits) + " frames waited)");
    }
    return std::nullopt;
}

// Bringing a lift on its way to its stop, or going to where it is told to follow from: the way there; the hello
// checked to be heard, a drill waited for, a group waited for; then the follow me.
bool RescueTask::GoToWhereItIsToldFrom(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;

    if (const std::optional<bool> outcome = GoOnWithTheWalkToTheSpot(leadingBlind))
    {
        return *outcome;
    }
    if (const std::optional<bool> outcome = EndTheLiftBringingWhenItIsAtItsStop(leadingBlind))
    {
        return *outcome;
    }
    if (const std::optional<bool> outcome = CheckThatItHearsTheHelloFromThere(leadingBlind))
    {
        return *outcome;
    }
    mBlindHelloChecked = true;
    if (const std::optional<bool> outcome = GoOnWithTheWalkToTheCellItIsHelloedFrom(leadingBlind))
    {
        return *outcome;
    }
    if (const std::optional<bool> outcome = WaitForTheDrillBeforeTheFollowMe(leadingBlind))
    {
        return *outcome;
    }
    if (const std::optional<bool> outcome = WaitForTheGroupToListenAndFaceTheirWay(leadingBlind))
    {
        return *outcome;
    }
    mRecruit = std::make_unique<RecruitTask>(mMud);
    mRecruit->SetSide(mBlindDir);
    mRecruit->SetRemote(true);
    mRecruit->SetAll(mBlindTalkAll);
    if (mBlindHello >= 0)
    {
        mRecruit->SetHelloOnly(true);
        mBlindHelloing = true;
    }
    mBlindPhase = eBlindBeingTold;
    mBlindAhead = false;
    return LeadBlind(bot, mud, portal, lastFailed, step);
}

} // namespace BotAe
