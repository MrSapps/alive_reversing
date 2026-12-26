#include "Runner.hpp"
#include "WayOn.hpp"

// He gets there, and to stand there is the end of him (a Scrab on his heels): he may be gone again before that. The line is asked once more without the wait at its
// end, and the next action of the plan from the moment the line is done, with the way on after it when it turns a switch: one moment to set out after the other,
// until all of it passes (not before the line was asked with a later start by itself). Then all of it is played, with no frame lost.
namespace BotCore {

static const s32 kMomentsTried = 12; // search: how often a line is begun later
static const s32 kMomentStep = 24; // search: turns between the beginnings of a line when what comes after it is a matter of the moment

// The start of the next of those, after this one (0: that was the last)
s32 Runner::NextMoment(s32 start)
{
    if (mMoments >= kMomentsTried)
    {
        return 0;
    }
    mMoments++;
    return start + kMomentStep;
}

// No line gets past from a later moment: the next one is asked (what stops it comes and goes); after the last it is asked from the first on again, and what comes
// after it then is asked from where he stands. False when it was no later one
bool Runner::NoLaterMoment()
{
    const bool later = mLater > 0;
    mMoments += later ? 1 : 0;
    mLater = later && mMoments < kMomentsTried ? mLater + kMomentStep : 0;
    return later;
}

bool Runner::TriesInOneBreath(const Action& action, const Bot::Answer& answer)
{
    if (mBreathTried || mStage == 0 || answer.mVerdict != Bot::Verdict::eCantStay || mAt + 1 >= mPlan.mSteps.size() || action.WaitsThere() || TurnsASwitch(action))
    {
        return false;
    }
    mBreathTried = true;
    mBreath = std::make_unique<Bot::Answer>(answer);
    mMoments = 0;
    mAsk.Log("[core] " + action.Text() + ": he gets there and can not stay: asked in one breath with " + mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt + 1])]->Text());
    return true;
}

// The two do not pass together from this start: the next moment, and after the last the answer of the line alone is dealt with as ever
void Runner::NotInOneBreath(const View& view, s32 start, bool again)
{
    mLater = again ? NextMoment(start) : 0;
    if (mLater == 0)
    {
        const std::unique_ptr<Bot::Answer> alone = std::move(mBreath);
        mMoments = 0;
        GiveUpLine(view, *alone);
    }
}

// What is asked where a line has ended: the ways on from there, always (a switch is turned for good), or when a Slig is after him there (played on with it, or only
// when a hunter is with him: WayOnFromHere)
std::function<std::shared_ptr<Bot::Ask>(const Bot::Answer*)> Runner::WayOnFromTheEnd(bool always, bool playedOn, bool whenHunted)
{
    return [this, always, playedOn, whenHunted](const Bot::Answer* answer) {
        mWayOn = answer ? std::move(mWayOn) : always || SomebodyIsAfterHim() ? WayOnFromHere(playedOn, whenHunted) : nullptr;
        return mWayOn ? mWayOn->Next(answer) : nullptr;
    };
}

} // namespace BotCore
