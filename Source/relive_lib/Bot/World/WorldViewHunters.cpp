#include "WorldView.hpp"
#include "ThrowFacts.hpp"
#include "WorldViewPlaces.hpp"
#include "World.hpp"
#include <algorithm>
#include <map>
#include <iterator>

// The Scrabs, the Slogs, the Paramites and the Fleeches of the path. Where each is and whether it is after somebody the game says; what it sees and how it runs is nobody's to reckon.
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
Cell CellNear(const Bot::NavGraph& map, s32 x, s32 y, bool half)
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

bool WorldView::LiveHunter(const Bot::World& world, const Fact& fact)
{
    if (fact == Eats(IdOf(fact)))
    {
        const auto eats = [&fact](const Bot::Entity& e) { return e.mKind == Bot::EntityKind::eSlog && e.mLive && e.mEats && (IdOf(fact) == kAnyHunter || e.mId == IdOf(fact)); };
        const Bot::ParamiteAt* paramite = ParamiteNow(world, IdOf(fact));
        return (paramite && paramite->mEating) || std::any_of(world.mEntities.begin(), world.mEntities.end(), eats);
    }
    const Bot::Entity* hunter = nullptr;
    for (const Bot::EntityKind kind : {Bot::EntityKind::eScrab, Bot::EntityKind::eSlog, Bot::EntityKind::eParamite, Bot::EntityKind::eFleech})
    {
        hunter = hunter ? hunter : EntityOf(world, kind, IdOf(fact));
    }
    return fact == Heels(IdOf(fact)) ? hunter && hunter->mHeels : (hunter && HuntsNow(world, *hunter)) == (fact.mValue != 0);
}

// Where the game has it now is a cell of the platform of the lift at that stop
bool WorldView::HunterOnALift(const Bot::World& world, const Bot::NavGraph& map, const Fact& fact)
{
    const Bot::ScrabAt* scrab = ScrabNow(world, IdOf(fact));
    const Bot::Entity* slog = EntityOf(world, Bot::EntityKind::eSlog, IdOf(fact));
    const Cell cell = scrab ? map.NodeAt(scrab->mX, scrab->mY, scrab->mHalf) : slog && slog->mLive ? map.NodeAt(slog->mLiveX, slog->mLiveY, slog->mHalf) : -1;
    return cell >= 0 && map.Nodes()[static_cast<std::size_t>(cell)].mLiftStop == fact.mValue - kOnALift;
}

s32 WorldView::ScreenOfCreature(const Guid& creature) const
{
    const auto slig = std::find_if(mSligs.begin(), mSligs.end(), [&creature](const Sligger& s) { return s.mAlive && s.mGuid == creature; });
    const auto hunter = std::find_if(mHunters.begin(), mHunters.end(), [&creature](const Hunter& h) { return h.mCell >= 0 && h.mGuid == creature; });
    if (hunter == mHunters.end())
    {
        return slig == mSligs.end() ? -1 : slig->mCamera;
    }
    return ScreenOfCell(hunter->mCell);
}

// A ball rolls no more: it lies in its hole (the game's state of it while there is an object of it), else its own switch is on
bool WorldView::BallLies(const Bot::World& world, const Bot::Entity& ball)
{
    return ball.mLive ? ball.mState == 1 : world.Switch(ball.mSwitch, true) != 0;
}

// A foot switch with rocks that fall to one side of it, or with a ball on one side that it lets go (in one game the path's things hold them, in the other a
// list of their own)
void WorldView::NotePlates(const Bot::World& world)
{
    std::vector<Bot::Entity> plates = world.mAoPlates;
    std::copy_if(world.mEntities.begin(), world.mEntities.end(), std::back_inserter(plates), [](const Bot::Entity& e) { return e.mKind == Bot::EntityKind::eFootSwitch; });
    for (const Bot::Entity& plate : plates)
    {
        s32 side = 0; // of the rocks: left -1, right 1
        bool oneSide = plate.mSwitch > 1 && !plate.mGone;
        Plate found;
        for (const Bot::Entity& e : world.mEntities)
        {
            // (a ball's mInputs[1]: the switch that lets it go in the end, its stopper's where it has one)
            const bool ball = e.mKind == Bot::EntityKind::eRollingBall && e.mInputs[1] == plate.mSwitch && e.mSwitch > 1;
            if ((ball || (e.mKind == Bot::EntityKind::eDropper && e.mSwitch == plate.mSwitch)) && !e.mGone && e.mHalf == plate.mHalf)
            {
                const s32 its = e.CentreX() < plate.CentreX() ? -1 : 1;
                oneSide = oneSide && (side == 0 || side == its);
                side = its;
            }
            if (ball)
            {
                found.mBall = e.mId;
                Put(Dead(e.mId).mKey, BallLies(world, e) ? 1 : 0);
                const auto hole = std::find_if(world.mEntities.begin(), world.mEntities.end(), [&e](const Bot::Entity& h) { return h.mKind == Bot::EntityKind::eBeeHole && h.mSwitch == e.mSwitch; });
                found.mPlugs = hole != world.mEntities.end() ? NumberOfGuid(hole->mGuid) : 0; // (the world gives a hole its ball's switch only where the ball's data has it end there)
            }
        }
        const s32 step = side * Bot::NavGraph::GridStep(plate.mHalf);
        const auto cell = [&](s32 off) { return mMap.NodeAt(plate.CentreX() + off, plate.mY2, plate.mHalf, 2 * std::abs(step)); }; // (its box reaches under the floor)
        found.mSwitch = plate.mSwitch;
        found.mBefore = cell(step);
        found.mOn = cell(0);
        found.mBeyond = cell(-step);
        if (oneSide && side != 0 && found.mBefore >= 0 && found.mOn >= 0 && found.mBeyond >= 0)
        {
            const Bot::NavNode& on = mMap.Nodes()[static_cast<std::size_t>(found.mOn)];
            for (std::size_t i = 0; i < mMap.Nodes().size(); i++)
            {
                const Bot::NavNode& n = mMap.Nodes()[i];
                if (n.mLine == on.mLine && n.mHalf == on.mHalf && (n.mX - on.mX) * side < 0 && ScreenOfCell(static_cast<Cell>(i)) == ScreenOfCell(found.mOn))
                {
                    found.mFrom.push_back(static_cast<Cell>(i));
                }
            }
            mPlates.push_back(found);
        }
    }
}

