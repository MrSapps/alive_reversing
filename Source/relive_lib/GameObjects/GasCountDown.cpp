#include "stdafx.h"
#include "../LcdLayout.hpp"
#include "../WorldStatic.hpp"
#include "../ObjectIds.hpp"
#include "../SerializedObjectData.hpp"
#include "GasCountDown.hpp"
#include "../relive_lib/Function.hpp"
#include "../relive_lib/GameObjects/Alarm.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "../relive_lib/Events.hpp"
#include "Sfx.hpp"
#include "../relive_lib/GameObjects/DeathGas.hpp"
#include "../relive_lib/GameObjects/ScreenManager.hpp"
#include "../relive_lib/GameObjects/BaseAbe.hpp"
#include "../relive_lib/GameType.hpp"
#include "BaseMap.hpp"

WorldStatic<s32> gDeathGasTimer("GasCountDown.gDeathGasTimer", 0);
WorldStatic<bool> gDeathGasOn("GasCountDown.gDeathGasOn", false);

GasCountDown::GasCountDown(relive::Path_GasCountDown* pTlv, const Guid& tlvInfo, ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, 0, resMan, map)
{
    SetType(ReliveTypes::eGasCountDown);
    mTlvId = tlvInfo;

    mPal = mResMan.LoadPal(PalId::LedFont_Red);
    mFontContext.LoadFontType(FontType::LcdFont, mResMan);
    mFont.Load(5, mPal, &mFontContext);
    SetDrawable(true);
    gObjListDrawables->Push_Back(this);

    mGasXPos = FP_GetExponent(FP_FromInteger(pTlv->mTopLeftX) - gScreenManager->CamXPos());
    mGasYPos = FP_GetExponent(FP_FromInteger(pTlv->mTopLeftY) - gScreenManager->CamYPos());

    gDeathGasOn = false;

    mStartTimerSwitchId = pTlv->mStartTimerSwitchId;

    if (GetGameType() == GameType::eAo)
    {
        // The stop switch and the time are in the TLV in both games (the converter writes AO's board room values, 70 and 3600)
        mGasCountdownTimer = pTlv->mGasCountdownTimer;
        mStopTimerSwitchId = pTlv->mStopTimerSwitchId;
        mGasTimeLeftSecs = static_cast<s16>(LcdLayout::GasSecondsFromTimer(mGasCountdownTimer));
    }
    else
    {
        mGasCountdownTimer = pTlv->mGasCountdownTimer;
        mStopTimerSwitchId = pTlv->mStopTimerSwitchId;
        if (gDeathGasTimer)
        {
            mGasTimeLeftSecs = static_cast<s16>((mGasCountdownTimer - (sGnFrame - gDeathGasTimer)) / 30);
            if (mGasTimeLeftSecs < 0)
            {
                mGasTimeLeftSecs = 0;
            }

            // (a restore has the alarm of the world it was saved in: a second one here took both away)
            if (!mMap.IsRestoring())
            {
                relive_new Alarm(mGasCountdownTimer, 0, 0, Layer::eLayer_Above_FG1_39, mResMan, mMap);
            }
        }
        else
        {
            mGasTimeLeftSecs = static_cast<s16>(LcdLayout::GasSecondsFromTimer(mGasCountdownTimer));
        }
    }
}

GasCountDown::~GasCountDown()
{
    gObjListDrawables->Remove_Item(this);
    mMap.TLV_Reset(mTlvId);
}

void GasCountDown::VScreenChanged()
{
    SetDead(true);
    if (mMap.LevelChanged() || mMap.PathChanged())
    {
        gDeathGasTimer = 0;
    }
}

