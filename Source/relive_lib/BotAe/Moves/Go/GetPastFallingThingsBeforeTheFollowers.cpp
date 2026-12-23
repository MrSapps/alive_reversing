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

// AE: past a thing that falls over and over: followers wait short of it, he passes, then calls them just after it
// lands.
std::optional<TaskStep> GoToTask::GetPastFallingThingsBeforeTheFollowers(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    std::vector<s32>& path = going.mPath;
    bool& led = going.mLed;

    // (AE, saving them: past a thing that falls over and over, on his own: the ones following told to wait short of it, he
    // goes past it, and from there they are told to follow again, timed for them to come under it just after it lands
    // (RecruitTask). Bonewerkz' path 3, Annex 7: "Run past the falling crates yourself, then ... say Follow me just after a
    // crate lands". Led after him under the crates of 1987,159, one of #11007 and #11008 was crushed every time.)
    if (mLeading && bot.IsAe() && bot.SavesMudokons())
    {
        const World& world = bot.GetWorld();
        const s32 step = NavGraph::GridStep(abe.mHalfScale);
        if (mFallerLead == 0 && led && abe.Settled() && abe.mMove == Move::eIdle)
        {
            bool near = false;
            for (const Entity& e : world.mEntities)
            {
                near = near || (e.mKind == EntityKind::eMudokon && e.mLive && e.mFollowing && e.mHalf == abe.mHalfScale && std::abs(e.mLiveY - abe.mY) <= 10 && std::abs(e.mLiveX - abe.mX) < 120);
            }
            s32 farX = abe.mX;
            for (std::size_t k = 0; near && k < path.size() && k < 8 && nav.Edges()[path[k]].mKind == EdgeKind::eWalk && std::abs(nav.Nodes()[nav.Edges()[path[k]].mTo].mY - abe.mY) <= 10; k++)
            {
                farX = nav.Nodes()[nav.Edges()[path[k]].mTo].mX;
            }
            const RockAt* r = near && farX != abe.mX && !UnderFaller(world, abe.mX, abe.mY, abe.mHalfScale) ? FallerBetween(world, abe.mX, farX, abe.mY, abe.mHalfScale) : nullptr;
            const s32 centre = r ? (r->mBoxX1 + r->mBoxX2) / 2 : 0;
            const s32 edgeGap = r ? std::min(std::abs(abe.mX - r->mBoxX1), std::abs(abe.mX - r->mBoxX2)) : 0;
            if (r && edgeGap <= 2 * step + 9 && std::find(mFallersPast.begin(), mFallersPast.end(), centre) == mFallersPast.end())
            {
                mFallerLead = 1;
                mFallerLeadX1 = r->mBoxX1;
                mFallerLeadX2 = r->mBoxX2;
                mFallerLeadFrames = 0;
                bot.Log("a thing that falls at " + std::to_string(centre) + " on the way: the ones following told to wait, and past it on his own");
                return TaskStep::Do(Prim::Press(bot.SpeakWait(), 6));
            }
        }
        if (mFallerLead > 0 && ++mFallerLeadFrames > 3000)
        {
            bot.Log("past the thing that falls at " + std::to_string((mFallerLeadX1 + mFallerLeadX2) / 2) + ": given up on");
            mFallersPast.push_back((mFallerLeadX1 + mFallerLeadX2) / 2);
            mFallerLead = 0;
        }
        if (mFallerLead > 0 && abe.Settled())
        {
            // (past it: as far from it as the cells he waits in for the follow me, clear of it, on the other side from them)
            s32 waiting = 0;
            u32 waiter = 0;
            s32 sideOfThem = 0;
            for (const u32 id : mFollowers)
            {
                const Entity* m = world.Find(id);
                if (m && m->mLive && !m->mFollowing && m->mHalf == abe.mHalfScale && std::abs(m->mLiveY - abe.mY) <= 10 && std::abs(m->mLiveX - abe.mX) < 250)
                {
                    waiting++;
                    waiter = id;
                    sideOfThem = m->mLiveX < mFallerLeadX1 ? -1 : 1;
                }
            }
            const bool past = sideOfThem < 0 ? abe.mX - mFallerLeadX2 >= 2 * step + 9 : (sideOfThem > 0 ? mFallerLeadX1 - abe.mX >= 2 * step + 9 : false);
            if (waiting == 0 && mFallerLead == 2)
            {
                bot.Log("the ones following him are past the thing that falls at " + std::to_string((mFallerLeadX1 + mFallerLeadX2) / 2));
                mFallersPast.push_back((mFallerLeadX1 + mFallerLeadX2) / 2);
                mFallerLead = 0;
            }
            else if (waiting > 0 && past && !UnderFaller(world, abe.mX, abe.mY, abe.mHalfScale))
            {
                mFallerLead = 2;
                bot.Log("past the thing that falls at " + std::to_string((mFallerLeadX1 + mFallerLeadX2) / 2) + ": Mudokon#" + std::to_string(waiter) + " told to follow, timed for it");
                mStop = std::make_unique<RecruitTask>(waiter);
                return Next(bot, "");
            }
            else if (waiting == 0 && mFallerLead == 1 && past)
            {
                // (they kept following him: nothing to wait for)
                mFallersPast.push_back((mFallerLeadX1 + mFallerLeadX2) / 2);
                mFallerLead = 0;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
