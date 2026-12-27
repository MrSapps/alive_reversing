#include "Runner.hpp"
#include "../Bot/World/GameSide.hpp"
#include <algorithm>

// What a never says of the way behind who stopped him: a plan that does away with one mine knows how many are left, and nobody before a wall that is on is worth doing away with.
namespace BotCore {

// A mine on the way was the end of him: the mines the way leads over after that one, those it would jump too (it did not get over the first). Not those before it, he
// got past them
std::vector<Guid> Runner::Beyond(const Never& never, const Action& action, const View& view)
{
    const std::vector<Cell> way = WayOf(action, view);
    const auto at = [&view](Cell cell) -> const Bot::NavNode& { return view.Map().Nodes()[static_cast<std::size_t>(cell)]; };
    std::vector<Guid> passed;
    for (std::size_t i = 1; i < way.size(); i++)
    {
        const Bot::NavNode& from = at(way[i - 1]);
        const Bot::NavNode& to = at(way[i]);
        std::vector<std::pair<s32, Guid>> under;
        for (const FloorMine& mine : view.FloorMines())
        {
            const s32 on = mine.mCell < 0 ? -1 : at(mine.mCell).mLine;
            const s32 x = mine.mCell < 0 ? 0 : at(mine.mCell).mX;
            if (mine.mCell >= 0 && (on == from.mLine || on == to.mLine) && x != from.mX && x >= std::min(from.mX, to.mX) && x <= std::max(from.mX, to.mX))
            {
                under.push_back({std::abs(x - from.mX), mine.mGuid});
            }
        }
        std::sort(under.begin(), under.end());
        std::transform(under.begin(), under.end(), std::back_inserter(passed), [](const auto& mine) { return mine.second; });
    }
    const auto first = std::find_if(passed.begin(), passed.end(), [&never](const Guid& mine) { return std::any_of(never.mStoppers.begin(), never.mStoppers.end(), [&mine](const Never::Stopper& s) { return s.mTlv == mine && s.mCount > 0; }); });
    return first == passed.end() ? std::vector<Guid>() : std::vector<Guid>(first + 1, passed.end());
}

void Runner::NoteWhatLiesBeyond(const View& view)
{
    for (Never& never : mNevers)
    {
        const auto of = std::find_if(mOffers.All().begin(), mOffers.All().end(), [&never](const auto& offer) { return offer->Text() == never.mAction; });
        if (!never.mLookedBeyond && of != mOffers.All().end() && Bot::GameSide::Now().CountsTheMinesBehind())
        {
            never.mLookedBeyond = true;
            never.mBeyond = Beyond(never, **of, view);
        }
    }
}

// The electric wall that is on, or the trap door that is shut, on the ways of it from where he stands: the first on the last of them (-1: there is a way without one)
static s32 WallOnEveryWay(const Action& action, const View& view)
{
    const Cell here = view.CellOf(Who::Abe());
    const std::size_t ways = here >= 0 && action.WhoDoes().mKind == Who::Kind::eAbe ? action.Do(view).size() : 0;
    s32 wall = -1;
    for (std::size_t way = 0; way < ways; way++)
    {
        wall = -1;
        const Cell end = action.EndCell(view, way);
        for (const s32 at : end < 0 ? std::vector<s32>() : view.WayEdges(here, end))
        {
            wall = wall < 0 ? view.WallThatIsOn(view.Map().Edges()[static_cast<std::size_t>(at)]) : wall;
        }
        if (wall < 0)
        {
            return -1;
        }
    }
    return wall;
}

// No start got there, and every way of it goes through an electric wall that is on or a trap door that is shut: when an action turns that, it is what the never is about
// and nothing else, for what else ended him on the way is no use to do away with before (an early never, let go when it leaves no plan)
bool Runner::AWallIsOnBeforeIt(const Action& action, const View& view)
{
    const s32 wall = WallOnEveryWay(action, view);
    return wall >= 0 && IsAboutThoseAlone(action, view, {wall});
}

// The never of it is about those things of the map and nothing else, when an action changes one of them (an early one: let go when it leaves no plan)
bool Runner::IsAboutThoseAlone(const Action& action, const View& view, const std::vector<s32>& things)
{
    std::vector<Never::Stopper> others;
    for (const s32 at : things)
    {
        others.push_back(Never::OfThing(view.Map().Input().mFeatures[static_cast<std::size_t>(at)]));
        others.back().mKey = KeyOf(others.back());
    }
    std::swap(mStoppers, others);
    if (NewChangeableStoppers(action).empty())
    {
        std::swap(mStoppers, others);
        return false;
    }
    NoteTried(action);
    SayNever(action, Bot::Answer(), true);
    return true;
}

// No start got there at any width, and the wall on every way ended him at some of them, those at which nobody before it did. The never is about the wall alone:
// with the others gone he comes as far as the wall
void OnlyTheWallCounts(const Action& action, const View& view, std::vector<Never::Stopper>& stoppers)
{
    const s32 wall = WallOnEveryWay(action, view);
    if (wall < 0)
    {
        return;
    }
    const Guid its = view.Map().Input().mFeatures[static_cast<std::size_t>(wall)].mGuid;
    const auto isTheWall = [&its](const Never::Stopper& stopper) { return stopper.mTlv == its && stopper.mHurts > 0; };
    if (std::any_of(stoppers.begin(), stoppers.end(), isTheWall))
    {
        stoppers.erase(std::remove_if(stoppers.begin(), stoppers.end(), [&isTheWall](const Never::Stopper& stopper) { return !isTheWall(stopper); }), stoppers.end());
    }
}

} // namespace BotCore
