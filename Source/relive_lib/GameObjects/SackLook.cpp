#include "stdafx.h"
#include "SackLook.hpp"
#include "../ResourceManager.hpp"
#include "../BaseMap.hpp"
#include "../data_conversion/guid.hpp"

bool SackLook::Load(ResourceManager& resMan, const BaseMap& map, const std::string& tlvTheme, PathThrowable ownKind, const Guid& id, std::vector<AnimResource>& loaded)
{
    const ResourceManager::ResolvedTheme& theme = resMan.ResolveSack(tlvTheme, map.mThrowable, ownKind, id);
    loaded.push_back(resMan.LoadAnimation(AnimId::Sack_Themed_Idle, theme.mImages));
    loaded.push_back(resMan.LoadAnimation(AnimId::Sack_Themed_SoftHit, theme.mImages));
    if (theme.mData.mHardHit)
    {
        loaded.push_back(resMan.LoadAnimation(AnimId::Sack_Themed_HardHit, theme.mImages));
    }
    return theme.mData.mHardHit;
}

void SackLook::Pend(ResourceManager& resMan, const BaseMap& map, const std::string& tlvTheme, PathThrowable ownKind, const Guid& id)
{
    const ResourceManager::ResolvedTheme& theme = resMan.ResolveSack(tlvTheme, map.mThrowable, ownKind, id);
    resMan.PendAnimation(AnimId::Sack_Themed_Idle, theme.mImages);
    resMan.PendAnimation(AnimId::Sack_Themed_SoftHit, theme.mImages);
    if (theme.mData.mHardHit)
    {
        resMan.PendAnimation(AnimId::Sack_Themed_HardHit, theme.mImages);
    }
}
