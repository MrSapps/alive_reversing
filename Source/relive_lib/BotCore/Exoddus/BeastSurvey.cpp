#include "BeastSurvey.hpp"
#include "BeastErrand.hpp"
#include "../../Bot/World/GameSide.hpp"
#include "../../Collisions.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

static const s32 kLevel = 12;             // search: a line this near under its feet is its floor
static const s32 kRingOver = 260;         // search: how far over the floor a ring may hang that it is walked under
static const s32 kStepsOn = 2;            // search: the cells it may walk on for once the key is let go
static const s32 kWebOver = 100;          // search: how far over the floor a web may end that it jumps up to
static const s32 kWebNear = 750;          // search: a web this far off is walked to
static const std::size_t kSpots = 120;    // search: a bound on the places of one survey
static const s32 kAsksAtMost = 1000;      // search: a bound on its questions
static const s32 kTimesNotTaken = 3;      // search: so often it is asked again when the chant did not take it
static const s32 kSame = 6;               // search: two places nearer than this are one
static const u32 kKeys[] = {Bot::Btn::eUp, Bot::Btn::eDown, Bot::Btn::eHop, Bot::Btn::eLeft, Bot::Btn::eRight};

static bool Same(const Bot::NavErrand::Leg& a, const Bot::NavErrand::Leg& b)
{
    return a.mKeys == b.mKeys && a.mTo == b.mTo && a.mLeft == b.mLeft && a.mTwice == b.mTwice;
}

static bool IsFloor(const Bot::NavLine& line)
{
    return line.mType == static_cast<s32>(eLineTypes::eFloor_0) || line.mType == static_cast<s32>(eLineTypes::eBackgroundFloor_4);
}

static bool IsUnder(const Bot::NavLine& floor, s32 x, s32 y)
{
    return IsFloor(floor) && std::abs(floor.mY1 - y) <= kLevel && x >= std::min(floor.mX1, floor.mX2) && x <= std::max(floor.mX1, floor.mX2);
}

std::vector<Bot::NavErrand::Leg> BeastSurvey::LegsFrom(const Bot::NavInput& map, const std::vector<Lever>& rings, s32 x, s32 y)
{
    std::vector<Bot::NavErrand::Leg> legs;
    const auto walkTo = [&](s32 to) {
        const Bot::NavErrand::Leg leg = {0, to, to < x, false};
        if (std::abs(to - x) > kSame && to >= 0 && std::none_of(legs.begin(), legs.end(), [&leg](const auto& l) { return Same(l, leg); }))
        {
            legs.push_back(leg);
        }
    };
    const bool far = std::any_of(map.mLines.begin(), map.mLines.end(), [x, y](const Bot::NavLine& line) { return IsUnder(line, x, y) && line.mType == static_cast<s32>(eLineTypes::eBackgroundFloor_4); });
    const s32 cell = Bot::NavGraph::GridStep(far); // (in the background it goes by smaller steps)
    for (const Lever& ring : rings)
    {
        // (let go, it walks on to the end of its step or two: how many it needs the game says)
        for (s32 before = 0; ring.mY < y && y - ring.mY <= kRingOver && before <= kStepsOn; before++)
        {
            walkTo(ring.mX < x ? ring.mX + before * cell : ring.mX - before * cell);
        }
    }
    for (const Bot::NavFeature& web : map.mFeatures)
    {
        const s32 at = (web.mX1 + web.mX2) / 2;
        const s32 step = Bot::NavGraph::GridStep(web.mHalf);
        if (web.mKind == Bot::FeatureKind::eWeb && std::abs(at - x) <= kWebNear && web.mY2 >= y - kWebOver)
        {
            walkTo(at); // (under it to jump up, or a step before it to take hold of it from a floor beside it)
            walkTo(at < x ? at + step : at - step);
        }
    }
    for (const Bot::NavLine& line : map.mLines)
    {
        const s32 left = std::min(line.mX1, line.mX2);
        const s32 right = std::max(line.mX1, line.mX2);
        if (IsUnder(line, x, y))
        {
            const s32 step = Bot::NavGraph::GridStep(line.mType == static_cast<s32>(eLineTypes::eBackgroundFloor_4)) / 2;
            walkTo(left + step);
            walkTo(right - step);
        }
    }
    // (the nearer ones first: where a walk ends short, the farther ones of that side need not be asked)
    std::stable_sort(legs.begin(), legs.end(), [x](const auto& a, const auto& b) { return std::abs(a.mTo - x) < std::abs(b.mTo - x); });
    for (const u32 keys : kKeys)
    {
        legs.push_back({keys, -1, false});
    }
    legs.push_back({Bot::Btn::eUp, -1, false, true});
    return legs;
}

