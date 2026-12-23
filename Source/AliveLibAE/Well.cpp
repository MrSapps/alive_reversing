#include "stdafx.h"
#include "Well.hpp"
#include "../relive_lib/ObjectInit/WellInit.hpp"
#include "../relive_lib/WorldStatic.hpp"
#include "../relive_lib/Function.hpp"
#include "../relive_lib/GameObjects/Leaf.hpp"
#include "../relive_lib/PsxDisplay.hpp"
#include "../relive_lib/Events.hpp"
#include "stdlib.hpp"
#include "../relive_lib/SwitchStates.hpp"
#include "Map.hpp"
#include "Path.hpp"

static WorldStatic<u32> sWellRndSeed("AE.Well.sWellRndSeed", 4);

static s16 Well_NextRandom()
{
    const auto curRand = gRandomBytes[sWellRndSeed];
    sWellRndSeed++;

    if (sWellRndSeed > 255)
    {
        sWellRndSeed = 0;
    }

    return curRand;
}

Well::Well(relive::Path_WellBase* pTlv, const Guid& tlvId, ResourceManager& resMan, BaseMap& map)
    : BaseGameObject(true, 0, resMan, map)
{
    mTlvInfo = tlvId;
    SetType(ReliveTypes::eWell);

    if (pTlv->mTlvType == ReliveTypes::eWellLocal)
    {
        WellLocal_Init(static_cast<relive::Path_WellLocal*>(pTlv));
    }
    else
    {
        WellExpress_Init(static_cast<relive::Path_WellExpress*>(pTlv));
    }
}

Well::~Well()
{
    if (mTlvInfo != Guid{})
    {
        mMap.TLV_Reset(mTlvInfo);
    }
}

void Well::WellExpress_Init(relive::Path_WellExpress* pTlv)
{
    // Where the leaves come from and their scale: WellInit's (shared with the editor's code)
    const WellInit::Result init = WellInit::Run(*pTlv, Placement::Game::eAe);
    mLeafScale = init.mHalfScale ? FP_FromDouble(0.5) : FP_FromInteger(1);

    mSwitchId = pTlv->mSwitchId;

    mExitX = FP_FromInteger(pTlv->mExitX) / FP_FromInteger(100);
    mExitY = FP_FromInteger(pTlv->mExitY) / FP_FromInteger(100);

    mEmitLeaves = init.mEmitLeaves;
    if (mEmitLeaves)
    {
        mLeafX = FP_FromInteger(init.mLeafX);
        mLeafY = FP_FromInteger(init.mLeafY);
    }
}

void Well::WellLocal_Init(relive::Path_WellLocal* pTlv)
{
    const WellInit::Result init = WellInit::Run(*pTlv, Placement::Game::eAe);
    mLeafScale = init.mHalfScale ? FP_FromDouble(0.5) : FP_FromInteger(1);

    mSwitchId = pTlv->mSwitchId;

    mEmitLeaves = init.mEmitLeaves;
    if (mEmitLeaves)
    {
        mLeafX = FP_FromInteger(init.mLeafX);
        mLeafY = FP_FromInteger(init.mLeafY);
    }
}

void Well::VScreenChanged()
{
    SetDead(true);
}

void Well::VUpdate()
{
    if (EventGet(Event::kEventDeathReset))
    {
        SetDead(true);
        // Reset well state when Abe dies.
        mMap.TLV_Reset(mTlvInfo);
    }

    if (mEmitLeaves)
    {
        // Always on or has been enabled?
        if (mSwitchId == 0 || SwitchStates_Get(mSwitchId))
        {
            // Random chance of leaves emitting.
            if (Well_NextRandom() < 10)
            {
                relive_new Leaf(mLeafX,
                                          mLeafY,
                                          FP_FromInteger(2),
                                          FP_FromInteger(-20),
                                          mLeafScale, mResMan, mMap);
            }
        }
    }
}
