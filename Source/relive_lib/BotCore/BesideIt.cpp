#include "BesideIt.hpp"
#include <cstdlib>

namespace BotCore {

void BesideIt::Start(const Bot::AbeState& abe)
{
    s32 x = 0;
    s32 y = 0;
    bool half = false;
    const s32 at = mWhere(x, y, half) ? mMap.NodeAt(x, y, half) : -1;
    mGoes = false;
    mTurns = false;
    s32 nearest = 0;
    for (const Bot::NavNode& node : mMap.Nodes())
    {
        const Bot::NavNode* pIts = at < 0 ? nullptr : &mMap.Nodes()[static_cast<std::size_t>(at)];
        if (pIts && !node.mRide && node.mLine == pIts->mLine && node.mHalf == pIts->mHalf && std::abs(node.mX - pIts->mX) == Bot::NavGraph::GridStep(half) && (!mGoes || std::abs(node.mX - abe.mX) < std::abs(nearest - abe.mX)))
        {
            mGoes = true;
            nearest = node.mX;
            mFaceLeft = pIts->mX < node.mX;
        }
    }
    mGoes ? mPilot.Start(Bot::Prim::MoveTo(nearest, Bot::Gait::eWalk), abe) : void();
}

Bot::PilotStatus BesideIt::Step(const Bot::AbeState& abe, u32& bits)
{
    Bot::PilotStatus status = mGoes ? mPilot.Step(abe, bits) : Bot::PilotStatus::eFailed;
    if (status == Bot::PilotStatus::eDone && !mTurns)
    {
        mTurns = true;
        mPilot.Start(Bot::Prim::Face(mFaceLeft), abe);
        status = mPilot.Step(abe, bits);
    }
    return status;
}

} // namespace BotCore
