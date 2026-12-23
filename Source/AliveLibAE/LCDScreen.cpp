#include "stdafx.h"
#include "LCDScreen.hpp"
#include "../relive_lib/SerializedObjectData.hpp"
#include "../relive_lib/Function.hpp"
#include "stdlib.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "StringFormatters.hpp"
#include "../relive_lib/Events.hpp"
#include "Sfx.hpp"
#include "Engine.hpp"
#include "../relive_lib/PathDataExtensionsTypes.hpp"
#include "Map.hpp"
#include "Path.hpp"
#include "Input.hpp"
#include "../relive_lib/GameObjects/ScreenManager.hpp"
#include "../relive_lib/PsxDisplay.hpp"
#include "../relive_lib/LcdMessages.hpp"
#include "../relive_lib/LcdLayout.hpp"

// The message of an id (LcdMessages.hpp)
static const char_type* GetLcdMessage(u32 msgId)
{
    return LcdMessages::Get(GameType::eAe, msgId);
}

LCDScreen::LCDScreen(relive::Path_LCDScreen* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, 0, resMan, map)
{
    mBaseGameObjectTlvInfo = tlvId;

    mTlvTopLeft.x = pTlv->mTopLeftX;
    mTlvTopLeft.y = pTlv->mTopLeftY;

    mTlvBottomRight.x = pTlv->mBottomRightX;
    mTlvBottomRight.y = pTlv->mBottomRightY;

    mMessageId1 = pTlv->mMessageId1;
    mMessageId2 = pTlv->mMessageId2;
    mToggleMessageSwitchId = static_cast<u16>(pTlv->mToggleMessageSwitchId);
    mTlvId = tlvId;

    mFontContext.LoadFontType(FontType::LcdFont, mResMan);

    mPal1 = mResMan.LoadPal(PalId::LedFont_1);
    mPal2 = mResMan.LoadPal(PalId::LedFont_2);

    mFont.Load(60, mPal1, &mFontContext);

    if (SwitchStates_Get(mToggleMessageSwitchId))
    {
        mActiveMessage = GetLcdMessage(mMessageId2);
    }
    else
    {
        mActiveMessage = GetLcdMessage(mMessageId1);
    }

    String_FormatString(mActiveMessage, mMessageBuffer, 1);
    mActiveMessage = mMessageBuffer;
    mMessageCutoffPtr = nullptr;
    mOffsetX = 0;

    SetDrawable(true);

    mMessageRandMinId = pTlv->mMessageRandMinId;
    mMessageRandMaxId = pTlv->mMessageRandMaxId;

    gFontDrawScreenSpace = true;
    mCharacterWidth = mFont.MeasureCharacterWidth(mActiveMessage[0]) + 2;
    gFontDrawScreenSpace = false;

    mShowRandomMessage = true;

    mPlayLetterSound = false;
    gObjListDrawables->Push_Back(this);
}

void LCDScreen::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }

#if LCD_PS1_SPEED
    mOffsetX += 6;
#else
    mOffsetX += 3;
#endif

    if (mOffsetX > mCharacterWidth)
    {
        mOffsetX -= mCharacterWidth;
        const s8 lastChar = *mActiveMessage;
        mActiveMessage++;

        if (lastChar == 0)
        {
            if (mShowRandomMessage)
            {
                mShowRandomMessage = false;
                mActiveMessage = GetLcdMessage(Math_RandomRange(mMessageRandMinId, mMessageRandMaxId));

                // Change pal
                mFont.mFontContext->UseFontSheet(mPal2);
            }
            else
            {
                mShowRandomMessage = true;
                if (SwitchStates_Get(mToggleMessageSwitchId))
                {
                    mActiveMessage = GetLcdMessage(mMessageId2);
                }
                else
                {
                    mActiveMessage = GetLcdMessage(mMessageId1);
                }

                // Change pal
                mFont.mFontContext->UseFontSheet(mPal1);
            }

            String_FormatString(mActiveMessage, mMessageBuffer, 1);
            mActiveMessage = mMessageBuffer;
        }

        gFontDrawScreenSpace = true;
        mCharacterWidth = mFont.MeasureCharacterWidth(mActiveMessage[0]) + 2;
        gFontDrawScreenSpace = false;
    }

    gFontDrawScreenSpace = true;

    auto screenLeft = mTlvTopLeft.x - FP_GetExponent(gScreenManager->CamXPos());
    auto screenRight = mTlvBottomRight.x - FP_GetExponent(gScreenManager->CamXPos());

    const char_type* slicedText = mFont.SliceText(
        mActiveMessage,
        PCToPsxX(screenLeft) - mOffsetX,
        FP_FromInteger(1),
        screenRight);
    gFontDrawScreenSpace = false;
    if (slicedText != mMessageCutoffPtr)
    {
        mPlayLetterSound = !mPlayLetterSound;
        mMessageCutoffPtr = slicedText;
        if (*slicedText != ' ')
        {
            if (mPlayLetterSound)
            {
                SfxPlayMono(relive::SoundEffects::LCDScreen, 0);
            }
        }
    }
}

