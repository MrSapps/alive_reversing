#pragma once
#include "../TaskBase.hpp"

namespace Bot {

class PressTask final : public Task
{
public:
    PressTask(std::string name, u32 bits, s32 frames)
        : mName(std::move(name))
        , mBits(bits)
        , mFrames(frames)
    {
    }
    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot&, const std::string&) override
    {
        if (mDone)
        {
            return TaskStep::Done();
        }
        mDone = true;
        return TaskStep::Do(Prim::Wait(mFrames, mBits));
    }

private:
    std::string mName;
    u32 mBits;
    s32 mFrames;
    bool mDone = false;
};

} // namespace Bot
