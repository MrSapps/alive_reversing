#include "LinesOnce.hpp"

namespace BotCore {

LinesOnce::Turn::Turn(LinesOnce& once, const View& view) : mOnce(once), mBefore(once.mView)
{
    mOnce.mMade.clear();
    mOnce.mView = &view;
}

LinesOnce::Turn::~Turn()
{
    mOnce.mMade.clear();
    mOnce.mView = mBefore;
}

Lines LinesOnce::Of(const Action& action, const View& view)
{
    if (&view != mView || !action.LinesAreOfTheViewAlone())
    {
        return action.Do(view);
    }
    if (view.LearnedTimes() != mLearned)
    {
        mMade.clear();
        mLearned = view.LearnedTimes();
    }
    const auto made = mMade.find(&action);
    return made != mMade.end() ? made->second : mMade[&action] = action.Do(view);
}

} // namespace BotCore
