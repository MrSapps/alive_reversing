#include "View.hpp"
#include "ViewPlaces.hpp"
#include "../Bot/World.hpp"
#include <algorithm>
#include <iterator>

// The Scrabs, the Slogs and the Paramites of the path. Where each is and whether it is after somebody the game says; what it sees and how it runs is nobody's to reckon.
namespace BotCore {

static const Bot::ScrabAt* ScrabNow(const Bot::World& world, u32 id)
{
    const auto it = std::find_if(world.mScrabs.begin(), world.mScrabs.end(), [id](const Bot::ScrabAt& scrab) { return scrab.mId == id; });
    return it == world.mScrabs.end() ? nullptr : &*it;
}

static const Bot::ParamiteAt* ParamiteNow(const Bot::World& world, u32 id)
{
    const auto it = std::find_if(world.mParamites.begin(), world.mParamites.end(), [id](const Bot::ParamiteAt& paramite) { return paramite.mId == id; });
    return it == world.mParamites.end() ? nullptr : &*it;
}

// (one that is dead, or that the game has not made, is after nobody)
static bool HuntsNow(const Bot::World& world, const Bot::Entity& hunter)
{
    if (hunter.mKind == Bot::EntityKind::eScrab)
    {
        const Bot::ScrabAt* scrab = ScrabNow(world, hunter.mId);
        return scrab && scrab->mChasing;
    }
    if (hunter.mKind == Bot::EntityKind::eParamite)
    {
        const Bot::ParamiteAt* paramite = ParamiteNow(world, hunter.mId);
        return paramite && paramite->mChasing;
    }
    return hunter.mLive && !hunter.mGone && hunter.mAfterHim;
}

// The cell it is in, else the nearest of its level on its screen: one that waits beyond the last cell of a floor, at the screen's edge, hunts all the same
static Cell CellOfHunter(const Bot::NavGraph& map, s32 x, s32 y, bool half)
{
    const std::vector<Bot::NavNode>& nodes = map.Nodes();
    Cell best = map.NodeAt(x, y, half);
    for (std::size_t i = 0; map.NodeAt(x, y, half) < 0 && i < nodes.size(); i++)
    {
        const Bot::NavNode& n = nodes[i];
        const bool there = !n.mRide && n.mHalf == half && std::abs(n.mY - y) < Bot::NavGraph::GridStep(half) && map.CameraOf(n.mX, n.mY) == map.CameraOf(x, y);
        if (there && (best < 0 || std::abs(n.mX - x) < std::abs(nodes[static_cast<std::size_t>(best)].mX - x)))
        {
            best = static_cast<Cell>(i);
        }
    }
    // (none on its level: it hangs over a floor, in its web, and comes down on to the cell under it)
    for (std::size_t i = 0; best < 0 && i < nodes.size(); i++)
    {
        const Bot::NavNode& n = nodes[i];
        best = !n.mRide && n.mHalf == half && n.mY > y && std::abs(n.mX - x) * 2 <= Bot::NavGraph::GridStep(half) && n.mY - y < map.Input().mCamH / 2 ? static_cast<Cell>(i) : best;
    }
    return best;
}

bool View::LiveHunter(const Bot::World& world, const Fact& fact)
{
    if (fact == Eats(IdOf(fact)))
    {
        const Bot::ParamiteAt* paramite = ParamiteNow(world, IdOf(fact));
        return paramite && paramite->mEating;
    }
    const Bot::Entity* hunter = nullptr;
    for (const Bot::EntityKind kind : {Bot::EntityKind::eScrab, Bot::EntityKind::eSlog, Bot::EntityKind::eParamite})
    {
        hunter = hunter ? hunter : EntityOf(world, kind, IdOf(fact));
    }
    return fact == Heels(IdOf(fact)) ? hunter && hunter->mHeels : (hunter && HuntsNow(world, *hunter)) == (fact.mValue != 0);
}

// Where the game has it now is a cell of the platform of the lift at that stop
bool View::HunterOnALift(const Bot::World& world, const Bot::NavGraph& map, const Fact& fact)
{
    const Bot::ScrabAt* scrab = ScrabNow(world, IdOf(fact));
    const Bot::Entity* slog = EntityOf(world, Bot::EntityKind::eSlog, IdOf(fact));
    const Cell cell = scrab ? map.NodeAt(scrab->mX, scrab->mY, scrab->mHalf) : slog && slog->mLive ? map.NodeAt(slog->mLiveX, slog->mLiveY, slog->mHalf) : -1;
    return cell >= 0 && map.Nodes()[static_cast<std::size_t>(cell)].mLiftStop == fact.mValue - kOnALift;
}

s32 View::ScreenOfCreature(const Guid& creature) const
{
    const auto slig = std::find_if(mSligs.begin(), mSligs.end(), [&creature](const Sligger& s) { return s.mAlive && s.mGuid == creature; });
    const auto hunter = std::find_if(mHunters.begin(), mHunters.end(), [&creature](const Hunter& h) { return h.mCell >= 0 && h.mGuid == creature; });
    if (hunter == mHunters.end())
    {
        return slig == mSligs.end() ? -1 : slig->mCamera;
    }
    return ScreenOfCell(hunter->mCell);
}

// A foot switch with rocks that fall to one side of it (in one game the path's things hold them, in the other a list of their own)
void View::NotePlates(const Bot::World& world)
{
    std::vector<Bot::Entity> plates = world.mAoPlates;
    std::copy_if(world.mEntities.begin(), world.mEntities.end(), std::back_inserter(plates), [](const Bot::Entity& e) { return e.mKind == Bot::EntityKind::eFootSwitch; });
    for (const Bot::Entity& plate : plates)
    {
        s32 side = 0; // of the rocks: left -1, right 1
        bool oneSide = plate.mSwitch > 1 && !plate.mGone;
        for (const Bot::Entity& e : world.mEntities)
        {
            if (e.mKind == Bot::EntityKind::eDropper && !e.mGone && e.mSwitch == plate.mSwitch && e.mHalf == plate.mHalf)
            {
                const s32 its = e.CentreX() < plate.CentreX() ? -1 : 1;
                oneSide = oneSide && (side == 0 || side == its);
                side = its;
            }
        }
        const s32 step = side * Bot::NavGraph::GridStep(plate.mHalf);
        const auto cell = [&](s32 off) { return mMap.NodeAt(plate.CentreX() + off, plate.mY2, plate.mHalf, 2 * std::abs(step)); }; // (its box reaches under the floor)
        const Plate found{plate.mSwitch, cell(step), cell(0), cell(-step)};
        if (oneSide && side != 0 && found.mBefore >= 0 && found.mOn >= 0 && found.mBeyond >= 0)
        {
            mPlates.push_back(found);
        }
    }
}

void View::NoteHunters(const Bot::World& world)
{
    for (const Bot::Entity& e : world.mEntities)
    {
        const bool eatsMeat = e.mKind == Bot::EntityKind::eParamite;
        if (e.mKind != Bot::EntityKind::eScrab && e.mKind != Bot::EntityKind::eSlog && !eatsMeat)
        {
            continue;
        }
        Put(Dead(e.mId).mKey, e.mGone ? 1 : 0); // (a shot's proof)
        if (e.mGone)
        {
            continue;
        }
        const Bot::ScrabAt* scrab = ScrabNow(world, e.mId);
        Hunter hunter;
        hunter.mId = e.mId;
        hunter.mGuid = e.mGuid;
        hunter.mCell = scrab ? mMap.NodeAt(scrab->mX, scrab->mY, scrab->mHalf) : e.mLive && e.mLiveY != 0 ? CellOfHunter(mMap, e.mLiveX, e.mLiveY, e.mHalf) : CellOfHunter(mMap, (e.mX1 + e.mX2) / 2, e.mY2, e.mHalf);
        if (const Bot::ParamiteAt* paramite = eatsMeat ? ParamiteNow(world, e.mId) : nullptr)
        {
            hunter.mCell = CellOfHunter(mMap, paramite->mX, paramite->mY, paramite->mHalf);
        }
        hunter.mEatsMeat = eatsMeat;
        hunter.mAsleep = e.mAsleep;
        mHunters.push_back(hunter);
        Put(Hunts(e.mId).mKey, eatsMeat && LiveHunter(world, Eats(e.mId)) ? Eats(e.mId).mValue : HuntsNow(world, e) ? 1 : 0);
    }
}

} // namespace BotCore
