#include "LightLayout.hpp"

LightLayout::Light LightLayout::For(s32 type, bool switchOn, bool facingLeft, s32 tlvX, s32 tlvY, s32 size)
{
    Light light;
    light.mFlipX = facingLeft;
    light.mY = tlvY;
    // The red door light is 6 further along from the TLV's corner (DoorLight's xOff), in the direction it faces
    s32 xOff = 0;

    switch (type)
    {
        case eStar:
            light.mDrawn = false;
            light.mAnim = AnimId::Star;
            light.mAnimName = "Star";
            light.mAnimGroup = "ungrouped";
            light.mX = tlvX;
            return light;

        case eGoldGlow:
            light.mDrawn = true;
            light.mAnim = AnimId::GoldGlow;
            light.mAnimName = "GoldGlow";
            light.mAnimGroup = "ungrouped";
            light.mWidth = size;
            light.mHeight = size;
            break;

        case eGreenGlow:
            light.mDrawn = true;
            light.mAnim = AnimId::GreenGlow;
            light.mAnimName = "GreenGlow";
            light.mAnimGroup = "ungrouped";
            light.mWidth = size;
            light.mHeight = size;
            break;

        case eFlintGlow:
            light.mDrawn = true;
            light.mAnim = AnimId::FlintGlow;
            light.mAnimName = "FlintGlow";
            light.mAnimGroup = "ungrouped";
            light.mWidth = size;
            light.mHeight = size;
            light.mTintBySwitch = true;
            break;

        case eSwitchableRedGreenDoorLights:
            light.mDrawn = true;
            light.mAnimGroup = "lights";
            if (switchOn)
            {
                light.mAnim = AnimId::GreenDoorLight;
                light.mAnimName = "GreenDoorLight";
            }
            else
            {
                light.mAnim = AnimId::RedDoorLight;
                light.mAnimName = "RedDoorLight";
                xOff = 6;
            }
            break;

        case eSwitchableRedGreenHubLight:
            light.mDrawn = true;
            light.mAnimGroup = "lights";
            light.mAnim = switchOn ? AnimId::GreenHubLight : AnimId::RedHubLight;
            light.mAnimName = switchOn ? "GreenHubLight" : "RedHubLight";
            break;

        default:
            break;
    }

    light.mX = facingLeft ? tlvX - xOff : tlvX + xOff;
    return light;
}
