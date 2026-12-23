#include "SligStepper.hpp"
#include "../../../SligWalk.hpp"
#include <algorithm>

namespace Bot {

struct SligRow final
{
    FP mX = {};
    bool mLeft = false;
    SligStage mStage = SligStage::Standing;
};

// One way the pauses can fall out: its rows, and from which row on it gave up (-1: it did not)
struct SligTrace final
{
    std::vector<SligRow> mRows;
    s32 mGaveUpAfter = -1;
};

static SligRow RowOf(const SligStepper& s)
{
    SligRow row;
    row.mX = s.mX;
    row.mLeft = s.mLeft;
    row.mStage = s.mStage;
    return row;
}

static void Explore(SligStepper s, const SligBeatPlace& place, s32 fromRow, s32 frames, s32 drawsLeft, std::vector<SligRow> rows, std::vector<SligTrace>& out)
{
    for (s32 row = fromRow; row < frames; row++)
    {
        SligStepperStep(s, place, row);
        if (s.mNeedsPause)
        {
            s.mNeedsPause = false;
            const std::vector<s32> pauses = SligStepperPausesFor(place, s.mPauseSideLeft);
            if (pauses.size() > 1)
            {
                if (drawsLeft <= 0)
                {
                    SligTrace trace;
                    trace.mRows = rows;
                    trace.mGaveUpAfter = row;
                    out.push_back(trace);
                    return;
                }
                for (const s32 pause : pauses)
                {
                    SligStepper next = s;
                    next.mPauseOut = row + pause;
                    std::vector<SligRow> nextRows = rows;
                    nextRows.push_back(RowOf(next));
                    Explore(next, place, row + 1, frames, drawsLeft - 1, nextRows, out);
                }
                return;
            }
            s.mPauseOut = row + pauses[0];
        }
        rows.push_back(RowOf(s));
    }
    SligTrace trace;
    trace.mRows = rows;
    out.push_back(trace);
}

static std::vector<SligTrace> TracesOf(const SligNow& now, const SligBeatPlace& place, s32 frames, s32 draws)
{
    const SligStepper start = SligStepperFrom(now, place);
    std::vector<SligRow> rows;
    rows.push_back(RowOf(start));
    std::vector<SligTrace> traces;
    Explore(start, place, 0, frames, std::min<s32>(std::max<s32>(draws, 0), 2), rows, traces);
    return traces;
}

std::vector<SligWhere> SligAhead::Where(const SligNow& now, const SligBeatPlace& place, s32 frames, s32 draws)
{
    const std::vector<SligTrace> traces = TracesOf(now, place, frames, draws);
    std::vector<SligWhere> answer(static_cast<size_t>(frames) + 1);
    for (s32 row = 0; row <= frames; row++)
    {
        SligWhere& where = answer[static_cast<size_t>(row)];
        bool first = true;
        bool left = false;
        bool right = false;
        bool unsure = false;
        for (const SligTrace& trace : traces)
        {
            FP x = FP_FromInteger(0);
            if (trace.mGaveUpAfter >= 0 && row > trace.mGaveUpAfter)
            {
                // It has drawn a pause too many: it may be anywhere along its beat, either way round. It turns two cells short of the ends of its
                // zone, and walks on until its walk cycle lets it stop (and the stop itself) before it stands.
                const FP run = SligWalk::StepPerFrame(place.mGridCell) * FP_FromInteger(place.mStartFrames + place.mWalkFrames + place.mStopFrames);
                const FP twoCells = place.mGridCell * FP_FromInteger(2);
                const FP zoneLeft = std::min(FP_FromInteger(place.mZoneLeft) + twoCells - run, now.mX);
                const FP zoneRight = std::max(FP_FromInteger(place.mZoneRight) - twoCells + run, now.mX);
                where.mLeast = first ? zoneLeft : std::min(where.mLeast, zoneLeft);
                where.mMost = first ? zoneRight : std::max(where.mMost, zoneRight);
                first = false;
                unsure = true;
                left = true;
                right = true;
                continue;
            }
            const SligRow& at = trace.mRows[static_cast<size_t>(row)];
            x = at.mX;
            where.mLeast = first ? x : (x < where.mLeast ? x : where.mLeast);
            where.mMost = first ? x : (x > where.mMost ? x : where.mMost);
            first = false;
            (at.mLeft ? left : right) = true;
        }
        if (left && right)
        {
            where.mFacing = SligSide::NotSure;
        }
        else
        {
            where.mFacing = left ? SligSide::Left : SligSide::Right;
        }
        where.mSure = !unsure && where.mLeast == where.mMost && where.mFacing != SligSide::NotSure;
    }
    return answer;
}

// The row a turn begins at (0 if it is turning now), or -1
static s32 FirstTurnRow(const SligTrace& trace)
{
    for (size_t i = 0; i < trace.mRows.size(); i++)
    {
        if (trace.mRows[i].mStage == SligStage::TurningAround && (i == 0 || trace.mRows[i - 1].mStage != SligStage::TurningAround))
        {
            return static_cast<s32>(i);
        }
    }
    return -1;
}

static SligWhen WhenOf(const std::vector<SligTrace>& traces, bool ends)
{
    SligWhen when;
    bool first = true;
    bool every = true;
    for (const SligTrace& trace : traces)
    {
        s32 row = -1;
        const s32 begin = FirstTurnRow(trace);
        if (begin >= 0 && !ends)
        {
            row = begin;
        }
        else if (begin >= 0)
        {
            for (size_t i = static_cast<size_t>(begin); i < trace.mRows.size(); i++)
            {
                if (trace.mRows[i].mStage != SligStage::TurningAround)
                {
                    row = static_cast<s32>(i);
                    break;
                }
            }
        }
        if (row < 0)
        {
            every = false;
            continue;
        }
        when.mLeast = first ? row : std::min(when.mLeast, row);
        when.mMost = first ? row : std::max(when.mMost, row);
        first = false;
    }
    when.mMaybe = !first;
    when.mAlways = !first && every;
    when.mSure = when.mAlways && when.mLeast == when.mMost;
    return when;
}

SligWhen SligAhead::TurnBegins(const SligNow& now, const SligBeatPlace& place, s32 frames)
{
    return WhenOf(TracesOf(now, place, frames, 1), false);
}

SligWhen SligAhead::TurnEnds(const SligNow& now, const SligBeatPlace& place, s32 frames)
{
    return WhenOf(TracesOf(now, place, frames, 1), true);
}

} // namespace Bot