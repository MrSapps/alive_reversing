#include "Widen.hpp"
#include <cstdlib>

namespace BotCore {

static const s32 kFirstWidth = 40;  // search: the tail W; the starts begin as wide as the tail he must stay unhurt after the goal
static const s32 kWidths = 5;       // search: 40, 80, 160, 320, 640 starts: a Slig's beat is some hundreds of frames
static const s32 kStay = 3;         // search: the width whose starts he can wait out where he stops: 160
static const s32 kRedo = 2;         // search: the last two widths once more at every 8th start before a never is kept
static const s32 kStages = kWidths + kRedo;
static const s32 kCoarseFirst = 8;  // search: every 8th start is tried first, as in the Ask's default
static const s32 kCoarseLater = 16; // search: wide stages try fewer starts
static const std::size_t kMinTriesForAFault = 3; // search: fewer starts say nothing of a delay that is the same for all
static const s32 kRefineTries = 8;  // search: tries on top of the coarse ones, for the neighbours of a pass

s32 Widen::Stages()
{
    return kStages;
}

s32 Widen::Tail()
{
    return kFirstWidth;
}

s32 Widen::Stay()
{
    return kFirstWidth << (kStay - 1);
}

static s32 EndOf(s32 stage)
{
    return kFirstWidth << stage;
}

Bot::Starts Widen::StartsOf(s32 stage)
{
    if (stage >= kWidths)
    {
        Bot::Starts redo = StartsOf(stage - kRedo);
        redo.mCoarse = kCoarseFirst;
        return redo;
    }
    Bot::Starts starts;
    starts.mFirst = stage == 0 ? 0 : EndOf(stage - 1) + 1;
    starts.mLast = EndOf(stage);
    starts.mCoarse = stage == 0 ? kCoarseFirst : kCoarseLater;
    return starts;
}

s32 Widen::TriesOf(s32 stage)
{
    const Bot::Starts starts = StartsOf(stage);
    return (starts.mLast - starts.mFirst) / starts.mCoarse + 1 + kRefineTries;
}

// A step's text is its prim's; one that waits for the game (Until) is no part of a prefix
static bool StepText(const Bot::LineStep& step, std::string& out)
{
    if (step.mUntil)
    {
        return false;
    }
    out = step.mPrim.Text() + (step.mHold ? " hold" : "");
    return true;
}

std::vector<std::string> Widen::FailedPrefix(const std::vector<Bot::LineStep>& line, const Bot::Answer& answer)
{
    s32 length = 0;
    for (const Bot::Answer::Stop& stop : answer.mStops)
    {
        if (stop.mPrim < 0 || stop.mKind == Bot::StopKind::eGoalNotReached || stop.mKind == Bot::StopKind::eHorizon)
        {
            return {};
        }
        length = std::max(length, stop.mPrim + 1);
    }
    std::vector<std::string> prefix;
    for (s32 i = 0; i < length && i < static_cast<s32>(line.size()); i++)
    {
        std::string text;
        if (!StepText(line[static_cast<std::size_t>(i)], text))
        {
            return {};
        }
        prefix.push_back(text);
    }
    return prefix;
}

// Something of the game stopped the try: he or a Mudokon was hurt, killed or lost. That is the game's answer, never the action's own fault,
// however alike the starts were stopped: a Slig on its beat shoots him at the same place for many starts in a row.
bool Widen::TheGameStoppedIt(Bot::StopKind kind)
{
    return kind == Bot::StopKind::eAbeHurt || kind == Bot::StopKind::eAbeDead || kind == Bot::StopKind::eMudokonKilled || kind == Bot::StopKind::eMudokonGone;
}

// The line was played and the game did not do it, or killed the body he drives: that way does not work from here. Not a fault of the action either
bool Widen::TheGameSaidNo(Bot::StopKind kind)
{
    return kind == Bot::StopKind::eGoalNotReached || kind == Bot::StopKind::eFactNotTrue || kind == Bot::StopKind::eDrivenDead;
}

bool Widen::IsFault(const Bot::Answer& answer)
{
    if (answer.mStops.empty() || answer.mStops.size() != answer.mTried.size())
    {
        return false;
    }
    const Bot::Answer::Stop& first = answer.mStops[0];
    bool early = true;    // every start stopped before the line began, or by a keep in the first frame
    bool sameDelay = answer.mStops.size() >= kMinTriesForAFault; // every start stopped in the same step the same number of turns after its start
    // (the first start may still have a turn, a slide or a chant to end before the line begins: it may differ by a step between the starts, as in
    // Runner::NoteAlike; the others are measured against the second)
    const Bot::Answer::Stop& usual = answer.mStops[sameDelay ? 1 : 0];
    const s32 step = usual.mStart - first.mStart;
    for (const Bot::Answer::Stop& stop : answer.mStops)
    {
        if (TheGameStoppedIt(stop.mKind))
        {
            return false;
        }
        const bool alike = stop.mKind == first.mKind && stop.mPrim == first.mPrim;
        early = early && alike && (stop.mPrim < 0 || (stop.mKind == Bot::StopKind::eKeepBroken && stop.mFrame == 0));
        const s32 off = std::abs((stop.mFrame - stop.mStart) - (usual.mFrame - usual.mStart));
        sameDelay = sameDelay && alike && off <= (&stop == &first ? step : 0);
    }
    return early || sameDelay;
}

} // namespace BotCore
