#include "Order.hpp"
#include <sstream>

namespace BotCore {

// One goal of a line's words; false when they are none
static bool GoalOf(std::istringstream& words, const std::string& kind, Fact& goal)
{
    u32 id = 0;
    s32 value = 0;
    if (!(words >> id))
    {
        return false;
    }
    if (kind == "rescue")
    {
        goal = Rescued(id);
    }
    else if (kind == "dead")
    {
        goal = Dead(id);
    }
    else if (kind == "switch" && words >> value)
    {
        goal = SwitchIs(static_cast<s32>(id), value);
    }
    else
    {
        return false;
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
            error = "not a line of an order: '" + line + "' (<level>/<path>, then rescue <id>, dead <id>, switch <id> <value>)";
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
