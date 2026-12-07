#include "stdafx.h"
#include "ShadowZone.hpp"
#include "../AliveLibAE/stdlib.hpp"
#include "FixedPoint.hpp"
#include "Events.hpp"
#include "FixedPoint.hpp"
#include "BaseMap.hpp"

static DynamicArrayT<ShadowZone>* sShadowZoneArray;

void ShadowZone::MakeArray()
{
    sShadowZoneArray = relive_new DynamicArrayT<ShadowZone>(4);
}

void ShadowZone::FreeArray()
{
    relive_delete sShadowZoneArray;
    sShadowZoneArray = nullptr;
}

ShadowZone::ShadowZone(relive::Path_ShadowZone* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, 0, resMan, map)
{
    sShadowZoneArray->Push_Back(this);

    mTlvId = tlvId;

    static_assert(static_cast<s32>(relive::Path_ShadowZone::Scale::eBoth) == static_cast<s32>(ShadowZoneColour::Scale::eBoth)
                      && static_cast<s32>(relive::Path_ShadowZone::Scale::eHalf) == static_cast<s32>(ShadowZoneColour::Scale::eHalf)
                      && static_cast<s32>(relive::Path_ShadowZone::Scale::eFull) == static_cast<s32>(ShadowZoneColour::Scale::eFull),
                  "ShadowZoneColour::Scale is Path_ShadowZone::Scale");
    ShadowZoneColour::Zone zone;
    zone.mLeft = pTlv->mTopLeftX;
    zone.mTop = pTlv->mTopLeftY;
    zone.mWidth = pTlv->Width();
    zone.mHeight = pTlv->Height();
    zone.mRed = pTlv->mRGB.r;
    zone.mGreen = pTlv->mRGB.g;
    zone.mBlue = pTlv->mRGB.b;
    zone.mScale = static_cast<ShadowZoneColour::Scale>(pTlv->mScale);
    mPrepared = ShadowZoneColour::Prepare(zone);
}

void ShadowZone::ShadowZones_Calculate_Colour(s32 xpos, s32 ypos, Scale scale, s16* r, s16* g, s16* b)
{
    for (s32 idx = 0; idx < sShadowZoneArray->Size(); idx++)
    {
        ShadowZone* pShadow = sShadowZoneArray->ItemAt(idx);
        if (!pShadow)
        {
            break;
        }

        ShadowZoneColour::Add(pShadow->mPrepared, xpos, ypos, scale == Scale::Bg, *r, *g, *b);
    }

    ShadowZoneColour::Clamp(*r, *g, *b);
}

ShadowZone::~ShadowZone()
{
    mMap.TLV_Reset(mTlvId);
    sShadowZoneArray->Remove_Item(this);
}

void ShadowZone::VScreenChanged()
{
    SetDead(true);
}

s16 ShadowZone::ApplysToScale(Scale scale)
{
    return ShadowZoneColour::Applies(mPrepared, scale == Scale::Bg) ? 1 : 0;
}

void ShadowZone::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
    }
}

void ShadowZone::GetColourAmount(FP* pOut, s16 xpos, s16 ypos)
{
    *pOut = ShadowZoneColour::Amount(mPrepared, xpos, ypos);
}