void BeastSurvey::Begin(const Bot::NavInput&, u32 beast, const std::vector<Lever>& rings)
{
    mBeast = beast;
    mRings = rings;
    mReached.assign(1, {});
    mAt = 0;
    mLeg = 0;
    mAsked = 0;
    mEnds.clear();
    mFound.clear();
}

std::vector<Bot::NavErrand::Leg> BeastSurvey::InHand() const
{
    std::vector<Bot::NavErrand::Leg> legs = mReached[mAt].mLegs;
    if (mLeg < mReached[mAt].mNext.size())
    {
        legs.push_back(mReached[mAt].mNext[mLeg]);
    }
    return legs;
}

static bool OnOneFloor(const Bot::NavInput& map, const BeastSurvey::Spot& a, const BeastSurvey::Spot& b)
{
    return std::any_of(map.mLines.begin(), map.mLines.end(), [&](const Bot::NavLine& line) { return IsUnder(line, a.mX, a.mY) && IsUnder(line, b.mX, b.mY); });
}

// It was seen to get no further than short of some place that way, on that floor and with the same rings pulled
bool BeastSurvey::IsBeyondAnEnd(const Spot& from, const Bot::NavErrand::Leg& leg) const
{
    return leg.mTo >= 0 && std::any_of(mEnds.begin(), mEnds.end(), [&](const End& end) {
               const s32 side = end.mLeft ? -1 : 1;
               return end.mLeft == leg.mLeft && end.mPulled == from.mPulled && std::abs(end.mY - from.mY) <= kLevel && (leg.mTo - end.mShortOf) * side >= 0 && (end.mShortOf - from.mX) * side > 0;
           });
}

// The next leg that may lead somewhere, of this place or of the ones after it
void BeastSurvey::GoOn()
{
    for (++mLeg; mAt < mReached.size(); mLeg = 0, mAt++)
    {
        while (mLeg < mReached[mAt].mNext.size() && IsBeyondAnEnd(mReached[mAt].mSpot, mReached[mAt].mNext[mLeg]))
        {
            mLeg++;
        }
        if (mLeg < mReached[mAt].mNext.size())
        {
            return;
        }
    }
}

