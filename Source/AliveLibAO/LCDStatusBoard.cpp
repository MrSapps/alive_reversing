#include "stdafx_ao.h"
#include "LCDStatusBoard.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "../relive_lib/Events.hpp"
#include "../relive_lib/GameObjects/ScreenManager.hpp"
#include "DDCheat.hpp"
#include "PathDataExtensions.hpp"
#include "Path.hpp"
#include "Map.hpp"
#include "../relive_lib/LcdLayout.hpp"

namespace AO {

void LCDStatusBoard::VScreenChanged()
{
    SetDead(true);
}

LCDStatusBoard::~LCDStatusBoard()
{
    gObjListDrawables->Remove_Item(this);
    mMap.TLV_Reset(mTlvId);
}

LCDStatusBoard::LCDStatusBoard(relive::Path_LCDStatusBoard* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, 0, resMan, map)
{
    mTlvId = tlvId;
    mFontContext.LoadFontType(FontType::LcdFont, mResMan);

    mPal = resMan.LoadPal(PalId::LedFont_Red);

    mKilledMudsFont.Load(3, mPal, &mFontContext);
    mRescuedMudsFont.Load(3, mPal, &mFontContext);
    mEmployeesFont.Load(3, mPal, &mFontContext);

    SetDrawable(true);
    gObjListDrawables->Push_Back(this);

    mXPos = (gScreenManager->mCamXOff + pTlv->mTopLeftX) - FP_GetExponent(gScreenManager->mCamPos->x);
    mYPos = (gScreenManager->mCamYOff + pTlv->mTopLeftY) - FP_GetExponent(gScreenManager->mCamPos->y);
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
    // Drawn in this order: the muds left (the employees), killed, rescued
    const std::vector<LcdLayout::Row> rows = LcdLayout::StatusBoardAo(mXPos, mYPos, Path_GetTotalMuds(mMap.mCurrentLevel, mMap.mCurrentPath) - gRescuedMudokons - gKilledMudokons, gKilledMudokons, gRescuedMudokons);
    AliveFont* fonts[3] = {&mEmployeesFont, &mKilledMudsFont, &mRescuedMudsFont};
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
            FP_FromInteger(1),
            rows[i].mMaxRenderWidth,
            LcdLayout::RowFlicker(!gDisableFontFlicker));
    }
}

} // namespace AO
