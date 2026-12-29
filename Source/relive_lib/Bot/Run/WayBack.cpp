#include "WayBack.hpp"
#include "../World/WorldView.hpp"
#include "Runner.hpp"
#include "../World/NavGraph.hpp"
#include <algorithm>
#include <iterator>
#include <utility>

namespace BotCore {

static const std::size_t kKept = 8; // search: the worlds kept, each some megabytes

s32 WayBack::PassageOf(const WorldView& view, Cell before, Cell now, bool* blind, bool played)
{
    const auto goes = [&view](Cell from, Cell to) {
        const s32 frames = from == to ? 0 : view.WalkFrames(from, to);
        return frames >= 0 && !WorldView::GoesThroughAThing(frames);
    };
    if (before < 0 || now < 0)
    {
        return -1;
    }
    // (the last of the way: it is the one he is shut in by. On a floor he can always turn round)
    const bool back = goes(now, before);
    const std::vector<s32> asItIs = view.WayEdges(before, now);
    // (played: the way he came by may be none any more, the lift he rode stands elsewhere now, a door has shut behind him. It is looked for through such things then)
    const std::vector<s32> way = back || !asItIs.empty() || !played ? asItIs : view.WayEdges(before, now, false, false, true);
    // (blind: there is a way back, but a well or a drop took him where he could not look first. Asked for only by who can tell the two apart)
    const auto passage = [&](const std::vector<s32>& edges) {
        const auto last = std::find_if(edges.rbegin(), edges.rend(), [&](s32 at) {
            const Bot::NavEdge& edge = view.Map().Edges()[static_cast<std::size_t>(at)];
            return back ? blind && (edge.mWell >= 0 || edge.mKind == Bot::EdgeKind::eFall) : edge.mKind != Bot::EdgeKind::eWalk && !goes(edge.mTo, edge.mFrom);
        });
        return last == edges.rend() ? -1 : *last;
    };
    if (blind)
    {
        *blind = back;
    }
    const s32 found = passage(way);
    // (no way back, and no edge of the walker's way is why (a lift he would have ridden and found again): he came by a runner's way, whose jump is dear to one who walks)
    return found < 0 && !back && played ? passage(view.WayEdges(before, now, true)) : found;
}

void WayBack::Note(const WorldView& view, Cell before, Cell now, const std::string& action, const std::function<Bot::Checkpoint()>& world)
{
    bool blind = false;
    const s32 edge = PassageOf(view, before, now, &blind, true);
    mOwing = before < 0 ? mOwing : Owing(); // (he was put there: that is nothing he did)
    Never took;
    took.mAction = action;
    took.mWayFrom = before;
    if (!mPassages.empty() && mPassages.back().mTook.mAction.empty())
    {
        mPassages.back().mTook = took; // (the first after the door)
    }
    if (edge >= 0)
    {
        const s32 line = mLine.mHere ? mLine.mNumber : 0;
        // (to and fro over a drop he can climb back up from: one passage, kept once with the world of the last time. Kept each time they pushed out the one he is shut in behind)
        mPassages.erase(std::remove_if(mPassages.begin(), mPassages.end(), [&](const Passage& kept) { return blind && kept.mBlind && kept.mEdge == edge; }), mPassages.end());
        mPassages.push_back({edge, blind, took, world()});
        mPassages.back().mOfLine = line;
        mPassages.erase(mPassages.begin(), mPassages.begin() + (mPassages.size() > kKept ? 1 : 0)); // (the way he came long ago)
    }
}

static const s32 kOwedAtMost = 3; // search: how often he is put back for creatures on one path before a passage is shut after all

static const s32 kOthersAtMost = 3; // search: how often on one path it is what he did that is taken back, not the passage

bool WayBack::Load(BaseMap& map, bool chosen)
{
    chosen ? mLoaded.Load(map) : void();
    mTaken += chosen ? 1 : 0;
    return chosen;
}

// No passage is left to go back before: once more the world of the last one, with every passage open. Another action may lead him through the same passage and out
// (Mudanchee's ender, path 9: a Scrab drawn off first), so the one that led into the trap is a never from there
bool WayBack::ChooseAnotherAction(Bot::NavGraph& nav, std::string& what)
{
    if (mTookFrom.mAction.empty() || mOthers == kOthersAtMost)
    {
        return false;
    }
    mOthers++;
    nav.OpenAgain();
    mShut = 0;
    what = "last passage, all are open again: from there never " + mTookFrom.mAction;
    mOwed.push_back(std::exchange(mTookFrom, Never()));
    return true;
}

// What was owed for the other side of a passage that is shut now is no debt any more in the world from before it: there he would have to do more with a creature than it takes
// (Runner::OwedBy). How many go, for the log
std::string WayBack::DropTheDebtsSince(const Passage& door)
{
    const std::size_t kept = std::min(door.mOwedThen, mOwed.size());
    const std::string gone = kept < mOwed.size() ? ", no longer owed: " + std::to_string(mOwed.size() - kept) : "";
    mOwed.erase(mOwed.begin() + static_cast<std::ptrdiff_t>(kept), mOwed.end());
    return gone;
}

// By name, for the log
static std::string NameOf(const Bot::NavGraph& nav, s32 passage)
{
    if (passage < 0)
    {
        return "door he came in by";
    }
    const Bot::NavEdge& edge = nav.Edges()[static_cast<std::size_t>(passage)];
    const Bot::NavNode& from = nav.Nodes()[static_cast<std::size_t>(edge.mFrom)];
    return std::string(Bot::EdgeKindName(edge.mKind)) + " at " + std::to_string(from.mX) + "," + std::to_string(from.mY);
}

// He stands where he was put back to and has nothing to do there: what is owed first is not to be had. The passage is shut after all, and it is the same world once more
bool WayBack::ShutsWhatOwes(Bot::NavGraph& nav, std::string& what)
{
    const Owing owing = std::exchange(mOwing, Owing());
    if (owing.mEdge < 0)
    {
        return false;
    }
    what = NameOf(nav, owing.mEdge) + ", once more: what is owed there leaves nothing to do, it is shut now";
    mOwed.erase(mOwed.begin() + static_cast<std::ptrdiff_t>(std::min(owing.mOwedThen, mOwed.size())), mOwed.end());
    mPassages.erase(mPassages.begin() + static_cast<std::ptrdiff_t>(std::min(owing.mPassagesThen, mPassages.size())), mPassages.end());
    nav.Shut(owing.mEdge);
    mShut++;
    return true;
}

bool WayBack::Choose(Bot::NavGraph& nav, const std::vector<Never::Stopper>& stoppedBy, std::string& what, const std::vector<Never::Stopper>& hurtBy)
{
    if (ShutsWhatOwes(nav, what))
    {
        return true;
    }
    // (not to a door he has done nothing beyond. With nobody to owe a passage with a way back is no trap, the one before it may be. But the world at a door is another one once a
    // passage has been shut since: the plan that led him away from it is no longer to be had)
    const auto did = [](const Passage& passage) { return !passage.mTook.mAction.empty(); };
    // (who stopped him since the world from before it. A never from before that still stands beyond it, but it is about the way he did not go)
    const auto owes = [&](const Passage& passage) {
        std::vector<Never::Stopper> beyond;
        std::copy_if(stoppedBy.begin(), stoppedBy.end(), std::back_inserter(beyond), [&](const Never::Stopper& stopper) { return mTimesOwed < kOwedAtMost && stopper.mSaid > passage.mWorld.mFrame; });
        return beyond;
    };
    const auto trap = [&](const Passage& passage) { return did(passage) && (!passage.mBlind || (passage.mEdge < 0 && passage.mShutThen < mShut) || !owes(passage).empty()); };
    auto last = std::find_if(mPassages.rbegin(), mPassages.rend(), trap);
    const bool none = last == mPassages.rend();
    last = none ? std::find_if(mPassages.rbegin(), mPassages.rend(), did) : last;
    if (none && ChooseWalledIn(hurtBy, what))
    {
        return true;
    }
    if (last == mPassages.rend())
    {
        return ChooseAnotherAction(nav, what);
    }
    Passage passage = std::move(*last);
    mPassages.erase(none ? mPassages.begin() : std::prev(last.base()), mPassages.end());
    const std::vector<Never::Stopper> beyond = owes(passage);
    mLoaded = std::move(passage.mWorld);
    mTookFrom = passage.mTook;
    if (none)
    {
        return ChooseAnotherAction(nav, what);
    }
    what = NameOf(nav, passage.mEdge);
    if (!beyond.empty())
    {
        mOwing = {passage.mBlind ? -1 : passage.mEdge, mOwed.size(), mPassages.size()};
        // (each of them: two that hunt together are not dealt with by feeding one)
        for (const Never::Stopper& stopper : beyond)
        {
            mOwed.push_back(passage.mTook);
            mOwed.back().mWayFrom = -1;
            mOwed.back().mStoppers = {stopper};
        }
        mTimesOwed++;
        what += ": " + passage.mTook.mAction + " owes " + std::to_string(beyond.size()) + " that stopped him beyond it";
    }
    else if (passage.mEdge < 0)
    {
        what += ", once more: a passage has been shut since" + DropTheDebtsSince(passage);
    }
    else
    {
        nav.Shut(passage.mEdge);
        mShut++;
        what += ", which is shut now";
    }
    return true;
}

Bot::Checkpoint WayBack::TakeLine()
{
    mLine.mHere = false;
    return std::move(mLine.mWorld);
}

static const s32 kDeathsAtMost = 5; // search: how often he is put back from his end on one path

bool WayBack::ChooseAfterHisEnd(const WorldView& view, const Bot::Answer::Stop& by, std::string& what)
{
    what = ", ended by " + (by.mBy == ReliveTypes::eNone ? std::string("nobody the game names") : std::string(ReliveTypeName(by.mBy))) + " in: " + mLine.mAction;
    std::vector<Never::Stopper> under;
    if (by.mBy != ReliveTypes::eNone)
    {
        Never::Stopper stopper;
        stopper.mType = by.mBy;
        stopper.mGuid = by.mById;
        stopper.mTlv = by.mByTlv;
        stopper.mSwitch = view.SwitchOfThing(NumberOfGuid(by.mByTlv));
        stopper.mHurts = 1;
        under = {stopper};
    }
    if (mDeaths >= kDeathsAtMost || !TakeBackTheLine(under))
    {
        return false;
    }
    mDeaths++;
    what += ": back to before it, and it is a never from there";
    return true;
}

std::vector<Never> WayBack::Begin(BaseMap& map, const WorldView& view, AskPort& game)
{
    if (Bot::Checkpoint::CanSave(map))
    {
        Bot::Checkpoint door;
        door.Save(map);
        Begin(std::move(door));
    }
    Owed(view);
    KeyTheThings(game);
    return mOwed;
}

void WayBack::KeyTheThings(AskPort& game)
{
    for (Never& owed : mOwed)
    {
        for (Never::Stopper& stopper : owed.mStoppers)
        {
            // (no creature of a screen but a thing: its state in the world he was put back to is what the never holds under)
            if (stopper.mScreen < 0 && stopper.mKey == 0)
            {
                stopper.mObject = game.StopperKey(stopper.mType, stopper.mGuid, stopper.mTlv);
                stopper.mKey = Runner::KeyOf(game, stopper);
            }
        }
    }
}

// The screen it is on, and the gates that keep it in, where a lever opens one: let out it is somewhere else before long, on that screen or not. Or the gate on its floor that a
// lever shuts: shut in it is on one side of it, on that same screen
static void BeginsToBeOwed(Never::Stopper& stopper, const WorldView& view)
{
    stopper.mScreen = view.ScreenOfCreature(stopper.mTlv);
    stopper.mGates = view.GatesOfHunter(NumberOfGuid(stopper.mTlv));
}

std::vector<Never> WayBack::Owed(const WorldView& view)
{
    for (Never& owed : mOwed)
    {
        if (!owed.mStoppers.empty()) // (else his end was nobody's the game names, or it was what he did)
        {
            Never::Stopper& stopper = owed.mStoppers[0];
            stopper.mScreen < 0 ? BeginsToBeOwed(stopper, view) : void();
            owed.mStopperId = NumberOfGuids({stopper.mTlv});
        }
    }
    return mOwed;
}

bool WayBack::Loading(BaseMap& map, bool betweenFrames)
{
    return mLoaded.Loading(map, betweenFrames);
}

} // namespace BotCore
