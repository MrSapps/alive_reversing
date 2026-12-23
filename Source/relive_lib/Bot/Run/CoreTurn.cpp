#include "../Bot.hpp"
#include "../../BotCore/Owner.hpp"
#include "../../BotCore/SligBody.hpp"
#include "../../BaseMap.hpp"
#include "../../BotCore/GamePort.hpp"
#include "../../Events.hpp"
#include "../../../AliveLibAO/Slig.hpp"
#include "../../../AliveLibAO/Mudokon.hpp"

namespace Bot {

// While the profile lists the path, the core plays it and the old bot waits; at the path change the old bot has it again.
bool Bot::CoreTurn(BaseMap& map)
{
    if (mProfile.mCoreIn.empty() || mState != BotState::eRunning)
    {
        return false;
    }
    mAbe = GameView::ReadAbe(map);
    s32 dest = -1;
    u32 only = 0;
    u32 sligId = 0;
    s32 sligCells = 0;
    if (!mAbe.mValid || mAbe.mTransition || !BotCore::Owner::Takes(mProfile, GameView::LevelName(mAbe.mLevel), mAbe.mPath, dest, only, sligId, sligCells) || (mCoreDoneLevel == mAbe.mLevel && mCoreDonePath == mAbe.mPath))
    {
        if (mCore && mAbe.mValid && (mAbe.mLevel != mCoreLevel || mAbe.mPath != mCorePath))
        {
            mCore.reset();
        }
        return mCore != nullptr;
    }
    LookAtTheGame(map);
    const BotCore::View view(mWorld, mAbe, mKnow->mNav);
    if (!mCore)
    {
        auto port = std::make_shared<BotCore::GamePort>(*this, [this](const std::string& text) { Log(text); }, mWorld, mAbe.mPath);
        mCorePort = port;
        mCore = std::make_shared<BotCore::Owner>(*mCorePort);
        mCoreLevel = mAbe.mLevel;
        mCorePath = mAbe.mPath;
        mCore->Enter(view, dest, SavesMudokons(), only, sligId, sligCells);
        Log("[core] in " + GameView::LevelName(mAbe.mLevel) + " " + std::to_string(mAbe.mPath));
    }
    if (!TheOracle().RewindFault().empty())
    {
        // An inexact rewind makes every answer worthless: no retry, not even one
        Log("[core] FAULT: rewind: " + TheOracle().RewindFault());
        mWhy = "core: FAULT: rewind: " + TheOracle().RewindFault();
        mState = BotState::eStuck;
        mCore.reset();
        return true;
    }
    static_cast<BotCore::GamePort&>(*mCorePort).Turn(map, mKnow->mNav);
    switch (mCore->Step(view))
    {
        case BotCore::Turn::eDone:
            Log("[core] done: " + mCore->Report(view));
            if (mCore->EndedWithParked())
            {
                // The core's run ends here: its report is the run's (the old bot does not go on from a path with goals left)
                mCoreEnd = "core f=" + std::to_string(mAbe.mFrame) + " " + mCore->Report(view);
                mState = BotState::eDone;
                mCore.reset();
                return true;
            }
            mCoreDoneLevel = mCoreLevel;
            mCoreDonePath = mCorePath;
            mCore.reset();
            return false;
        case BotCore::Turn::eStuck:
            Log("[core] stuck: " + mCore->TheRunner().Why() + " | " + mCore->Report(view));
            mWhy = "core: " + mCore->TheRunner().Why();
            mState = BotState::eStuck;
            mCore.reset();
            return true;
        default:
            return true;
    }
}

} // namespace Bot
