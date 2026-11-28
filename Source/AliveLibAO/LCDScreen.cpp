#include "stdafx_ao.h"
#include "CameraSwapper.hpp"
#include "../relive_lib/Events.hpp"
#include "../relive_lib/PsxDisplay.hpp"
#include "../relive_lib/GameObjects/ScreenManager.hpp"
#include "Math.hpp"
#include "Sfx.hpp"
#include "../relive_lib/Function.hpp"
#include "LCDScreen.hpp"
#include "../relive_lib/SerializedObjectData.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "StringFormatters.hpp"
#include "../relive_lib/Primitives.hpp"
#include "Input.hpp"
#include "../relive_lib/PathDataExtensionsTypes.hpp"
#include "PathData.hpp"
#include "Path.hpp"
#include "Map.hpp"
#include "../relive_lib/Engine.hpp"
#include "../relive_lib/LcdMessages.hpp"
#include "../relive_lib/LcdLayout.hpp"

namespace AO {

// The message of an id (LcdMessages.hpp)
static const char_type* GetLcdMessage(u32 msgId)
{
    return LcdMessages::Get(GameType::eAo, msgId);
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
    mTlvId = tlvId;

    mFontContext.LoadFontType(FontType::LcdFont, mResMan);

    mPal1 = resMan.LoadPal(PalId::LedFont_1);
    mPal2 = resMan.LoadPal(PalId::LedFont_2);

    mFont.Load(60, mPal1, &mFontContext);

    if (Input().IsJoyStickEnabled() || mMessageId1 != 62)
    {
        String_FormatString(GetLcdMessage(mMessageId1), mMessageBuffer);
    }
    else
    {
        strcpy(mMessageBuffer,
               "                               To alert a Mudokon, say hello by holding (1) on the keyboard.   Then, talk to"
               " Mudokons by using the keyboard numbers (1) thru (8).   Experiment!");
    }

    mActiveMessage = mMessageBuffer;
    mMessageCutoffPtr = nullptr;
    mOffsetX = 0;

    SetDrawable(true);

    mMessageRandMinId = pTlv->mMessageRandMinId;
    mMessageRandMaxId = pTlv->mMessageRandMaxId;

    gFontDrawScreenSpace = true;
    mCharacterWidth = mFont.MeasureCharacterWidth(mMessageBuffer[0]);
    gFontDrawScreenSpace = false;

    mShowRandomMessage = 0;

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
            mShowRandomMessage++; // TODO: wot? must be a bug?
            if (mShowRandomMessage == 1) // TODO: Double wot
            {
                const auto rangedRandom = Math_RandomRange(
                    mMessageRandMinId,
                    mMessageRandMaxId);

                if (Input().IsJoyStickEnabled() || rangedRandom != 62)
                {
                    String_FormatString(GetLcdMessage(rangedRandom), mMessageBuffer);
                }
                else
                {
                    strcpy(
                        mMessageBuffer,
                        "                               To alert a Mudokon, say hello by holding (1) on the keyboard.   Then, talk to Mudokons by using the keyboard numbers (1) thru (8).   Experiment!");
                }

                // Change pal
                mFont.mFontContext->UseFontSheet(mPal2);
            }
            else
            {
                mShowRandomMessage = 0;

                if (Input().IsJoyStickEnabled() || mMessageId1 != 62)
                {
                    String_FormatString(
                        GetLcdMessage(mMessageId1),
                        mMessageBuffer);
                }
                else
                {
                    strcpy(
                        mMessageBuffer,
                        "                               To alert a Mudokon, say hello by holding (1) on the keyboard.   Then, talk to Mudokons by using the keyboard numbers (1) thru (8).   Experiment!");
                }

                // Change pal
                mFont.mFontContext->UseFontSheet(mPal1);
            }

            mActiveMessage = mMessageBuffer;
        }

        gFontDrawScreenSpace = true;
        mCharacterWidth = mFont.MeasureCharacterWidth(mActiveMessage[0]);
        gFontDrawScreenSpace = false;
    }

    gFontDrawScreenSpace = true;

    auto screenLeft = mTlvTopLeft.x - FP_GetExponent(gScreenManager->mCamPos->x);
    auto screenRight = mTlvBottomRight.x - FP_GetExponent(gScreenManager->mCamPos->x);

    const char_type* slicedText = mFont.SliceText(
        mActiveMessage,
        PsxToPCX(screenLeft - gScreenManager->mCamXOff, 11) - mOffsetX,
        FP_FromInteger(1),
        screenRight - gScreenManager->mCamXOff);
    gFontDrawScreenSpace = false;
    if (slicedText != mMessageCutoffPtr)
    {
        mMessageCutoffPtr = slicedText;
        if (*slicedText != ' ')
        {
            SfxPlayMono(relive::SoundEffects::LCDScreen, 0);
        }
    }
}

void LCDScreen::VRender(OrderingTable& ot)
{
    if (gNumCamSwappers == 0)
    {
        const LcdLayout::ScreenLayout layout = LcdLayout::Screen(GameType::eAo, mTlvTopLeft.x, mTlvTopLeft.y, mTlvBottomRight.x, mTlvBottomRight.y, gScreenManager->mCamPos->x, gScreenManager->mCamPos->y, gScreenManager->mCamXOff, gScreenManager->mCamYOff, mOffsetX, gPsxDisplay.mHeight, gDisableFontFlicker == false);

        PSX_RECT clipRect = {layout.mClipAll.mX, layout.mClipAll.mY, layout.mClipAll.mWidth, layout.mClipAll.mHeight};

        mPrimClippers[0].SetRect(clipRect);
        ot.Add(Layer::eLayer_BeforeWell_22, &mPrimClippers[0]);

        gFontDrawScreenSpace = true;
        mFont.DrawString(
            ot,
            mActiveMessage,
            static_cast<s16>(layout.mTextX),
            layout.mTextY,
            relive::TBlendModes::eBlend_1,
            1,
            0,
            Layer::eLayer_BeforeWell_22,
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
        ot.Add(Layer::eLayer_BeforeWell_22, &mPrimClippers[1]);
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
    data.mActiveMessageOffset = static_cast<s32>(mActiveMessage - mMessageBuffer);

    pSaveBuffer.Write(data);
}

void LCDScreen::CreateFromSaveState(SerializedObjectData& pBuffer, ResourceManager& resMan, BaseMap& map)
{
    const auto pState = pBuffer.ReadTmpPtr<LCDScreenSaveState>();
    auto tlvIterator = map.TLV_From_Offset_Lvl_Cam(pState->mTlvId);
    auto pTlv = tlvIterator.GetTlvChecked<relive::Path_LCDScreen>(ReliveTypes::eLCDScreen);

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
        pScreen->mActiveMessage = pScreen->mMessageBuffer + pState->mActiveMessageOffset;
        pScreen->mMessageCutoffPtr = nullptr;

        pScreen->mFont.mFontContext->UseFontSheet(pScreen->mShowRandomMessage ? pScreen->mPal2 : pScreen->mPal1);
    }
}

} // namespace AO
