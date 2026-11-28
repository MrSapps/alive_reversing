#pragma once

#include "../relive_lib/GameObjects/BaseAnimatedWithPhysicsGameObject.hpp"
#include "../relive_lib/Primitives.hpp"
#include "../relive_lib/Layer.hpp"
#include "../relive_lib/ResourceManager.hpp"

namespace relive {
struct Path_WellBase;
struct Path_WellExpress;
struct Path_WellLocal;
}

namespace AO {

class Well final : public BaseAnimatedWithPhysicsGameObject
{
public:
    Well(relive::Path_WellBase* pTlv, FP xpos, FP ypos, const Guid& tlvId, ResourceManager& resMan, BaseMap& map);
    ~Well();

    virtual void VUpdate() override;
    virtual void VRender(OrderingTable& ot) override;
    virtual void VScreenChanged() override;

private:
    void WellExpress_Init(relive::Path_WellExpress* pTlv, FP xpos, FP ypos);
    void WellLocal_Init(relive::Path_WellLocal* pTlv, FP xpos, FP ypos);
    void InitBgAnim(s16 bgAnimId);
    void InitBakedLayer(bool halfScale);
    
private:
    Guid mTlvInfo;
    s16 mSwitchId = 0;
    FP mLeafScale = {};
    FP mLeafVelX = {};
    FP mLeafVelY = {};
    FP mLeafX = {};
    FP mLeafY = {};
    bool mEmitLeaves = false;
    // The well's picture baked into its camera (the camera's fg_well or bg_well layer, by the well's scale), drawn here instead of by the well's own animation
    Fg1Resource mFg1Res;
    Fg1Layer* mpBakedLayer = nullptr;
    CamResource* mpCamRes = nullptr;
    Poly_FT4 mBakedPoly = {};
    Layer mBakedLayerId = Layer::eLayer_Well_23;
};

} // namespace AO
