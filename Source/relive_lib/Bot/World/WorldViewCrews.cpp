#include "WorldView.hpp"
#include "GameSide.hpp"
#include <algorithm>
#include <map>

// Which Mudokons can be called together, and who could work wheels that have to be turned at once.
namespace BotCore {

std::vector<std::vector<u32>> WorldView::Crews() const
{
    std::map<s32, std::vector<u32>> byScreen;
    for (const Mudokon& mud : mMuds)
    {
        if (mud.mAlive && !mud.mRescuedNow && mud.mTakesOrders)
        {
            byScreen[mud.mHomeScreen].push_back(mud.mId);
        }
    }
    std::vector<std::vector<u32>> crews;
    for (const auto& [screen, crew] : byScreen)
    {
        if (crew.size() > 1 && crew.size() <= static_cast<std::size_t>(Bot::GameSide::Now().FollowAtOnce()))
        {
            crews.push_back(crew);
        }
    }
    return crews;
}

bool WorldView::WantsFromElsewhere(const Works& works) const
{
    s32 screen = -1;
    const std::vector<std::vector<u32>> crews = Crews();
    // (and there is somebody to fetch: the sick are healed first, and are a crew then)
    return works.WantsACrew() && !IsTrue(SwitchIs(works.mSwitch, 1)) && !CrewsFor(works, screen).empty() && std::none_of(crews.begin(), crews.end(), [&works](const std::vector<u32>& crew) { return crew.size() + 1 >= works.mWheels.size(); });
}

// The crews for wheels that have to be set within a moment, one for each wheel but his: those of the wheels' screen first. For one that is missing each of the others in turn, for more the nearest
std::vector<std::vector<u32>> WorldView::CrewsFor(const Works& works, s32& screen) const
{
    const auto wheel = std::find_if(mLevers.begin(), mLevers.end(), [&works](const Lever& lever) { return lever.mId == works.mWheels.front(); });
    const Cell stand = wheel == mLevers.end() || wheel->mStands.empty() ? -1 : wheel->mStands[0].mCell;
    const std::size_t wanted = works.mWheels.size() - 1;
    if (stand < 0 || wanted > static_cast<std::size_t>(Bot::GameSide::Now().FollowAtOnce()))
    {
        return {};
    }
    screen = ScreenOfCell(stand);
    std::vector<u32> there;
    std::vector<std::pair<std::size_t, u32>> others;
    for (const Mudokon& mud : mMuds)
    {
        if (mud.mAlive && !mud.mRescuedNow && mud.mCell >= 0 && (mud.mTakesOrders || mud.mUpset))
        {
            // (past what is shut now too: that is opened first)
            const std::size_t edges = WayEdges(mud.mCell, stand, false, false, true).size();
            mud.mTakesOrders && ScreenOfCell(mud.mCell) == screen ? there.push_back(mud.mId) : edges > 0 ? others.push_back({edges, mud.mId}) : void();
        }
    }
    std::sort(others.begin(), others.end());
    there.resize(std::min(there.size(), wanted));
    const std::size_t missing = wanted - there.size();
    std::vector<std::vector<u32>> crews;
    for (std::size_t first = 0; first + missing <= others.size() && (first == 0 || missing == 1); first++)
    {
        crews.push_back(there);
        std::transform(others.begin() + static_cast<std::ptrdiff_t>(first), others.begin() + static_cast<std::ptrdiff_t>(first + missing), std::back_inserter(crews.back()), [](const auto& other) { return other.second; });
        if (missing == 0)
        {
            break;
        }
    }
    return crews;
}

} // namespace BotCore
