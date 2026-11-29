#pragma once

#include "BaseGameObject.hpp"
#include "BaseAnimatedWithPhysicsGameObject.hpp"
#include "../data_conversion/relive_tlvs.hpp"
#include "../ShadowZoneColour.hpp"

enum class EReliveLevelIds : s16;

class Map;

class ShadowZone final : public BaseGameObject
{
public:
    static void MakeArray();
    static void FreeArray();

    ShadowZone(relive::Path_ShadowZone* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map);
    ~ShadowZone();

    virtual void VScreenChanged() override;
    virtual void VUpdate() override;

    void GetColourAmount(FP* pOut, s16 xpos, s16 ypos);
    static void ShadowZones_Calculate_Colour(s32 xpos, s32 ypos, Scale scale, s16* r, s16* g, s16* b);

    // Note: Completely inlined in AO
    s16 ApplysToScale(Scale scale);

    Guid mTlvId;
    // The zone's centre, soft edge and colour: ShadowZoneColour (the editor draws the sprites inside a zone from the same)
    ShadowZoneColour::Prepared mPrepared;
};
