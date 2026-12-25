#pragma once
#include <optional>
#include "../Actions/TaskBase.hpp"
#include "../Actions/Items/Disarm.hpp"
#include "../Actions/Sligs/FlierClock.hpp"
#include "Go/WhenAsk.hpp"
#include "Hurry.hpp"

namespace Bot {

// Walk, hop, climb... to a cell the goal accepts, by the nav graph
enum class OneThreatVerdict;
class GoToTask final : public Task
{
public:
    // Where he is a frame of a way: his feet, how tall he is then, and whether he is off the floor
    struct Body final
    {
        s32 mX = 0;
        s32 mY = 0;
        bool mHalf = false;
        // His box about his feet at full scale: how far up, and to the back and the front of the way he goes
        // (and how far down past them: hung from a ledge)
        s32 mUp = 53;
        s32 mDown = 0;
        bool mLeft = false;
    };
    // The frames a walk (or run) from one cell to another along its floor takes, about
    static s32 WalkFrames(const NavGraph& nav, s32 from, s32 to, bool run = false);
    // The drill that reaches a cell and runs as things are, or null
    static const Entity* SweepOver(const NavGraph& nav, const World& world, s32 node);
    GoToTask(std::string name, std::function<bool(s32 node)> isGoal);
    // Got to the cell, or to the one beside it on its screen for a cell by a screen's edge (NavGraph::AtScreenEdge).
    // regions: the plan's (Domain::mRegions), when the cell is a crossing's end: the one beside it only in the same one
    // from: where he sets off from, if known (AO: whether the cell over a screen's edge is the side he goes to)
    static std::function<bool(s32 node)> CellGoal(const NavGraph& nav, s32 target, const std::vector<s32>* regions = nullptr, s32 from = -1);

    std::string Name() const override
    {
        return mName;
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    static std::function<bool(s32 node)> PortalLandingGoal(const NavGraph& nav, s32 edge, s32 next, std::function<bool(s32 node)> goal, bool watched = false);
    // AO, saving them: hung at this node he is done, whatever the holds for a hang (a greeting follows that times the climb itself)
    void ErrandHang(s32 node)
    {
    }

private:




    struct Walking;
    struct Walking;
    std::string mName;
    std::function<bool(s32)> mIsGoal;
    s32 mSteps = 0;
    bool ZMove(Bot& bot, const NavGraph& nav, const std::vector<s32>& path, s32 cur, std::size_t far, TaskStep& step);
public:
    // AE: what a thing that falls over and over (FallingItem) says of the way ahead from the cell cur: go, wait
    // where he is, or walk to the cell beside where it comes down and wait there. His box's sides, whether he
    // stands settled, the frames it had left when last asked (-1: not asked) and how long he has waited.
    struct FallerCall final
    {
        enum Kind
        {
            eGo,
            eWait,
            eBeside
        };
        Kind mKind = eGo;
        // He stands under one: nothing is waited for, and he is to be out from under it at a run
        bool mUnder = false;
        s32 mLeft = 0;
    };
    static FallerCall Faller(const NavGraph& nav, const World& world, const std::vector<s32>& path, s32 cur, s32 boxX1, s32 boxX2, bool settled, s32& lastLeft, s32 waits);


private:
    s32 mStand = 0;
    s32 mStops = 0;
    std::function<bool(s32)> mGoalAfterLift;
    // Up two hoists in one go (Next): frames since the press, the node he hangs from at the end, the waits for the mines hung
    s32 mChain = 0;
    // The game's say on when to go (WhenToGo)
    WhenAsk mWhen;
    std::function<bool(s32)> mRefuse;
};

} // namespace Bot
