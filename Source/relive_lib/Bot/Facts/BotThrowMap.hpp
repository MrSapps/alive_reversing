#pragma once

#include "../../CollisionRaycast.hpp"
#include "../../GameObjects/ThrowStep.hpp"
#include "../NavGraph.hpp"
#include <vector>

namespace Bot {

// The game's flight steps over the map the bot has read: its lines made into the game's own PathLines, and the game's own
// raycast maths (CollisionRaycast, which Collisions::Raycast runs) over them, so a hit is where the game puts it to the last bit
class BotMap final : public ThrowMap
{
public:
    BotMap(const NavInput& in, bool half)
        : mIn(in)
        , mHalf(half)
    {
        mLines.reserve(in.mLines.size());
        for (const NavLine& line : in.mLines)
        {
            PathLine out = {};
            out.mRect.x = static_cast<s16>(line.mX1);
            out.mRect.y = static_cast<s16>(line.mY1);
            out.mRect.w = static_cast<s16>(line.mX2);
            out.mRect.h = static_cast<s16>(line.mY2);
            out.mLineType = static_cast<eLineTypes>(line.mType);
            out.mPrevious = -1;
            out.mNext = -1;
            mLines.push_back(out);
        }
    }

    ThrowRayHit Cast(FP x1, FP y1, FP x2, FP y2, ThrowRayKind kind) override
    {
        ThrowRayHit result;
        mLastLine = CollisionRaycast::Cast(mLines.data(), static_cast<s32>(mLines.size()), x1, y1, x2, y2, &result.mX, &result.mY, ThrowRayMask(kind, !mHalf));
        if (mLastLine >= 0)
        {
            result.mHit = true;
            result.mType = mLines[mLastLine].mLineType;
        }
        return result;
    }

    // The line the last raycast hit
    const NavLine* LastLine() const
    {
        return mLastLine >= 0 ? &mIn.mLines[mLastLine] : nullptr;
    }

private:
    const NavInput& mIn;
    bool mHalf;
    std::vector<PathLine> mLines;
    s32 mLastLine = -1;
};

} // namespace Bot
