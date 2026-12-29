#include "Widen.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

static const s32 kFirstWidth = 40;  // search: the tail W; the starts begin as wide as the tail he must stay unhurt after the goal
static const s32 kWidths = 5;       // search: 40, 80, 160, 320, 640 starts: a Slig's beat is some hundreds of frames
static const s32 kStay = 3;         // search: the width whose starts he can wait out where he stops: 160
static const s32 kRedo = 2;         // search: the last two widths once more, closer, before a never is kept
static const s32 kStages = kWidths + kRedo;
static const s32 kCoarseFirst = 8;  // search: every 8th start is tried first, as in the Ask's default
static const s32 kCoarseLater = 16; // search: wide stages try fewer starts
static const s32 kCoarseRedo = 7;   // search: the last two widths once more (odd: what comes round every 128 turns stood in the same places at every start 8 or 16 apart)
static const std::size_t kMinTriesForAFault = 3; // search: fewer starts say nothing of a delay that is the same for all
static const s32 kRefineTries = 8;  // search: tries on top of the coarse ones, for the neighbours of a pass

static s32 EndOf(s32 stage)
{
    return kFirstWidth << stage;
}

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

Bot::Starts Widen::StartsOf(s32 stage)
{
    if (stage >= kWidths)
    {
        Bot::Starts redo = StartsOf(stage - kRedo);
        redo.mCoarse = kCoarseRedo;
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
    return TriesOf(StartsOf(stage));
}

s32 Widen::TriesOf(const Bot::Starts& starts)
{
    return (starts.mLast - starts.mFirst) / starts.mCoarse + 1 + kRefineTries;
}

// Something of the game stopped the try: he or a Mudokon was hurt, killed or lost. That is the game's answer, never the action's own fault,
// however alike the starts were stopped: a Slig on its beat shoots him at the same place for many starts in a row.
bool Widen::TheGameStoppedIt(const Bot::Answer::Stop& stop)
{
    return (stop.Harms() && stop.mKind != Bot::StopKind::eDrivenDead) || stop.mKind == Bot::StopKind::eMudokonKilled || stop.mKind == Bot::StopKind::eMudokonGone;
}

// The line was played and the game did not do it, or killed the body he drives: that way does not work from here. Not a fault of the action either
bool Widen::TheGameSaidNo(Bot::StopKind kind)
{
    return kind == Bot::StopKind::eGoalNotReached || kind == Bot::StopKind::eFactNotTrue || kind == Bot::StopKind::eDrivenDead;
}

const Bot::Answer::Stop* Widen::WhereTheWaitRanOut(const Bot::Answer& answer, s32 begins, s32 ends)
{
    const Bot::Answer::Stop* first = nullptr;
    s32 alike = 0;
    for (const Bot::Answer::Stop& stop : answer.mStops)
    {
        if (stop.mPrim < begins)
        {
            continue; // (it never came to these steps)
        }
        first = first ? first : &stop;
        const bool there = stop.mKind == Bot::StopKind::eFactNotTrue && stop.mBy == ReliveTypes::eNone && stop.mPrim < ends;
        if (!there || stop.mX != first->mX || stop.mY != first->mY || stop.mHalf != first->mHalf || stop.mHangs != first->mHangs)
        {
            return nullptr;
        }
        alike++;
    }
    return alike > 1 ? first : nullptr;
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
        if (TheGameStoppedIt(stop))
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

s32 Widen::EndsByItself(const Bot::Answer& answer)
{
    const std::vector<Bot::Answer::Stop>& stops = answer.mStops;
    const auto same = [&stops](const Bot::Answer::Stop& stop) { return stop.mKind == Bot::StopKind::eKeepBroken && stop.mPrim < 0 && stop.mKeep == stops[0].mKeep && stop.mFrame == stops[0].mFrame; };
    // (a start later than that frame says nothing: he was bound to stand there still. One before it has to have ended so too)
    const bool early = std::any_of(stops.begin(), stops.end(), [](const Bot::Answer::Stop& stop) { return stop.mStart < stop.mFrame; });
    return stops.size() >= kMinTriesForAFault && early && std::all_of(stops.begin(), stops.end(), same) ? stops[0].mFrame : -1;
}

} // namespace BotCore