// The nearest cell of each floor on another level than a creature's own (what lies beyond a hole in its own is a jump away for it), the nearest floor first
// (a Slig is drawn off its screen: on it a Go has him already)
std::vector<Cell> WorldView::Rests(Cell its, Cell in, bool offItsScreen, std::size_t most) const
{
    std::map<std::pair<s32, s32>, std::pair<s32, Cell>> nearest; // the stretch of floor and the row of screens (a lift joins the floors it goes to) -> the frames there, the cell
    const std::vector<s32> framesTo = FramesFrom(in);
    for (std::size_t i = 0; i < framesTo.size(); i++)
    {
        const Cell cell = static_cast<Cell>(i);
        const Bot::NavNode& node = mMap.Nodes()[i];
        const std::pair<s32, s32> stretch = {FloorOf(cell), node.mY / std::max(1, mMap.Input().mCamH)};
        const bool sameLevel = std::abs(node.mY - mMap.Nodes()[static_cast<std::size_t>(its)].mY) < Bot::NavGraph::GridStep(node.mHalf);
        const bool onIts = offItsScreen && ScreenOfCell(cell) == ScreenOfCell(its);
        const s32 frames = sameLevel || node.mRide || onIts ? -1 : framesTo[i];
        if (frames >= 0 && (nearest.count(stretch) == 0 || frames < nearest[stretch].first))
        {
            nearest[stretch] = {frames, cell};
        }
    }
    std::vector<std::pair<s32, Cell>> found;
    std::transform(nearest.begin(), nearest.end(), std::back_inserter(found), [](const auto& at) { return at.second; });
    std::sort(found.begin(), found.end());
    std::vector<Cell> cells;
    for (std::size_t i = 0; i < std::min(found.size(), most); i++)
    {
        cells.push_back(found[i].second);
    }
    return cells;
}

// The cell of a floor a Scrab or a Fleech is on this turn (-1: on none, in the air)
Cell HunterAt(const Bot::World& world, const Bot::NavGraph& map, u32 id)
{
    if (const Bot::ScrabAt* scrab = ScrabNow(world, id))
    {
        return map.NodeAt(scrab->mX, scrab->mY, scrab->mHalf);
    }
    const auto e = std::find_if(world.mEntities.begin(), world.mEntities.end(), [id](const Bot::Entity& entity) { return entity.mId == id && entity.mKind == Bot::EntityKind::eFleech; });
    return e == world.mEntities.end() ? -1 : e->mLive ? map.NodeAt(e->mLiveX, e->mLiveY, e->mHalf) : map.NodeAt(e->CentreX(), e->mY2, e->mHalf);
}