void GasCountDown::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

    if (EventGet(Event::kEventDeathResetEnd))
    {
        gDeathGasTimer = 0;
        gDeathGasOn = false;
    }

    // Enable
    if (!gDeathGasTimer && SwitchStates_Get(mStartTimerSwitchId) && !SwitchStates_Get(mStopTimerSwitchId))
    {
        gDeathGasTimer = sGnFrame;
        relive_new Alarm(mGasCountdownTimer, 0, 0, Layer::eLayer_Above_FG1_39, mResMan, mMap);
    }

    if (!gDeathGasTimer)
    {
        // Off/idle
        mGasTimeLeftSecs = static_cast<s16>(LcdLayout::GasSecondsFromTimer(mGasCountdownTimer));
    }
    else
    {
        // Running
        if (SwitchStates_Get(mStopTimerSwitchId))
        {
            gDeathGasTimer = 0;
            return;
        }

        if (EventGet(Event::kEventResetting))
        {
            gDeathGasTimer++;
        }

        const s32 oldTimer = mGasTimeLeftSecs;
        const s32 newTimer = (mGasCountdownTimer - (static_cast<s32>(sGnFrame) - gDeathGasTimer)) / 30;
        mGasTimeLeftSecs = static_cast<s16>(newTimer);
        if (oldTimer != mGasTimeLeftSecs && mGasTimeLeftSecs > 0)
        {
            SFX_Play_Pitch(relive::SoundEffects::RedTick, 55, -1000);
        }
    }

    DealDamage();
}

void GasCountDown::DealDamage()
{
    // This value will re-calc per frame becoming a larger and larger
    // negative number eventually.
    if (mGasTimeLeftSecs < 0)
    {
        // Ensure a few frames have passed before we gas everyone
        if (mGasTimeLeftSecs <= -3)
        {
            GetAbe()->VTakeDamage(this);
            for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
            {
                BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
                if (!pObj)
                {
                    break;
                }

                if (pObj->Type() == ReliveTypes::eMudokon)
                {
                    pObj->VTakeDamage(this);
                }
            }
        }
        // Clamp to 0 anytime below 0
        mGasTimeLeftSecs = 0;
    }

    if (!gDeathGasOn && mGasTimeLeftSecs <= 0)
    {
        gDeathGasOn = true;
        if (!gDeathGasCount)
        {
            relive_new DeathGas(Layer::eLayer_Above_FG1_39, 2, mResMan, mMap);
        }
    }
}

void GasCountDown::VRender(OrderingTable& ot)
{
    const LcdLayout::Row row = LcdLayout::GasCountDown(GetGameType(), mGasXPos, mGasYPos, mGasTimeLeftSecs);

    mFont.DrawString(
        ot,
        row.mText.c_str(),
        row.mX,
        static_cast<s16>(row.mY),
        relive::TBlendModes::eBlend_1,
        1,
        0,
        Layer::eLayer_BeforeWell_22,
        127,
        127,
        127,
        0,
        FP_FromInteger(1),
        row.mMaxRenderWidth,
        gDisableFontFlicker ? 0 : 50);
}

std::vector<BaseGameObject::NotStateMemory> GasCountDown::VNotStateMemory()
{
    // The font and its palette are resources: ids of what was loaded, not state
    return {{&mFontContext, sizeof(mFontContext)}, {&mFont, sizeof(mFont)}, {&mPal, sizeof(mPal)}};
}

void GasCountDown::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    GasCountDownSaveState data = {};
    data.mGasTimeLeftSecs = mGasTimeLeftSecs;
    data.mGasCountdownTimer = mGasCountdownTimer;
    data.mGasXPos = mGasXPos;
    data.mGasYPos = mGasYPos;
    pSaveBuffer.Write(data);
}

void GasCountDown::RestoreFromSaveState(const GasCountDownSaveState& state)
{
    BaseGameObject* pObj = sObjectIds.Find_Impl(state.mObjectId);
    if (!pObj || pObj->Type() != ReliveTypes::eGasCountDown)
    {
        return;
    }
    GasCountDown* p = static_cast<GasCountDown*>(pObj);
    p->mGasTimeLeftSecs = state.mGasTimeLeftSecs;
    p->mGasCountdownTimer = state.mGasCountdownTimer;
    p->mGasXPos = state.mGasXPos;
    p->mGasYPos = state.mGasYPos;
}
