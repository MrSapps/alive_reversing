#include "Runner.hpp"
#include "../Bot/World/GameSide.hpp"
#include <algorithm>

// What a never of a mine says of the way behind it: a plan that does away with that one mine knows how many are left.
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

} // namespace BotCore
