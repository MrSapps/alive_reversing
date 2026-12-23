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

// AE: out of cover into the open under Slig(s) in the background: followers wait, he crosses alone, then calls them
// over.
std::optional<TaskStep> GoToTask::LeaveFollowersBehindBeforeBackgroundSligs(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const bool& atGoal = going.mAtGoal;
    bool& led = going.mLed;

    // (AE, saving them, the Brewery: out of a cover into the open under Sligs in the background, the ones following told to
    // wait first, he crosses alone, and from the next cover on their screen they are called over. The burst is aimed at
    // him and hits the one a step behind him; alone, they are not shot at. Zulag 11: "After the 'A' door, make them
    // "Wait" while you cross, then call them all over; the Slig only shoots at you, but he'll hit them if they're with
    // you when you cross." mBgSplit: 1 told to wait, he on his way; 2 called, waited for.)
    if (mLeading && !atGoal && bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && mFallerLead == 0)
    {
        const World& world = bot.GetWorld();
        const s32 now = static_cast<s32>(abe.mFrame);
        const s32 cam = nav.CameraOf(abe.mX, abe.mY - 5);
        const NavNode& here = nav.Nodes()[cur];
        if (mBgSplit == 0 && led && !path.empty() && abe.Settled() && abe.mMove == Move::eIdle && here.mZCover && cur != mBgSplitFrom &&
            ZShooterAbout(nav, world, abe.mX, abe.mY))
        {
            // (the way on leaves the cover on this screen, to the next cover on this screen too: from there they are called,
            // and they hear him on their screen only. Where the next cover is on the next screen they come along, as the
            // walkthrough has them on Zulag 11's first screen: "follow you over the ledge behind the boxes, then run across
            // to the next screen".)
            bool open = false;
            s32 coverHere = -1;
            for (std::size_t k = 0; k < path.size() && k < 12; k++)
            {
                const s32 toNode = nav.Edges()[path[k]].mTo;
                const NavNode& to = nav.Nodes()[toNode];
                // (along his floor only: called from below a ledge, they come to its edge and stop there. Zulag 11: told
                // to wait at 1162,1440 and called from 1312,1500, #5000 stood at 1287,1440 for 900 frames. "have them all
                // follow you over the ledge behind the boxes")
                if (nav.CameraOf(to.mX, to.mY - 5) != cam || std::abs(to.mY - here.mY) > 10 || (nav.Edges()[path[k]].mKind != EdgeKind::eWalk && nav.Edges()[path[k]].mKind != EdgeKind::eRoll))
                {
                    break;
                }
                if (!to.mZCover)
                {
                    open = true;
                }
                else if (open)
                {
                    coverHere = toNode;
                    break;
                }
            }
            open = open && coverHere >= 0;
            std::vector<u32> near;
            for (const Entity& e : world.mEntities)
            {
                if (e.mKind == EntityKind::eMudokon && e.mLive && !e.mGone && e.mFollowing && e.mHalf == abe.mHalfScale && std::abs(e.mLiveY - abe.mY) <= 30 &&
                    std::abs(e.mLiveX - abe.mX) <= 120)
                {
                    near.push_back(e.mId);
                }
            }
            if (open && !near.empty())
            {
                mBgSplit = 1;
                mBgSplitGos = 0;
                mBgSplitFrom = cur;
                mBgSplitX = abe.mX;
                mBgSplitSince = now;
                mBgWaiters = near;
                mBgSplitCover = coverHere;
                bot.Log("out of the cover at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " under the Sligs in the background: the " + std::to_string(near.size()) +
                        " following told to wait, he crosses alone and calls them over");
                return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
            }
        }
        if (mBgSplit != 0 && now - mBgSplitSince > 4000)
        {
            // (a failure of the lead, so that it is not begun again for good: Zulag 11 at 1987,1500, told to wait and given
            // up on over and over for 80,000 frames)
            mBgSplit = 0;
            return TaskStep::Failed("the ones told to wait under the Sligs in the background: given up on after 4000 frames");
        }
        // (from the first cover past the open on their screen, or, where the way on leaves their screen first, from the last
        // cell of it: they hear him on their screen only. Zulag 11's first screen: from 1262,1440 his way went on through
        // 1312 and 1412 to the cover of 1512 on the next screen, and they were never called.)
        bool leaving = false;
        for (std::size_t k = 0; mBgSplit == 1 && k < path.size() && k < 8; k++)
        {
            const NavNode& to = nav.Nodes()[nav.Edges()[path[k]].mTo];
            if (nav.CameraOf(to.mX, to.mY - 5) != cam)
            {
                leaving = true;
                break;
            }
            if (to.mZCover)
            {
                break;
            }
        }
        // (on to that cover, and no further: the way on from there may go on without a stop in it. Zulag 11: from 1262,1440
        // down to 1312,1500 and on through 1412 to the next screen.)
        if (mBgSplit == 1 && cur != mBgSplitCover && mBgSplitCover >= 0 && cur == mBgSplitFrom && abe.Settled() && abe.mMove == Move::eIdle && mBgSplitGos++ == 0)
        {
            const s32 coverNode = mBgSplitCover;
            mStop = std::make_unique<GoToTask>("to the cover past the open, alone", [coverNode](s32 n)
                                               {
                                                   return n == coverNode;
                                               });
            return Next(bot, "");
        }
        (void)leaving;
        if (mBgSplit == 1 && abe.Settled() && cur != mBgSplitFrom && (cur == mBgSplitCover || std::abs(abe.mX - mBgSplitX) >= 50) && here.mZCover && (abe.mMove == Move::eIdle || abe.mMove == Move::eCrouch))
        {
            u32 waiter = 0;
            bool any = false;
            for (const u32 id : mBgWaiters)
            {
                const Entity* m = world.Find(id);
                if (m && m->mLive && !m->mGone && !m->mFollowing)
                {
                    any = true;
                    waiter = nav.CameraOf(m->mLiveX, m->mLiveY - 5) == cam ? id : waiter;
                }
            }
            if (!any)
            {
                mBgSplit = 0;
            }
            else if (waiter != 0)
            {
                // (up to talk from a cover; out of one, the talk itself is timed for their backs, RecruitTask's ZHoldForTalk)
                if (abe.mMove == Move::eCrouch && here.mZCover)
                {
                    return TaskStep::Do(Prim::Press(Btn::eUp));
                }
                mBgSplit = 2;
                mBgSplitSince = now;
                bot.Log("in the cover at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": the ones told to wait called over");
                auto call = std::make_unique<RecruitTask>(waiter);
                call->SetRemote(true);
                call->SetAll(true);
                mStop = std::move(call);
                return Next(bot, "");
            }
            else
            {
                bot.Log("the ones told to wait under the Sligs in the background are off his screen: left to be told again");
                mBgSplit = 0;
            }
        }
        if (mBgSplit == 2)
        {
            bool all = true;
            for (const u32 id : mBgWaiters)
            {
                const Entity* m = world.Find(id);
                all = all && (!m || !m->mLive || m->mGone || (m->mFollowing && std::abs(m->mLiveX - abe.mX) <= 60 && std::abs(m->mLiveY - abe.mY) <= 30));
            }
            if (all || now - mBgSplitSince > 900)
            {
                bot.Log(std::string("the ones called over ") + (all ? "are with him" : "did not all come: on") + " at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY));
                mBgSplit = 0;
                mBgSplitFrom = all ? -1 : cur;
            }
            else
            {
                // (waited for down, out of a cover: as he waited there before)
                mSteps--;
                if (!here.mZCover && abe.Settled() && abe.mMove == Move::eIdle && !here.mLow)
                {
                    return TaskStep::Do(Prim::Press(Btn::eDown));
                }
                return TaskStep::Do(Prim::Wait(1));
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
