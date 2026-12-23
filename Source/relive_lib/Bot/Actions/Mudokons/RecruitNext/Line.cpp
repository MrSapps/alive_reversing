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

// Quiet is needed for a line and its answer before the sorry, the slap or the follow me of one that follows.
std::optional<TaskStep> RecruitTask::HoldForTheSligBeforeALineToAFollowerOrAnUpsetOne(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    TaskStep& step = talking.mStep;

    if (HoldForSlig(bot, *mud, mSaidHello ? QuietNeeded::kForALineAndItsAnswer : QuietNeeded::kForAHelloAndWhatFollows, mGo, mHeld, step))
    {
        return step;
    }
    return std::nullopt;
}

// Forty words to it and it does not follow: given up.
std::optional<TaskStep> RecruitTask::FailWhenItWillNotFollow(Talking& talking)
{
    if (++mTalks > 40)
    {
        return TaskStep::Failed("the Mudokon won't follow");
    }
    return std::nullopt;
}

// A word and its answer come in turn: after a line he waits forty frames for the answer, a line at a time in cover.
std::optional<TaskStep> RecruitTask::WaitForTheAnswerOfTheLineJustSaid(Talking& talking)
{
    Bot& bot = talking.mBot;

    // Every line gets a pause for the answer
    // (AE, saving them: with the Sligs of the background timed, ZHoldForTalk, one line a walk out of the cover, the pause
    // waited out back in it: a hello, its answer and a sorry don't fit in one turn of their backs. Bonewerkz' Secret 22,
    // the Mudokon of 562: shot as Abe walked back from his sorry, s22/var/d19.)
    
    if (mTalks % 2 == 0)
    {
        return TaskStep::Do(Prim::Wait(40));
    }
    return std::nullopt;
}

// AE, saving them: an angry worker is told sorry or slapped when the trap doors of its lever are shut and not about
// to turn over (the Mudomo vault's Zulag 1: told as they opened, they were open for good).
std::optional<TaskStep> RecruitTask::WaitForTheTrapDoorsOfAnAngryWorkersLeverToBeShut(Talking& talking)
{
    Bot& bot = talking.mBot;

    // (AE, saving them, Zulag 1: an angry worker at its lever stops pulling it once talked to, and whatever trap doors
    // the lever works, through a timer, stay as they are then: talked to just after they have shut. #4005 at 1762,360,
    // whose lever (switch 166) turns the doors of switch 167 at 1625..1825 over: told as they had opened, they were open
    // for good, and the way back over them was hopped into the hole 300 times.)
    
    return std::nullopt;
}

// The first word to one that does not listen yet, follows no one and is not angry: hello.
std::optional<TaskStep> RecruitTask::SayHelloToAMudokonThatIsNotAngry(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const AbeState& abe = bot.Abe();
    const bool& listening = talking.mListening;

    bot.Log("talk to Mudokon#" + std::to_string(mMud) + " at " + std::to_string(mud->mLiveX) + " mood " + std::to_string(static_cast<s32>(mud->mMood)) + (mud->mFollowing ? " following" : "") + " state " + std::to_string(mud->mState));
    mZLineAt = abe.mFrame;
    // (hello until it listens: a sorry is heard only then. The final Zulag's at 1562,980, "Say 'Hi' and 'Sorry' to
    // the Mudokon, then get him to follow you": told sorry as it scrubbed, for 1200 frames.)
    // (not an angry one at its lever, Brain_8_AngryWorker: that hears nothing but sorry. The final Zulag's at
    // 1262,1500, the lever of the trap door of 16.)
    const bool angry = mud->mState / 100 == 8;
    if (!listening && !mud->mFollowing && !angry)
    {
        mSaidHello = true;
        return TaskStep::Do(Prim::Press(bot.SpeakHello(), 6));
    }
    return std::nullopt;
}

// AE, saving them: a sad one is told sorry from a cell from it: a walk up to that cell, up to three times.
std::optional<TaskStep> RecruitTask::WalkUpToASadOneForTheSorry(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;

    // (AE, saving them: a sorry is a touch, heard by the Mudokon one cell ahead of him and no other, Abe's Motion_63_Sorry:
    // up to it first. The Barracks' Block 0, #15006 at 62,360: told sorry from 112 three times and it stayed sad, and it
    // never followed.)
    
    return std::nullopt;
}

// The sorry to a sad one, up to three.
std::optional<TaskStep> RecruitTask::SaySorryToASadOne(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;

    if (mud->mMood == MudMood::eUpset && mSorries++ < 3)
    {
        return TaskStep::Do(Prim::Press(bot.SpeakSorry(), 6));
    }
    return std::nullopt;
}

// A wired one that is calm: the slap, once it does not stand in one cell with another (it would land on that one):
// two cells on to let them settle apart, a wait, or given up.
std::optional<TaskStep> RecruitTask::SlapAWiredOne(Talking& talking)
{
    Bot& bot = talking.mBot;
    const Entity*& mud = talking.mMud;
    const AbeState& abe = bot.Abe();

    if (mud->mMood == MudMood::eWired && mCalm)
    {
        // (a slap counts as landed by the target's own state only: pressed, and it is wired still with another Mudokon in its cell now, it
        // landed on that one and is not "the gas is still on it". Mines 1: both followers came to rest on one cell, three slaps all on #21005.)
        // (not stood with another: the slap lands on the first of them in the cell ahead (Abe::Motion_62_Punch). Two cells on, and a wait for the
        // runners to settle again, a few times: slapped when they stand apart.)
        const SlapWhat slapWhat = SlapChoice(Domain::SlapLandsOnAnother(bot.GetWorld(), *mud), mSlapPressed, mSlaps, mShareSteps);
        // (the walks back to the right cell by it after a step apart are not tries at getting to it)
        mCloseIns = slapWhat == SlapWhat::eStepApart || slapWhat == SlapWhat::eSettle ? 0 : mCloseIns;
        switch (slapWhat)
        {
            case SlapWhat::eStepApart:
            {
                bot.Log("Mudokon#" + std::to_string(mMud) + " stands in one cell with another: two cells on, for them to settle apart");
                s32 away = abe.mX < mud->mLiveX ? -1 : 1;
                // (away from a sleeping Slig of his floor first: the runners come after him, and one within 6 cells of it wakes it. Mines 1's
                // two followers at 4662 with the Slig of 4312 the other way: stepped on towards it, they were at 4462 in the end.)
                {
                    s32 sligX = 0;
                    if (SleeperBy(bot.GetWorld(), abe.mX - 4 * NavGraph::GridStep(mud->mHalf), abe.mY, mud->mHalf, 2 * kStoppingCells + 8, sligX) ||
                        SleeperBy(bot.GetWorld(), abe.mX + 4 * NavGraph::GridStep(mud->mHalf), abe.mY, mud->mHalf, 2 * kStoppingCells + 8, sligX))
                    {
                        away = sligX < abe.mX ? 1 : -1;
                    }
                }
                return TaskStep::Do(Prim::MoveTo(abe.mX + away * 2 * NavGraph::GridStep(mud->mHalf), Gait::eWalk));
            }
            case SlapWhat::eSettle:
                return TaskStep::Do(Prim::Wait(25));
            case SlapWhat::eGiveUpShared:
                return TaskStep::Failed("another Mudokon stands with it: the slap would land on that one");
            case SlapWhat::eGiveUpWired:
                return TaskStep::Failed("the Mudokon stays wired");
            case SlapWhat::eSlap:
                break;
        }
        return TaskStep::Do(Prim::Press(bot.SpeakSlap(), 6));
    }
    return std::nullopt;
}

} // namespace Bot
