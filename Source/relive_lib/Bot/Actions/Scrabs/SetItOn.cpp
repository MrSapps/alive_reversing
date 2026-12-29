#include "SetItOn.hpp"
#include "../Paramites/BeastErrand.hpp"
#include <map>

namespace BotCore {

static const s32 kGetsThere = 600; // search: turns it may take to them
static const s32 kKillsFor = 300;  // search: turns it is at them at most until the next of them is dead
static const s32 kHowls = 4;       // search: the turns the key of the howl is held
static const s32 kSpinsFrom[] = {2, 4}; // search: the cells before the nearest of them where the spin begins: it does not last long
static const s32 kTimes = 2;       // search: dearer than to be off or to draw one away: he may lose the beast
static const s32 kOneFloor = 60;   // search: a gate and a floor no further apart than this belong together

Facts SetItOn::Preconditions() const
{
    Facts needs = mGates;
    needs.push_back(In(Who::Abe(), {PlaceKind::eSligScreen, mBeast}));
    return needs;
}

Facts SetItOn::ExpectedResult() const
{
    Facts changes = {Fact{CanVanish().mKey, 0}};
    for (const Hunter& prey : mPrey)
    {
        changes.push_back(Dead(prey.mId));
        changes.push_back(Changed(NumberOfGuid(prey.mGuid)));
    }
    return changes;
}

Line SetItOn::ThenItIsLetGo(Line line, u32 keys) const
{
    std::transform(mPrey.begin(), mPrey.end(), std::back_inserter(line), [keys](const Hunter& prey) { return Step::HoldUntil(keys, Dead(prey.mId), kKillsFor); });
    line.push_back(Step::Until(HoldsBeast(mBeast), kGetsThere)); // (out of the spin it runs on: it hears the chant when it stands)
    const Line back = BeastErrand::LetItGo();
    line.insert(line.end(), back.begin(), back.end());
    return line;
}

// It howls, is charged when the game says so, runs up to some cells before the nearest of them and goes through them all in the spin
void SetItOn::Spins(Lines& lines) const
{
    const u32 there = static_cast<u32>(mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight) | Bot::Btn::eRun;
    for (const s32 cells : kSpinsFrom)
    {
        Line line = BeastErrand::TakeIt(mBeast);
        line.push_back(Step::Hold(Bot::Btn::eSpeak1, kHowls));
        line.push_back(Step::Until(BeastIsCharged(), kKillsFor));
        line.push_back(Step::Until(HoldsBeast(mBeast), kKillsFor));
        line.push_back(Step::HoldUntil(there, BeastReaches(mAt.back() + (mLeft ? 1 : -1) * cells * Bot::NavGraph::GridStep(false), mLeft), kGetsThere));
        lines.push_back(ThenItIsLetGo(line, there | Bot::Btn::eAction));
    }
}

void SetItOn::Stamps(Lines& lines) const
{
    for (const u32 fast : {static_cast<u32>(Bot::Btn::eRun), 0u})
    {
        for (const s32 to : mAt)
        {
            Line line = BeastErrand::TakeIt(mBeast);
            line.push_back(Step::HoldUntil(static_cast<u32>(mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight) | fast, BeastReaches(to, mLeft), kGetsThere));
            lines.push_back(ThenItIsLetGo(line, Bot::Btn::eAction));
        }
    }
}

Lines SetItOn::InputToPerform(const WorldView&) const
{
    Lines lines;
    mHowls ? Spins(lines) : void();
    Stamps(lines);
    return lines;
}

s32 SetItOn::Cost(const Bot::NavGraph&) const
{
    return kTimes * kRoughCost;
}

std::string SetItOn::Text() const
{
    std::string text = "Have hunter#" + std::to_string(mBeast) + " kill";
    std::vector<u32> ids; // (in the order of their numbers: they go about, and a never is of the action of this name)
    std::transform(mPrey.begin(), mPrey.end(), std::back_inserter(ids), [](const Hunter& prey) { return prey.mId; });
    std::sort(ids.begin(), ids.end());
    std::for_each(ids.begin(), ids.end(), [&text](u32 id) { text += " #" + std::to_string(id); });
    return text;
}

// What has to be so for a beast to come from the one place to the other: each gate between them is open. False when one is and no switch opens it
static bool GatesBetween(const Bot::NavGraph& map, const Bot::NavNode& from, s32 to, Facts& needs)
{
    for (const Bot::NavFeature& gate : map.Input().mFeatures)
    {
        const s32 x = (gate.mX1 + gate.mX2) / 2;
        const bool between = gate.mKind == Bot::FeatureKind::eBarrier && gate.mSolid && gate.mHalf == from.mHalf && std::abs(gate.mY2 - from.mY) <= kOneFloor && std::min(from.mX, to) < x && x < std::max(from.mX, to);
        if (between && gate.mSwitch <= 1)
        {
            return false;
        }
        needs.insert(needs.end(), between ? 1 : 0, SwitchIs(gate.mSwitch, gate.mStartClosed ? 1 : 0));
    }
    return true;
}

void SetItOn::Find(const WorldView& view, PossibleActions& offers)
{
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    for (const Hunter& beast : view.Hunters())
    {
        if (!beast.mCanBeTaken || beast.mCell < 0)
        {
            continue;
        }
        const Bot::NavNode& its = nodes[static_cast<std::size_t>(beast.mCell)];
        std::map<s32, std::vector<Hunter>> byScreen;
        for (const Hunter& prey : view.Hunters())
        {
            // (the bite of a Paramite does another one nothing: Paramite::VTakeDamage)
            const bool there = prey.mId != beast.mId && !(beast.mEatsMeat && prey.mEatsMeat) && prey.mCell >= 0 && nodes[static_cast<std::size_t>(prey.mCell)].mLine == its.mLine;
            there ? byScreen[view.ScreenOfCell(prey.mCell)].push_back(prey) : void();
        }
        for (auto& [screen, prey] : byScreen)
        {
            const auto x = [&nodes](const Hunter& hunter) { return nodes[static_cast<std::size_t>(hunter.mCell)].mX; };
            const bool left = x(prey[0]) < its.mX;
            std::sort(prey.begin(), prey.end(), [&](const Hunter& a, const Hunter& b) { return left ? x(a) < x(b) : x(a) > x(b); });
            std::vector<s32> at;
            std::transform(prey.begin(), prey.end(), std::back_inserter(at), x);
            at.erase(std::unique(at.begin(), at.end()), at.end());
            Facts gates;
            if (GatesBetween(view.Map(), its, x(prey[0]), gates))
            {
                offers.Add<SetItOn>(beast, prey, at, gates, left);
            }
        }
    }
}

} // namespace BotCore
