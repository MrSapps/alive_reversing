#pragma once

#include "Types.hpp"
#include "AnimResources.hpp"

// AO's light_effect TLV: which light object the game makes for each type, with which animation, where, how big and with which blend (AliveLibAO/DoorLight.cpp, LightEffect.cpp). The game objects
// call this and the editor calls it to draw the light, so what a type is, and where its picture goes, is in one place. Qt-free, no state, no engine headers beyond the AnimId enum.
class LightLayout final
{
public:
    // Path_LightEffect::Type, as numbers (the values are checked against the enum where the game calls this)
    enum Type : s32
    {
        eStar = 0,
        eGoldGlow = 1,
        eGreenGlow = 2,
        eFlintGlow = 3,
        eSwitchableRedGreenDoorLights = 4,
        eSwitchableRedGreenHubLight = 5,
    };

    struct Light final
    {
        // False for the Star: the game makes the object (LightEffect) but its VRender is empty, the "stars" of the stock yards were never drawn
        bool mDrawn = false;
        AnimId mAnim = AnimId::None;
        // The animation as the converter writes it: <group>/<name>
        const char* mAnimName = "";
        const char* mAnimGroup = "";
        // The object's position: the point DoorLight::VRender draws from, before it takes half the size off
        s32 mX = 0;
        s32 mY = 0;
        // The size the picture is stretched to (0: the animation's own size). With a size the picture's top left is at (mX - mWidth / 2, mY - mHeight / 2)
        s32 mWidth = 0;
        s32 mHeight = 0;
        bool mFlipX = false;
        // The animation's own offsets are not used
        bool mIgnorePosOffset = true;
        // Semi transparent with PSX blend mode 3 (the picture's quarter is added to what is behind it)
        bool mSemiTrans = true;
        s32 mBlendMode = 3;
        // The colour follows the switch (red until it is on, green after): the flint glow
        bool mTintBySwitch = false;
    };

    // type: a Type; switchOn: the TLV's switch state now (it picks red or green for the switchable lights); facingLeft: the TLV's direction; tlvX/tlvY: its top left; size: its size field
    static Light For(s32 type, bool switchOn, bool facingLeft, s32 tlvX, s32 tlvY, s32 size);
};
