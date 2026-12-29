#include "HubDoors.hpp"
#include "../Ask/AskPort.hpp"
#include "../World/WorldView.hpp"
#include "../../BaseMap.hpp"
#include "../../BinaryPath.hpp"
#include "../../data_conversion/relive_tlvs.hpp"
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

Order::Wish HubDoors::WishFor(s32 wanted, const WorldView& view, const std::string& why)
{
    const auto turnsItOn = [wanted](const Lever& lever) {
        return (lever.mSwitch == wanted && lever.mValueAfterPull == 1) || std::find(lever.mFollow.begin(), lever.mFollow.end(), SwitchIs(wanted, 1)) != lever.mFollow.end();
    };
    Order::Wish wish;
    if (wanted > 1 && std::any_of(view.Levers().begin(), view.Levers().end(), turnsItOn)) // (0 and 1 are the game's constants)
    {
        wish.mGoal = SwitchIs(wanted, 1);
        wish.mText = "switch " + std::to_string(wanted) + " 1 (" + why + ")";
        wish.mAfterPeople = true;
    }
    return wish;
}

std::vector<Order::Wish> HubDoors::WantedHere(BaseMap& map, const WorldView& view, s32 theEnd)
{
    std::vector<Order::Wish> wishes;
    mSwitches.clear();
    for (const s32 wanted : SwitchesOfTheHubDoors(map))
    {
        wishes.push_back(WishFor(wanted, view, "a door of the hub wants it"));
        if (wishes.back().mText.empty())
        {
            wishes.pop_back();
            continue;
        }
        mSwitches.push_back(wanted);
    }
    if (const Order::Wish end = WishFor(theEnd, view, "the game ends"); !end.mText.empty())
    {
        wishes.push_back(end);
    }
    return wishes;
}

bool HubDoors::StillWant(AskPort& game) const
{
    return std::any_of(mSwitches.begin(), mSwitches.end(), [&game](s32 wanted) { return game.SwitchValue(wanted) != 1; });
}

} // namespace BotCore
