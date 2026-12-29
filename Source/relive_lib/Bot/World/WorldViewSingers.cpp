#include "WorldView.hpp"
#include "WorldViewPlaces.hpp"
#include "World.hpp"
#include "GameSide.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>

// What works without his hand on it: the Mudokons that sing (AO's ring and lift Mudokons), those that turn the wheels, and those that are called together.
namespace BotCore {

// The lever it pulls: the one a step from it (Mudokon::Brain_6_LeverUse looks a cell ahead of where it stands)
static const Bot::Entity* LeverBy(const Bot::World& world, const Bot::Entity& mud)
{
    const s32 step = Bot::NavGraph::GridStep(mud.mHalf);
    for (const Bot::Entity& e : world.mEntities)
    {
        if (e.mKind == Bot::EntityKind::eLever && e.mHalf == mud.mHalf && e.mX1 <= mud.mX2 + step && e.mX2 >= mud.mX1 - step && e.mY1 <= mud.mY2 && e.mY2 >= mud.mY1 - step)
        {
            return &e;
        }
    }
    return nullptr;
}

// (Entity::mInputs[0] of it: 0 it pulls the lever by it, 1 it gives the ring, 2 it brings down the lift whose number is mInputs[1])
void WorldView::NoteSinger(const Bot::World& world, const Bot::NavGraph& map, const Bot::Entity& e)
{
    Lever singer;
    singer.mId = e.mId;
    singer.mKind = Lever::Kind::eSinger;
    singer.mX = e.CentreX();
    singer.mNotes = e.mSay;
    singer.mStands = OnTheScreenOf(map, e);
    for (Lever::Stand& stand : singer.mStands)
    {
        stand.mFaceLeft = e.mOp == 0; // (a hello counts face to face: he looks the other way than it does, Mudokon::Brain_2_SingSequenceIdle)
    }
    singer.mGivesRing = e.mInputs[0] == 1;
    const Bot::Entity* lever = e.mInputs[0] == 0 ? LeverBy(world, e) : nullptr;
    if (lever)
    {
        singer.mSwitch = lever->mSwitch;
        singer.mValueAfterPull = lever->mOp == 0 ? 1 : lever->mOp == 1 ? 0 : 1 - world.Switch(lever->mSwitch, true);
        singer.mHangs = HangingOn(world, map, lever->mSwitch);
    }
    for (const Bot::NavFeature& stop : map.Input().mFeatures)
    {
        if (e.mInputs[0] == 2 && stop.mKind == Bot::FeatureKind::eLiftStop && stop.mB == e.mInputs[1])
        {
            singer.mHangs.push_back(NumberOfGuid(stop.mGuid));
        }
    }
    for (const u32 thing : singer.mHangs)
    {
        mHangSwitch[thing] = singer.mSwitch;
    }
    mLevers.push_back(singer);
}

// What is set by stepping on it and by no key: the plates and the invisible zones of the path (Exoddus: Oddysee's plates are kept apart, WorldView::NotePlates)
static Lever StepOf(const Bot::World& world, const Bot::NavGraph& map, const Bot::Entity& e)
{
    Lever step;
    step.mId = e.mId;
    step.mKind = Lever::Kind::eStep;
    step.mSwitch = e.mSwitch;
    step.mX = e.CentreX();
    step.mY = e.mY1;
    step.mValueAfterPull = e.mOp == 0 ? 1 : e.mOp == 1 ? 0 : 1 - world.Switch(e.mSwitch, true);
    step.mByAnyone = e.mKind == Bot::EntityKind::eFootSwitch && e.mInputs[0] != 0;
    const bool anyScale = e.mKind == Bot::EntityKind::eSwitchZone && e.mInputs[0] != 0;
    // (a plate asks who stands on it with its own box, which the map has: the level's rectangle may end a pixel over the floor)
    const std::vector<Bot::NavFeature>& features = map.Input().mFeatures;
    const auto own = std::find_if(features.begin(), features.end(), [&e](const Bot::NavFeature& f) { return f.mKind == Bot::FeatureKind::ePlate && f.mGuid == e.mGuid; });
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        const bool onIt = own != features.end() ? map.OnPlate(*own, n.mX, n) : Inside(e, n) && (anyScale || n.mHalf == e.mHalf);
        if (!n.mRide && onIt)
        {
            step.mStands.push_back({static_cast<Cell>(i), false});
        }
    }
    step.mHangs = HangingOn(world, map, e.mSwitch);
    step.mFollow = FollowsBy(world, e.mSwitch);
    return step;
}

void WorldView::NoteSteps(const Bot::World& world)
{
    for (const Bot::Entity& e : world.mEntities)
    {
        const bool steps = (e.mKind == Bot::EntityKind::eFootSwitch || e.mKind == Bot::EntityKind::eSwitchZone) && e.mSwitch > 1;
        const Lever step = steps ? StepOf(world, mMap, e) : Lever();
        mSteps.insert(mSteps.end(), step.mStands.empty() ? 0 : 1, step);
    }
}

