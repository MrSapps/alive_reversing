#include "stdafx.h"
#include "../relive_lib/LcdLayout.hpp"
#include "../relive_lib/MeterLayout.hpp"
#include "../relive_lib/ObjectIds.hpp"
#include "../relive_lib/SerializedObjectData.hpp"
#include "ColourfulMeter.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "Map.hpp"
#include "../relive_lib/Events.hpp"
#include "MinesAlarm.hpp"
#include "Path.hpp"
#include "../relive_lib/PsxDisplay.hpp"
#include "../relive_lib/GameObjects/ScreenManager.hpp"

u8 gTotalMeterBars = 0;
bool gbDrawMeterCountDown = false;

ColourfulMeter::ColourfulMeter(relive::Path_ColourfulMeter* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, 0, resMan, map),
    mTlvInfo(tlvId),
    mTlvX(pTlv->mTopLeftX),
    mTlvY(pTlv->mTopLeftY),
    mPal(mResMan.LoadPal(PalId::LedFont_ColourfulMeter)),
    mSwitchId(pTlv->mSwitchId),
    mNumberOfMeterBars(pTlv->mNumberOfMeterBars)
{
    SetType(ReliveTypes::eColourfulMeter);

    mFontContext.LoadFontType(FontType::LcdFont, mResMan);
    mFont.Load(5, mPal, &mFontContext);
    SetDrawable(true);
    gObjListDrawables->Push_Back(this);

    mTextX = FP_GetExponent((FP_FromInteger(pTlv->mTopLeftX)) - gScreenManager->CamXPos());
    mTextY = FP_GetExponent((FP_FromInteger(pTlv->mTopLeftY)) - gScreenManager->CamYPos());

    mBarCount = static_cast<s16>(MeterLayout::BarsPerMeter(mNumberOfMeterBars));

    mStartingSwitchState = static_cast<s16>(SwitchStates_Get(mSwitchId));
    mStartFilled = pTlv->mStartFilled;
    mMinesAlarmCountdown = pTlv->mMinesAlarmCountdown;

    mPolysToRenderCount = static_cast<s16>(MeterLayout::InitialBars(mStartFilled, mStartingSwitchState != 0, mBarCount, gTotalMeterBars));
}

ColourfulMeter::~ColourfulMeter()
{
    gObjListDrawables->Remove_Item(this);
    mMap.TLV_Reset(mTlvInfo);
}

void ColourfulMeter::VScreenChanged()
{
    SetDead(true);

    if (mMap.LevelChanged() || mMap.PathChanged())
    {
        gTotalMeterBars = 0;
    }
}

void ColourfulMeter::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
        gTotalMeterBars = 0;
    }

    if (EventGet(Event::kEventDeathResetEnd))
    {
        gbDrawMeterCountDown = false;
    }

    if (!MeterLayout::CanShowCountdown(mStartFilled))
    {
        // A start-filled meter never shows the countdown
        gbDrawMeterCountDown = false;

        if (SwitchStates_Get(mSwitchId))
        {
            if (mPolysToRenderCount > 0)
            {
                if (mCount == 0)
                {
                    mCount = 15;
                    mPolysToRenderCount--;
                }
                mCount--;
            }
        }
    }
    else
    {
        if (!mStartingSwitchState)
        {
            if (SwitchStates_Get(mSwitchId))
            {
                gTotalMeterBars++;
                mStartingSwitchState = 1;
            }
        }

        if (mPolysToRenderCount < gTotalMeterBars * mBarCount)
        {
            if (mCount == 0)
            {
                mCount = 15;
                mPolysToRenderCount++;
            }
            mCount--;
        }

        if (mNumberOfMeterBars > gTotalMeterBars)
        {
            gbDrawMeterCountDown = false;
        }
        else if (!gbDrawMeterCountDown)
        {
            gbDrawMeterCountDown = true;
            MinesAlarm::Create(30 * mMinesAlarmCountdown, mResMan, mMap);
        }
    }
}

std::vector<BaseGameObject::NotStateMemory> ColourfulMeter::VNotStateMemory()
{
    // The font and its palette are resources, and the polys are what it was last drawn with
    return {{&mFontContext, sizeof(mFontContext)}, {&mFont, sizeof(mFont)}, {&mPal, sizeof(mPal)}, {mPolyG4s, sizeof(mPolyG4s)}};
}

void ColourfulMeter::VRender(OrderingTable& ot)
{
    const s16 screenXOff = FP_GetExponent(gScreenManager->CamXPos() + FP_FromInteger(4));
    const s16 screenYOff = FP_GetExponent(gScreenManager->CamYPos() + FP_FromInteger(4));

    for (s16 poly_idx = 0; poly_idx < mPolysToRenderCount && poly_idx < kMeterBarsXCount - 1; poly_idx++)
    {
        Poly_G4* pPolyG4 = &mPolyG4s[poly_idx];
        const MeterLayout::Bar bar = MeterLayout::BarAt(poly_idx, mTlvX, mTlvY, screenXOff, screenYOff);

        pPolyG4->SetXY0(bar.mX[0], bar.mY[0]);
        pPolyG4->SetXY1(bar.mX[1], bar.mY[1]);
        pPolyG4->SetXY2(bar.mX[2], bar.mY[2]);
        pPolyG4->SetXY3(bar.mX[3], bar.mY[3]);
        pPolyG4->SetRGB0(bar.mR[0], bar.mG[0], 0);
        pPolyG4->SetRGB1(bar.mR[1], bar.mG[1], 0);
        pPolyG4->SetRGB2(bar.mR[2], bar.mG[2], 0);
        pPolyG4->SetRGB3(bar.mR[3], bar.mG[3], 0);

        pPolyG4->SetSemiTransparent(false);
        ot.Add(Layer::eLayer_Well_23, pPolyG4);
    }

    if (gbDrawMeterCountDown)
    {
        const LcdLayout::Row row = LcdLayout::MeterCountdown(mTextX, mTextY, gExplosionTimer);

        mFont.DrawString(
            ot,
            row.mText.c_str(),
            row.mX,
            static_cast<s16>(row.mY),
            relive::TBlendModes::eBlend_1,
            1,
            0,
            Layer::eLayer_BeforeWell_22,
            127, 127, 127,
            0,
            FP_FromInteger(1),
            row.mMaxRenderWidth,
            LcdLayout::RowFlicker(!gDisableFontFlicker));
    }
}

void ColourfulMeter::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    ColourfulMeterSaveState data = {};
    data.mPolysToRenderCount = mPolysToRenderCount;
    data.mCount = mCount;
    data.mMinesAlarmCountdown = mMinesAlarmCountdown;
    data.mStartingSwitchState = mStartingSwitchState;
    data.mBarCount = mBarCount;
    data.mStartFilled = mStartFilled;
    data.mTextX = mTextX;
    data.mTextY = mTextY;
    pSaveBuffer.Write(data);
}

void ColourfulMeter::RestoreFromSaveState(const ColourfulMeterSaveState& state)
{
    BaseGameObject* pObj = sObjectIds.Find_Impl(state.mObjectId);
    if (!pObj)
    {
        return;
    }
    ColourfulMeter* p = static_cast<ColourfulMeter*>(pObj);
    p->mPolysToRenderCount = state.mPolysToRenderCount;
    p->mCount = state.mCount;
    p->mMinesAlarmCountdown = state.mMinesAlarmCountdown;
    p->mStartingSwitchState = state.mStartingSwitchState;
    p->mBarCount = state.mBarCount;
    p->mStartFilled = state.mStartFilled;
    p->mTextX = state.mTextX;
    p->mTextY = state.mTextY;
}
