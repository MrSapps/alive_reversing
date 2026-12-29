#pragma once

#include "../World/WorldView.hpp"
#include <map>

// The map's ways on foot out of a few cells to many: one search of the map for each cell he sets out from, however many cells are asked about.
// May know: the ways (WorldView). It holds while the view is as it was.
namespace BotCore {

class OnFoot final
{
public:
    explicit OnFoot(const WorldView& view) : mView(view) {}
    // The nearest of the cells (-1: there is a way to none), the first of those that are as near, and the frames there
    Cell Nearest(Cell from, const std::vector<Cell>& cells, s32& frames)
    {
        const std::vector<s32>& all = From(from);
        Cell to = -1;
        for (const Cell cell : all.empty() ? std::vector<Cell>() : cells)
        {
            const s32 there = all[static_cast<std::size_t>(cell)];
            if (there >= 0 && (to < 0 || there < frames))
            {
                to = cell;
                frames = there;
            }
        }
        return to;
    }
    bool ToAny(Cell from, const std::vector<Cell>& cells)
    {
        s32 frames = 0;
        return Nearest(from, cells, frames) >= 0;
    }

private:
    const std::vector<s32>& From(Cell from)
    {
        const auto known = mFrom.find(from);
        return known != mFrom.end() ? known->second : mFrom[from] = mView.FramesFrom(from);
    }
    const WorldView& mView;
    std::map<Cell, std::vector<s32>> mFrom;
};

} // namespace BotCore
