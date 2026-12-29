#include "Crew.hpp"
#include <algorithm>
#include <cstdlib>
#include <tuple>

namespace BotCore {

// It has to be led over other floors, it wants a sorry first, how far it is
static std::tuple<bool, bool, s32> FarFrom(const WorldView& view, const Mudokon& mud, const Lever& thing)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Cell stand = thing.mStands.empty() ? -1 : thing.mStands[0].mCell;
    if (mud.mCell < 0 || stand < 0)
    {
        return {true, !mud.mTakesOrders, 0};
    }
    const Bot::NavNode& from = nodes[static_cast<std::size_t>(mud.mCell)];
    const Bot::NavNode& to = nodes[static_cast<std::size_t>(stand)];
    return {view.StretchOf(mud.mCell) != view.StretchOf(stand), !mud.mTakesOrders, std::abs(from.mX - to.mX) + std::abs(from.mY - to.mY)};
}

static bool HeGetsTo(const WorldView& view, const Lever& thing)
{
    const Cell here = view.CellOf(Who::Abe());
    return here < 0 || std::any_of(thing.mStands.begin(), thing.mStands.end(), [&](const Lever::Stand& stand) { return stand.mCell == here || view.WalkFrames(here, stand.mCell) >= 0; });
}

std::vector<Post> Crew::PostsOf(const WorldView& view, const Works& works, const Lever*& own)
{
    std::vector<const Lever*> wheels;
    for (const Lever& lever : view.Levers())
    {
        const bool ofThese = std::find(works.mWheels.begin(), works.mWheels.end(), lever.mId) != works.mWheels.end();
        if (ofThese && !view.IsTrue(Turned(lever.mId)))
        {
            wheels.push_back(&lever);
        }
    }
    std::vector<const Mudokon*> free;
    for (const Mudokon& mud : view.Mudokons())
    {
        if (mud.mAlive && !mud.mRescuedNow && mud.mTurns == 0)
        {
            free.push_back(&mud);
        }
    }
    std::vector<Post> posts;
    // (and the last one too where he has no way to it and one of them is to spare)
    while (!free.empty() && (wheels.size() > 1 || (wheels.size() == 1 && !HeGetsTo(view, *wheels[0]))))
    {
        std::pair<std::size_t, std::size_t> best = {0, 0};
        for (std::size_t w = 0; w < wheels.size(); w++)
        {
            for (std::size_t m = 0; m < free.size(); m++)
            {
                best = FarFrom(view, *free[m], *wheels[w]) < FarFrom(view, *free[best.second], *wheels[best.first]) ? std::make_pair(w, m) : best;
            }
        }
        posts.push_back({*free[best.second], *wheels[best.first]});
        wheels.erase(wheels.begin() + static_cast<std::ptrdiff_t>(best.first));
        free.erase(free.begin() + static_cast<std::ptrdiff_t>(best.second));
    }
    own = wheels.size() == 1 ? wheels.front() : nullptr;
    return wheels.size() > 1 ? std::vector<Post>() : posts; // (they are too few)
}

std::vector<Post> Crew::BeyondHim(const WorldView& view)
{
    std::vector<Post> posts;
    for (const Lever& thing : view.Levers())
    {
        const bool shared = std::any_of(view.AllWorks().begin(), view.AllWorks().end(), [&thing](const Works& works) { return works.mAtOnce && std::find(works.mWheels.begin(), works.mWheels.end(), thing.mId) != works.mWheels.end(); });
        const bool isSet = thing.mSwitch <= 1 || view.IsTrue(SwitchIs(thing.mSwitch, thing.mValueAfterPull));
        const bool works = thing.mKind == Lever::Kind::eWheel || thing.mKind == Lever::Kind::eLever;
        const Mudokon* nearest = nullptr;
        for (const Mudokon& mud : view.Mudokons())
        {
            const bool can = mud.mAlive && !mud.mRescuedNow && mud.mTurns == 0 && !std::get<0>(FarFrom(view, mud, thing));
            nearest = can && (!nearest || FarFrom(view, mud, thing) < FarFrom(view, *nearest, thing)) ? &mud : nearest;
        }
        if (works && !shared && !isSet && nearest && !HeGetsTo(view, thing))
        {
            posts.push_back({*nearest, thing});
        }
    }
    return posts;
}

} // namespace BotCore
