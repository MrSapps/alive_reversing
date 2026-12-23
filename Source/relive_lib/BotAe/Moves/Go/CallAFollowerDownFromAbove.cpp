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

// AO: a follower stops at the end of its floor after he went down: from below he calls it down.
std::optional<TaskStep> GoToTask::CallAFollowerDownFromAbove(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;

    // (AO, saving them: one that follows him stops at the end of its floor when he has gone down off it, and stands there: it
    // takes a step on, off the end, only when it is told "Follow me" again as it stands there facing him (AO Mudokon's
    // Brain_10, sub-state 3: LastGameSpeak at a line's end, then sub-state 2, one step). Stood 150 frames it is back at its
    // work. So from the floor below, a few cells on past where it lands, he calls it down, and leads on once it is down.
    // Zulag 2's path 10, #5002 and #5019 on the ledge of 4473..4864,214 over the floor of 317: "Finally ... lead Mudokons
    // 77-78 to the portal back to the left".)
    if (mLeading && !bot.IsAe() && bot.SavesMudokons() && mCallDowns < 6 && abe.mOnGround)
    {
        const s32 cell = NavGraph::GridStep(abe.mHalfScale);
        for (const Entity& e : bot.GetWorld().mEntities)
        {
            if (e.mKind != EntityKind::eMudokon || !e.mLive || e.mGone || e.mHalf != abe.mHalfScale || e.mLiveY > abe.mY - 40 ||
                nav.CameraOf(e.mLiveX, e.mLiveY - 5) != nav.CameraOf(abe.mX, abe.mY - 5))
            {
                continue;
            }
            // (and never off the floor of its own worker portal, within its reach: it runs in by itself when that opens, Mudokon::FindBirdPortal,
            // AoRunsToPortalAlone. The Scrabanian Temple's path 1, #8003 on the ledge of portal 8000: walked off it for nothing)
            if (Domain::AoMudOnItsPortalsFloor(nav, bot.GetWorld(), e.mLiveX, e.mLiveY, e.mHalf))
            {
                continue;
            }
            // (one that was following and stands at its floor's end over him: called down all the same while it still listens,
            // which it does for 150 frames stood there)
            if (!e.mFollowing && e.mId != mCallMud)
            {
                continue;
            }
            const s32 edge = Domain::AoStepOffEdge(nav, e.mLiveX, e.mLiveY, e.mHalf, nav.Nodes()[cur].mLine);
            const s32 call = edge >= 0 ? Domain::AoCallDownCell(nav, nav.Edges()[edge]) : -1;
            if (call < 0)
            {
                if (mCallNone != e.mId)
                {
                    mCallNone = e.mId;
                    bot.Log("(Mudokon#" + std::to_string(e.mId) + " follows him on the floor above at " + std::to_string(e.mLiveX) + "," + std::to_string(e.mLiveY) + ": no end of it to call it down off onto his at " +
                            std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + ")");
                }
                continue;
            }
            const NavNode& callNode = nav.Nodes()[call];
            const NavNode& end = nav.Nodes()[nav.Edges()[edge].mFrom];
            if (mCallMud != e.mId)
            {
                mCallMud = e.mId;
                mCallWaits = 0;
                bot.Log("Mudokon#" + std::to_string(e.mId) + " at " + std::to_string(e.mLiveX) + "," + std::to_string(e.mLiveY) + " follows him to the end of its floor at " + std::to_string(end.mX) +
                        " and no further: called down from " + std::to_string(callNode.mX) + "," + std::to_string(callNode.mY));
            }
            mSteps--;
            if (!abe.Settled())
            {
                return TaskStep::Do(Prim::Wait(1));
            }
            if (std::abs(abe.mX - callNode.mX) > 3)
            {
                return TaskStep::Do(Prim::MoveTo(callNode.mX, Gait::eWalk));
            }
            const bool faceLeft = e.mLiveX < abe.mX;
            if (abe.mFacingLeft != faceLeft)
            {
                return TaskStep::Do(Prim::Face(faceLeft));
            }
            // (at the end of its floor and stood: not while it is still on its way there)
            const bool atEnd = std::abs(e.mLiveX - end.mX) <= cell && e.mLiveX == mCallMudX;
            mCallMudX = e.mLiveX;
            if (!atEnd && mCallWaits < 300)
            {
                mCallWaits += 4;
                return TaskStep::Do(Prim::Wait(4));
            }
            if (static_cast<s32>(abe.mFrame) - mCallAt < 70)
            {
                return TaskStep::Do(Prim::Wait(4));
            }
            mCallAt = static_cast<s32>(abe.mFrame);
            mCallDowns++;
            mCallWaits = 0;
            bot.Log("follow me: Mudokon#" + std::to_string(e.mId) + " stands at " + std::to_string(e.mLiveX) + "," + std::to_string(e.mLiveY) + ", to step off its floor's end");
            return TaskStep::Do(Prim::Press(bot.SpeakFollow(), 6));
        }
    }
    return std::nullopt;
}

} // namespace BotAe
