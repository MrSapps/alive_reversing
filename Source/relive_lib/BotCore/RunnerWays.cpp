#include "Runner.hpp"
#include <algorithm>

// A way whose starts all failed gives way to another one: the jumps and drops of it a try died in cost more from now on, so that the map's cheapest way
// is one round them. Only the order: with no other way it is the same way again, and an edge costs what it did once what stopped him there has changed.
namespace BotCore {

// The edges of the line the failed tries were in the middle of (a stop names its step of the ask's line, which has several for an edge)
void Runner::NoteDyingEdges(const Action& action, const View& view, const Bot::Answer& answer)
{
    const Lines lines = action.Do(view);
    if (action.WhoDoes().mKind != Who::Kind::eAbe || mVariant >= lines.size())
    {
        return;
    }
    const LiveFact none = [](const Fact&) { return []() { return false; }; };
    s32 begins = 0;
    for (const BotCore::Step& step : lines[mVariant])
    {
        const s32 ends = begins + static_cast<s32>(ToAskLine(action.WhoDoes(), {step}, view.Map(), none).size());
        for (const Bot::Answer::Stop& stop : answer.mStops)
        {
            const bool known = std::any_of(mDearEdges.begin(), mDearEdges.end(), [&step](const DearEdge& dear) { return dear.mEdge == step.mEdge; });
            if (step.mKind == BotCore::Step::Kind::eEdge && begins <= stop.mPrim && stop.mPrim < ends && stop.mKind != Bot::StopKind::eKeepBroken && !known)
            {
                DearEdge dear;
                dear.mEdge = step.mEdge;
                dear.mStopper.mType = stop.mBy;
                dear.mStopper.mGuid = stop.mById;
                dear.mStopper.mTlv = stop.mByTlv;
                dear.mStopper.mSwitch = stop.mBy == ReliveTypes::eNone ? -1 : view.SwitchOfThing(NumberOfGuid(stop.mByTlv));
                dear.mStopper.mObject = stop.mBy == ReliveTypes::eNone ? 0 : mAsk.StopperKey(stop.mBy, stop.mById);
                dear.mStopper.mKey = stop.mBy == ReliveTypes::eNone ? 0 : KeyOf(dear.mStopper);
                mDearEdges.push_back(dear);
            }
        }
        begins = ends;
    }
}

std::vector<s32> Runner::DearEdges() const
{
    std::vector<s32> edges;
    for (const DearEdge& dear : mDearEdges)
    {
        // (nothing named, or not seen yet when it was noted: nothing says that it has changed)
        const bool unknown = dear.mStopper.mType == ReliveTypes::eNone || dear.mStopper.mObject == 0;
        if (dear.mInForce && (unknown || KeyOf(dear.mStopper) == dear.mStopper.mKey))
        {
            edges.push_back(dear.mEdge);
        }
    }
    return edges;
}

static bool SameLines(const Lines& a, const Lines& b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Line& l, const Line& m) {
               return l.size() == m.size() && std::equal(l.begin(), l.end(), m.begin(), [](const Step& s, const Step& t) { return s.mKind == t.mKind && s.mEdge == t.mEdge && s.mCell == t.mCell; });
           });
}

// True when the edges the tries died in, once dear, make the action's ways others: it is asked again by those, from the narrowest width
bool Runner::AnotherWay(const Action& action, const View& view)
{
    const Lines before = action.Do(view);
    std::string names;
    for (DearEdge& dear : mDearEdges)
    {
        if (!dear.mInForce)
        {
            const Bot::NavEdge& edge = view.Map().Edges()[static_cast<std::size_t>(dear.mEdge)];
            const Bot::NavNode& from = view.Map().Nodes()[static_cast<std::size_t>(edge.mFrom)];
            names += std::string(names.empty() ? "" : ", ") + Bot::EdgeKindName(edge.mKind) + " at " + std::to_string(from.mX) + "," + std::to_string(from.mY);
            dear.mInForce = true;
        }
    }
    if (names.empty())
    {
        return false;
    }
    view.SetDearEdges(DearEdges());
    const bool another = !SameLines(before, action.Do(view));
    mAsk.Log("[core] " + action.Text() + ": no start gets past: " + names + (another ? ": another way" : ": there is no other way"));
    if (another)
    {
        mStage = 0;
        mVariant = 0;
        mBadVariants.clear();
        mAlike = true;
        mAlikeLater = false;
        mAlikeHits.clear();
        mHits.clear();
    }
    return another;
}

} // namespace BotCore
