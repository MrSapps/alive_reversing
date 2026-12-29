#include "Exit.hpp"
#include "../../Moves/PortalWay.hpp"

namespace BotCore {

// Walking on through a path exit does it, the key of its side held until the path changes; a door or a well the same with up; a bird portal is chanted open
// and hopped into; a level loader needs him nowhere
Lines Exit::InputToPerform(const WorldView& view) const
{
    const Bot::NavGraph& map = view.Map();
    const Bot::NavExit& exit = map.Exits()[static_cast<std::size_t>(mExit)];
    switch (map.Input().mFeatures[static_cast<std::size_t>(exit.mFeature)].mKind)
    {
        case Bot::FeatureKind::ePortal:
            return PortalWay::StepsOut(map, mExit);
        case Bot::FeatureKind::eLevelLoader:
            return {{Step::Until(Left(mExit))}};
        case Bot::FeatureKind::ePathExit:
            return {{Step::HoldUntil(KeyTowards(view), Left(mExit))}};
        default:
            return {{Step::HoldUntil(Bot::Btn::eUp, Left(mExit))}};
    }
}

// The side the exit lies on from where he stands (it may be come at from both)
u32 Exit::KeyTowards(const WorldView& view) const
{
    const Bot::NavGraph& map = view.Map();
    const Bot::NavExit& exit = map.Exits()[static_cast<std::size_t>(mExit)];
    const Bot::NavFeature& way = map.Input().mFeatures[static_cast<std::size_t>(exit.mFeature)];
    const Cell cell = view.CellOf(Who::Abe());
    const s32 x = map.Nodes()[static_cast<std::size_t>(cell >= 0 ? cell : exit.mNode)].mX;
    return (way.mX1 + way.mX2) / 2 < x ? Bot::Btn::eLeft : Bot::Btn::eRight;
}

// He is where that way out leads, or where none of the path's does: the story sends him on from there (the last door of both Exoddus' trials says another path of Necrum than the one the
// game takes him to once both are done)
bool Exit::LeftBy(const Bot::NavGraph& map, u32 exit, s32 level, s32 path)
{
    const auto leads = [&](const Bot::NavExit& out) {
        const Bot::NavFeature& way = map.Input().mFeatures[static_cast<std::size_t>(out.mFeature)];
        const auto to = [&](s32 destLevel, s32 destPath) { return path == destPath && (destLevel < 0 || level == destLevel); };
        return to(way.mDestLevel, way.mDestPath) || to(way.mOnDestLevel, way.mOnDestPath); // (a well leads elsewhere with its switch on)
    };
    const bool away = path != map.Input().mPath || level != map.Input().mLevel;
    return leads(map.Exits()[exit]) || (away && std::none_of(map.Exits().begin(), map.Exits().end(), leads));
}

std::string Exit::Text() const
{
    return "Exit " + std::to_string(mExit);
}

// What its switch must be for it to lead where it is wanted to (switches 0 and 1 are the game's constants)
static Facts OpenWhen(const Bot::NavFeature& way)
{
    if (way.mSwitch <= 1)
    {
        return {};
    }
    switch (way.mKind)
    {
        case Bot::FeatureKind::eDoor:
            return {SwitchIs(way.mSwitch, way.mStartClosed ? 1 : 0)}; // (shut until it is on, or open until it is)
        case Bot::FeatureKind::eWellExpress:
            return way.mDestPath < 0 ? Facts{SwitchIs(way.mSwitch, 1)} : way.mOnDestPath < 0 ? Facts{SwitchIs(way.mSwitch, 0)} : Facts(); // (the side of its switch that leads out)
        case Bot::FeatureKind::ePathExit:
            return {};
        default:
            return {SwitchIs(way.mSwitch, 1)};
    }
}

void Exit::Find(const WorldView& view, PossibleActions& offers)
{
    const Bot::NavGraph& map = view.Map();
    for (std::size_t i = 0; i < map.Exits().size(); i++)
    {
        const Bot::NavExit& exit = map.Exits()[i];
        const Bot::NavFeature& way = map.Input().mFeatures[static_cast<std::size_t>(exit.mFeature)];
        if (view.IsGone(exit.mFeature))
        {
            continue; // (the door he came in by, which shut behind him for good)
        }
        Facts needs = OpenWhen(way);
        if (exit.mNode >= 0)
        {
            needs.push_back(In(Who::Abe(), {PlaceKind::eExit, static_cast<u32>(i)}));
        }
        if (way.mKind == Bot::FeatureKind::ePortal)
        {
            const bool afar = PortalWay::OpenedFromElsewhere(map, static_cast<s32>(i));
            needs.push_back(afar ? PortalOpen(way.mId) : BirdsAt(way.mId)); // (a blast or a shot on its screen scatters them: BirdPortal's idle state)
        }
        offers.Add<Exit>(static_cast<s32>(i), needs);
    }
}

} // namespace BotCore