void WorldView::NoteHunters(const Bot::World& world)
{
    NoteSleepers(world);
    for (const Bot::Entity& e : world.mEntities)
    {
        if (e.mKind == Bot::EntityKind::eMine && !e.mGone)
        {
            mMines.push_back({e.mId, e.mGuid, mMap.NodeAt(e.CentreX(), e.mY2, e.mHalf)});
        }
        const bool eatsMeat = e.mKind == Bot::EntityKind::eParamite;
        if (e.mKind != Bot::EntityKind::eScrab && e.mKind != Bot::EntityKind::eSlog && e.mKind != Bot::EntityKind::eFleech && !eatsMeat)
        {
            continue;
        }
        Put(Dead(e.mId).mKey, e.mGone ? 1 : 0); // (a shot's proof)
        if (e.mGone)
        {
            continue;
        }
        if (e.mSpawner)
        {
            mKennels.push_back({e.mId, e.mGuid, CellNear(mMap, e.CentreX(), e.mY2, e.mHalf), e.mMore, e.mInputs[5]}); // packing: its switch, as the reader keeps it
            continue;
        }
        const Bot::ScrabAt* scrab = ScrabNow(world, e.mId);
        Hunter hunter;
        hunter.mId = e.mId;
        hunter.mGuid = e.mGuid;
        hunter.mCell = scrab ? CellNear(mMap, scrab->mX, scrab->mY, scrab->mHalf) : e.mLive && e.mLiveY != 0 ? CellNear(mMap, e.mLiveX, e.mLiveY, e.mHalf) : CellNear(mMap, (e.mX1 + e.mX2) / 2, e.mY2, e.mHalf);
        const Bot::ParamiteAt* paramite = eatsMeat ? ParamiteNow(world, e.mId) : nullptr;
        hunter.mCell = paramite ? CellNear(mMap, paramite->mX, paramite->mY, paramite->mHalf) : hunter.mCell;
        eatsMeat && world.mBeastsAreTaken ? NoteItsWeb(mMap, e, paramite, hunter) : void();
        hunter.mEatsMeat = eatsMeat;
        hunter.mEatsBones = e.mKind == Bot::EntityKind::eSlog && world.mGivesBones && !e.mAsleep;
        hunter.mCanBeTaken = world.mBeastsAreTaken && (eatsMeat || e.mKind == Bot::EntityKind::eScrab);
        hunter.mComesOver = world.mBeastsAreTaken && !eatsMeat && e.mKind != Bot::EntityKind::eSlog;
        hunter.mAsleep = e.mAsleep;
        mHunters.push_back(hunter);
        Put(Hunts(e.mId).mKey, (eatsMeat || hunter.mEatsBones) && LiveHunter(world, Eats(e.mId)) ? Eats(e.mId).mValue : HuntsNow(world, e) ? 1 : 0);
    }
}

// The map's way to a lever or a way out passes, or ends on, the screen and the floor of a kennel (to where he chants or throws from he need not go by it)
bool WorldView::GoesByAKennel(Place place) const
{
    const bool goesBy = place.mKind == PlaceKind::eLeverStand || place.mKind == PlaceKind::eExit;
    std::vector<Cell> cells = mKennels.empty() || !goesBy ? std::vector<Cell>() : CellsOf(place);
    const Cell here = CellOf(Who::Abe());
    for (const s32 edge : cells.empty() || here < 0 ? std::vector<s32>() : WayEdges(here, cells[0]))
    {
        cells.push_back(mMap.Edges()[static_cast<std::size_t>(edge)].mTo);
    }
    return std::any_of(mKennels.begin(), mKennels.end(), [&](const Kennel& kennel) {
        return std::any_of(cells.begin(), cells.end(), [&](Cell cell) { return ScreenOfCell(cell) == ScreenOfCell(kennel.mCell) && FloorOf(cell) == FloorOf(kennel.mCell); });
    });
}

bool WorldView::ByWalksAlone(Cell from, Cell to) const
{
    const std::vector<s32> way = SligsWay(from, to);
    return from == to || (!way.empty() && std::all_of(way.begin(), way.end(), [this](s32 at) { return mMap.Edges()[static_cast<std::size_t>(at)].mKind == Bot::EdgeKind::eWalk; }));
}

static const s32 kNear = 75; // search: three cells, a step or two from where it lies

static std::vector<Cell> NearOnItsFloor(const Bot::NavGraph& map, Cell cell)
{
    std::vector<Cell> cells;
    for (std::size_t i = 0; cell >= 0 && i < map.Nodes().size(); i++)
    {
        const Bot::NavNode& n = map.Nodes()[i];
        const Bot::NavNode& at = map.Nodes()[static_cast<std::size_t>(cell)];
        if (!n.mRide && !n.mHazard && n.mLine == at.mLine && n.mHalf == at.mHalf && std::abs(n.mX - at.mX) <= kNear)
        {
            cells.push_back(static_cast<Cell>(i));
        }
    }
    return cells;
}

// One he can pick up, while one is out and he has none on him: no sack and no machine gives another
void WorldView::NoteWhatIsOut(const Bot::World& world)
{
    if (ThrowFacts::Now(Throwing::eGiven) && mCarried == 0)
    {
        const std::vector<ThrowFacts::Piece> out = ThrowFacts::Out();
        std::vector<Guid> meals;
        std::transform(world.mParamites.begin(), world.mParamites.end(), std::back_inserter(meals), [](const Bot::ParamiteAt& eater) { return eater.mMeal; });
        const ThrowFacts::Piece* piece = ThrowFacts::ToPickUp(out, meals);
        if (piece || out.empty())
        {
            const Cell lies = piece && piece->mLies ? mMap.NodeAt(piece->mX, piece->mY, piece->mHalf) : -1; // (in the air still: it comes down near him)
            mGivers.push_back({0, NearOnItsFloor(mMap, lies >= 0 ? lies : CellOf(Who::Abe())), false, true, {}, lies});
        }
    }
}

} // namespace BotCore
