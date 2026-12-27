#include "View.hpp"
#include "ViewPlaces.hpp"
#include "../Bot/World.hpp"
#include "../Bot/World/GameSide.hpp"
#include <algorithm>
#include <cstdlib>

// The Mudokons that sing (AO's ring and lift Mudokons): what each does once it has heard its code said back. And those that are called together.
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
void View::NoteSinger(const Bot::World& world, const Bot::NavGraph& map, const Bot::Entity& e)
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

// Those that are there still, by the screen each is on (in the order of the screens)
void View::NoteRingTargets(const Bot::World& world)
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
std::vector<Cell> View::ScreenCells(u32 thing) const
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

// The Fleeches and Scrabs behind a gate that opens with the switch: they come out at him, or go for each other, and are where he wants to be no more
static std::vector<u32> LetOutBy(const Bot::World& world, const Bot::NavGraph& map, s32 switchId)
{
    std::vector<u32> out;
    for (const Bot::NavFeature& gate : map.Input().mFeatures)
    {
        const bool opens = gate.mKind == Bot::FeatureKind::eBarrier && gate.mSolid && switchId > 1 && gate.mSwitch == switchId && world.Switch(switchId, true) == (gate.mStartClosed ? 0 : 1);
        for (const Bot::Entity& e : opens ? world.mEntities : std::vector<Bot::Entity>())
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

// The other switch a lock with a spirit turns as it breaks, with what hangs on that and what follows it; and who comes out through the gate it opens
void AddWhatItTurnsToo(const Bot::World& world, const Bot::NavGraph& map, s32 switchId, Lever& lever)
{
    const std::vector<u32> hangs = HangingOn(world, map, switchId);
    const Facts follow = FollowsBy(world, switchId);
    lever.mHangs.insert(lever.mHangs.end(), hangs.begin(), hangs.end());
    lever.mFollow.insert(lever.mFollow.end(), switchId > 1 ? 1 : 0, SwitchIs(switchId, 1 - world.Switch(switchId, true)));
    lever.mFollow.insert(lever.mFollow.end(), follow.begin(), follow.end());
    lever.mLetsOut = LetOutBy(world, map, lever.mSwitch);
}

std::vector<std::vector<u32>> View::Crews() const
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
