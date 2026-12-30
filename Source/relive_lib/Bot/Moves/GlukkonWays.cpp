#include "GlukkonWays.hpp"
#include "../World/Drops.hpp"
#include "../World/GameSide.hpp"
#include "../../Collisions.hpp"
#include <algorithm>
#include <cstdlib>
#include <set>

namespace BotCore {

using Leg = GlukkonWays::Leg;

// (only the order of the ways: the game says what each comes to)
static const s32 kStep = 9;       // search: half a stride
static const s32 kJump = 45;      // search: more than the steps it saves, so that it jumps only where it can not walk
static const s32 kTaken = 300;    // search: to be brought there by others
static const s32 kBarred = 5000;  // search: many times a walk: past what bars it only when there is no way round

class GlukkonSearch final
{
public:
    GlukkonSearch(const WorldView& view, Cell from) : mView(view), mMap(view.Map()), mStop(from < 0 ? -1 : view.Map().Nodes()[static_cast<std::size_t>(from)].mLiftStop), mOut(view.Map().Nodes().size())
    {
        for (std::size_t i = 0; i < mMap.Edges().size(); i++)
        {
            const Bot::NavEdge& edge = mMap.Edges()[i];
            mOut[static_cast<std::size_t>(edge.mFrom)].push_back(static_cast<s32>(i));
            // (a jump clears a hole or a mine, not a gate)
            if (mMap.IsAStep(edge) && edge.mClear < 0 && Node(edge.mFrom).mTrapDoor < 0 && Node(edge.mTo).mTrapDoor < 0 && !NeedsOf(edge).empty())
            {
                mShut.push_back(edge);
            }
        }
    }
    std::vector<Leg> From(Cell cell) const;
    s32 CostOf(const Leg& leg) const;
    Facts NeedsOf(const Leg& leg) const { return leg.mEdge < 0 || leg.mKind == Leg::Kind::eTaken ? Facts() : NeedsOf(mMap.Edges()[static_cast<std::size_t>(leg.mEdge)]); }

private:
    const Bot::NavNode& Node(Cell cell) const { return mMap.Nodes()[static_cast<std::size_t>(cell)]; }
    Facts NeedsOf(const Bot::NavEdge& edge) const;
    bool Passes(const Bot::NavEdge& edge) const;
    bool ShutsAgain(const Bot::NavEdge& edge) const;
    bool WallBetween(const Bot::NavNode& from, const Bot::NavNode& to) const;
    bool IsAHole(const Bot::NavNode& node) const;
    void AddJump(Cell from, bool left, std::vector<Leg>& legs) const;
    const WorldView& mView;
    const Bot::NavGraph& mMap;
    s32 mStop; // of the lift it stands on, now or when it has been brought there by it
    std::vector<std::vector<s32>> mOut; // by cell: the map's edges out of it
    std::vector<Bot::NavEdge> mShut;    // the steps a gate or a wall of current stands in now
};

// What is not as the edge needs it: a gate, a trap door, a wall of current by its switch, a mine by its end
Facts GlukkonSearch::NeedsOf(const Bot::NavEdge& edge) const
{
    Facts needs;
    s32 switchId = 0;
    s32 value = 0;
    if (edge.mClear < 0 && mView.BarrierOf(edge, switchId, value) && switchId > 1 && !mView.IsTrue(SwitchIs(switchId, value)))
    {
        needs.push_back(SwitchIs(switchId, value));
    }
    for (const s32 more : edge.mMoreBarriers)
    {
        const Bot::NavFeature& barrier = mMap.Input().mFeatures[static_cast<std::size_t>(more)];
        const Fact open = SwitchIs(barrier.mSwitch, barrier.mStartClosed ? 1 : 0);
        needs.insert(needs.end(), barrier.mSwitch > 1 && !mView.IsTrue(open) ? 1 : 0, open);
    }
    if (edge.mClear >= 0 && !mView.IsGone(edge.mClear))
    {
        const Guid& mine = mMap.Input().mFeatures[static_cast<std::size_t>(edge.mClear)].mGuid;
        for (const FloorMine& lies : mView.FloorMines())
        {
            needs.insert(needs.end(), lies.mGuid == mine ? 1 : 0, Dead(lies.mId));
        }
    }
    return needs;
}

bool GlukkonSearch::ShutsAgain(const Bot::NavEdge& edge) const
{
    const Bot::NavFeature* door = edge.mFeature < 0 ? nullptr : &mMap.Input().mFeatures[static_cast<std::size_t>(edge.mFeature)];
    return edge.mKind == Bot::EdgeKind::eFall && door && door->mKind == Bot::FeatureKind::eTrapDoor && door->mB > 0 && !NeedsOf(edge).empty(); // (mB: the frames it stays open, 0: until its switch is turned)
}

// An edge a Glukkon can go: a step where it can stand, a drop to a floor, a lift's ride. Not on to the platform of a lift that is elsewhere, but where a switch brings it
bool GlukkonSearch::Passes(const Bot::NavEdge& edge) const
{
    const bool stands = Node(edge.mFrom).StandsUp() && Node(edge.mTo).StandsUp() && !Node(edge.mFrom).mRide && !Node(edge.mTo).mRide;
    const bool drops = edge.mKind == Bot::EdgeKind::eFall && !edge.mHung && !edge.mCrouched && edge.mWell < 0;
    return stands && ((mMap.IsAStep(edge) && !(edge.mKind == Bot::EdgeKind::eRoll && WallBetween(Node(edge.mFrom), Node(edge.mTo)))) || drops || edge.mKind == Bot::EdgeKind::eLift) && (!mView.LiftIsAway(edge) || !NeedsOf(edge).empty() || (edge.mKind != Bot::EdgeKind::eFall && mStop >= 0 && (Node(edge.mFrom).mLiftStop == mStop || Node(edge.mTo).mLiftStop == mStop)));
}

bool GlukkonSearch::WallBetween(const Bot::NavNode& from, const Bot::NavNode& to) const
{
    return std::any_of(mMap.Input().mLines.begin(), mMap.Input().mLines.end(), [&](const Bot::NavLine& l) {
        const eLineTypes type = static_cast<eLineTypes>(l.mType);
        const bool wall = to.mHalf ? type == eLineTypes::eBackgroundWallLeft_5 || type == eLineTypes::eBackgroundWallRight_6 : type == eLineTypes::eWallLeft_1 || type == eLineTypes::eWallRight_2;
        return wall && std::min(from.mX, to.mX) < l.mX1 && l.mX1 < std::max(from.mX, to.mX) && std::min(l.mY1, l.mY2) < to.mY && to.mY - Bot::NavGraph::GridStep(to.mHalf) < std::max(l.mY1, l.mY2);
    });
}

// A trap door that is open now
bool GlukkonSearch::IsAHole(const Bot::NavNode& node) const
{
    const Bot::NavFeature* door = node.mTrapDoor < 0 ? nullptr : &mMap.Input().mFeatures[static_cast<std::size_t>(node.mTrapDoor)];
    return door && mView.IsTrue(SwitchIs(door->mSwitch, door->mStartClosed ? 1 : 0));
}

void GlukkonSearch::AddJump(Cell from, bool left, std::vector<Leg>& legs) const
{
    const Bot::NavNode& at = Node(from);
    const s32 far = Bot::GameSide::Now().GlukkonJump() / (at.mHalf ? 2 : 1);
    const Cell to = far == 0 ? -1 : mMap.NodeAt(at.mX + (left ? -far : far), at.mY, at.mHalf);
    if (to < 0 || to == from || !Node(to).StandsUp() || IsAHole(Node(to)) || (Node(to).mHazard && !mView.IsGone(Node(to).mClear)) || WallBetween(at, Node(to)))
    {
        return;
    }
    const auto within = [&](const Bot::NavEdge& shut) {
        const s32 x = (Node(shut.mFrom).mX + Node(shut.mTo).mX) / 2;
        return Node(shut.mFrom).mHalf == at.mHalf && std::abs(Node(shut.mFrom).mY - at.mY) < Bot::NavGraph::GridStep(at.mHalf) && x > std::min(at.mX, Node(to).mX) && x < std::max(at.mX, Node(to).mX);
    };
    if (std::none_of(mShut.begin(), mShut.end(), within))
    {
        legs.push_back({Leg::Kind::eJump, from, to, left, -1});
    }
}

std::vector<Leg> GlukkonSearch::From(Cell cell) const
{
    std::vector<Leg> legs;
    for (const s32 at : mOut[static_cast<std::size_t>(cell)])
    {
        const Bot::NavEdge& edge = mMap.Edges()[static_cast<std::size_t>(at)];
        const bool taken = edge.mKind == Bot::EdgeKind::eLift || ShutsAgain(edge);
        const Leg::Kind kind = taken ? Leg::Kind::eTaken : mMap.IsAStep(edge) ? Leg::Kind::eStep : Leg::Kind::eDrop;
        Passes(edge) ? legs.push_back({kind, cell, edge.mTo, edge.mLeft, at}) : void();
    }
    for (const VoiceLock& lock : mView.Glukkons().mLocks)
    {
        const std::vector<Lever::Stand>& box = lock.mSets.mStands;
        if (lock.mPutAt >= 0 && std::any_of(box.begin(), box.end(), [cell](const Lever::Stand& stand) { return stand.mCell == cell; }))
        {
            legs.push_back({Leg::Kind::eTaken, cell, lock.mPutAt, false, -1});
        }
    }
    AddJump(cell, true, legs);
    AddJump(cell, false, legs);
    return legs;
}

s32 GlukkonSearch::CostOf(const Leg& leg) const
{
    const s32 barred = static_cast<s32>(NeedsOf(leg).size()) * kBarred;
    switch (leg.mKind)
    {
        case Leg::Kind::eStep: return kStep + barred;
        case Leg::Kind::eJump: return kJump;
        case Leg::Kind::eDrop: return mMap.Edges()[static_cast<std::size_t>(leg.mEdge)].mCost + barred;
        default: return kTaken;
    }
}

GlukkonWays::GlukkonWays(const WorldView& view, u32 glukkonId, Cell from) : mView(view), mGlukkon(glukkonId), mFrom(from), mCame(view.Map().Nodes().size())
{
    if (from < 0)
    {
        return;
    }
    const GlukkonSearch search(view, from);
    std::set<std::pair<s32, Cell>> open = {{0, from}};
    mCame[static_cast<std::size_t>(from)].mFrames = 0;
    while (!open.empty())
    {
        const auto [soFar, at] = *open.begin();
        open.erase(open.begin());
        for (const Leg& leg : search.From(at))
        {
            Came& known = mCame[static_cast<std::size_t>(leg.mTo)];
            const s32 frames = soFar + search.CostOf(leg);
            if (known.mFrames < 0 || frames < known.mFrames)
            {
                open.erase({known.mFrames, leg.mTo});
                known = {frames, leg, search.NeedsOf(leg)};
                open.insert({frames, leg.mTo});
            }
        }
    }
}

GlukkonWays::Way GlukkonWays::To(const std::vector<Cell>& to) const
{
    Way way;
    for (const Cell cell : to)
    {
        const s32 frames = cell < 0 ? -1 : mCame[static_cast<std::size_t>(cell)].mFrames;
        if (frames >= 0 && (way.mEnd < 0 || frames < way.mFrames))
        {
            way.mEnd = cell;
            way.mFrames = frames;
        }
    }
    for (Cell at = way.mEnd; at >= 0 && at != mFrom; at = way.mLegs.back().mFrom)
    {
        way.mLegs.push_back(mCame[static_cast<std::size_t>(at)].mLeg);
    }
    std::reverse(way.mLegs.begin(), way.mLegs.end());
    for (const Leg& leg : way.mLegs)
    {
        // (what bars it before others take it on is for who has it taken there)
        const bool taken = leg.mKind == Leg::Kind::eTaken;
        const Facts needs = taken ? Facts{GlukkonOn(mGlukkon, mView.Glukkons().FloorOf(leg.mTo))} : mCame[static_cast<std::size_t>(leg.mTo)].mNeeds;
        taken ? way.mNeeds.clear() : void();
        way.mNeeds.insert(way.mNeeds.end(), needs.begin(), needs.end());
    }
    return way;
}

std::vector<GlukkonWays::Way> GlukkonWays::Nearest(std::vector<Cell> to, std::size_t most) const
{
    std::vector<Way> ways;
    for (Way way = To(to); way.mEnd >= 0 && ways.size() < most; way = To(to))
    {
        ways.push_back(way);
        to.erase(std::remove(to.begin(), to.end(), way.mEnd), to.end());
    }
    return ways;
}

Line GlukkonWays::LineOf(const Way& way)
{
    Line line;
    Cell walksTo = -1;
    for (const Leg& leg : way.mLegs)
    {
        if (leg.mKind == Leg::Kind::eTaken)
        {
            return {};
        }
        if (leg.mKind == Leg::Kind::eJump)
        {
            line.push_back(Step::RunJump(leg.mFrom, leg.mLeft)); // (GlukkonPilot: it walks to that cell first)
        }
        if (leg.mKind == Leg::Kind::eDrop)
        {
            line.push_back(Step::MoveTo(leg.mFrom));
            line.push_back(Step::Edge(leg.mEdge));
        }
        walksTo = leg.mTo;
    }
    if (walksTo >= 0)
    {
        line.push_back(Step::MoveTo(walksTo));
    }
    return line;
}

GlukkonWays::Door GlukkonWays::DoorOf(const WorldView& view, s32 switchId)
{
    const Cell on = Drops::DoorOf(view.Map(), switchId);
    const s32 door = on < 0 ? -1 : view.Map().Nodes()[static_cast<std::size_t>(on)].mTrapDoor;
    return door < 0 || view.Map().Input().mFeatures[static_cast<std::size_t>(door)].mB == 0 ? Door() : Door{on, Drops::UnderDoor(view.Map(), switchId)};
}

} // namespace BotCore
