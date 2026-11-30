#pragma once

#include "../PathInfoTypes.hpp"
#include "../AnimResources.hpp"
#include <string>
#include <vector>

class ResourceManager;
class BaseMap;
class AnimResource;
class Guid;

// The look of a sack, a bone bag or a boom machine's pipe: a theme of ThemedType::eSack (Themes.hpp), named after what the path gives (its "throwable"), so that what is
// seen is what is given. The TLV's own `theme` (a sack, a bone bag) overrides it.
namespace SackLook
{
    // Loads the theme's animations into loaded; true if the theme has a harder hit (Sack_HardHit)
    bool Load(ResourceManager& resMan, const BaseMap& map, const std::string& tlvTheme, PathThrowable ownKind, const Guid& id, std::vector<AnimResource>& loaded);

    // Pends them (what the factory does when the camera loads)
    void Pend(ResourceManager& resMan, const BaseMap& map, const std::string& tlvTheme, PathThrowable ownKind, const Guid& id);

    // The animation id a save from before the looks were themes holds (RockSack_Idle, MeatSack_Hit, BoneBag_HardHit, ...) is the themed one now; any other id is left alone
    AnimId FromSaved(AnimId id);

    // The animation of a hit: the harder one where the sack's own rule says so and its theme has it
    inline AnimId HitAnim(bool hard, bool themeHasHardHit)
    {
        return hard && themeHasHardHit ? AnimId::Sack_Themed_HardHit : AnimId::Sack_Themed_SoftHit;
    }
}
