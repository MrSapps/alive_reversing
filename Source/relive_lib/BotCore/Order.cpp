#include "Order.hpp"
#include <sstream>

namespace BotCore {

// One goal of a line's words; false when they are none
static bool GoalOf(std::istringstream& words, const std::string& word, Fact& goal)
{
    static const std::map<std::string, FactKind> kinds = {{"rescue", FactKind::eRescued}, {"dead", FactKind::eDead}, {"take", FactKind::eHolds}, {"in", FactKind::eThrough}, {"switch", FactKind::eSwitch}};
    const auto kind = kinds.find(word);
    u32 id = 0;
    s32 value = 0;
    if (kind == kinds.end() || !(words >> id) || (kind->second == FactKind::eSwitch && !(words >> value)))
    {
        return false;
    }
    switch (kind->second)
    {
        case FactKind::eRescued:
            goal = Rescued(id);
            break;
        case FactKind::eDead:
            goal = Dead(id);
            break;
        case FactKind::eHolds:
            goal = Holds(id);
            break;
        case FactKind::eThrough:
            goal = Through(id);
            break;
        default:
            goal = SwitchIs(static_cast<s32>(id), value);
            break;
    }
    std::string more;
    return !(words >> more);
}

bool Order::Parse(const std::string& text, Order& order, std::string& error)
{
    order = {};
    std::istringstream lines(text);
    std::string line;
    Facts* goals = nullptr;
    while (std::getline(lines, line))
    {
        std::istringstream words(line.substr(0, line.find('#')));
        std::string first;
        Fact goal;
        if (!(words >> first))
        {
            continue;
        }
        if (first.find('/') != std::string::npos)
        {
            goals = &order.mPaths[first];
        }
        else if (goals && GoalOf(words, first, goal))
        {
            goals->push_back(goal);
        }
        else
        {
            error = "not a line of an order: '" + line + "' (<level>/<path>, then rescue <id>, dead <id>, take <id>, in <id>, switch <id> <value>)";
            return false;
        }
    }
    return true;
}

Facts Order::For(const std::string& path) const
{
    const auto found = mPaths.find(path);
    return found == mPaths.end() ? Facts{} : found->second;
}

} // namespace BotCore
