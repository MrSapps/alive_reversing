#include "Owner.hpp"
#include <algorithm>

namespace BotCore {

bool Owner::Takes(const Bot::Profile& profile, const std::string& levelName, s32 path, s32& destPath, u32& onlyMud, u32& sligId, s32& sligCells)
{
    const std::string here = levelName + "/" + std::to_string(path);
    for (const std::string& entry : profile.mCoreIn)
    {
        // (a mark of its own: '~' for the Slig measuring entry, '+' for the one Mudokon)
        const std::size_t tilde = entry.find('~');
        const std::size_t hash = entry.find('+');
        const std::size_t cut = std::min(tilde, hash);
        const std::string named = entry.substr(0, cut);
        const std::size_t arrow = named.find('>');
        if (named.substr(0, arrow) == here)
        {
            destPath = arrow == std::string::npos ? -1 : std::stoi(named.substr(arrow + 1));
            onlyMud = 0;
            sligId = 0;
            if (tilde != std::string::npos)
            {
                const std::string rest = entry.substr(tilde + 1);
                const std::size_t colon = rest.find(':');
                sligId = static_cast<u32>(std::stoul(rest.substr(0, colon)));
                sligCells = colon == std::string::npos ? 0 : std::stoi(rest.substr(colon + 1));
            }
            else if (hash != std::string::npos)
            {
                onlyMud = static_cast<u32>(std::stoul(entry.substr(hash + 1)));
            }
            return true;
        }
    }
    return false;
}

// The exits of the map that lead to destPath (the same way out on two floors is two of them)
static std::vector<s32> ExitsTo(const Bot::NavGraph& map, s32 destPath)
{
    std::vector<s32> exits;
    for (std::size_t i = 0; i < map.Exits().size(); i++)
    {
        if (map.Input().mFeatures[static_cast<std::size_t>(map.Exits()[i].mFeature)].mDestPath == destPath)
        {
            exits.push_back(static_cast<s32>(i));
        }
    }
    return exits;
}

// The cell n along the floor of a Slig's own (to the right if there is one, else the left); -1 if there is none
static Cell CellAlong(const View& view, u32 sligId, s32 n)
{
    for (const Sligger& slig : view.Sligs())
    {
        if (slig.mId != sligId || slig.mFloorCell < 0)
        {
            continue;
        }
        const auto& nodes = view.Map().Nodes();
        const Bot::NavNode& at = nodes[static_cast<std::size_t>(slig.mFloorCell)];
        std::vector<std::pair<s32, Cell>> row;
        for (std::size_t i = 0; i < nodes.size(); i++)
        {
            if (nodes[i].mLine == at.mLine && nodes[i].mHalf == at.mHalf)
            {
                row.push_back({nodes[i].mX, static_cast<Cell>(i)});
            }
        }
        std::sort(row.begin(), row.end());
        const auto here = std::find_if(row.begin(), row.end(), [&](const std::pair<s32, Cell>& r) { return r.second == slig.mFloorCell; });
        const s32 index = static_cast<s32>(here - row.begin());
        if (index + n < static_cast<s32>(row.size()))
        {
            return row[static_cast<std::size_t>(index + n)].second;
        }
        return index - n >= 0 ? row[static_cast<std::size_t>(index - n)].second : -1;
    }
    return -1;
}

// The test action of the measuring entry: the held Slig walks to a cell (one MoveTo line, walk then run)
class WalkSlig final : public Action
{
public:
    WalkSlig(u32 id, Cell cell) : mId(id), mCell(cell) {}
    Who WhoDoes() const override { return Who::Slig(mId); }
    Facts Needs() const override { return {Holds(mId)}; }
    Facts Changes() const override { return {At(Who::Slig(mId), mCell)}; }
    Lines Do(const View&) const override
    {
        return {{Step::MoveTo(mCell, Bot::Gait::eWalk)}, {Step::MoveTo(mCell, Bot::Gait::eRun)}};
    }
    std::size_t GaitsPerWay() const override { return 2; }
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Walk Slig#" + std::to_string(mId) + " to cell " + std::to_string(mCell); }

private:
    u32 mId;
    Cell mCell;
};

void Owner::Enter(const View& view, s32 destPath, bool savesMudokons, u32 onlyMud, u32 sligId, s32 sligCells)
{
    if (sligId != 0)
    {
        const Cell cell = sligCells > 0 ? CellAlong(view, sligId, sligCells) : -1;
        for (const Sligger& slig : view.Sligs())
        {
            mPort.Log("[core] slig#" + std::to_string(slig.mId) + " cell " + std::to_string(slig.mCell) + (slig.mAlive ? " alive" : " dead") + (slig.mAwake ? " awake" : " asleep") + (slig.mHeld ? " held" : "") + (view.TakeOverId() == slig.mId ? " takeover" : ""));
        }
        mPort.Log("[core] walk to cell " + std::to_string(cell));
        mRunner = std::make_unique<Runner>(mPort, mOffers, [sligId, cell](const View& v, Offers& offers) {
            FindAll(v, offers);
            if (cell >= 0)
            {
                offers.Add<WalkSlig>(sligId, cell);
            }
        });
        mRunner->Begin(view, cell >= 0 ? Facts{At(Who::Slig(sligId), cell)} : Facts{Dead(sligId)});
        return;
    }
    mRunner = std::make_unique<Runner>(mPort, mOffers, mFind);
    if (onlyMud == 0 && savesMudokons)
    {
        mOneAtATime = true;
        mExits = ExitsTo(view.Map(), destPath);
        mTotal = static_cast<s32>(OpenMudokons(view).size());
        mOpen = mTotal;
        mKilledAtStart = view.KilledCount();
        return;
    }
    const std::vector<s32> exits = ExitsTo(view.Map(), destPath);
    mRunner->Begin(view, onlyMud != 0 ? Facts{Rescued(onlyMud)} : Plan::GoalsOf(view, exits.empty() ? -1 : exits[0], savesMudokons));
}

Turn Owner::Step(const View& view)
{
    return mOneAtATime ? StepGoals(view) : mRunner->Step(view);
}

std::string Owner::Report(const View& view) const
{
    std::string parked;
    for (const Parked& p : mParked)
    {
        parked += (parked.empty() ? "" : "; ") + FactText(p.mGoal) + ": " + p.mReason;
    }
    const std::string goals = mOneAtATime ? " goals " + std::to_string(mTotal - mOpen) + " of " + std::to_string(mTotal) + (parked.empty() ? "" : ", parked: " + parked) : std::string();
    return "rescued " + std::to_string(view.RescuedCount()) + " killed " + std::to_string(view.KilledCount()) + goals + " " + mRunner->Report();
}

} // namespace BotCore
