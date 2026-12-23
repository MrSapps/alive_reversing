#include "Exit.hpp"

namespace BotCore {

// Walking on through a path exit does it, the key of its side held until the path changes; a door the same with up
Lines Exit::Do(const View& view) const
{
    return {{Step::HoldUntil(mBits != 0 ? mBits : KeyTowards(view), Left(mExit))}};
}

// The side the exit lies on from where he stands (it may be come at from both)
u32 Exit::KeyTowards(const View& view) const
{
    const Bot::NavGraph& map = view.Map();
    const Bot::NavExit& exit = map.Exits()[static_cast<std::size_t>(mExit)];
    const Bot::NavFeature& way = map.Input().mFeatures[static_cast<std::size_t>(exit.mFeature)];
    const Cell cell = view.CellOf(Who::Abe());
    const s32 x = map.Nodes()[static_cast<std::size_t>(cell >= 0 ? cell : exit.mNode)].mX;
    return (way.mX1 + way.mX2) / 2 < x ? Bot::Btn::eLeft : Bot::Btn::eRight;
}

std::string Exit::Text() const
{
    return "Exit " + std::to_string(mExit);
}

void Exit::Find(const View& view, Offers& offers)
{
    const Bot::NavGraph& map = view.Map();
    for (std::size_t i = 0; i < map.Exits().size(); i++)
    {
        const Bot::NavExit& exit = map.Exits()[i];
        const Bot::NavFeature& way = map.Input().mFeatures[static_cast<std::size_t>(exit.mFeature)];
        if (exit.mNode >= 0 && way.mKind == Bot::FeatureKind::ePathExit)
        {
            offers.Add<Exit>(static_cast<s32>(i), 0, Facts());
        }
        if (exit.mNode >= 0 && way.mKind == Bot::FeatureKind::eDoor && way.mDestPath >= 0)
        {
            // (a door on a switch: shut until it is on, or open until it is; switches 0 and 1 are the game's constants)
            const Facts open = way.mSwitch > 1 ? Facts{SwitchIs(way.mSwitch, way.mStartClosed ? 1 : 0)} : Facts();
            offers.Add<Exit>(static_cast<s32>(i), Bot::Btn::eUp, open);
        }
    }
}

} // namespace BotCore
