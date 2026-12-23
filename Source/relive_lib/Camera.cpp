#include "stdafx.h"
#include "Camera.hpp"
#include "GameType.hpp"
#include "FG1.hpp"

Camera::Camera()
{
    mLevel = EReliveLevelIds::eNone;
}

Camera::~Camera()
{

}

void Camera::CreateFG1(ResourceManager& resMan, BaseMap& map)
{
    Fg1Resource fg1Res = resMan.LoadFg1(mLevel, mPath, mCameraNumber);
    if (GetGameType() == GameType::eAo ? fg1Res.AnyOutsideWells() : fg1Res.Any())
    {
        relive_new FG1(fg1Res, mCamRes, resMan, map);
    }
}
