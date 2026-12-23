#include "../Bot.hpp"
#include "../../BotCore/Owner.hpp"
#include "../../BotCore/SligBody.hpp"
#include "../../BaseMap.hpp"
#include "../../GameObjects/IBirdPortal.hpp"
#include "../../Events.hpp"
#include "../../../AliveLibAO/Slig.hpp"
#include "../../../AliveLibAO/Mudokon.hpp"

namespace Bot {

// The core's meeting place with this bot: the look-ahead (AskDesk), the live game for an Until step, the log.
class CorePort final : public BotCore::AskPort
{
public:
    CorePort(Bot& bot, s32 enterPath) : mBot(bot), mWorld(bot.GetWorld()), mEnterPath(enterPath) {}
    void Turn(BaseMap& map)
    {
        mMap = &map;
    }
    u32 Put(const Ask& ask) override
    {
        return mBot.QueueAsk(ask);
    }
    const Answer* Get(u32 ticket) override
    {
        return mBot.AskAnswer(ticket);
    }
    bool CanAsk() const override
    {
        return mBot.MayAsk() && !mBot.AskBusy() && Checkpoint::CanSave(*mMap);
    }
    // What an Until step and a goal read each turn of a try: the game as it is then, read afresh
    std::function<bool()> Live(const BotCore::Fact& fact) override
    {
        return [this, fact]() {
            const AbeState abe = GameView::ReadAbe(*mMap);
            if (BotCore::KindOf(fact) == BotCore::FactKind::eLeft)
            {
                return abe.mValid && abe.mPath != mEnterPath;
            }
            GameView::ReadWorld(*mMap, mWorld);
            return BotCore::View::Live(mWorld, abe, mBot.Nav(), fact);
        };
    }
    std::function<s32()> AbeCell() override
    {
        return [this]() {
            const AbeState abe = GameView::ReadAbe(*mMap);
            return abe.mValid && abe.mOnGround ? static_cast<s32>(mBot.Nav().NodeAt(abe.mX, abe.mY, abe.mHalfScale)) : -1;
        };
    }
    u64 StopperKey(ReliveTypes type, const Guid& id) override
    {
        return Oracle::KeyOfStopper(type, id);
    }
    s32 PredictionDiffs() const override
    {
        return static_cast<s32>(mBot.TheOracle().Count().mPredictionDiffs);
    }
    std::function<s32()> HeldCell() override
    {
        return [this]() {
            GameView::ReadWorld(*mMap, mWorld);
            for (const SligAt& slig : mWorld.mSligs)
            {
                if (slig.mPossessed && BotCore::SligBody::DoingOf(static_cast<s16>(slig.mMotion)) != BotCore::SligBody::Doing::eAir)
                {
                    return static_cast<s32>(mBot.Nav().NodeAt(slig.mX, slig.mY, slig.mHalf));
                }
            }
            return -1;
        };
    }
    s32 RescuedCount() override
    {
        GameView::ReadWorld(*mMap, mWorld);
        return mWorld.mRescued;
    }
    std::string Probe() override
    {
        std::string out;
        for (s32 i = 0; i < gBaseGameObjects->Size(); i++)
        {
            const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
            if (pObj && pObj->Type() == ReliveTypes::eBirdPortal)
            {
                const IBirdPortal* pPortal = static_cast<const IBirdPortal*>(pObj);
                out += " portal " + pObj->VTlvId().ToString().substr(0, 8) + " state " + std::to_string(static_cast<s32>(pPortal->mState)) + " doves " + (pPortal->DovesExist() ? "yes" : "no") + (pObj->GetDead() ? " dead" : "") + " x " + std::to_string(FP_GetExponent(pPortal->mXPos)) + " hit " + std::to_string(FP_GetExponent(pPortal->mHitY));
            }
        }
        out = out.empty() ? "no portal object" : out;
        // (what the game does to the doves: shots, and who stands near the portal)
        out += EventGet(Event::kEventShooting) ? " SHOOTING" : "";
        for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
        {
            const BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
            if (pObj && pObj->Type() == ReliveTypes::eSlig)
            {
                const AO::Slig* pSlig = static_cast<const AO::Slig*>(pObj);
                out += " slig " + std::to_string(FP_GetExponent(pSlig->mXPos)) + "," + std::to_string(FP_GetExponent(pSlig->mYPos)) + " motion " + std::to_string(static_cast<s32>(pSlig->mCurrentMotion)) + " sub " + std::to_string(pSlig->mBrainSubState) + (pSlig->GetDead() ? " dead" : "");
            }
        }
        for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
        {
            const BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
            if (pObj && pObj->Type() == ReliveTypes::eMudokon && !pObj->GetDead())
            {
                const AO::Mudokon* pMud = static_cast<const AO::Mudokon*>(pObj);
                out += " mud " + pMud->VTlvId().ToString().substr(0, 8) + " " + std::to_string(FP_GetExponent(pMud->mXPos)) + " brain " + std::to_string(pMud->field_1B8_brain_state) + "/" + std::to_string(pMud->field_1BA_brain_sub_state) + " motion " + std::to_string(static_cast<s32>(pMud->mCurrentMotion)) + (pMud->mAlerted ? " alerted" : "") + (pMud->mDeaf ? " deaf" : "");
            }
        }
        return out + " | cam " + std::to_string(mMap->mCurrentCamera) + " camstate " + std::to_string(static_cast<s32>(mMap->mCamState));
    }
    s32 SwitchValue(s32 switchId) override
    {
        GameView::ReadWorld(*mMap, mWorld);
        return mWorld.Switch(switchId, true);
    }
    std::string Costs() const override
    {
        const Oracle::Counters& c = mBot.TheOracle().Count();
        return "oracle: tries " + std::to_string(c.mTries) + " restores " + std::to_string(c.mRestores) + " restore_ms " + std::to_string(c.mRestoreUs / 1000) + " hash_ms " +
               std::to_string(c.mRestoreHashUs / 1000) + " frames " + std::to_string(c.mFrames) + " ask_ms " + std::to_string(c.mAskUs / 1000);
    }
    void Log(const std::string& text) override
    {
        mBot.Log(text);
    }

private:
    Bot& mBot;
    BaseMap* mMap = nullptr;
    World mWorld;
    s32 mEnterPath;
};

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
        auto port = std::make_shared<CorePort>(*this, mAbe.mPath);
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
    static_cast<CorePort&>(*mCorePort).Turn(map);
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
