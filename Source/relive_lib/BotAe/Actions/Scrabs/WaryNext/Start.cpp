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

// The trap door or lever he is using on the Scrab's floor: its steps are given until it is done (a failure of it
// fails the task).
std::optional<TaskStep> ScrabWaryTask::FinishWithTheThingHeUsedToGetThere(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const std::string& lastFailed = waiting.mLastFailed;

    if (mUse)
    {
        TaskStep step = mUse->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mUse.reset();
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            return step;
        }
        mUsed = true;
    }
    return std::nullopt;
}

// AO: the lure, by short presses so that he turns the frame the Scrab is on his screen: out along the floor, back at
// a run the moment it is seen, then up the ledge.
std::optional<TaskStep> ScrabWaryTask::RunTheLureOfAScrabThatIsNotOnHisScreen(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const AbeState& abe = bot.Abe();

    // AO: the lure, by short presses so that it turns the frame the Scrab is on his screen (a run to a cell ends too late): out along the floor with the run held,
    // back at a run the moment the Scrab is seen (the Scrab comes after him), then to the ledge by the way a walk takes, and up it
    if (mLure >= Lure::eOutAlongTheFloor && mLure <= Lure::eBackToTheLedge && mLureRefuge >= 0)
    {
        bool onHisScreen = false;
        for (const ScrabAt& scrab : world.mScrabs)
        {
            onHisScreen = onHisScreen || (scrab.mId == mLureScrab && !scrab.mPossessed && nav.CameraOf(scrab.mX, scrab.mY - 5) == nav.CameraOf(abe.mX, abe.mY - 5));
        }
        const s32 refugeX = nav.Nodes()[static_cast<std::size_t>(mLureRefuge)].mX;
        const s32 entryX = nav.Nodes()[static_cast<std::size_t>(mLureEntry)].mX;
        if (mLure == Lure::eOutAlongTheFloor)
        {
            if (onHisScreen || abe.mX > entryX + 300)
            {
                mLure = Lure::eBackAtARun;
                bot.Log(std::string("the lure: ") + (onHisScreen ? "the Scrab is on his screen" : "it did not come") + ", back to the ledge at a run");
            }
            else
            {
                return TaskStep::Do(Prim::Press(Btn::eRight | Btn::eRun, 2));
            }
        }
        if (mLure == Lure::eBackAtARun)
        {
            // (at a run until it is a few cells off the foot of the ledge, then the walk's own way: the way back is the hoist up)
            if (abe.mX > refugeX + 100 && std::abs(abe.mY - nav.Nodes()[static_cast<std::size_t>(mLureRefuge)].mY) >= 40)
            {
                return TaskStep::Do(Prim::Press(Btn::eLeft | Btn::eRun, 2));
            }
            mLure = Lure::eBackToTheLedge;
            mGo = GoToNode(mLureRefuge);
            mGo->SetHurry(true);
        }
        if (mLure == Lure::eBackToTheLedge && !mGo)
        {
            mLure = Lure::eDone;
            bot.Log("the lure: back on the ledge");
        }
    }
    return std::nullopt;
}

// Goes on with the walk he is on (in a hurry on the floor in AO); a walk that failed ends the call unless he is safe
// now where the thing is used or a way to the start went wrong.
std::optional<TaskStep> ScrabWaryTask::KeepWalkingTheWayAlreadyBegun(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const std::string& lastFailed = waiting.mLastFailed;

    {
        TaskStep step;
        const bool going = mGo != nullptr;
        if (HurryOnTheFloor(bot.IsAe(), going, mWentAt))
        {
            mGo->SetHurry(true);
        }
        if (!RunGo(mGo, bot, lastFailed, step))
        {
            return step;
        }
        const bool wasPrefix = going && mPrefix;
        if (wasPrefix)
        {
            mPrefix = false;
            bot.KeepTo({});
            mKept = nullptr;
        }
        // (the way out of its sight after the thing is used: where he ended up will do if it is out of its sight.
        // And a way to where a stint starts that went wrong, a well that led elsewhere: from where he is, again.)
        const bool safeNow = bot.AbeNode() >= 0 && !Hot(bot)[bot.AbeNode()];
        if (going && step.mKind == TaskStep::Kind::eFailed && !((mUsed || (wasPrefix && ++mPrefixFails <= 3)) && safeNow))
        {
            return step;
        }
    }
    return std::nullopt;
}

// AO: hung from the ledge to draw the Scrab over to his side: its steps are given until it is done.
std::optional<TaskStep> ScrabWaryTask::TeaseTheScrabOverFromTheLedge(Waiting& waiting)
{
    Bot& bot = waiting.mBot;

    if (mTease > 0)
    {
        TaskStep tease;
        if (TeaseStep(bot, tease))
        {
            return tease;
        }
    }
    return std::nullopt;
}

// What comes next is started in the same frame (a frame with nothing held stops a run); after more than six such in a
// row, a frame's wait.
TaskStep ScrabWaryTask::StartWhatComesNextInTheSameFrame(Waiting& waiting)
{
// What comes next is started in the same frame: a frame with nothing held stops a run
    Bot& bot = waiting.mBot;

    if (++mDepth > 6)
    {
        mDepth = 0;
        return TaskStep::Do(Prim::Wait(1));
    }
    const TaskStep step = Next(bot, "");
    mDepth = 0;
    return step;
}