// Those that are there still, by the screen each is on (in the order of the screens)
void WorldView::NoteRingTargets(const Bot::World& world)
{
    for (const Bot::Entity& e : world.mEntities)
    {
        if (CanBeBlownUp(e) && !e.mGone) // (the game's VTakeDamage of each: Mine, UXB, MovingBomb, SecurityClaw)
        {
            mRingTargets.push_back({e.mId, NumberOfGuid(e.mGuid), static_cast<u32>(mMap.CameraOf(e.CentreX(), e.mY1))});
        }
    }
    for (const Sligger& slig : mSligs) // (and Slig: a Slig on the screen the ring is let go on)
    {
        if (slig.mAlive && !slig.mHeld && slig.mCamera >= 0)
        {
            mRingTargets.push_back({slig.mId, slig.StopperKey(), static_cast<u32>(slig.mCamera)});
        }
    }
    std::stable_sort(mRingTargets.begin(), mRingTargets.end(), [](const RingTarget& a, const RingTarget& b) { return a.mScreen < b.mScreen; });
}

// The cells of the screen of a thing the ring blows up (none: it is no such thing)
std::vector<Cell> WorldView::ScreenCells(u32 thing) const
{
    std::vector<Cell> cells;
    const auto of = std::find_if(mRingTargets.begin(), mRingTargets.end(), [thing](const RingTarget& t) { return t.mId == thing; });
    if (of == mRingTargets.end())
    {
        return cells;
    }
    const u32 screen = of->mScreen;
    for (std::size_t i = 0; i < mMap.Nodes().size(); i++)
    {
        const Bot::NavNode& n = mMap.Nodes()[i];
        if (!n.mRide && !n.mLow && static_cast<u32>(mMap.CameraOf(n.mX, n.mY)) == screen)
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

// What a timer turns the other way after a lever's switch (TimerTrigger toggles its outputs), of the switches no lever turns itself (HangingOn has what
// hangs on those)
Facts FollowsBy(const Bot::World& world, s32 input)
{
    Facts follow;
    for (const Bot::Entity& timer : world.mEntities)
    {
        const bool turned = std::any_of(world.mEntities.begin(), world.mEntities.end(), [&timer](const Bot::Entity& lever) { return lever.mKind == Bot::EntityKind::eLever && lever.mSwitch == timer.mSwitch; });
        if (timer.mKind == Bot::EntityKind::eSwitchLogic && timer.mHoldOnly && timer.mInputs[0] == input && !turned)
        {
            follow.push_back(SwitchIs(timer.mSwitch, 1 - world.Switch(timer.mSwitch, true)));
        }
    }
    return follow;
}

static const s32 kFloorOfAGate = 60; // search: a gate and who waits behind it are on floors no further apart than this

// The Fleeches and Scrabs on the floor of a gate the switch turns. Behind it when it opens: they come out at him, or go for each other, and are where he wants to be no more. When it
// shuts they are kept to the side they are on then; which side that is the game says
static std::vector<u32> ByTheGateOf(const Bot::World& world, const Bot::NavGraph& map, s32 switchId, bool opens)
{
    std::vector<u32> out;
    for (const Bot::NavFeature& gate : map.Input().mFeatures)
    {
        const bool shutNow = world.Switch(switchId, true) == (gate.mStartClosed ? 0 : 1);
        const bool turns = gate.mKind == Bot::FeatureKind::eBarrier && gate.mSolid && switchId > 1 && gate.mSwitch == switchId && shutNow == opens;
        for (const Bot::Entity& e : turns ? world.mEntities : std::vector<Bot::Entity>())
        {
            const bool behind = (e.mKind == Bot::EntityKind::eFleech || (world.mBeastsAreTaken && e.mKind == Bot::EntityKind::eScrab)) && !e.mGone && e.mHalf == gate.mHalf && std::abs(e.mY2 - gate.mY2) <= kFloorOfAGate && std::abs(e.CentreX() - (gate.mX1 + gate.mX2) / 2) <= map.Input().mCamW;
            if (behind && std::find(out.begin(), out.end(), NumberOfGuid(e.mGuid)) == out.end())
            {
                out.push_back(NumberOfGuid(e.mGuid));
            }
        }
    }
    return out;
}

// (there may be several: in Mudanchee's vault, path 4, a Scrab stands between the gates of two levers)
std::vector<std::pair<s32, bool>> WorldView::GatesOfHunter(u32 hunter) const
{
    std::vector<std::pair<s32, bool>> gates;
    for (const Lever& lever : mLevers)
    {
        const auto has = [hunter](const std::vector<u32>& all) { return std::find(all.begin(), all.end(), hunter) != all.end(); };
        const std::pair<s32, bool> gate{lever.mSwitch, IsTrue(SwitchIs(lever.mSwitch, 1))};
        if ((has(lever.mLetsOut) || has(lever.mShutsIn)) && std::find(gates.begin(), gates.end(), gate) == gates.end())
        {
            gates.push_back(gate);
        }
    }
    return gates;
}

// The other switch a lock with a spirit turns as it breaks, with what hangs on that and what follows it; and who comes out through the gate it opens
void AddWhatItTurnsToo(const Bot::World& world, const Bot::NavGraph& map, s32 switchId, Lever& lever)
{
    const std::vector<u32> hangs = HangingOn(world, map, switchId);
    const Facts follow = FollowsBy(world, switchId);
    lever.mHangs.insert(lever.mHangs.end(), hangs.begin(), hangs.end());
    lever.mFollow.insert(lever.mFollow.end(), switchId > 1 ? 1 : 0, SwitchIs(switchId, 1 - world.Switch(switchId, true)));
    lever.mFollow.insert(lever.mFollow.end(), follow.begin(), follow.end());
    lever.mLetsOut = ByTheGateOf(world, map, lever.mSwitch, true);
    lever.mShutsIn = ByTheGateOf(world, map, lever.mSwitch, false);
    for (const Bot::NavFeature& gate : map.Input().mFeatures) // (and by the gates a timer turns after it)
    {
        const bool follows = std::any_of(lever.mFollow.begin(), lever.mFollow.end(), [&gate](const Fact& other) { return other.mKey == SwitchIs(gate.mSwitch, 0).mKey; });
        const std::vector<u32> also = follows ? ByTheGateOf(world, map, gate.mSwitch, false) : std::vector<u32>();
        std::copy_if(also.begin(), also.end(), std::back_inserter(lever.mShutsIn), [&lever](u32 hunter) { return std::find(lever.mShutsIn.begin(), lever.mShutsIn.end(), hunter) == lever.mShutsIn.end(); });
    }
}

// What sets a switch once all of its inputs are on
void WorldView::NoteWorks(const Bot::World& world)
{
    for (const Bot::Entity& logic : world.mEntities)
    {
        Works works;
        works.mSwitch = logic.mSwitch;
        s32 inputs = 0;
        for (const s32 input : logic.mInputs)
        {
            inputs += input > 1 ? 1 : 0;
            const auto wheel = std::find_if(mLevers.begin(), mLevers.end(), [input](const Lever& lever) { return lever.mKind == Lever::Kind::eWheel && lever.mSwitch == input; });
            if (input > 1 && wheel != mLevers.end())
            {
                works.mWheels.push_back(wheel->mId);
                works.mAtOnce = works.mAtOnce || logic.mWithin > 0 || EntityOf(world, Bot::EntityKind::eWorkWheel, wheel->mId)->mHoldOnly; // (a controller puts the early ones back)
            }
            works.mInputs.insert(works.mInputs.end(), input > 1 ? 1 : 0, input);
        }
        if (logic.mKind == Bot::EntityKind::eSwitchLogic && !logic.mHoldOnly && inputs > 0)
        {
            works.mHangs = HangingOn(world, mMap, works.mSwitch);
            mWorks.push_back(works);
        }
    }
    NoteWhoTurns(world);
}

// A wheel sets its switch in each frame that somebody turns it (the game: WorkWheel::VUpdate), so who has been set to one holds it for as long as it takes the others
void WorldView::NoteWhoTurns(const Bot::World& world)
{
    for (const Lever& wheel : mLevers)
    {
        wheel.mKind == Lever::Kind::eWheel ? Put(Turned(wheel.mId).mKey, LiveMudokon(world, mMap, Turned(wheel.mId)) ? 1 : 0) : void();
    }
}

// Some wheels that are not done yet want every Mudokon that is left: when one of them dies there is no way on
bool WorldView::NeedsEveryMudokon() const
{
    const std::size_t left = static_cast<std::size_t>(std::count_if(mMuds.begin(), mMuds.end(), [](const Mudokon& mud) { return mud.mAlive && !mud.mRescuedNow; }));
    return left > 0 && std::any_of(mWorks.begin(), mWorks.end(), [&](const Works& works) { return works.mAtOnce && !IsTrue(SwitchIs(works.mSwitch, 1)) && works.mWheels.size() == left + 1; });
}

std::vector<std::vector<u32>> WorldView::Crews() const
{
    std::map<s32, std::vector<u32>> byScreen;
    for (const Mudokon& mud : mMuds)
    {
        if (mud.mAlive && !mud.mRescuedNow && mud.mTakesOrders)
        {
            byScreen[mud.mHomeScreen].push_back(mud.mId);
        }
    }
    std::vector<std::vector<u32>> crews;
    for (const auto& [screen, crew] : byScreen)
    {
        if (crew.size() > 1 && crew.size() <= static_cast<std::size_t>(Bot::GameSide::Now().FollowAtOnce()))
        {
            crews.push_back(crew);
        }
    }
    return crews;
}

} // namespace BotCore
