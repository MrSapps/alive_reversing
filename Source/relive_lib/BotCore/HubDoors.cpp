#include "HubDoors.hpp"
#include "AskPort.hpp"
#include "View.hpp"
#include "../BaseMap.hpp"
#include "../BinaryPath.hpp"
#include "../data_conversion/relive_tlvs.hpp"
#include <algorithm>
#include <set>

namespace BotCore {

static std::set<s32> SwitchesOfTheHubDoors(BaseMap& map)
{
    std::set<s32> wanted;
    for (const auto& path : map.GetLoadedPaths())
    {
        for (const auto& camera : path->GetCameras())
        {
            for (const auto& tlv : camera->mTlvs.mTlvs)
            {
                if (tlv->mTlvType == ReliveTypes::eDoor)
                {
                    const auto& door = static_cast<const relive::Path_Door&>(*tlv);
                    if (door.mDoorType == relive::Path_Door::eHubDoor)
                    {
                        wanted.insert({door.mHub1, door.mHub2, door.mHub3, door.mHub4, door.mHub5, door.mHub6, door.mHub7, door.mHub8});
                    }
                }
            }
        }
    }
    return wanted;
}

std::vector<Order::Wish> HubDoors::WantedHere(BaseMap& map, const View& view)
{
    std::vector<Order::Wish> wishes;
    mSwitches.clear();
    for (const s32 wanted : SwitchesOfTheHubDoors(map))
    {
        const auto turnsItOn = [wanted](const Lever& lever) {
            return (lever.mSwitch == wanted && lever.mValueAfterPull == 1) || std::find(lever.mFollow.begin(), lever.mFollow.end(), SwitchIs(wanted, 1)) != lever.mFollow.end();
        };
        if (wanted > 1 && std::any_of(view.Levers().begin(), view.Levers().end(), turnsItOn)) // (0 and 1 are the game's constants)
        {
            Order::Wish wish;
            wish.mGoal = SwitchIs(wanted, 1);
            wish.mText = "switch " + std::to_string(wanted) + " 1 (a door of the hub wants it)";
            wishes.push_back(wish);
            mSwitches.push_back(wanted);
        }
    }
    return wishes;
}

bool HubDoors::StillWant(AskPort& game) const
{
    return std::any_of(mSwitches.begin(), mSwitches.end(), [&game](s32 wanted) { return game.SwitchValue(wanted) != 1; });
}

} // namespace BotCore
