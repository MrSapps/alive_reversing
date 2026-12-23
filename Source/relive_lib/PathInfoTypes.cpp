#include "PathInfoTypes.hpp"
#include <utility>

// The names of the throwables as path.json has them, in the order a drop-down lists them (the one table: PathThrowableFromString and the editor's row use it)
static const std::pair<PathThrowable, const char*> kThrowableNames[] = {
    {PathThrowable::eNone, "none"},
    {PathThrowable::eRock, "rock"},
    {PathThrowable::eMeat, "meat"},
    {PathThrowable::eBone, "bone"},
    {PathThrowable::eGrenade, "grenade"},
};

std::vector<std::string> PathThrowableNames()
{
    std::vector<std::string> names;
    for (const auto& entry : kThrowableNames)
    {
        names.push_back(entry.second);
    }
    return names;
}

const char* PathThrowableName(PathThrowable throwable)
{
    for (const auto& entry : kThrowableNames)
    {
        if (entry.first == throwable)
        {
            return entry.second;
        }
    }
    return "none";
}

bool PathThrowableByName(const std::string& name, PathThrowable& out)
{
    for (const auto& entry : kThrowableNames)
    {
        if (name == entry.second)
        {
            out = entry.first;
            return true;
        }
    }
    return false;
}
