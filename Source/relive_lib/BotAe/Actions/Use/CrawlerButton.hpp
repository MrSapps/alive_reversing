#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// Take over a naked Slig, crawl it to the button for its kind and press it. Then, with a locker for guns on that
// floor: to the locker, where it comes by a gun and is still his, the other naked ones of the floor shot with it
// before they come by theirs; and burst.
class CrawlerButtonTask final : public Task
{
public:
    CrawlerButtonTask(u32 button, s32 from)
        : mButton(button)
        , mFrom(from)
    {
    }
    ~CrawlerButtonTask() override;
    std::string Name() const override
    {
        return "Press SligButton#" + std::to_string(mButton) + " with a naked Slig";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mButton;
    s32 mFrom;
    std::unique_ptr<GoToTask> mGo;
    s32 mChanted = 0;
    s32 mCrawled = 0;
    s32 mPresses = 0;
    s32 mPressWait = 0;
    bool mMoved = true;
    s32 mShot = 0;
    s32 mQuiet = 0;
    bool mWas = false;
    bool mSaid = false;
};

} // namespace BotAe
