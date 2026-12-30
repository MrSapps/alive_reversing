#include "WorldView.hpp"
#include "WorldViewPlaces.hpp"
#include "World.hpp"
#include <algorithm>
#include <numeric>

// The Glukkons of the path, the locks that listen to one, and the Sligs that do what one says, as the game has them.
namespace BotCore {

using State = Bot::GlukkonAt::State;

static const Bot::GlukkonAt* GlukkonNow(const Bot::World& world, u32 id)
{
    const auto it = std::find_if(world.mGlukkons.begin(), world.mGlukkons.end(), [id](const Bot::GlukkonAt& at) { return at.mId == id; });
    return it == world.mGlukkons.end() ? nullptr : &*it;
}

static bool IsIn(const Bot::GlukkonAt& at)
{
    return at.mState == State::eThere || at.mState == State::eComes;
}

s32 GlukkonsHere::ScreenOf(u32 id) const
{
    const auto it = std::find_if(mAll.begin(), mAll.end(), [id](const Glukkon& glukkon) { return glukkon.mId == id; });
    return it == mAll.end() ? -1 : it->mScreen;
}

Guid GlukkonsHere::ObjectOf(u32 id) const
{
    const auto it = std::find_if(mAll.begin(), mAll.end(), [id](const Glukkon& glukkon) { return glukkon.mId == id; });
    return it == mAll.end() ? Guid{} : it->mObject;
}

std::vector<s32> GlukkonsHere::Floors(const Bot::NavGraph& map)
{
    std::vector<s32> of(map.Nodes().size());
    std::iota(of.begin(), of.end(), 0);
    const auto first = [&of](s32 cell) {
        while (of[static_cast<std::size_t>(cell)] != cell)
        {
            cell = of[static_cast<std::size_t>(cell)] = of[static_cast<std::size_t>(of[static_cast<std::size_t>(cell)])];
        }
        return cell;
    };
    for (const Bot::NavEdge& edge : map.Edges())
    {
        if (map.IsAStep(edge))
        {
            const s32 a = first(edge.mFrom);
            const s32 b = first(edge.mTo);
            of[static_cast<std::size_t>(std::max(a, b))] = std::min(a, b);
        }
    }
    std::vector<s32> names(of.size());
    for (std::size_t i = 0; i < of.size(); i++)
    {
        names[i] = first(static_cast<s32>(i)) + 1;
    }
    return names;
}

bool GlukkonsHere::HoldsOne(const Bot::World& world)
{
    return std::any_of(world.mGlukkons.begin(), world.mGlukkons.end(), [](const Bot::GlukkonAt& at) { return at.mDriven; });
}

bool GlukkonsHere::IsAbout(const Bot::World& world, const Fact& fact)
{
    switch (KindOf(fact))
    {
        case FactKind::eWaitsForAWord:
        case FactKind::eComesBy:
        case FactKind::eRidesWith:
            return IsOfASlig(fact);
        case FactKind::eHolds:
        case FactKind::eDead:
        case FactKind::eAt:
        case FactKind::eStandsOn:
        case FactKind::eOnFloorOf:
            return GlukkonNow(world, IdOf(fact)) != nullptr;
        default:
            return false;
    }
}

// The Slig fires by a Glukkon's word, no kennel that is set going has another Slog to let out, and one at the most is left that comes along its floor
static bool LiveLastShots(const Bot::World& world, const Bot::SligAt& slig)
{
    for (std::size_t i = 0; i < world.mSlogSpawners.size(); i++)
    {
        if (world.Switch(world.mSlogSpawners[i][2], true) != 0 && !world.mSlogSpawnersSpent[i])
        {
            return false;
        }
    }
    const s32 step = Bot::NavGraph::GridStep(slig.mHalf);
    return slig.mFiresOnAWord && std::count_if(world.mSlogs.begin(), world.mSlogs.end(), [&](const Bot::SlogAt& slog) { return !slog.mAsleep && slog.mHalf == slig.mHalf && std::abs(slog.mY - slig.mY) <= step; }) <= 1;
}

// Of a Slig that hears a Glukkon: it waits for its next word, and what "do it" would have it do then
static bool LiveListener(const Bot::World& world, const Fact& fact)
{
    const auto slig = std::find_if(world.mSligs.begin(), world.mSligs.end(), [&fact](const Bot::SligAt& s) { return s.mId == IdOf(fact); });
    if (slig != world.mSligs.end() && fact == FiresAtTheLast(IdOf(fact)))
    {
        return LiveLastShots(world, *slig);
    }
    if (slig == world.mSligs.end() || !slig->mAwaitsAWord)
    {
        return false;
    }
    if (KindOf(fact) == FactKind::eComesBy)
    {
        const Bot::Entity* lever = EntityOf(world, Bot::EntityKind::eLever, static_cast<u32>(fact.mValue));
        return lever && lever->mGuid == slig->mLeverOnDoIt;
    }
    return KindOf(fact) != FactKind::eRidesWith || slig->mSendsItsLift;
}

bool GlukkonsHere::Live(const Bot::World& world, const Bot::NavGraph& map, const Fact& fact)
{
    const Bot::GlukkonAt* at = IsOfASlig(fact) && KindOf(fact) != FactKind::eAt && KindOf(fact) != FactKind::eOnFloorOf ? nullptr : GlukkonNow(world, IdOf(fact));
    if (!at)
    {
        return LiveListener(world, fact);
    }
    const Cell cell = at->mState == State::eThere ? map.NodeAt(at->mX, at->mY, at->mHalf) : -1;
    switch (KindOf(fact))
    {
        case FactKind::eHolds:
            // (held: up to a key; let go: dead, or the pad is another's. The shake under a chant is neither)
            return fact.mValue != 0 ? at->mTakesKeys : !(at->mDriven && at->mState == State::eThere);
        case FactKind::eDead:
            return IsIn(*at) == (fact.mValue == 0);
        case FactKind::eAt:
            return cell >= 0 && cell == fact.mValue - 1;
        case FactKind::eStandsOn:
            return cell >= 0 && Floors(map)[static_cast<std::size_t>(cell)] == fact.mValue;
        default:
        {
            // (on the floor of a cell, or in the air: SligFalls)
            const std::vector<s32> floors = cell >= 0 && fact.mValue > 0 ? Floors(map) : std::vector<s32>();
            return floors.empty() ? at->mState == State::eThere && cell < 0 && fact.mValue == 0 : floors[static_cast<std::size_t>(cell)] == floors[static_cast<std::size_t>(fact.mValue - 1)];
        }
    }
}

static VoiceLock LockOf(const Bot::World& world, const Bot::NavGraph& map, const Bot::Entity& e)
{
    VoiceLock lock;
    lock.mSets.mId = e.mId;
    lock.mSets.mKind = Lever::Kind::eLock;
    lock.mSets.mSwitch = e.mSwitch;
    lock.mSets.mValueAfterPull = 1 - world.Switch(e.mSwitch, true); // (GlukkonSwitch::VUpdate: it is turned the other way)
    lock.mSets.mX = e.CentreX();
    lock.mSets.mY = e.mY1;
    lock.mSets.mHangs = HangingOn(world, map, e.mSwitch);
    lock.mSets.mFollow = FollowsBy(world, e.mSwitch);
    for (std::size_t i = 0; i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& node = map.Nodes()[i];
        if (!node.mRide && node.StandsUp() && Inside(e, node))
        {
            lock.mSets.mStands.push_back({static_cast<Cell>(i), false});
        }
    }
    lock.mPutAt = e.mInputs[0] == 0 && e.mInputs[1] == 0 ? -1 : CellNear(map, e.mInputs[0], e.mInputs[1], e.mHalf);
    return lock;
}

void WorldView::NoteGlukkons(const Bot::World& world)
{
    mGlukkons.mFloors = world.mGlukkons.empty() ? std::vector<s32>() : GlukkonsHere::Floors(mMap);
    for (const Bot::GlukkonAt& at : world.mGlukkons)
    {
        const Bot::Entity* e = EntityOf(world, Bot::EntityKind::eGlukkon, at.mId);
        Glukkon glukkon;
        glukkon.mId = at.mId;
        glukkon.mGuid = e ? e->mGuid : Guid{};
        glukkon.mObject = at.mGuid;
        glukkon.mCell = CellNear(mMap, at.mX, at.mY, at.mHalf);
        glukkon.mScreen = mMap.CameraOf(at.mX, at.mY);
        glukkon.mThere = IsIn(at);
        glukkon.mSeen = at.mState == State::eThere && at.mGuid.IsValid();
        glukkon.mHeld = at.mDriven && at.mState == State::eThere;
        glukkon.mCalledBy = at.mCalledBy;
        glukkon.mComesBack = at.mComesBack;
        glukkon.mHelp = at.mHelp;
        glukkon.mHelpFollows = at.mHelp == 0 ? Facts() : FollowsBy(world, at.mHelp);
        glukkon.mFilm = at.mFilm;
        Put(Holds(at.mId).mKey, glukkon.mHeld ? 1 : 0);
        Put(ItIsThere(at.mId).mKey, IsIn(at) ? 0 : 1);
        Put(At(Who::Glukkon(at.mId), 0).mKey, at.mState == State::eThere ? mMap.NodeAt(at.mX, at.mY, at.mHalf) + 1 : 0);
        Put(GlukkonOn(at.mId, 0).mKey, mGlukkons.FloorOf(glukkon.mCell));
        at.mState != State::eGone ? mGlukkons.mAll.push_back(glukkon) : void();
    }
    for (const Sligger& slig : world.mGlukkons.empty() ? std::vector<Sligger>() : mSligs)
    {
        Put(SligOnFloorOf(slig.mId, 0).mKey, mGlukkons.FloorOf(slig.mFloorCell));
    }
    for (const Bot::Entity& e : world.mEntities)
    {
        if (e.mKind == Bot::EntityKind::eVoiceLock && !world.mGlukkons.empty())
        {
            mGlukkons.mLocks.push_back(LockOf(world, mMap, e));
            for (const u32 thing : mGlukkons.mLocks.back().mSets.mHangs)
            {
                mHangSwitch[thing] = e.mSwitch;
            }
        }
    }
}

} // namespace BotCore
