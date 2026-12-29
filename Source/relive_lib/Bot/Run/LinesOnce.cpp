#include "LinesOnce.hpp"

namespace BotCore {

LinesOnce::Turn::Turn(LinesOnce& once, const WorldView& view) : mOnce(once), mBefore(once.mView)
{
    mOnce.mMade.clear();
    mOnce.mView = &view;
}

LinesOnce::Turn::~Turn()
{
    mOnce.mMade.clear();
    mOnce.mView = mBefore;
}

Lines LinesOnce::Of(const Action& action, const WorldView& view)
{
    if (&view != mView || !action.LinesAreOfTheViewAlone())
    {
        return action.InputToPerform(view);
    }
    if (view.LearnedTimes() != mLearned)
    {
        mMade.clear();
        mLearned = view.LearnedTimes();
    }
    const auto made = mMade.find(&action);
    return made != mMade.end() ? made->second : mMade[&action] = action.InputToPerform(view);
}

} // namespace BotCore
