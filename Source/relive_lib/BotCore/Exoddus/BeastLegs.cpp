#include "BeastSurvey.hpp"
#include "../../Collisions.hpp"
#include <algorithm>
#include <cstdlib>

// What a Paramite or a Scrab he holds may do from the place it stands in: the walks and the keys that are worth asking the game about.
namespace BotCore {

static const s32 kLevel = 12;             // search: a line this near under its feet is its floor
static const s32 kSame = 6;               // search: two places nearer than this are one
static const s32 kRingOver = 260;         // search: how far over the floor a ring may hang that it is walked under
static const s32 kStepsOn = 2;            // search: the cells it may walk on for once the key is let go
static const s32 kWebOver = 100;          // search: how far over the floor a web may end that it jumps up to
static const s32 kHopLong = 4;            // search: the cells of a hop: from no further off it may come down right under a ring
static const s32 kWebNear = 750;          // search: a web this far off is walked to
static const s32 kMoments = 5;             // search: how many later moments a hop near a ring is asked at
static const s32 kMomentsApart = 8;       // search: the turns between them
static const u32 kKeys[] = {Bot::Btn::eUp, Bot::Btn::eDown, Bot::Btn::eHop, Bot::Btn::eLeft, Bot::Btn::eRight};

static bool Same(const Bot::NavErrand::Leg& a, const Bot::NavErrand::Leg& b)
{
    return a.mKeys == b.mKeys && a.mTo == b.mTo && a.mLeft == b.mLeft && a.mTwice == b.mTwice && a.mTap == b.mTap && a.mWait == b.mWait;
}

static bool IsFloor(const Bot::NavLine& line)
{
    return line.mType == static_cast<s32>(eLineTypes::eFloor_0) || line.mType == static_cast<s32>(eLineTypes::eBackgroundFloor_4);
}

bool BeastSurvey::IsUnder(const Bot::NavLine& floor, s32 x, s32 y)
{
    return IsFloor(floor) && std::abs(floor.mY1 - y) <= kLevel && x >= std::min(floor.mX1, floor.mX2) && x <= std::max(floor.mX1, floor.mX2);
}

// The ring hangs over there, a hop off at most: the very cell it stands in counts then, a ring is pulled from right under it only
bool BeastSurvey::IsOverhead(const Lever& ring, s32 x, s32 y)
{
    return ring.mY < y && y - ring.mY <= kRingOver && std::abs(ring.mX - x) <= kHopLong * Bot::NavGraph::GridStep(false);
}

// By single steps, and a hop at other moments: the first tap may only turn it round, the next is the step; rocks may fall in the gap before the ring
static void NearARing(std::vector<Bot::NavErrand::Leg>& legs)
{
    for (const bool twice : {false, true})
    {
        legs.push_back({Bot::Btn::eLeft, -1, true, twice, true});
        legs.push_back({Bot::Btn::eRight, -1, false, twice, true});
    }
    for (s32 moment = 1; moment <= kMoments; moment++)
    {
        legs.push_back({Bot::Btn::eHop, -1, false, false, false, moment * kMomentsApart});
    }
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
            // (and short of them: let go at the very end it walks on over it, and a gap is hopped from the last cell)
            for (s32 before = 0; before <= kStepsOn; before++)
            {
                walkTo(left + step + before * cell);
                walkTo(right - step - before * cell);
            }
        }
    }
    // (the nearer ones first: where a walk ends short, the farther ones of that side need not be asked)
    std::stable_sort(legs.begin(), legs.end(), [x](const auto& a, const auto& b) { return std::abs(a.mTo - x) < std::abs(b.mTo - x); });
    for (const u32 keys : kKeys)
    {
        legs.push_back({keys, -1, false});
    }
    legs.push_back({Bot::Btn::eUp, -1, false, true});
    if (std::any_of(rings.begin(), rings.end(), [x, y](const Lever& ring) { return IsOverhead(ring, x, y); }))
    {
        NearARing(legs);
    }
    return legs;
}

std::string BeastSurvey::TextOf(const Bot::NavErrand::Leg& leg)
{
    return leg.mTo >= 0 ? " to " + std::to_string(leg.mTo) : std::string(leg.mWait > 0 ? " waits " + std::to_string(leg.mWait) : "") + (leg.mTwice ? " twice" : "") + (leg.mTap ? " tap keys " : " keys ") + std::to_string(leg.mKeys);
}

} // namespace BotCore