// Abe is between places the way can start from: a frame's wait.
std::optional<TaskStep> ScrabWaryTask::WaitWhenHeIsNotAtAnyPlace(Waiting& waiting)
{
    const s32& cur = waiting.mCur;

    if (cur < 0)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    return std::nullopt;
}

// AO: his own bird portal on a floor a Scrab may be drawn onto is chanted open first, from where the doves are not
// scared.
std::optional<TaskStep> ScrabWaryTask::ChantHisBirdPortalOpenFirst(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const s32& cur = waiting.mCur;
    const std::vector<char>& hot = waiting.mHot;

    if (!mEntity && mWentAt == 0 && mTease <= 0 && !hot[cur])
    {
        TaskStep chant;
        if (OpenPortalStep(bot, hot, chant))
        {
            return chant;
        }
    }
    return std::nullopt;
}

// He set out and is off the Scrab's floor now: the way kept is let go.
std::optional<TaskStep> ScrabWaryTask::NoteThatHeIsOffTheScrabsFloor(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const AbeState& abe = bot.Abe();
    const s32& cur = waiting.mCur;
    const std::vector<char>& hot = waiting.mHot;

    if (mWentAt != 0 && !hot[cur])
    {
        bot.KeepTo({});
        mKept = nullptr;
        bot.Log("off the Scrab's floor " + std::to_string(abe.mFrame - mWentAt) + " frames after setting out");
        mWentAt = 0;
    }
    return std::nullopt;
}

// The thing to use is not in the world any more.
std::optional<TaskStep> ScrabWaryTask::FailWhenTheThingHeGoesForIsGone(Waiting& waiting)
{
    const Entity*& entity = waiting.mEntity;

    if (mEntity && !entity)
    {
        return TaskStep::Failed("no such entity");
    }
    return std::nullopt;
}

// The thing is used (or he is at the place): done when he is out of the Scrab's sight, else to the place picked for
// it or the nearest way out of it.
std::optional<TaskStep> ScrabWaryTask::FinishWhenHeHasGotThereAndIsOutOfItsSight(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const s32& cur = waiting.mCur;
    const std::vector<char>& hot = waiting.mHot;
    const Entity*& entity = waiting.mEntity;

    if (entity ? mUsed : cur == mGoal)
    {
        if (!hot[cur] || !entity)
        {
            return TaskStep::Done();
        }
        // Out of its sight: to the place picked for it, else the nearest way
        if (mRetreat >= 0 && !hot[mRetreat])
        {
            mGo = GoToNode(mRetreat);
            mRetreat = -1;
            return StartWhatComesNextInTheSameFrame(waiting);
        }
        std::vector<s32> back;
        if (!nav.FindPath(cur, [&](s32 n)
                          { return !hot[n]; }, bot.EdgeCostFn(), back) || back.empty())
        {
            return TaskStep::Done();
        }
        mGo = GoToNode(nav.Edges()[back.back()].mTo);
        return StartWhatComesNextInTheSameFrame(waiting);
    }
    return std::nullopt;
}

// Sets off: the thing is used from where it is (a trap door by a drop, a lever), or the walk to the way's end begun
// (AO, over the Scrab's floor: at a run).
TaskStep ScrabWaryTask::SetOffAlongTheWay(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const s32& cur = waiting.mCur;
    const Entity*& entity = waiting.mEntity;
    Stint& planned = waiting.mPlanned;
    const Stint& stint = planned;
    const s32& target = waiting.mTarget;

    if (entity)
    {
        std::unique_ptr<UseTask> use = std::make_unique<UseTask>(mEntity, mValue);
        if (stint.mSide != 0)
        {
            use->FixSide(stint.mSide);
        }
        if (stint.mDrop >= 0 && stint.mAt.size() >= 2)
        {
            // Off at a run the way out lies as his feet touch
            use->SetAfter((stint.mAt[1].first < stint.mAt[0].first ? Btn::eLeft : Btn::eRight) | Btn::eRun);
        }
        mUse = std::move(use);
    }
    else
    {
        const NavEdge* firstEdge = stint.mFirst == 0 ? &nav.Edges()[static_cast<std::size_t>(stint.mPath[0])] : nullptr;
        if (stint.mRunUp >= 0 && firstEdge && cur == stint.mRunUp && abe.mFacingLeft != firstEdge->mLeft)
        {
            // (faced the way he goes first: the way the walk would go to it is not among the edges kept)
            return TaskStep::Do(Prim::Face(firstEdge->mLeft));
        }
        if (stint.mRunUp >= 0 && firstEdge && cur == stint.mRunUp && abe.mFacingLeft == firstEdge->mLeft)
        {
            // (the run-up, the jump and the run after it as one: the way held and the run button through all of it)
            Prim jump = Prim::RunJump(nav.Nodes()[static_cast<std::size_t>(firstEdge->mFrom)].mX, firstEdge->mLeft);
            jump.mRunOut = true;
            bot.Log("down by a running jump from the run-up at " + std::to_string(nav.Nodes()[static_cast<std::size_t>(stint.mRunUp)].mX) + ", the run held through the landing");
            return TaskStep::Do(jump);
        }
        mGo = GoToNode(target);
        // (AO: over a Scrab's floor with it after him: at a run, the jumps one after the other with no stop between, as ChainJumps does in a
        // hurry. A stop at a landing put the next jump's take-off a cell and a half on, into his own open portal.)
        mGo->SetHurry(!bot.IsAe() && mWentAt != 0);
    }
    return StartWhatComesNextInTheSameFrame(waiting);
}

} // namespace BotAe
