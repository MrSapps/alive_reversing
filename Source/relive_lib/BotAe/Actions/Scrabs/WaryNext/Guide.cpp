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

// The ends of the stretch of floor he comes down on, walked along within the Scrab's reach: the one under him behind
// the way he goes, and the one ahead.
std::optional<TaskStep> ScrabWaryTask::FindTheEndsOfTheFloorHeComesDownOn(Waiting& waiting, const NavEdge& hop, const NavNode& land)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const std::vector<char>& hot = waiting.mHot;

    // (the ends of the stretch of floor he comes down on, walked along within the Scrab's reach, and the one
    // under him, behind the way he goes)
    waiting.mLo = land.mX;
    s32& lo = waiting.mLo;
    waiting.mHi = land.mX;
    s32& hi = waiting.mHi;
    for (s32 dir = -1; dir <= 1; dir += 2)
    {
        for (s32 n = hop.mTo, guard = 0; n >= 0 && guard < 64; guard++)
        {
            const NavNode& c = nav.Nodes()[n];
            lo = std::min(lo, c.mX);
            hi = std::max(hi, c.mX);
            s32 step = -1;
            for (s32 j = c.mFirstEdge; j < c.mFirstEdge + c.mEdgeCount; j++)
            {
                const NavEdge& w = nav.Edges()[j];
                const NavNode& to = nav.Nodes()[w.mTo];
                if (w.mKind == EdgeKind::eWalk && hot[w.mTo] && to.mLine == land.mLine && (to.mX - c.mX) * dir > 0)
                {
                    step = w.mTo;
                }
            }
            n = step;
        }
    }
    return std::nullopt;
}

// The running jump out from where he lands, on the way he goes, off its floor; and the Scrabs not possessed that are
// on that stretch of floor (it is only done for one).
std::optional<TaskStep> ScrabWaryTask::FindTheRunningJumpOffThatFloorAndTheScrabsOnIt(Waiting& waiting, const NavEdge& hop, const NavNode& land)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const std::vector<char>& hot = waiting.mHot;
    s32& lo = waiting.mLo;
    s32& hi = waiting.mHi;

    // (the running jump out from where he lands, on the way he goes, off its floor)
    waiting.mOut = -1;
    s32& out = waiting.mOut;
    for (s32 j = land.mFirstEdge; j < land.mFirstEdge + land.mEdgeCount && out < 0; j++)
    {
        const NavEdge& jump = nav.Edges()[j];
        out = jump.mKind == EdgeKind::eRunJump && jump.mLeft == hop.mLeft && !hot[jump.mTo] && nav.Nodes()[jump.mTo].mY < land.mY ? j : -1;
    }
    // (one Scrab on that floor)
    waiting.mUnder = nullptr;
    const ScrabAt*& under = waiting.mUnder;
    waiting.mCount = 0;
    s32& count = waiting.mCount;
    for (const ScrabAt& scrab : world.mScrabs)
    {
        if (!scrab.mPossessed && scrab.mHalf == land.mHalf && std::abs(scrab.mY - land.mY) <= 30 && scrab.mX >= lo - 30 && scrab.mX <= hi + 30)
        {
            under = &scrab;
            count++;
        }
    }
    return std::nullopt;
}

// Whether the Scrab is in its turn at that end and since which frame, looked at every frame or two.
std::optional<TaskStep> ScrabWaryTask::WatchTheScrabTurnAtTheEndOfItsFloor(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const AbeState& abe = bot.Abe();
    bool& guideArmed = waiting.mGuideArmed;
    const s32& end = waiting.mEnd;
    const ScrabAt*& under = waiting.mUnder;

    guideArmed = true;
    // (in its turn (AO Motion_4_Turn) at that end, from the turn's start, looked at every frame or two)
    const bool turning = under->mMotion == 104 && std::abs(under->mX - end) <= 10;
    if (!turning || under->mId != mTurnScrab || abe.mFrame > mTurnLook + 3)
    {
        mTurnFrom = 0;
    }
    else if (mTurnMotion != 104)
    {
        mTurnFrom = abe.mFrame;
    }
    mTurnScrab = under->mId;
    mTurnLook = abe.mFrame;
    mTurnMotion = turning ? 104 : under->mMotion == 104 ? -1 : under->mMotion;
    return std::nullopt;
}

// Down past the Scrab as it turns and up across at once: the way kept, the walk to the goal begun in a hurry.
std::optional<TaskStep> ScrabWaryTask::GoDownPastTheScrabAndUpAcrossAtOnce(Waiting& waiting, const NavNode& land)
{
    Bot& bot = waiting.mBot;
    const AbeState& abe = bot.Abe();
    const ScrabAt*& under = waiting.mUnder;
    std::vector<s32>& on = waiting.mOn;
    std::vector<s32>& rest = waiting.mRest;

    on.insert(on.end(), rest.begin(), rest.end());
    bot.Log("the Scrab turns at " + std::to_string(under->mX) + " under him, " + std::to_string(abe.mFrame - mTurnFrom) + " frames into its turn: down past it to " +
            std::to_string(land.mX) + " and up across at once");
    bot.KeepTo(std::set<s32>(on.begin(), on.end()));
    mKept = &bot;
    mWentAt = abe.mFrame;
    mGo = GoToNode(mGoal);
    mGo->SetHurry(true);
    return StartWhatComesNextInTheSameFrame(waiting);
}

} // namespace BotAe
