#include "stdafx.h"
#include "SwitchStates.hpp"
#include "SwitchId.hpp"
#include "Function.hpp"

SwitchStates gSwitchStates = {};

// The byte of a switch id, null when there is no such switch
static s8* SwitchSlot(u16 idx)
{
    if (idx == SwitchStates::kNoSwitch)
    {
        return nullptr;
    }
    if (idx < SwitchStates::kLevelCount)
    {
        return &gSwitchStates.mData[idx];
    }
    if (idx < SwitchStates::kTotal)
    {
        return &gSwitchStates.mGlobal[idx - SwitchStates::kGlobalFirst];
    }
    return nullptr;
}

void SwitchStates_ClearRange(u16 start, u16 end)
{
    if (end < SwitchStates::kTotal)
    {
        for (u32 i = start; i <= end; i++)
        {
            *SwitchSlot(static_cast<u16>(i)) = 0;
        }
    }
}

void SwitchStates_Set(u16 idx, s8 value)
{
    if (s8* pSlot = SwitchSlot(idx))
    {
        *pSlot = value;
    }
}

s32 SwitchStates_Get(u16 idx)
{
    const s8* pSlot = SwitchSlot(idx);
    if (!pSlot)
    {
        if (idx == SwitchStates::kNoSwitch)
        {
            return 0;
        }
        LOG_WARNING("switch id value is %d and exceeds 511. if you see this in a custom level consider lowering the switch id value.", idx);
        return 0;
    }

    if (idx == 0)
    {
        return 0;
    }

    if (idx == 1)
    {
        return 1;
    }

    return *pSlot;
}

void SwitchStates_Add(u16 idx, s8 value)
{
    if (s8* pSlot = SwitchSlot(idx))
    {
        *pSlot += value;
    }
}

void SwitchStates_Do_Operation(s16 idx, relive::reliveSwitchOp operation)
{
    if (idx >= 2)
    {
        switch (operation)
        {
            case relive::reliveSwitchOp::eSetTrue:
                SwitchStates_Set(idx, 1);
                break;

            case relive::reliveSwitchOp::eSetFalse:
                SwitchStates_Set(idx, 0);
                break;

            case relive::reliveSwitchOp::eToggle:
                if (SwitchStates_Get(idx))
                {
                    // Its on, so turn off
                    SwitchStates_Set(idx, 0);
                }
                else
                {
                    // Its off, so turn on
                    SwitchStates_Set(idx, 1);
                }
                break;

            case relive::reliveSwitchOp::eIncrement:
                SwitchStates_Add(idx, 1);
                break;

            case relive::reliveSwitchOp::eDecrement:
                SwitchStates_Add(idx, -1);
                break;
        }
    }
}

static std::vector<std::string> sGlobalNames;
// The ids of the nine, found when the names are declared
enum StoryIds : u32
{
    eMudanchee,
    eMudomo,
    eVisitedBonewerkz,
    eVisitedBarracks,
    eVisitedFeecoEnder,
    eParamonia,
    eScrabania,
    eShrykullToGive,
    eGotShrykull,
    eStoryIdCount,
};
static const char* const kStoryNames[eStoryIdCount] = {
    "mudanchee_done", "mudomo_done", "visited_bonewerkz", "visited_barracks", "visited_feeco_ender", "paramonia_done", "scrabania_done", "shrykull_to_give", "got_shrykull"};
static u16 sStoryIds[eStoryIdCount] = {};

u16 SwitchStates_GlobalId(const std::string& name)
{
    for (size_t i = 0; i < sGlobalNames.size(); i++)
    {
        if (sGlobalNames[i] == name)
        {
            return SwitchStates::GlobalId(static_cast<u16>(i));
        }
    }
    return SwitchStates::kNoSwitch;
}

const std::vector<std::string>& SwitchStates_GlobalNames()
{
    return sGlobalNames;
}

void SwitchStates_DeclareGlobals(const std::vector<std::string>& names)
{
    sGlobalNames = names;
    if (sGlobalNames.size() > SwitchStates::kGlobalCount)
    {
        LOG_ERROR("%d global switches are declared, only %d are kept", static_cast<s32>(sGlobalNames.size()), static_cast<s32>(SwitchStates::kGlobalCount));
        sGlobalNames.resize(SwitchStates::kGlobalCount);
    }
    for (u32 i = 0; i < eStoryIdCount; i++)
    {
        sStoryIds[i] = SwitchStates_GlobalId(kStoryNames[i]);
    }
}

u16 StorySwitch::Mudanchee() { return sStoryIds[eMudanchee]; }
u16 StorySwitch::Mudomo() { return sStoryIds[eMudomo]; }
u16 StorySwitch::VisitedBonewerkz() { return sStoryIds[eVisitedBonewerkz]; }
u16 StorySwitch::VisitedBarracks() { return sStoryIds[eVisitedBarracks]; }
u16 StorySwitch::VisitedFeecoEnder() { return sStoryIds[eVisitedFeecoEnder]; }
u16 StorySwitch::Paramonia() { return sStoryIds[eParamonia]; }
u16 StorySwitch::Scrabania() { return sStoryIds[eScrabania]; }
u16 StorySwitch::ShrykullToGive() { return sStoryIds[eShrykullToGive]; }
u16 StorySwitch::GotShrykull() { return sStoryIds[eGotShrykull]; }

u16 SwitchId::Resolve() const
{
    return mName.empty() ? mId : SwitchStates_GlobalId(mName);
}
