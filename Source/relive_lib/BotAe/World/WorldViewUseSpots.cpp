// Where Abe can stand to use a sentry, a lock of bells or a Mudokon (WorldView)
#include "WorldView.hpp"
#include "../Bot.hpp"
#include "../Domain.hpp"
#include "../NavGraph.hpp"

namespace BotAe {

const World::ListenerAt* WorldView::LiveListener(const Entity& mud) const
{
    const World::ListenerAt* found = nullptr;
    for (const World::ListenerAt& at : mBot.GetWorld().mListeners)
    {
        // (the lift kind walks in off its TLV first, Mudokon::Brain_0_ComingIn: Paramonia's path 2, from 302 to 365)
        if (at.mHalf == mud.mHalf && std::abs(at.mX - mud.CentreX()) <= (mud.mInputs[0] == 2 ? 100 : 40) && std::abs(at.mY - mud.mY2) <= 40)
        {
            found = &at;
        }
    }
    return found;
}

s32 WorldView::LeverOfRingMud(const Entity& mud) const
{
    return Domain::RingMudLever(mBot.GetWorld(), mud);
}

const BombCycle& WorldView::Bombs() const
{
    return mBot.GetBombCycle();
}

const World::SentryAt* WorldView::LiveSentry(const Entity& sentry) const
{
    const World::SentryAt* found = nullptr;
    for (const World::SentryAt& at : mBot.GetWorld().mSentries)
    {
        if (at.mHalf == sentry.mHalf && std::abs(at.mX - sentry.CentreX()) <= 60 && std::abs(at.mY - sentry.mY2) <= 40)
        {
            found = &at;
        }
    }
    return found;
}

const World::ChimeAt* WorldView::LiveChime(const Entity& lock) const
{
    const World::ChimeAt* found = nullptr;
    for (const World::ChimeAt& at : mBot.GetWorld().mChimes)
    {
        if (std::abs(at.mX - lock.mX1) <= 60 && std::abs(at.mY - lock.mY1) <= 80)
        {
            found = &at;
        }
    }
    return found;
}

std::vector<Cell> WorldView::CellsToSayThePasswordFrom(const Entity& sentry) const
{
    const NavGraph& map = Map();
    const s32 scale = sentry.mHalf ? 2 : 1;
    const s32 camera = map.CameraOf(sentry.CentreX(), sentry.mY2 - 5);
    std::vector<Cell> cells;
    for (std::size_t n = 0; n < map.Nodes().size(); n++)
    {
        const NavNode& at = map.Nodes()[n];
        const s32 off = std::abs(at.mX - sentry.CentreX()) * scale;
        const bool onItsFloor = at.mHalf == sentry.mHalf && std::abs(at.mY - sentry.mY2) * scale <= 10 && map.CameraOf(at.mX, at.mY - 5) == camera;
        if (onItsFloor && !at.mHazard && off > Domain::kSentryReach + 25 && off <= Domain::kSentryReach + 100)
        {
            cells.push_back(static_cast<Cell>(n));
        }
    }
    return cells;
}

std::vector<Cell> WorldView::CellsToRingBellsFrom(const Entity& lock) const
{
    const NavGraph& map = Map();
    const s32 camera = map.CameraOf(lock.mX1, lock.mY1 + 40);
    std::vector<Cell> cells;
    for (std::size_t n = 0; n < map.Nodes().size(); n++)
    {
        const NavNode& at = map.Nodes()[n];
        if (!at.mHazard && !at.mLow && map.CameraOf(at.mX, at.mY - 5) == camera)
        {
            cells.push_back(static_cast<Cell>(n));
        }
    }
    return cells;
}

std::vector<Cell> WorldView::CellsToGreetFrom(const Entity& giver) const
{
    const NavGraph& map = Map();
    const s32 camera = map.CameraOf(giver.CentreX(), giver.mY2 - 5);
    std::vector<Cell> cells;
    for (s32 n = 0; n < static_cast<s32>(map.Nodes().size()); n++)
    {
        const NavNode& at = map.Nodes()[static_cast<std::size_t>(n)];
        if (!at.mRide && !at.mHazard && map.CameraOf(at.mX, at.mY - 5) == camera && !map.AtScreenEdge(n))
        {
            cells.push_back(n);
        }
    }
    return cells;
}

std::vector<const Entity*> WorldView::LeversBeside(const Entity& mud) const
{
    const s32 x = mud.CentreX();
    const s32 cell = NavGraph::GridStep(mud.mHalf);
    std::vector<const Entity*> levers;
    for (const Entity* lever : Things(EntityKind::eLever))
    {
        const bool beside = (x + cell >= lever->mX1 && x + cell <= lever->mX2) || (x - cell >= lever->mX1 && x - cell <= lever->mX2);
        if (lever->mSwitch > 1 && lever->mHalf == mud.mHalf && Switch(lever->mSwitch) == 0 && std::abs(lever->mY2 - mud.mY2) <= 30 && beside)
        {
            levers.push_back(lever);
        }
    }
    return levers;
}

s32 WorldView::CellWidthAt(const Entity& thing)
{
    return NavGraph::GridStep(thing.mHalf);
}

bool WorldView::CellIsNear(const NavGraph& map, Cell cell, s32 x, s32 y, s32 across, s32 down)
{
    const NavNode& node = map.Nodes()[static_cast<std::size_t>(cell)];
    return std::abs(node.mX - x) <= across && std::abs(node.mY - y) <= down;
}

} // namespace BotAe