// (the first answer is to being taken over alone: where it stands then, and what it can do from there)
bool BeastSurvey::Took(const Bot::NavInput& map, const Spot& spot)
{
    const std::vector<Bot::NavErrand::Leg> legs = InHand();
    const bool first = mReached[0].mNext.empty();
    mAsked++;
    if (first)
    {
        mReached[0].mSpot = spot;
        mReached[0].mNext = spot.mCame ? LegsFrom(map, mRings, spot.mX, spot.mY) : std::vector<Bot::NavErrand::Leg>();
        return spot.mCame;
    }
    bool pulls = false;
    for (const s32 pulled : spot.mCame ? spot.mPulled : std::vector<s32>())
    {
        const auto& before = mReached[mAt].mSpot.mPulled;
        const bool known = std::any_of(mFound.begin(), mFound.end(), [pulled](const Bot::NavErrand& e) { return e.mSwitch == pulled; });
        pulls = pulls || std::find(before.begin(), before.end(), pulled) == before.end();
        if (!known)
        {
            mFound.push_back({mBeast, pulled, legs});
        }
    }
    const bool seen = std::any_of(mReached.begin(), mReached.end(), [&spot](const Reach& r) { return std::abs(r.mSpot.mX - spot.mX) <= kSame && std::abs(r.mSpot.mY - spot.mY) <= kSame && r.mSpot.mPulled == spot.mPulled; });
    // (it has walked this floor from another place on it, with the same rings pulled: where that leads is asked already, and so is every place a walk stops at. What it does with a key
    // there is a matter of the spot; where a step or a hop along the floor puts it down is none to go on from)
    const bool walked = std::any_of(mReached.begin(), mReached.end(), [&](const Reach& r) { return r.mSpot.mPulled == spot.mPulled && OnOneFloor(map, r.mSpot, spot); });
    const bool byAKey = !legs.empty() && legs.back().mTo < 0;
    if (spot.mCame && !seen && !(walked && byAKey) && mReached.size() < kSpots)
    {
        std::vector<Bot::NavErrand::Leg> next = LegsFrom(map, mRings, spot.mX, spot.mY);
        if (walked)
        {
            next.erase(std::remove_if(next.begin(), next.end(), [](const Bot::NavErrand::Leg& leg) { return leg.mTo >= 0; }), next.end());
        }
        mReached.push_back({legs, next, spot});
    }
    if (spot.mRanOut && !legs.empty() && legs.back().mTo >= 0)
    {
        mEnds.push_back({mReached[mAt].mSpot.mY, legs.back().mTo, legs.back().mLeft, mReached[mAt].mSpot.mPulled});
    }
    GoOn();
    return mAt < mReached.size() && mFound.size() < mRings.size() && mAsked < kAsksAtMost;
}

// (the last leg of what was asked, where it stood before it and what came of it)
void BeastSurvey::LogLeg(const Bot::Answer& answer, AskPort& port) const
{
    const Spot& from = mReached[mAt].mSpot;
    const std::vector<Bot::NavErrand::Leg> legs = InHand();
    const bool passed = answer.mVerdict == Bot::Verdict::ePass;
    const std::string end = passed ? " it stands at " + std::to_string(mSpot->mX) + "," + std::to_string(mSpot->mY) + ", pulled " + std::to_string(mSpot->mPulled.size()) : answer.mStops.empty() ? std::string(" no answer") : " stop kind " + std::to_string(static_cast<s32>(answer.mStops[0].mKind)) + " " + answer.mStops[0].mFact + " frame " + std::to_string(answer.mStops[0].mFrame);
    port.Log("[core] leg from " + std::to_string(from.mX) + "," + std::to_string(from.mY) + (legs.empty() ? " none" : legs.back().mTo >= 0 ? " to " + std::to_string(legs.back().mTo) : (legs.back().mTwice ? " twice keys " : " keys ") + std::to_string(legs.back().mKeys)) + ":" + end);
}

Bot::Ask BeastSurvey::AskOf(const View& view, AskPort& port) const
{
    Line line = BeastErrand::TakeIt(mBeast);
    for (const Bot::NavErrand::Leg& leg : InHand())
    {
        const Line steps = BeastErrand::TheLeg(mBeast, leg);
        line.insert(line.end(), steps.begin(), steps.end());
    }
    Bot::Ask ask;
    ask.mLine = ToAskLine(Who::Abe(), line, view.Map(), [&port](const Fact& fact) { return port.Live(fact); });
    const std::shared_ptr<Spot> spot = mSpot;
    std::vector<std::pair<s32, std::function<bool()>>> rings;
    std::transform(mRings.begin(), mRings.end(), std::back_inserter(rings), [&port](const Lever& ring) { return std::make_pair(ring.mSwitch, port.Live(SwitchIs(ring.mSwitch, ring.mValueAfterPull))); });
    const auto noted = [spot, rings]() {
        spot->mCame = Bot::GameSide::Now().MountStands(spot->mX, spot->mY);
        spot->mPulled.clear();
        for (const auto& [ring, pulled] : rings)
        {
            pulled() ? spot->mPulled.push_back(ring) : void();
        }
        return spot->mCame;
    };
    ask.mLine.push_back(Bot::LineStep::Until(noted, kUntilCap, "it stands"));
    ask.mStarts = {0, 0, 1, 1};
    ask.mMaxTries = 1;
    ask.mHorizon = kUntilCap * static_cast<s32>(ask.mLine.size());
    ask.mSafeAfter = 0;
    ask.mWatchMudokons = false;
    ask.mGoNow = true;
    return ask;
}

