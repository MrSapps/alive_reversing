#include "Explain.hpp"
#include "../ObjectTypes.hpp"
#include <algorithm>
#include <set>

namespace BotCore {

static const u32 kWordBits = 32; // packing
static const s32 kMaxDepth = 5; // search: how far back the sentence walks

// Which creatures a Changed(id) is about: the stoppers of the never that has that id (their class and TLV), so the line says what has to change
static std::string NamesOfWhatChanges(const Fact& fact, const std::vector<Never>& nevers)
{
    if (KindOf(fact) != FactKind::eChanged)
    {
        return "";
    }
    std::string out;
    for (const Never& never : nevers)
    {
        for (const Never::Stopper& stopper : never.mStoppers)
        {
            if (never.mStopperId == IdOf(fact) || NumberOfGuid(stopper.mTlv) == IdOf(fact))
            {
                out += std::string(out.empty() ? "" : ", ") + ReliveTypeName(stopper.mType) + " tlv " + stopper.mTlv.ToString() + " (never of " + never.mAction + ")";
            }
        }
    }
    return out.empty() ? "" : " [" + out + "]";
}

// "fact needs ...": the first action that makes it and the first of its needs that is not true and has no way, recursively
static void Walk(const View& view, const std::vector<Bot::Goap::Action>& actions, const Fact& fact, s32 depth, std::set<u64>& seen, const std::vector<Never>& nevers, std::string& out)
{
    const u64 key = (static_cast<u64>(fact.mKey) << kWordBits) | static_cast<u32>(fact.mValue);
    if (view.IsTrue(fact) || !seen.insert(key).second)
    {
        return;
    }
    s32 makers = 0;
    for (const Bot::Goap::Action& action : actions)
    {
        if (std::find(action.mEffects.begin(), action.mEffects.end(), fact) == action.mEffects.end())
        {
            continue;
        }
        makers++;
        if (depth >= kMaxDepth)
        {
            continue;
        }
        for (const Fact& need : action.mPre)
        {
            if (!view.IsTrue(need))
            {
                out += "; " + FactText(fact) + " <- " + action.mName + " needs " + FactText(need);
                Walk(view, actions, need, depth + 1, seen, nevers, out);
                break;
            }
        }
    }
    if (makers == 0)
    {
        out += "; " + FactText(fact) + ": no action makes it" + NamesOfWhatChanges(fact, nevers);
    }
}

std::string Explain(const View& view, const Offers& offers, const Facts& goal, const std::vector<Never>& nevers)
{
    std::string out = "view: " + std::to_string(view.Mudokons().size()) + " Mudokons, " + std::to_string(view.Portals().size()) + " portals, " + std::to_string(view.Levers().size()) + " levers, Abe in cell " +
                      std::to_string(view.CellOf(Who::Abe())) + ", " + std::to_string(offers.All().size()) + " offers";
    for (const Mudokon& mud : view.Mudokons())
    {
        out += "; Mudokon#" + std::to_string(mud.mId) + (mud.mAlive ? "" : " gone") + " talk cells " + std::to_string(mud.mTalkCells.size());
    }
    for (const Portal& portal : view.Portals())
    {
        out += "; portal#" + std::to_string(portal.mId) + " chant cells " + std::to_string(portal.mChantCells.size());
    }
    const Cell here = view.CellOf(Who::Abe());
    if (here >= 0 && here < static_cast<Cell>(view.Map().Nodes().size()))
    {
        // No way starts at Abe's cell: say which edges are there and which of them have no line
        const Bot::NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(here)];
        std::string kinds;
        for (s32 k = 0; k < node.mEdgeCount; k++)
        {
            const Bot::NavEdge& edge = view.Map().Edges()[static_cast<std::size_t>(node.mFirstEdge + k)];
            kinds += std::string(" ") + Bot::EdgeKindName(edge.mKind) + (EdgeKindInLines(edge.mKind) ? "" : "(no line)");
        }
        out += "; edges at cell " + std::to_string(here) + ":" + (kinds.empty() ? " none" : kinds);
    }
    return out + ExplainNeeds(view, offers, goal, nevers);
}

std::string ExplainNeeds(const View& view, const Offers& offers, const Facts& goal, const std::vector<Never>& nevers)
{
    std::string out;
    const std::vector<Bot::Goap::Action> actions = offers.ForSearch(view, nevers);
    std::set<u64> seen;
    for (const Fact& fact : goal)
    {
        Walk(view, actions, fact, 0, seen, nevers, out);
    }
    return out;
}

} // namespace BotCore
