#include "Runner.hpp"
#include "Widen.hpp"
#include "../Moves/SligBody.hpp"
#include <algorithm>
#include <functional>

// The Runner's question to the game: the ask of one variant of an action at one width, and the ask of the next step of the plan from the end of a line
// before it is played (the chained ask).
namespace BotCore {

static const s32 kAround = 24; // search: the starts to each side of the one the best try had
static const s32 kEvery = 8;   // search: every so many of them is tried
static const s32 kHorizonFrames = 4000; // search: a try longer than this is a no way (a path of thirty screens sneaked from end to end is 3,000)

// A Slig or a Glukkon he holds is the body the line drives: the Ask reads it (Abe's own state is still what the judge watches: Abe unhurt always)
static void SetDrivenBody(Bot::Ask& ask, const WorldView& view, const Action& action)
{
    if (action.WhoDoes().mKind == Who::Kind::eSlig || action.WhoDoes().mKind == Who::Kind::eGlukkon)
    {
        const u32 id = action.WhoDoes().mId;
        const Guid object = action.WhoDoes().mKind == Who::Kind::eGlukkon ? view.Glukkons().ObjectOf(id) : view.SligObject(id);
        ask.mDriven = object;
        ask.mReadBody = SligBody::Reader(object);
        ask.mEndsPossession = action.MayBeItsEnd();
    }
}

// What may be the end of the body is that only by what it does: a boss dies of the film its lock shows, and under a drill on the way to that lock as at any other time (null: the line itself
// is the end of the possession)
static std::function<bool()> OnlyOnceItIsDone(const Action& action, const std::function<std::function<bool()>(const Fact&)>& live)
{
    const Facts does = action.EndsPossession() ? Facts() : action.ExpectedResult();
    const auto turned = std::find_if(does.begin(), does.end(), [](const Fact& fact) { return KindOf(fact) == FactKind::eSwitch; });
    return turned != does.end() ? live(*turned) : nullptr;
}

// What the ask keeps true in every turn of a try: the action's own, and (not for the next ask of a chain) what the next action of the plan needs
void Runner::AddKeeps(Bot::Ask& ask, const WorldView& view, const Action& action, bool then)
{
    if (!then)
    {
        mKeepFacts.clear();
    }
    Facts keeps = then ? action.Keeps(view) : KeepsOf(view, action);
    if (view.Map().Input().mRide)
    {
        keeps.push_back(BeastLives()); // (it is his like a Mudokon he leads, and dead it is gone for good: no bell brings another)
    }
    for (const Fact& keep : keeps)
    {
        // (a kept fact holds until the line has done what it was for: the Mudokon the portal took is no longer with him, and the portal is gone)
        std::function<bool()> live = LiveOf(view, keep);
        std::vector<std::function<bool()>> ends;
        Bot::Mix key(KeyOfLive(view, keep));
        for (const Fact& end : action.Ends(view))
        {
            ends.push_back(LiveOf(view, end));
            key.Add(KeyOfLive(view, end));
        }
        ask.mKeeps.push_back({[live, ends]() {
                                  return live() || std::any_of(ends.begin(), ends.end(), [](const std::function<bool()>& end) { return end(); });
                              },
                              FactText(keep), mAsk.WhoBreaks(keep), key.Value(), keep == BeastLives()});
        if (!then)
        {
            mKeepFacts.push_back(keep);
        }
    }
}

// A stop on a way that the best tries set out on late: its second width is around then
static void SetOutAsTheBestDid(Bot::Ask& ask, const Never* need)
{
    if (need && need->mSetOut > ask.mStarts.mLast)
    {
        ask.mStarts = {need->mSetOut - kAround, need->mSetOut + kAround, 1, kEvery};
        ask.mMaxTries = Widen::TriesOf(ask.mStarts);
    }
}

// The creature that is owed is on another screen than it was, or let out of where it was, or gone. Where what he goes there for is on that very screen it is enough that it eats: he does it meanwhile
// (whether there is time for that is asked with it); to a place beyond he comes back when it has long eaten
bool Runner::OwedIsDone(const Never& never, const Never::Stopper& stopper, const WorldView& now) const
{
    const auto eats = std::find_if(now.Hunters().begin(), now.Hunters().end(), [&](const Hunter& hunter) { return hunter.mGuid == stopper.mTlv && now.IsTrue(Eats(hunter.mId)); });
    const bool letOut = std::any_of(stopper.mGates.begin(), stopper.mGates.end(), [&now](const auto& gate) { return now.IsTrue(SwitchIs(gate.first, 1)) != gate.second; });
    return letOut || now.ScreenOfCreature(stopper.mTlv) != stopper.mScreen || (eats != now.Hunters().end() && std::any_of(mOffers.All().begin(), mOffers.All().end(), [&](const auto& offer) {
               Place place;
               const std::vector<Cell> cells = offer->Text() == never.mAction && offer->Destination(place) ? now.CellsOf(place) : std::vector<Cell>();
               return std::any_of(cells.begin(), cells.end(), [&](Cell cell) { return now.ScreenOfCell(cell) == stopper.mScreen; });
           }));
}

// What the action changes that is owed (WayBack): its line has done it when the creature is on another screen than it was, or gone, or his: the look-ahead says so,
// and nothing is played that leaves it where it was (meat thrown where it only eats on the spot)
std::vector<std::function<bool()>> Runner::OwedBy(const Action& action) const
{
    std::vector<std::function<bool()>> owed;
    Facts changes = action.ExpectedResult();
    const Facts later = action.ComesLater();
    changes.erase(std::remove_if(changes.begin(), changes.end(), [&later](const Fact& fact) { return std::find(later.begin(), later.end(), fact) != later.end(); }), changes.end());
    for (const Never& never : mNevers)
    {
        for (const Never::Stopper& stopper : never.mStoppers)
        {
            if (stopper.mScreen >= 0 && std::find(changes.begin(), changes.end(), Changed(NumberOfGuid(stopper.mTlv))) != changes.end())
            {
                owed.push_back([this, never, stopper]() {
                    const std::unique_ptr<WorldView> now = mAsk.Look();
                    return now && (OwedIsDone(never, stopper, *now) || std::any_of(now->Sligs().begin(), now->Sligs().end(), [&stopper](const Sligger& slig) { return slig.mHeld && slig.mGuid == stopper.mTlv; }));
                });
            }
        }
    }
    return owed;
}

// What the line of that variant waits for first and is not so yet (none: no fact)
static Fact FirstWaitOf(const WorldView& view, const Action& action, std::size_t variant)
{
    const Lines lines = action.InputToPerform(view);
    const Line line = variant < lines.size() ? lines[variant] : Line();
    const auto wait = std::find_if(line.begin(), line.end(), [&view](const auto& step) { return step.mKind == BotCore::Step::Kind::eUntil && !view.IsTrue(step.mFact); });
    return wait == line.end() ? Fact() : wait->mFact;
}

// The ask for one variant of an action at one width. For the next ask of a chain (then) nothing of the step under way is touched or logged.
Bot::Ask Runner::MakeAsk(const WorldView& view, const Action& action, s32 stage, std::size_t variant, bool then)
{
    Bot::Ask ask;
    ask.mLine = AskLineOf(view, action, variant);
    ask.mStarts = action.FindsItsMoment() ? Bot::Starts{0, 0, 1, 1} : Widen::StartsOf(stage);
    ask.mSafeAfter = action.TakesHisFloorAway(view) ? 0 : action.WaitsThere() ? Widen::Stay() : Widen::Tail();
    WatchHimDown(ask, view, action, variant);
    ask.mHorizon = kHorizonFrames;
    ask.mMaxTries = Widen::TriesOf(stage);
    if (!then && (mLater > 0 || mFrameByFrame))
    {
        ask.mStarts = LaterStarts();
        ask.mMaxTries = Widen::TriesOf(ask.mStarts);
    }
    SetOutAsTheBestDid(ask, then || stage != 1 ? nullptr : NeedOf(action));
    if (!then && mCloseUp >= 0)
    {
        ask.mStarts = CloseStarts();
        ask.mMaxTries = 2 * (ask.mStarts.mLast - ask.mStarts.mFirst + 1);
    }
    SetDrivenBody(ask, view, action);
    ask.mEndsOnlyOnce = ask.mEndsPossession ? OnlyOnceItIsDone(action, [&](const Fact& fact) { return LiveOf(view, fact); }) : nullptr;
    ask.mGoNow = then || mCloseUp < 0; // (a closer look goes by its starts only)
    ask.mWatchMudokons = mMindsMudokons;
    ask.mMindsBitesOf = WhoseBitesHeMinds(action, view);
    ask.mTrace = true; // (the action that is to follow as well: what stops it is seen as it happens)
    ask.mTraceNote = [this](Bot::GameNote& note) { mAsk.Probe(note); };
    if (!then)
    {
        mLastLine = ask.mLine;
        mFirstWait = FirstWaitOf(view, action, variant);
        LogAsk(view, action);
        ask.mPlay = true;
    }
    std::vector<std::function<bool()>> done;
    Bot::Mix key;
    // (a way inside the path may not lead over an exit's cells: only the action that leaves it may)
    ask.mMayLeavePath = false;
    const Facts later = action.ComesLater();
    for (const Fact& fact : action.ExpectedResult())
    {
        ask.mMayLeavePath = ask.mMayLeavePath || KindOf(fact) == FactKind::eLeft;
        // (who is the next one a chant takes is only what the plan goes on with: a Slig let go on another screen than Abe's leaves none to be seen)
        if (IsObservable(fact) && KindOf(fact) != FactKind::eFirst && std::find(later.begin(), later.end(), fact) == later.end())
        {
            done.push_back(LiveOf(view, fact));
            key.Add(KeyOfLive(view, fact));
            if (KindOf(fact) == FactKind::eHolds && fact.mValue != 0)
            {
                ask.mStays = done.back();
            }
        }
    }
    ask.mDone.mKind = Bot::Goal::Kind::eFact;
    const std::vector<std::function<bool()>> owed = OwedBy(action);
    ask.mDone.mKey = owed.empty() ? key.Add(done.size()).Value() : Bot::Goal::kOfItsOwn;
    ask.mDone.mFact = [done, owed](bool lineOver) {
        return lineOver && std::all_of(done.begin(), done.end(), [](const auto& f) { return f(); }) && std::all_of(owed.begin(), owed.end(), [](const auto& f) { return f(); });
    };
    AddKeeps(ask, view, action, then);
    return ask;
}

// The map has a way there but for things that lie in it (a mine before a portal, a lift that stands at another stop): they are what the never is about, and what blows them up or brings it ends it
bool Runner::ThingsBarIt(const Action& action, const WorldView& view, const std::vector<s32>& things)
{
    for (const s32 at : things)
    {
        const Bot::NavFeature& thing = view.Map().Input().mFeatures[static_cast<std::size_t>(at)];
        Never::Stopper stopper = Never::OfThing(thing);
        stopper.mKey = KeyOf(stopper);
        mStoppers.push_back(stopper);
        if (thing.mKind == Bot::FeatureKind::eBarrier && thing.mSwitch > 1)
        {
            mGates[{action.Text(), thing.mSwitch}] = thing.mStartClosed ? 1 : 0;
        }
    }
    if (!things.empty())
    {
        SayNever(action, Bot::Answer(), false);
    }
    return !things.empty();
}

// He lets go of the Slig and goes himself then, and the map has no way for him but for a thing that is away (a lift the Slig has ridden): it is brought before he lets
// go, when there may be nobody to bring it any more
bool Runner::NoWayOnceHeLetsGo(const Action& action, const WorldView& view)
{
    const Action* next = action.EndsPossession() && mAt + 1 < mPlan.mSteps.size() ? mOffers.All()[static_cast<std::size_t>(mPlan.mSteps[mAt + 1])].get() : nullptr;
    Place place;
    if (!next || next->WhoDoes().mKind != Who::Kind::eAbe || !next->Destination(place) || view.CellOf(Who::Abe()) < 0 || !next->InputToPerform(view).empty())
    {
        return false;
    }
    return ThingsBarIt(*next, view, view.ThingsBefore(view.CellOf(Who::Abe()), view.CellsOf(place)));
}

// The map has a way there but for the beast he rides, and the path has a bell that brings one: the bell is what the never is about, and who rings it ends it
bool Runner::ABellBringsIt(const Action& action, const WorldView& view, const std::vector<Cell>& cells)
{
    if (view.TheBeast().mBells.empty() || !view.WayWantsTheBeast(mAtCell, cells))
    {
        return false;
    }
    for (const Beast::Bell& bell : view.TheBeast().mBells)
    {
        Never::Stopper stopper;
        stopper.mType = ReliveTypes::eBellHammer;
        stopper.mGuid = bell.mGuid;
        stopper.mTlv = bell.mGuid;
        stopper.mSwitch = bell.mSwitch;
        stopper.mKey = KeyOf(stopper);
        stopper.mCount = 1;
        mStoppers.push_back(stopper);
    }
    SayNever(action, Bot::Answer(), false);
    return true;
}

// An action with no line from where he stands (no cell of its place has a way): a never nobody named, so nothing is waited for
void Runner::NoLine(const Action& action, const WorldView& view)
{
    Place place;
    const bool hisWay = action.WhoDoes().mKind == Who::Kind::eAbe && action.Destination(place);
    if (hisWay && (ThingsBarIt(action, view, view.ThingsBefore(mAtCell, view.CellsOf(place))) || ABellBringsIt(action, view, view.CellsOf(place))))
    {
        return;
    }
    if (DropStop(action, 0))
    {
        return; // (he has got past it by another plan: what it was for is asked from where he is now, not owed it for ever. Bonewerkz: the cell before the drills, from beyond them)
    }
    mNoLine.erase(action.Text());
    mNoLine.insert({action.Text(), mAtCell});
    mNoWayTo.erase(action.Text());
    hisWay ? void(mNoWayTo.insert({action.Text(), {place, view.CellsOf(place)}})) : void();
    mAsk.Log("[core] no line for " + action.Text() + " from cell " + std::to_string(mAtCell) + " " + action.WhyNoLine(view));
    mCount.mNoLines++;
    mHavePlan = false;
}

} // namespace BotCore
