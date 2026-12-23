#include "Bridge.hpp"
#include "../Bot.hpp"
#include "ActionTask.hpp"
#include "StepsAction.hpp"
#include "Moves/RunOff.hpp"
#include "Use/InvisAgain.hpp"
#include "Use/Table.hpp"
#include "Slogs/Table.hpp"
#include "Moves/RunThrough.hpp"
#include "Moves/RunJumpUp.hpp"
#include "Use/Table.hpp"
#include "Items/Table.hpp"

namespace Bot {

void ActionUse::Count(Kind kind, bool newAction)
{
    (newAction ? mNew : mOld)[static_cast<std::size_t>(kind)]++;
}

std::string ActionUse::Line() const
{
    static const char* const names[] = {"pull_lever", "read_stone", "pick_up"};
    std::string line = "actions";
    for (std::size_t i = 0; i < static_cast<std::size_t>(Kind::eCount); i++)
    {
        line += std::string(" ") + names[i] + " new=" + std::to_string(mNew[i]) + " old=" + std::to_string(mOld[i]);
    }
    return line;
}

namespace Bridge {

// The side to use a thing from, as the old UseTask chose it. These are rules about which side is good, i.e. planning: the planner
// will get both sides from SpotsToUse and let their costs choose. Until then: from the side he is on with a Fleech awake, and not
// round to the other side over a plate that turns a gate over.
static DirectionalStandSpot ChooseSpot(const WorldView& world, const Entity& thing, s32 fixedSide)
{
    const s32 mine = world.Abe().mX > thing.CentreX() ? 1 : -1;
    s32 side = fixedSide != 0 ? fixedSide : -1;
    if (fixedSide == 0)
    {
        side = thing.mKind == EntityKind::eLever && world.FleechAwake() ? mine : side;
        const Cell far = world.SpotOnSide(thing, -mine).mCell;
        side = far >= 0 && world.GatePlateOn(far) && world.SpotOnSide(thing, mine).mCell >= 0 ? mine : side;
    }
    return world.SpotOnSide(thing, side);
}

// The old task's hazard branches are not taken: nothing else is set going by it and nothing can get at him there
static bool IsPlain(const WorldView& world, const Entity& thing, const DirectionalStandSpot& spot)
{
    return spot.mCell >= 0 && !world.GateGone(thing.mSwitch) && !world.SetsSomethingGoing(thing) && !world.ThreatsAt(spot.mCell).Any();
}

static Cell NeedsCell(const Facts& needs)
{
    for (const Fact& need : needs)
    {
        if (need.mKind == Fact::Kind::eAbeStandsAt || need.mKind == Fact::Kind::eAbeIsAt)
        {
            return need.mA;
        }
    }
    return -1;
}

// The action the finder lists for this subject, from that cell, that makes this change
static std::unique_ptr<Action> Pick(const WorldView& world, void (*find)(const WorldView&, PossibleActions&), u32 subject, Cell cell, const Fact& change)
{
    PossibleActions actions(world);
    find(world, actions);
    for (const PossibleAction& possible : actions.All())
    {
        const bool changes = !possible.mChanges.empty() && possible.mChanges.front().mKind == change.mKind && possible.mChanges.front().mA == change.mA && possible.mChanges.front().mB == change.mB;
        if (possible.mSubject == subject && NeedsCell(possible.mNeeds) == cell && changes)
        {
            return possible.mMake();
        }
    }
    return nullptr;
}

static std::unique_ptr<Task> Wrap(Bot& bot, ActionUse::Kind kind, std::unique_ptr<Action> action)
{
    bot.Used().Count(kind, action != nullptr);
    return action ? std::make_unique<ActionTask>(std::move(action)) : nullptr;
}

std::unique_ptr<Task> ForUse(Bot& bot, u32 entity, s32 want, s32 fixedSide)
{
    const WorldView world(bot);
    const Entity* thing = world.Find(entity);
    const bool lever = thing && thing->mKind == EntityKind::eLever;
    if (!lever && !(thing && thing->mKind == EntityKind::eHandStone))
    {
        return nullptr;
    }
    const DirectionalStandSpot spot = ChooseSpot(world, *thing, fixedSide);
    const bool plain = IsPlain(world, *thing, spot);
    const ActionUse::Kind kind = lever ? ActionUse::Kind::ePullLever : ActionUse::Kind::eReadStone;
    const auto find = lever ? FindPullLever : FindReadStone;
    return Wrap(bot, kind, plain ? Pick(world, find, thing->mId, spot.mCell, SwitchIs(thing->mSwitch, want)) : nullptr);
}

std::unique_ptr<Task> ForPickUp(Bot& bot, Cell cell)
{
    const WorldView world(bot);
    const bool plain = cell >= 0 && !world.Map().Nodes()[cell].mLow && !world.ThreatsAt(cell).Any();
    return Wrap(bot, ActionUse::Kind::ePickUp, plain ? Pick(world, FindPickUp, static_cast<u32>(cell), cell, Carries(Item::eThrowable, world.Rocks() + 1)) : nullptr);
}

// What the planner asked for and the finder does not offer: it fails at once, as the old tasks did with an entity that was not there
class NothingToDo final : public Action
{
public:
    std::string Name() const override
    {
        return "nothing to do";
    }
    Step Next(ActionContext&) override
    {
        return Step::Failed(FailWhy::eOther, "no such entity");
    }
};

std::unique_ptr<Task> ForRollBall(Bot& bot, u32 ball, Cell before)
{
    const WorldView world(bot);
    const Entity* thing = world.Find(ball);
    std::unique_ptr<Action> action = thing ? Pick(world, FindRollBall, ball, before, SwitchIs(thing->mSwitch, 1)) : nullptr;
    return std::make_unique<ActionTask>(action ? std::move(action) : std::make_unique<NothingToDo>());
}

// The action the finder lists for this subject that has this expected result first (none given: any)
static std::unique_ptr<Action> PickByResult(const WorldView& world, void (*find)(const WorldView&, PossibleActions&), u32 subject, const Fact* result)
{
    PossibleActions actions(world);
    find(world, actions);
    for (const PossibleAction& possible : actions.All())
    {
        const bool same = !result || (!possible.mChanges.empty() && possible.mChanges.front().mKind == result->mKind && possible.mChanges.front().mA == result->mA &&
                                       possible.mChanges.front().mB == result->mB && possible.mChanges.front().mC == result->mC);
        if (possible.mSubject == subject && same)
        {
            return possible.mMake();
        }
    }
    return nullptr;
}

static std::unique_ptr<Task> OrNothingToDo(std::unique_ptr<Action> action)
{
    return std::make_unique<ActionTask>(action ? std::move(action) : std::make_unique<NothingToDo>());
}

std::unique_ptr<Task> ForLiftCall(Bot& bot, u32 entity, s32 stop)
{
    const WorldView world(bot);
    const Entity* thing = world.Find(entity);
    const bool lever = thing && thing->mKind == EntityKind::eLever;
    if (!thing || stop < 0 || stop >= static_cast<s32>(world.Map().Input().mFeatures.size()))
    {
        return OrNothingToDo(nullptr);
    }
    const NavFeature& feature = world.Map().Input().mFeatures[static_cast<std::size_t>(stop)];
    const Fact result = LiftIsAt(feature.mX1, feature.mX2, world.HeightOfLiftStop(stop));
    return OrNothingToDo(PickByResult(world, lever ? FindLiftCallByLever : FindLiftCallByWheel, entity, &result));
}

std::unique_ptr<Task> ForDrillSlogs(Bot& bot, u32 lever)
{
    const WorldView world(bot);
    return OrNothingToDo(PickByResult(world, FindDrillSlogs, lever, nullptr));
}

std::unique_ptr<Task> ForInvisAgain(Cell trapCell)
{
    return std::make_unique<ActionTask>(std::make_unique<InvisAgain>(trapCell));
}

std::unique_ptr<Task> ForRunOff(bool left)
{
    return std::make_unique<ActionTask>(std::make_unique<RunOff>(left));
}

std::unique_ptr<Task> ForRunThrough(bool left, s32 x, s32 y, bool easesIntoADoor)
{
    return std::make_unique<ActionTask>(std::make_unique<RunThrough>(left, x, y, easesIntoADoor));
}

std::unique_ptr<Task> ForRunJumpUp(s32 runningJump)
{
    return std::make_unique<ActionTask>(std::make_unique<RunJumpUp>(runningJump));
}

std::string TaskName(const std::string& action, u32 subject)
{
    return action == "Pick up rock" ? "Pick up the rock at cell " + std::to_string(subject) : "Use #" + std::to_string(subject);
}

std::string NoEffect(const Facts& changes)
{
    for (const Fact& fact : changes)
    {
        if (fact.mKind == Fact::Kind::eCarries)
        {
            return "the rock wasn't picked up";
        }
        if (fact.mKind == Fact::Kind::eSwitchIs)
        {
            return "switch " + std::to_string(fact.mA) + " didn't change";
        }
    }
    return "nothing changed";
}

std::string NoWay(const Facts& changes)
{
    return !changes.empty() && changes.front().mKind == Fact::Kind::eCarries ? "can't get to the rock" : "can't get where it is done from";
}

} // namespace Bridge
} // namespace Bot