bool BeastSurvey::Step(const View& view, AskPort& port, bool mayBegin)
{
    const Bot::NavInput& map = view.Map().Input();
    if (mTicket != 0)
    {
        const Bot::Answer* answer = port.Get(mTicket);
        if (!answer)
        {
            return true;
        }
        mTicket = 0;
        LogLeg(*answer, port);
        // (not taken over: another was nearer to him, or it was off his screen. That says nothing of what it can do: it is asked again once it is wanted again)
        if (mAsked == 0 && answer->mVerdict != Bot::Verdict::ePass && ++mNotTaken[mBeast] < kTimesNotTaken)
        {
            view.Map().WantErrands(0);
            return false;
        }
        Spot failed;
        failed.mRanOut = !answer->mStops.empty() && answer->mStops[0].mKind == Bot::StopKind::eFactNotTrue;
        if (!Took(map, answer->mVerdict == Bot::Verdict::ePass ? *mSpot : failed))
        {
            view.Map().NoteErrands(mBeast, mSwitches, mFound);
            mNews = !mFound.empty();
            port.Log("[core] hunter#" + std::to_string(mBeast) + " taken over, asked of the game: " + std::to_string(mReached.size()) + " places, " + std::to_string(mAsked) + " asks, " + std::to_string(mFound.size()) + " of " + std::to_string(mRings.size()) + " rings");
            std::string stood;
            std::for_each(mReached.begin(), mReached.end(), [&stood](const Reach& reach) { stood += " " + std::to_string(reach.mSpot.mX) + "," + std::to_string(reach.mSpot.mY); });
            port.Log("[core] it stood at" + stood);
            for (const Bot::NavErrand& errand : mFound)
            {
                std::string legs;
                for (const Bot::NavErrand::Leg& leg : errand.mLegs)
                {
                    legs += leg.mTo >= 0 ? " to " + std::to_string(leg.mTo) : (leg.mTwice ? " twice keys " : " keys ") + std::to_string(leg.mKeys);
                }
                port.Log("[core] ring of switch " + std::to_string(errand.mSwitch) + ":" + legs);
            }
            return false;
        }
    }
    else
    {
        const Cell here = view.CellOf(Who::Abe());
        const auto taken = std::find_if(view.Hunters().begin(), view.Hunters().end(), [&](const Hunter& h) { return h.mId == view.Map().ErrandsWanted() && h.mCanBeTaken && h.mCell >= 0 && here >= 0 && view.ScreenOfCell(h.mCell) == view.ScreenOfCell(here) && !view.Map().ErrandsKnownOf(h.mId, BeastErrand::SwitchesOf(view)); });
        const std::vector<Lever> rings = mayBegin && taken != view.Hunters().end() ? BeastErrand::RingsNotPulled(view) : std::vector<Lever>();
        if (rings.empty() || !port.CanAsk())
        {
            return false;
        }
        Begin(map, taken->mId, rings);
        mSwitches = BeastErrand::SwitchesOf(view);
    }
    mSpot = std::make_shared<Spot>();
    mTicket = port.Put(AskOf(view, port));
    return true;
}

} // namespace BotCore