void LCDScreen::VRender(OrderingTable& ot)
{
    if (gNumCamSwappers == 0)
    {
        const LcdLayout::ScreenLayout layout = LcdLayout::Screen(GameType::eAe, mTlvTopLeft.x, mTlvTopLeft.y, mTlvBottomRight.x, mTlvBottomRight.y, gScreenManager->CamXPos(), gScreenManager->CamYPos(), 0, 0, mOffsetX, 240, gDisableFontFlicker == false);

        PSX_RECT clipRect = {layout.mClipAll.mX, layout.mClipAll.mY, layout.mClipAll.mWidth, layout.mClipAll.mHeight};

        mPrimClippers[0].SetRect(clipRect);
        ot.Add(Layer::eLayer_RopeWebDrillMeatSaw_24, &mPrimClippers[0]);

        gFontDrawScreenSpace = true;
        mFont.DrawString(
            ot,
            mActiveMessage,
            static_cast<s16>(layout.mTextX),
            layout.mTextY,
            relive::TBlendModes::eBlend_1,
            1,
            0,
            Layer::eLayer_RopeWebDrillMeatSaw_24,
            layout.mRed,
            layout.mGreen,
            layout.mBlue,
            0,
            FP_FromInteger(1),
            layout.mMaxRenderWidth,
            layout.mFlicker);
        gFontDrawScreenSpace = false;

        clipRect = {layout.mClipWindow.mX, layout.mClipWindow.mY, layout.mClipWindow.mWidth, layout.mClipWindow.mHeight};

        mPrimClippers[1].SetRect(clipRect);
        ot.Add(Layer::eLayer_RopeWebDrillMeatSaw_24, &mPrimClippers[1]);
    }
}

void LCDScreen::VScreenChanged()
{
    SetDead(true);
}

LCDScreen::~LCDScreen()
{
    gObjListDrawables->Remove_Item(this);
    mMap.TLV_Reset(mTlvId);
}

void LCDScreen::VGetSaveState(SerializedObjectData& pSaveBuffer)
{
    LCDScreenSaveState data = {};

    data.mTlvId = mTlvId;
    for (s32 i = 0; i < 512; i++)
    {
        data.mMessageBuffer[i] = mMessageBuffer[i];
    }
    data.mMessageId1 = mMessageId1;
    data.mOffsetX = mOffsetX;
    data.mCharacterWidth = mCharacterWidth;
    data.mShowRandomMessage = mShowRandomMessage;
    data.mPlayLetterSound = mPlayLetterSound;
    data.mActiveMessageOffset = static_cast<s32>(mActiveMessage - mMessageBuffer);
    data.mMessageCutoffOffset = mMessageCutoffPtr ? static_cast<s32>(mMessageCutoffPtr - mMessageBuffer) : -1;

    pSaveBuffer.Write(data);
}

void LCDScreen::CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map)
{
    const auto pState = pBuffer.ReadTmpPtr<LCDScreenSaveState>();
    auto tlvIterator = map.TLV_From_Offset_Lvl_Cam(pState->mTlvId);
    if (!tlvIterator.GetTlv() || tlvIterator.GetTlv()->mTlvType != ReliveTypes::eLCDScreen)
    {
        // The saved tlv-info didn't resolve back to a TLV of the expected
        // type (can happen if two TLVs ended up sharing the same id) -
        // nothing safe to do here, so drop this record.
        return;
    }
    auto pTlv = tlvIterator.GetTlv<relive::Path_LCDScreen>();

    auto pScreen = relive_new LCDScreen(pTlv, pState->mTlvId, resMan, map);
    if (pScreen)
    {
        for (s32 i = 0; i < 512; i++)
        {
            pScreen->mMessageBuffer[i] = pState->mMessageBuffer[i];
        }
        pScreen->mMessageId1 = pState->mMessageId1;
        pScreen->mOffsetX = pState->mOffsetX;
        pScreen->mCharacterWidth = pState->mCharacterWidth;
        pScreen->mShowRandomMessage = pState->mShowRandomMessage;
        pScreen->mPlayLetterSound = pState->mPlayLetterSound;
        pScreen->mActiveMessage = pScreen->mMessageBuffer + pState->mActiveMessageOffset;
        pScreen->mMessageCutoffPtr = pState->mMessageCutoffOffset >= 0 ? pScreen->mMessageBuffer + pState->mMessageCutoffOffset : nullptr;

        // Unlike AO, true here means message 1/2 is showing (VUpdate clears it for the random message)
        pScreen->mFont.mFontContext->UseFontSheet(pScreen->mShowRandomMessage ? pScreen->mPal1 : pScreen->mPal2);
    }
}
