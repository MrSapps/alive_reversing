#include "SetItOn.hpp"
#include "../Paramites/BeastErrand.hpp"
#include <map>

namespace BotCore {

static const s32 kGetsThere = 600; // search: turns it may take to them
static const s32 kKillsFor = 300;  // search: turns it is at them at most until the next of them is dead
static const s32 kHowls = 4;       // search: the turns the key of the howl is held
static const s32 kSpinsFrom[] = {2, 4}; // search: the cells before the nearest of them where the spin begins: it does not last long
static const s32 kTimes = 2;       // search: dearer than to be off or to draw one away: he may lose the beast
static const s32 kLeftLoose = 4;   // search: dearer than to shut it in again, by the pulls that open and shut its gate
static const s32 kOneFloor = 60;   // search: a gate and a floor no further apart than this belong together

Facts SetItOn::Preconditions() const
{
    Facts needs = mGates;
    needs.insert(needs.end(), mComesDownBy != 0 ? 1 : 0, SwitchIs(mComesDownBy, 1)); // (up its web it is no use to him: what brings it down is turned first)
    needs.push_back(In(Who::Abe(), {PlaceKind::eSligScreen, mBeast}));
    needs.insert(needs.end(), mShuts ? 1 : 0, In(Who::Abe(), {PlaceKind::eLeverStand, mShuts ? mShuts->mId : 0}));
    return needs;
}

Facts SetItOn::ExpectedResult() const
{
    Facts changes = {Fact{CanVanish().mKey, 0}};
    for (const Hunter& prey : AllOfThem())
    {
        changes.push_back(Dead(prey.mId));
        changes.push_back(Changed(NumberOfGuid(prey.mGuid)));
    }
    if (mShuts)
    {
        const Facts shut = PullLever(Who::Abe(), *mShuts).ExpectedResult();
        changes.insert(changes.end(), shut.begin(), shut.end());
    }
    changes.insert(changes.end(), mBeastsNumber != 0 ? 1 : 0, Changed(mBeastsNumber));
    return changes;
}

std::vector<Hunter> SetItOn::AllOfThem() const
{
    std::vector<Hunter> all = mPrey;
    std::for_each(mThen.begin(), mThen.end(), [&all](const MorePrey& more) { all.insert(all.end(), more.mPrey.begin(), more.mPrey.end()); });
    return all;
}

// Those it killed were in his way, and where the last of them died it stands in his way itself, free and after him. Home: it is brought to the other of its kind (he
// then has one side to run from, not two), else back to where it stood, the world he had his ways in before
Line SetItOn::ThenItIsLetGo(Line line, u32 keys, bool home) const
{
    const auto dead = [&line](const std::vector<Hunter>& those, u32 held) {
        std::transform(those.begin(), those.end(), std::back_inserter(line), [held](const Hunter& prey) { return Step::HoldUntil(held, Dead(prey.mId), kKillsFor); });
    };
    const auto runs = [&line](s32 to, bool left) {
        line.push_back(Step::HoldUntil(static_cast<u32>(left ? Bot::Btn::eLeft : Bot::Btn::eRight) | Bot::Btn::eRun, BeastReaches(to, left), kGetsThere));
    };
    dead(mPrey, keys);
    for (const MorePrey& more : mThen)
    {
        runs(more.mTo, more.mLeft);
        dead(more.mPrey, Bot::Btn::eAction);
    }
    line.push_back(Step::Until(HoldsBeast(mBeast), kGetsThere)); // (out of the spin it runs on: it hears the chant when it stands)
    if (mShuts)
    {
        return line; // (WalkedBackAndShutIn)
    }
    if (home)
    {
        runs(mHome, true); // (from whichever side of it the last of them died)
        runs(mHome, false);
        line.push_back(Step::Until(HoldsBeast(mBeast), kGetsThere));
    }
    const Line back = BeastErrand::LetItGo();
    line.insert(line.end(), back.begin(), back.end());
    return line;
}

// One that hangs in its web comes down by itself once its switch is on: the chant begins when the game shows it on a floor, however long that takes it
Line SetItOn::TakesIt() const
{
    Line line = BeastErrand::TakeIt(mBeast);
    mComesDownBy != 0 ? void(line.insert(line.begin(), Step::Until(BeastIsDown(mBeast), kGetsThere))) : void();
    return line;
}

// It howls, is charged when the game says so, runs up to some cells before the nearest of them and goes through them all in the spin
void SetItOn::Spins(Lines& lines, bool home) const
{
    const u32 there = static_cast<u32>(mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight) | Bot::Btn::eRun;
    for (const s32 cells : kSpinsFrom)
    {
        Line line = TakesIt();
        line.push_back(Step::Hold(Bot::Btn::eSpeak1, kHowls));
        line.push_back(Step::Until(BeastIsCharged(), kKillsFor));
        line.push_back(Step::Until(HoldsBeast(mBeast), kKillsFor));
        line.push_back(Step::HoldUntil(there, BeastReaches(mAt.back() + (mLeft ? 1 : -1) * cells * Bot::NavGraph::GridStep(false), mLeft), kGetsThere));
        lines.push_back(ThenItIsLetGo(line, there | Bot::Btn::eAction, home));
    }
}

void SetItOn::Stamps(Lines& lines, bool home) const
{
    for (const u32 fast : {static_cast<u32>(Bot::Btn::eRun), 0u})
    {
        for (const s32 to : mAt)
        {
            Line line = TakesIt();
            line.push_back(Step::HoldUntil(static_cast<u32>(mLeft ? Bot::Btn::eLeft : Bot::Btn::eRight) | fast, BeastReaches(to, mLeft), kGetsThere));
            lines.push_back(ThenItIsLetGo(line, Bot::Btn::eAction, home));
        }
    }
}

// Away from those it has killed as far as it goes: the end of its pen. The turns between the end of the chant and the pull are part of every try
Line SetItOn::WalkedBackAndShutIn(Line line, const Line& pull) const
{
    const u32 back = static_cast<u32>(mLeft ? Bot::Btn::eRight : Bot::Btn::eLeft);
    for (const Line& part : {Line{Step::HoldUntil(back | Bot::Btn::eRun, BeastReaches(mHome, !mLeft), kGetsThere), Step::Until(HoldsBeast(mBeast), kGetsThere)}, BeastErrand::TheLeg(mBeast, {back, -1, false}), BeastErrand::LetItGo(), pull})
    {
        line.insert(line.end(), part.begin(), part.end());
    }
    return line;
}

Lines SetItOn::InputToPerform(const WorldView& view) const
{
    Lines lines;
    const Lines kills = Kills(view, !mShuts);
    for (const Line& pull : mShuts ? PullLever(Who::Abe(), *mShuts).InputToPerform(view) : Lines())
    {
        std::transform(kills.begin(), kills.end(), std::back_inserter(lines), [&](const Line& kill) { return WalkedBackAndShutIn(kill, pull); });
    }
    return mShuts ? lines : kills;
}

Lines SetItOn::Kills(const WorldView&, bool bringsItHome) const
{
    Lines lines;
    for (const bool home : {true, false})
    {
        if (home && (mHome < 0 || !bringsItHome))
        {
            continue;
        }
        mHowls && mThen.empty() ? Spins(lines, home) : void(); // (the spin does not last from one screen to the next)
        Stamps(lines, home);
    }
    return lines;
}

s32 SetItOn::Cost(const Bot::NavGraph&) const
{
    return (kTimes + (mLoose ? kLeftLoose : 0)) * kRoughCost - (mThen.empty() ? 0 : 1); // (all it can come to in one go, before those of one screen alone)
}

std::string SetItOn::Text() const
{
    std::string text = "Have hunter#" + std::to_string(mBeast) + " kill";
    std::vector<u32> ids; // (in the order of their numbers: they go about, and a never is of the action of this name)
    const std::vector<Hunter> all = AllOfThem();
    std::transform(all.begin(), all.end(), std::back_inserter(ids), [](const Hunter& prey) { return prey.mId; });
    std::sort(ids.begin(), ids.end());
    std::for_each(ids.begin(), ids.end(), [&text](u32 id) { text += " #" + std::to_string(id); });
    return text + (mShuts ? " and shut it in by lever#" + std::to_string(mShuts->mId) : "");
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

// Those of one screen on its floor, the farthest from it first
struct Group final
{
    std::vector<Hunter> mPrey;
    std::vector<s32> mAt;
    Facts mGates;
    bool mLeft = false;
};

// Those of several screens: one possession kills all it can come to, the nearest screen's first, then on to the next. Those on the side it is brought to afterwards come
// last: a free one of its kind on that floor hunts along (Paramite::Brain_0_Patrol takes the target of the one he holds) and stays where the last of them died
static void OfferThemAll(const Hunter& beast, s32 from, s32 home, std::vector<Group> groups, PossibleActions& offers)
{
    if (groups.size() < 2)
    {
        return;
    }
    const auto onTheWayHome = [from, home](const Group& group) { return home != from && (group.mAt.back() < from) == (home < from); };
    std::sort(groups.begin(), groups.end(), [&](const Group& a, const Group& b) {
        return onTheWayHome(a) != onTheWayHome(b) ? onTheWayHome(b) : std::abs(a.mAt.back() - from) < std::abs(b.mAt.back() - from);
    });
    std::vector<MorePrey> then;
    Facts gates = groups[0].mGates;
    for (std::size_t i = 1; i < groups.size(); i++)
    {
        then.push_back({groups[i].mPrey, groups[i].mAt.back(), groups[i].mAt.back() < groups[i - 1].mAt.back()});
        gates.insert(gates.end(), groups[i].mGates.begin(), groups[i].mGates.end());
    }
    offers.Add<SetItOn>(beast, groups[0].mPrey, groups[0].mAt, gates, groups[0].mLeft, home, home != from ? NumberOfGuid(beast.mGuid) : 0, then);
}

// The lever that turns the first gate between it and them, its own, which is the last of these it goes through on its way back; as that lever stands when the gate is open (it may be
// shut now: then the pull that opens it is a step before this one). None when it is no lever's, or the gate is not the beast's alone
static std::optional<Lever> LeverOfItsPen(const WorldView& view, const Bot::NavNode& its, bool left)
{
    const Bot::NavFeature* pen = nullptr;
    for (const Bot::NavFeature& gate : view.Map().Input().mFeatures)
    {
        const s32 x = (gate.mX1 + gate.mX2) / 2;
        const bool there = gate.mKind == Bot::FeatureKind::eBarrier && gate.mSolid && gate.mSwitch > 1 && gate.mHalf == its.mHalf && std::abs(gate.mY2 - its.mY) <= kOneFloor && (left ? x < its.mX : x > its.mX);
        pen = there && (!pen || std::abs(x - its.mX) < std::abs((pen->mX1 + pen->mX2) / 2 - its.mX)) ? &gate : pen;
    }
    for (Lever lever : pen ? view.Levers() : std::vector<Lever>())
    {
        const Fact shut = SwitchIs(pen->mSwitch, pen->mStartClosed ? 0 : 1);
        const auto turned = std::find_if(lever.mFollow.begin(), lever.mFollow.end(), [&shut](const Fact& fact) { return fact.mKey == shut.mKey; });
        const bool itself = lever.mSwitch == pen->mSwitch;
        if (lever.mKind != Lever::Kind::eLever || (!itself && turned == lever.mFollow.end()))
        {
            continue;
        }
        const bool turns = (itself ? lever.mValueAfterPull : turned->mValue) != shut.mValue;
        lever.mValueAfterPull = turns ? 1 - lever.mValueAfterPull : lever.mValueAfterPull;
        std::for_each(lever.mFollow.begin(), lever.mFollow.end(), [turns](Fact& fact) { fact.mValue = turns ? 1 - fact.mValue : fact.mValue; });
        lever.mLetsOut.clear();
        return lever;
    }
    return std::nullopt;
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
        const auto x = [&nodes](const Hunter& hunter) { return nodes[static_cast<std::size_t>(hunter.mCell)].mX; };
        const auto mate = std::find_if(view.Hunters().begin(), view.Hunters().end(), [&](const Hunter& other) {
            return other.mId != beast.mId && other.mCanBeTaken && other.mEatsMeat == beast.mEatsMeat && other.mCell >= 0 && nodes[static_cast<std::size_t>(other.mCell)].mLine == its.mLine;
        });
        const s32 home = mate != view.Hunters().end() ? x(*mate) : its.mX;
        std::vector<Group> groups;
        for (auto& [screen, prey] : byScreen)
        {
            Group group;
            group.mLeft = x(prey[0]) < its.mX;
            std::sort(prey.begin(), prey.end(), [&](const Hunter& a, const Hunter& b) { return group.mLeft ? x(a) < x(b) : x(a) > x(b); });
            group.mPrey = prey;
            std::transform(prey.begin(), prey.end(), std::back_inserter(group.mAt), x);
            group.mAt.erase(std::unique(group.mAt.begin(), group.mAt.end()), group.mAt.end());
            if (GatesBetween(view.Map(), its, x(prey[0]), group.mGates))
            {
                const std::optional<Lever> pen = LeverOfItsPen(view, its, group.mLeft);
                SetItOn kill(beast, prey, group.mAt, group.mGates, group.mLeft, home, home != its.mX ? NumberOfGuid(beast.mGuid) : 0);
                // (only from where he is: a way to the lever of a far pen is no reason for another plan)
                const auto isHere = [here = view.CellOf(Who::Abe())](const Lever::Stand& stand) { return stand.mCell == here; };
                if (pen && !group.mGates.empty() && std::any_of(pen->mStands.begin(), pen->mStands.end(), isHere))
                {
                    SetItOn shuts(beast, prey, group.mAt, group.mGates, group.mLeft, its.mX);
                    shuts.ShutItInBy(*pen, NumberOfGuid(beast.mGuid));
                    offers.Add<SetItOn>(shuts);
                    kill.LeavesItLoose();
                }
                offers.Add<SetItOn>(kill);
                groups.push_back(group);
            }
        }
        OfferThemAll(beast, its.mX, home, groups, offers);
    }
}

} // namespace BotCore
