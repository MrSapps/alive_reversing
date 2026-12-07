#include "stdafx.h"
#include "LCDStatusBoard.hpp"
#include "../relive_lib/Function.hpp"
#include "stdlib.hpp"
#include "../relive_lib/Events.hpp"
#include "MainMenu.hpp"
#include "Map.hpp"
#include "DDCheat.hpp" // only mud info
#include "Path.hpp"
#include "../relive_lib/FatalError.hpp"
#include <algorithm>
#include "../relive_lib/LcdLayout.hpp"
#include "../relive_lib/GameObjects/ScreenManager.hpp"

s16 gMudokonsInArea = 0;
s8 gZulagNumber = 0;

LCDStatusBoard::LCDStatusBoard(relive::Path_LCDStatusBoard* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, 0, resMan, map)
{
    mTlvId = tlvId;

    mFontContext.LoadFontType(FontType::LcdFont, mResMan);

    mPal = mResMan.LoadPal(PalId::LedFont_Red);

    mKilledMudsFont.Load(3, mPal, &mFontContext);
    mRescuedMudsFont.Load(3, mPal, &mFontContext);
    mMudsInLevelFont.Load(3, mPal, &mFontContext);
    mMudsInAreaFont.Load(3, mPal, &mFontContext);

    SetDrawable(true);
    gObjListDrawables->Push_Back(this);
    mXPos = FP_GetExponent(FP_FromInteger(static_cast<s32>(pTlv->mTopLeftX)) - gScreenManager->CamXPos());
    mYPos = FP_GetExponent(FP_FromInteger(static_cast<s32>(pTlv->mTopLeftY)) - gScreenManager->CamYPos());
    mHideBoard = static_cast<s16>(pTlv->mHideBoard);
    if (mHideBoard)
    {
        // What a hidden board says is its camera's "zulag_number" and "muds_in_area", set before the camera's objects are made (the same
        // numbers in converted data; in the editor the camera's are the ones to edit). The board is made all the same: it has its place in the
        // order the camera's objects update in, as in the game
        return;
    }
    gMudokonsInArea = pTlv->mNumberOfMuds;
    gZulagNumber = static_cast<s8>(pTlv->mZulagNumber);
    if (gZulagNumber > ALIVE_COUNTOF(gSavedKilledMudsPerZulag.mData))
    {
        ALIVE_FATAL("sZulagNumber_5C1A20 out of bounds %d max is 20. Don't set your zulag number to > 20", gZulagNumber);
    }
}

LCDStatusBoard::~LCDStatusBoard()
{
    gObjListDrawables->Remove_Item(this);
    mMap.TLV_Reset(mTlvId);
}

void LCDStatusBoard::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }
}

void LCDStatusBoard::VRender(OrderingTable& ot)
{
    // (a hidden one draws nothing: its font's flicker would draw random numbers)
    if (mHideBoard)
    {
        return;
    }

    const s16 mudsLeftInArea = gMudokonsInArea - gSavedKilledMudsPerZulag.mData[gZulagNumber];
    mMudsLeftInArea = mudsLeftInArea;

    // The numbers drawn in this order: muds in the level, in this area, rescued, killed
    const std::vector<LcdLayout::Row> rows = LcdLayout::StatusBoardAe(mXPos, mYPos, static_cast<s16>(mMap.GetLevelInfo().mMudsInLevel), mudsLeftInArea, gRescuedMudokons, gKilledMudokons);
    AliveFont* fonts[4] = {&mMudsInLevelFont, &mMudsInAreaFont, &mRescuedMudsFont, &mKilledMudsFont};
    for (size_t i = 0; i < rows.size(); i++)
    {
        fonts[i]->DrawString(
            ot,
            rows[i].mText.c_str(),
            rows[i].mX,
            static_cast<s16>(rows[i].mY),
            relive::TBlendModes::eBlend_1,
            1,
            0,
            Layer::eLayer_BeforeWell_22,
            127,
            127,
            127,
            0,
            FP_FromDouble(1.0),
            rows[i].mMaxRenderWidth,
            LcdLayout::RowFlicker(!gDisableFontFlicker));
    }
}

void LCDStatusBoard::VScreenChanged()
{
    SetDead(true);
}
