#include "Answer.hpp"
#include <iterator>

namespace BotCore {

static const std::size_t kCells = 3; // search: cells of the box it is asked from

static std::vector<Cell> BoxOf(const VoiceLock& lock)
{
    std::vector<Cell> box;
    std::transform(lock.mSets.mStands.begin(), lock.mSets.mStands.end(), std::back_inserter(box), [](const Lever::Stand& stand) { return stand.mCell; });
    return box;
}

Facts Answer::ExpectedResult() const
{
    Facts changes = ChangesOf(mLock.mSets, mFall);
    if (mLock.mPutAt >= 0 && mFall.mOn < 0)
    {
        changes.push_back(mPut);
    }
    return changes;
}

Lines Answer::InputToPerform(const WorldView& view) const
{
    Lines lines;
    for (const GlukkonWays::Way& way : GlukkonWays(view, mGlukkon.mId, view.CellOf(WhoDoes())).Nearest(BoxOf(mLock), kCells))
    {
        if (!view.AreTrue(way.mNeeds))
        {
            continue;
        }
        Line line = GlukkonWays::LineOf(way);
        line.insert(line.end(), {Step::Until(Talk(mLock.mSets.mId, Talking::eWantsHello)), GlukkonPilot::Say(GlukkonWord::eHey), Step::Until(Talk(mLock.mSets.mId, Talking::eWantsCode)), GlukkonPilot::Say(GlukkonWord::eDoIt)});
        StepOnTo(view, mGlukkon, way.mEnd, mFall, line);
        WaitFor(view, mLock.mSets, mFall, line);
        if (mLock.mPutAt >= 0 && mFall.mOn < 0)
        {
            line.push_back(Step::Until(mPut));
        }
        lines.push_back(line);
    }
    return lines;
}

void Answer::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Glukkon& glukkon : view.Glukkons().mLocks.empty() ? std::vector<Glukkon>() : view.Glukkons().mAll)
    {
        const GlukkonWays ways(view, glukkon.mId, glukkon.mCell);
        for (const VoiceLock& lock : view.Glukkons().mLocks)
        {
            const GlukkonWays::Way way = ways.To(BoxOf(lock));
            if (way.mEnd >= 0)
            {
                offers.Add<Answer>(glukkon, lock, way, FallBy(view, glukkon, ways, lock.mSets.mSwitch), GlukkonOn(glukkon.mId, view.Glukkons().FloorOf(lock.mPutAt)));
            }
        }
    }
}

} // namespace BotCore
