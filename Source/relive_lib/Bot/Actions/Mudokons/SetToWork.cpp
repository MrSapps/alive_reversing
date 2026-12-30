#include "SetToWork.hpp"
#include "Call.hpp"
#include "TurnWith.hpp"
#include "Work.hpp"
#include "../../World/GameSide.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

static const Bot::Gait kGaits[] = {Bot::Gait::eWalk, Bot::Gait::eRun};

// A wheel is being turned, a lever has set its switch
Fact SetToWork::Done() const
{
    return mThing.mKind == Lever::Kind::eWheel ? Turned(mThing.mId) : SwitchIs(mThing.mSwitch, mThing.mValueAfterPull);
}

Facts SetToWork::Preconditions() const
{
    Facts needs = mLeads ? Facts{Following(mMud)} : Facts{In(Who::Abe(), {PlaceKind::eHello, mMud}), NobodyListens(), AtEase(mMud)};
    needs.insert(needs.end(), mAfter != 0 ? 1 : 0, Turned(mAfter));
    return needs;
}

Facts SetToWork::ExpectedResult() const
{
    Facts changes = {Done(), NobodyListens()};
    if (mAlone)
    {
        changes.insert(changes.end(), mThing.mKind == Lever::Kind::eWheel ? 1 : 0, SwitchIs(mThing.mSwitch, mThing.mValueAfterPull));
        changes.insert(changes.end(), mThing.mFollow.begin(), mThing.mFollow.end());
        for (const u32 thing : mThing.mHangs)
        {
            changes.push_back(Changed(thing));
        }
    }
    return changes;
}

std::size_t SetToWork::GaitsPerWay() const
{
    return mLeads ? std::size(kGaits) : 1;
}

// The cells of the thing's floor up to where one that follows him stops at it, the nearest by his way first: on which side of it he ends the game says
std::vector<Cell> SetToWork::CellsPast(const WorldView& view) const
{
    std::vector<std::pair<s32, Cell>> found;
    const std::vector<Bot::NavNode>& nodes = view.Map().Nodes();
    const Cell stand = mThing.mStands.empty() ? -1 : mThing.mStands[0].mCell;
    const Cell here = view.CellOf(Who::Abe());
    for (std::size_t i = 0; stand >= 0 && here >= 0 && i < nodes.size(); i++)
    {
        const Bot::NavNode& at = nodes[static_cast<std::size_t>(stand)];
        const s32 reach = (Bot::GameSide::Now().CellsAFollowerStopsFromHim() + 1) * Bot::NavGraph::GridStep(at.mHalf);
        const bool near = nodes[i].mLine == at.mLine && nodes[i].mHalf == at.mHalf && !nodes[i].mRide && std::abs(nodes[i].mX - mThing.mX) <= reach;
        const s32 frames = !near ? -1 : static_cast<Cell>(i) == here ? 0 : view.WalkFrames(here, static_cast<Cell>(i));
        frames >= 0 ? found.push_back({frames, static_cast<Cell>(i)}) : void();
    }
    std::sort(found.begin(), found.end());
    std::vector<Cell> cells;
    std::transform(found.begin(), found.end(), std::back_inserter(cells), [](const auto& at) { return at.second; });
    return cells;
}

Lines SetToWork::InputToPerform(const WorldView& view) const
{
    const Line work = {Step::Until(ComesBy(mMud, mThing.mId)), Step::Say(Speak::eWork), Step::Until(Done())};
    Lines lines;
    if (!mLeads)
    {
        // (at a lever it does not stop by itself: only one that stands beside it is told so)
        Line line = {Step::Say(Speak::eHello), Step::Until(Answered(mMud))};
        if (mThing.mKind == Lever::Kind::eWheel)
        {
            line.insert(line.end(), {Step::SayTo(Speak::eFollowMe, mMud), Step::Until(Following(mMud))});
        }
        lines.push_back(line);
    }
    for (const Cell cell : mLeads ? CellsPast(view) : std::vector<Cell>())
    {
        for (const Bot::Gait gait : kGaits)
        {
            const Cell here = view.CellOf(Who::Abe());
            lines.push_back(cell == here ? Line() : Work::WayWithACrew(view, view.WayEdges(here, cell, gait == Bot::Gait::eRun), gait, {mMud}));
        }
    }
    for (Line& line : lines)
    {
        line.insert(line.end(), work.begin(), work.end());
    }
    return lines;
}

Cell SetToWork::EndCell(const WorldView& view, std::size_t variant) const
{
    const std::vector<Cell> cells = mLeads ? CellsPast(view) : std::vector<Cell>();
    const std::size_t way = variant / GaitsPerWay();
    return !mLeads ? view.CellOf(Who::Abe()) : way < cells.size() ? cells[way] : -1;
}

std::string SetToWork::Text() const
{
    return std::string(mLeads ? "Lead" : "Send") + " Mudokon#" + std::to_string(mMud) + " to " + (mThing.mKind == Lever::Kind::eWheel ? "wheel#" : "lever#") + std::to_string(mThing.mId) + " to work";
}

static void Add(const WorldView& view, const Post& post, u32 after, bool alone, PossibleActions& offers)
{
    const bool sameFloor = post.mMud.mCell >= 0 && !post.mThing.mStands.empty() && view.StretchOf(post.mMud.mCell) == view.StretchOf(post.mThing.mStands[0].mCell);
    if (sameFloor)
    {
        offers.Add<SetToWork>(post, false, after, alone);
    }
    offers.Add<SetToWork>(post, true, after, alone);
    offers.Add<Call>(post.mMud.mId);
}

void SetToWork::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Works& works : view.AllWorks())
    {
        const Lever* own = nullptr;
        const bool open = works.mAtOnce && !view.WantsFromElsewhere(works) && works.mWheels.size() == works.mInputs.size() && !view.IsTrue(SwitchIs(works.mSwitch, 1));
        const std::vector<Post> posts = open ? Crew::PostsOf(view, works, own) : std::vector<Post>();
        u32 after = 0;
        for (const Post& post : posts)
        {
            Add(view, post, after, false, offers);
            after = post.mThing.mId;
        }
        // (with a Mudokon for each of them he has none of his own)
        const bool manned = std::all_of(works.mWheels.begin(), works.mWheels.end(), [&](u32 wheel) { return view.IsTrue(Turned(wheel)) || std::any_of(posts.begin(), posts.end(), [wheel](const Post& post) { return post.mThing.mId == wheel; }); });
        if (open && (own || manned))
        {
            offers.Add<TurnWith>(works, own ? *own : Lever());
        }
    }
    for (const Post& post : Crew::BeyondHim(view))
    {
        Add(view, post, 0, true, offers);
    }
}

} // namespace BotCore
