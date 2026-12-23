#pragma once

#include "../relive_lib/GameObjects/BaseGameObject.hpp"
#include "../relive_lib/MapWrapper.hpp"
#include "BaseMap.hpp"

enum class CameraSwapEffects : s16;
class ScreenClipper;

namespace AO {

class CameraSwapper final : public ::BaseGameObject
{
public:
    CameraSwapper(CamResource& camRes, ResourceManager& resMan, BaseMap& map, bool bPutDispEnv1, const std::string& pFmv1, bool bPutDispEnv2 = false, const std::string& pFmv2 = {}, bool bPutDispEnv3 = false, const std::string& pFmv3 = {});
    CameraSwapper(CamResource& camRes, ResourceManager& resMan, BaseMap& map, CameraSwapEffects changeEffect, s32 xpos, s32 ypos);
    ~CameraSwapper();

    virtual void VScreenChanged() override;
    virtual void VUpdate() override;

    void Init(CamResource& camRes, CameraSwapEffects changeEffect);


private:
    CamResource mCamRes;
    ScreenClipper* mScreenClipper = nullptr;

    CameraSwapEffects mCamChangeEffect = CameraSwapEffects::eInstantChange_0;

    std::string mFmvs[3];
    bool mPutDispEnv[3] = {false, false, false};

    s16 mCurrentSlice = 0;
    s16 mSlicesPerTick = 0;
    s16 mTotalSlices = 0;

    bool mMoviePutDispEnv = false;

    s16 mXPosConverted = 0;
    s16 mYPosConverted = 0;

    s16 mXSlices = 0;
    s16 mYSlices = 0;
    s16 mSliceWidth = 0;
};

} // namespace AO
