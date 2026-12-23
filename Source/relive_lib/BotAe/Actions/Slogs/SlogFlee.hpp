#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// Off the floor of a Slog that is after him, by the nearest way that leads away from it. Coming down next to one,
// the run starts in the air: with the way held as he lands he runs at once, and the landing is nine frames
// shorter (measured in the Mudanchee trial: the Slog has him on the hoist otherwise).
class SlogFleeTask final : public Task
{
public:
    SlogFleeTask(s32 refuge, bool left, s32 fromX, s32 jumpEdge = -1)
        : mRefuge(refuge)
        , mLeft(left)
        , mFromX(fromX)
        , mJumpEdge(jumpEdge)
    {
    }
    std::string Name() const override
    {
        return "Off the Slog's floor";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The running jump at a ledge is taken out of the run he is in while its take-off is still ahead, however little: the
    // pilot asks for the hop over the last stretch, and the run looks for it at each cell it reaches (Abe's run loop, both
    // games). Past the take-off it is the way there from a stand. (Only from more than a cell short of it, a Slog that
    // was seen a frame or two later had him stop under the ledge: let go of, the run slid out past the take-off.)
    static bool JumpsFromRun(Move move, s32 toTakeoff);

private:
    s32 mRefuge = -1;
    bool mLeft = false;
    // Where on its floor the way off starts
    s32 mFromX = 0;
    // The way off is a running jump at a ledge (-1: not): taken out of the run, and the run is not stopped first
    s32 mJumpEdge = -1;
    bool mJumped = false;
    // AO: the well at the refuge he goes into there (an edge), and whether he has (SlogRefuge's wells)
    s32 mWellEdge = -1;
    bool mInWell = false;
public:
    void SetWell(s32 edge)
    {
        mWellEdge = edge;
    }
private:
    s32 mHeld = 0;
    // The way off is a teleporter set off by a foot switch: -1 not looked at yet, 1 run over without a stop
    s32 mThrough = -1;
    std::unique_ptr<GoToTask> mGo;
};

} // namespace BotAe
