#include "Order.hpp"
#include <algorithm>
#include <iterator>
#include <sstream>

namespace BotCore {

// One goal of a line's words; false when they are none
static bool GoalOf(std::istringstream& words, const std::string& word, Order::Wish& wish)
{
    static const std::map<std::string, How> ways = {{"throw", How::eThrow}, {"drop", How::eDrop}, {"flip", How::eAlone}, {"bring", How::eAlone}, {"defuse", How::eDefuse}};
    static const std::map<std::string, FactKind> kinds = {{"throw", FactKind::eDead}, {"drop", FactKind::eDead}, {"rescue", FactKind::eRescued}, {"dead", FactKind::eDead}, {"defuse", FactKind::eDead}, {"take", FactKind::eHolds}, {"bring", FactKind::eWaitsBy}, {"carry", FactKind::eThrown}, {"in", FactKind::eThrough}, {"flip", FactKind::eSwitch}, {"switch", FactKind::eSwitch}};
    static const std::map<std::string, Fact> toLeave = {{"leave_with_ring", HasRing()}, {"leave_with_throwable", Thrown(Throwing::eCarries)}};
    std::string more;
    if (const auto with = toLeave.find(word); with != toLeave.end())
    {
        wish = {with->second, How::eAny, word, true};
        return !(words >> more);
    }
    const auto kind = kinds.find(word);
    u32 id = 0;
    s32 value = 0;
    if (kind == kinds.end() || (kind->second != FactKind::eThrown && !(words >> id)) || ((kind->second == FactKind::eSwitch || kind->second == FactKind::eWaitsBy) && !(words >> value)))
    {
        return false;
    }
    const auto way = ways.find(word);
    wish.mHow = way == ways.end() ? How::eAny : way->second;
    Fact& goal = wish.mGoal;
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
        case FactKind::eThrown:
            goal = Thrown(Throwing::eCarries);
            break;
        case FactKind::eWaitsBy:
            goal = WaitsBy(id, static_cast<u32>(value));
            break;
        default:
            goal = SwitchIs(static_cast<s32>(id), value);
            break;
    }
    wish.mText = word + (id != 0 ? " " + std::to_string(id) : "") + (kind->second == FactKind::eSwitch || kind->second == FactKind::eWaitsBy ? " " + std::to_string(value) : "");
    return !(words >> more);
}

static const char* const kRouteWord = "route"; // (a word of the file)

bool Order::Parse(const std::string& text, Order& order, std::string& error)
{
    order = {};
    std::istringstream lines(text);
    std::string line;
    std::vector<Wish>* goals = nullptr;
    while (std::getline(lines, line))
    {
        std::istringstream words(line.substr(0, line.find('#')));
        std::string first;
        Wish goal;
        if (!(words >> first))
        {
            continue;
        }
        if (first == kRouteWord)
        {
            std::copy(std::istream_iterator<std::string>(words), std::istream_iterator<std::string>(), std::back_inserter(order.mRoute));
        }
        else if (first.find('/') != std::string::npos)
        {
            goals = &order.mPaths[first];
        }
        else if (goals && GoalOf(words, first, goal))
        {
            goals->push_back(goal);
        }
        else
        {
            error = "not a line of an order: '" + line + "' (<level>/<path>, then rescue <id>, dead <id>, throw <id>, drop <id>, defuse <id>, take <id>, in <id>, bring <id> <lever>, switch or flip <id> <value>, carry, leave_with_ring, leave_with_throwable)";
            return false;
        }
    }
    return true;
}

std::vector<Order::Wish> Order::For(const std::string& path, const std::string& next, bool rescues) const
{
    std::vector<Wish> wishes = For(path, rescues);
    const std::vector<Wish> more = For(path + ">" + next, rescues);
    wishes.insert(wishes.end(), more.begin(), more.end());
    return wishes;
}

std::vector<Order::Wish> Order::For(const std::string& path, bool rescues) const
{
    const auto found = mPaths.find(path);
    if (found == mPaths.end())
    {
        return {};
    }
    const std::vector<Wish>& all = found->second;
    const auto last = std::find_if(all.rbegin(), all.rend(), [](const Wish& wish) { return KindOf(wish.mGoal) == FactKind::eRescued; });
    return rescues ? all : std::vector<Wish>(last.base(), all.end());
}

} // namespace BotCore
