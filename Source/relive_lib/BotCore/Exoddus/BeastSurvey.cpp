#include "BeastSurvey.hpp"
#include "BeastErrand.hpp"
#include "../../Bot/World/GameSide.hpp"
#include "../../Collisions.hpp"
#include <algorithm>
#include <cstdlib>

namespace BotCore {

static const s32 kLevel = 12;             // search: a line this near under its feet is its floor
static const s32 kRingOver = 260;         // search: how far over the floor a ring may hang that it is walked under
static const s32 kWebNear = 750;          // search: a web this far off is walked to
static const std::size_t kSpots = 60;     // search: a bound on the places of one survey
static const s32 kAsksAtMost = 400;       // search: a bound on its questions
static const s32 kSame = 6;               // search: two places nearer than this are one
static const u32 kKeys[] = {Bot::Btn::eUp, Bot::Btn::eDown, Bot::Btn::eHop, Bot::Btn::eLeft, Bot::Btn::eRight};

static bool Same(const Bot::NavErrand::Leg& a, const Bot::NavErrand::Leg& b)
{
    return a.mKeys == b.mKeys && a.mTo == b.mTo && a.mLeft == b.mLeft;
}

std::vector<Bot::NavErrand::Leg> BeastSurvey::LegsFrom(const Bot::NavInput& map, const std::vector<Lever>& rings, s32 x, s32 y)
{
    std::vector<Bot::NavErrand::Leg> legs;
    const auto walkTo = [&](s32 to) {
        const Bot::NavErrand::Leg leg = {0, to, to < x};
        if (std::abs(to - x) > kSame && to >= 0 && std::none_of(legs.begin(), legs.end(), [&leg](const auto& l) { return Same(l, leg); }))
        {
            legs.push_back(leg);
        }
    };
    for (const Lever& ring : rings)
    {
        ring.mY < y && y - ring.mY <= kRingOver ? walkTo(ring.mX) : void();
    }
    for (const Bot::NavFeature& web : map.mFeatures)
    {
        const s32 at = (web.mX1 + web.mX2) / 2;
        const s32 step = Bot::NavGraph::GridStep(web.mHalf);
        if (web.mKind == Bot::FeatureKind::eWeb && std::abs(at - x) <= kWebNear && web.mY2 >= y - kLevel)
        {
            walkTo(at); // (under it to jump up, or a step before it to take hold of it from a floor beside it)
            walkTo(at < x ? at + step : at - step);
        }
    }
    for (const Bot::NavLine& line : map.mLines)
    {
        const bool floor = line.mType == static_cast<s32>(eLineTypes::eFloor_0) || line.mType == static_cast<s32>(eLineTypes::eBackgroundFloor_4);
        const s32 left = std::min(line.mX1, line.mX2);
        const s32 right = std::max(line.mX1, line.mX2);
        if (floor && std::abs(line.mY1 - y) <= kLevel && x >= left && x <= right)
        {
            const s32 step = Bot::NavGraph::GridStep(line.mType == static_cast<s32>(eLineTypes::eBackgroundFloor_4)) / 2;
            walkTo(left + step);
            walkTo(right - step);
        }
    }
    for (const u32 keys : kKeys)
    {
        legs.push_back({keys, -1, false});
    }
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
    if (spot.mCame && !seen && mReached.size() < kSpots)
    {
        mReached.push_back({legs, LegsFrom(map, mRings, spot.mX, spot.mY), spot});
    }
    if (++mLeg >= mReached[mAt].mNext.size())
    {
        mLeg = 0;
        mAt++;
    }
    return mAt < mReached.size() && mFound.size() < mRings.size() && mAsked < kAsksAtMost;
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
        if (mAsked == 0 && !answer->mStops.empty())
        {
            const Bot::Answer::Stop& stop = answer->mStops[0];
            port.Log("[core] hunter#" + std::to_string(mBeast) + " is not taken over: stop kind " + std::to_string(static_cast<s32>(stop.mKind)) + " " + stop.mFact + " step " + std::to_string(stop.mPrim) + " frame " + std::to_string(stop.mFrame));
        }
        if (!Took(map, answer->mVerdict == Bot::Verdict::ePass ? *mSpot : Spot()))
        {
            view.Map().NoteErrands(mBeast, mSwitches, mFound);
            port.Log("[core] hunter#" + std::to_string(mBeast) + " taken over, asked of the game: " + std::to_string(mReached.size()) + " places, " + std::to_string(mAsked) + " asks, " + std::to_string(mFound.size()) + " of " + std::to_string(mRings.size()) + " rings");
            for (const Bot::NavErrand& errand : mFound)
            {
                std::string legs;
                for (const Bot::NavErrand::Leg& leg : errand.mLegs)
                {
                    legs += leg.mTo >= 0 ? " to " + std::to_string(leg.mTo) : " keys " + std::to_string(leg.mKeys);
                }
                port.Log("[core] ring of switch " + std::to_string(errand.mSwitch) + ":" + legs);
            }
            return false;
        }
    }
    else
    {
        const Cell here = view.CellOf(Who::Abe());
        const auto taken = std::find_if(view.Hunters().begin(), view.Hunters().end(), [&](const Hunter& h) { return h.mCanBeTaken && h.mCell >= 0 && here >= 0 && view.ScreenOfCell(h.mCell) == view.ScreenOfCell(here) && !view.Map().ErrandsKnownOf(h.mId, BeastErrand::SwitchesOf(view)); });
        const std::vector<Lever> rings = mayBegin && taken != view.Hunters().end() ? BeastErrand::RingsOutOfReach(view) : std::vector<Lever>();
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
