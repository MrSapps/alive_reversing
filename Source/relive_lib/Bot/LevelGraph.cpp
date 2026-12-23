#include "LevelGraph.hpp"
#include "Goap.hpp"
#include <algorithm>

namespace Bot {

void LevelGraph::Build(s32 level, const std::vector<PathSummary>& paths, const std::set<s32>& been)
{
    mLevel = level;
    mPaths = paths;
    for (PathSummary& p : mPaths)
    {
        p.mExits.erase(std::remove_if(p.mExits.begin(), p.mExits.end(), [&](const std::pair<s32, s32>& exit)
                                      { return exit.first != level && been.count(exit.first) != 0; }),
                       p.mExits.end());
        p.mWants.erase(std::remove_if(p.mWants.begin(), p.mWants.end(), [&](const PathSummary::Want& want)
                                      { return want.mLevel != level && been.count(want.mLevel) != 0; }),
                       p.mWants.end());
    }
    mShut.clear();
    mBackIn.clear();
    Measure();
}

bool LevelGraph::Shut(s32 path)
{
    const s32 here = Distance(path);
    if (here < 0)
    {
        return false;
    }
    // Its ways towards the end: out of the level, or into a path that is nearer to the end than it is
    const std::vector<PathSummary> was = mPaths;
    const std::set<s32> wasShut = mShut;
    const std::set<s32> wasBackIn = mBackIn;
    bool any = false;
    for (PathSummary& p : mPaths)
    {
        if (p.mPath != path)
        {
            continue;
        }
        if (here == 0 && mShut.insert(path).second)
        {
            any = true;
        }
        const std::size_t before = p.mExits.size();
        p.mExits.erase(std::remove_if(p.mExits.begin(), p.mExits.end(), [&](const std::pair<s32, s32>& exit)
                                      { return exit.first == mLevel && here > 0 && Distance(exit.second) >= 0 && Distance(exit.second) < here; }),
                       p.mExits.end());
        any = any || p.mExits.size() != before;
    }
    if (any)
    {
        Measure();
    }
    if (any && Distance(path) > 0)
    {
        return true;
    }
    // (the level's only way out, and no other: round through a path of the level that leads back into this one. FeeCo's
    // path 5, third visit: its way out to the Brewery is in its lower part, come into from path 10; from its upper part
    // nothing led there, and "no way on from here" was the end, nec/f_m3. The baseline went round only because paths 3
    // and 4 still had ways into levels been in, which a wiped mLevelsBeen had left in the graph.)
    if (here == 0 && any && Distance(path) < 0)
    {
        for (const PathSummary& p : mPaths)
        {
            if (p.mPath != path)
            {
                continue;
            }
            for (const auto& exit : p.mExits)
            {
                if (exit.first == mLevel && exit.second != path && Leads(exit.second, path))
                {
                    mBackIn.insert(exit.second);
                }
            }
        }
        Measure();
        if (Distance(path) > 0)
        {
            return true;
        }
    }
    // (no other way from it: it stays as it was)
    mPaths = was;
    mShut = wasShut;
    mBackIn = wasBackIn;
    Measure();
    return false;
}

void LevelGraph::Measure()
{
    const s32 level = mLevel;
    mDistance.clear();
    for (const PathSummary& p : mPaths)
    {
        for (const auto& exit : p.mExits)
        {
            if (exit.first != level && mShut.count(p.mPath) == 0)
            {
                mDistance[p.mPath] = 0;
            }
        }
    }
    for (const s32 path : mBackIn)
    {
        if (mShut.count(path) == 0)
        {
            mDistance[path] = 0;
        }
    }
    // Outwards from the paths that leave the level, a step at a time
    bool grew = true;
    while (grew)
    {
        grew = false;
        for (const PathSummary& p : mPaths)
        {
            for (const auto& exit : p.mExits)
            {
                const auto to = mDistance.find(exit.second);
                if (exit.first != level || to == mDistance.end())
                {
                    continue;
                }
                const auto from = mDistance.find(p.mPath);
                if (from == mDistance.end() || from->second > to->second + 1)
                {
                    mDistance[p.mPath] = to->second + 1;
                    grew = true;
                }
            }
        }
    }
}

bool LevelGraph::Leads(s32 from, s32 to) const
{
    std::set<s32> done{from};
    std::vector<s32> open{from};
    while (!open.empty())
    {
        const s32 at = open.back();
        open.pop_back();
        for (const PathSummary& p : mPaths)
        {
            if (p.mPath != at)
            {
                continue;
            }
            for (const auto& exit : p.mExits)
            {
                if (exit.first != mLevel)
                {
                    continue;
                }
                if (exit.second == to)
                {
                    return true;
                }
                if (done.insert(exit.second).second)
                {
                    open.push_back(exit.second);
                }
            }
        }
    }
    return false;
}
std::vector<s32> LevelGraph::Next(s32 at, const ClosedExits& closed) const
{
    std::vector<s32> next;
    for (const PathSummary& p : mPaths)
    {
        for (const auto& exit : p.mPath == at ? p.mExits : std::vector<std::pair<s32, s32>>())
        {
            if (exit.first == mLevel && exit.second != at && closed.count({at, exit.second}) == 0)
            {
                Goap::AddOnce(next, exit.second);
            }
        }
    }
    return next;
}

s32 LevelGraph::GrenadeHops(s32 from, s32 via, const std::set<s32>& skip, const std::set<s32>& pass, const ClosedExits& closed, s32 back) const
{
    std::set<s32> done{from};
    std::vector<s32> layer{via};
    for (s32 hops = 1; !layer.empty(); hops++)
    {
        std::vector<s32> next;
        for (const s32 at : layer)
        {
            if (!done.insert(at).second || skip.count(at) != 0)
            {
                continue;
            }
            const PathSummary* p = Summary(at);
            if (p && pass.count(at) == 0 && p->mBoomMachines > 0 && TripCloses(from, at, back, closed))
            {
                return hops;
            }
            for (const s32 n : Next(at, closed))
            {
                next.push_back(n);
            }
        }
        layer = next;
    }
    return -1;
}

s32 LevelGraph::NearestGrenades(s32 from, const std::set<s32>& skip, const std::set<s32>& pass, const ClosedExits& closed, s32 back) const
{
    s32 best = -1;
    s32 bestHops = 0;
    for (const s32 via : Next(from, closed))
    {
        const s32 hops = GrenadeHops(from, via, skip, pass, closed, back);
        if (hops < 0 || (best >= 0 && hops >= bestHops))
        {
            continue;
        }
        const s32 found = GrenadesVia(from, via, skip, pass, closed, back);
        if (found >= 0)
        {
            best = found;
            bestHops = hops;
        }
    }
    return best;
}

s32 LevelGraph::GrenadesVia(s32 from, s32 via, const std::set<s32>& skip, const std::set<s32>& pass, const ClosedExits& closed, s32 back) const
{
    // (layer by layer out of via, never back through from)
    std::set<s32> done{from};
    std::vector<s32> layer{via};
    while (!layer.empty())
    {
        std::vector<s32> next;
        for (const s32 at : layer)
        {
            if (!done.insert(at).second || skip.count(at) != 0)
            {
                continue;
            }
            const PathSummary* p = Summary(at);
            if (p && pass.count(at) == 0 && p->mBoomMachines > 0 && TripCloses(from, at, back, closed))
            {
                return at;
            }
            for (const s32 n : Next(at, closed))
            {
                next.push_back(n);
            }
        }
        layer = next;
    }
    return -1;
}

ClosedExits LevelGraph::ShutBy(const std::vector<s32>& route) const
{
    // (the switches the paths of the route set for good, then the exits whose barrier those switches shut)
    std::set<s32> forGood;
    for (const s32 at : route)
    {
        const PathSummary* p = Summary(at);
        forGood.insert(p ? p->mSetsForGood.begin() : std::vector<s32>::const_iterator{}, p ? p->mSetsForGood.end() : std::vector<s32>::const_iterator{});
    }
    ClosedExits shut;
    for (const PathSummary& p : mPaths)
    {
        for (const PathSummary::Guard& g : p.mGuards)
        {
            if (g.mShutValue == 1 && forGood.count(g.mSwitch) != 0 && (g.mLevel < 0 || g.mLevel == mLevel))
            {
                shut.insert({p.mPath, g.mPath});
            }
        }
    }
    return shut;
}

bool LevelGraph::ShutsAWayInto(s32 path, s32 owed) const
{
    for (const auto& exit : ShutBy({path}))
    {
        if (exit.second == owed && exit.first != path)
        {
            return true;
        }
    }
    return false;
}

bool LevelGraph::TripCloses(s32 from, s32 machine, s32 owed, const ClosedExits& closed) const
{
    if (owed < 0 || machine == owed)
    {
        return true;
    }
    // (the way out, hop by hop, and what it shuts for good: the way back must be there without it)
    std::vector<s32> route{from};
    for (s32 at = from; at != machine && route.size() < 64;)
    {
        at = NextHop(at, machine, closed);
        if (at < 0)
        {
            return false;
        }
        route.push_back(at);
    }
    // (and no path of it that shuts a way back into the owed path is entered at all while the debt is awake)
    for (std::size_t i = 1; i < route.size(); i++)
    {
        if (ShutsAWayInto(route[i], owed))
        {
            return false;
        }
    }
    ClosedExits shut = ShutBy(route);
    shut.insert(closed.begin(), closed.end());
    return NextHop(machine, owed, shut) >= 0;
}

std::set<s32> LevelGraph::WithMudokons() const
{
    std::set<s32> out;
    for (const PathSummary& p : mPaths)
    {
        if (p.mMudokons > 0)
        {
            out.insert(p.mPath);
        }
    }
    return out;
}

std::set<s32> LevelGraph::GrenadeBackCameras(s32 from, s32 via, const std::set<s32>& skip) const
{
    // (the way back from the machine, NextHop by NextHop, to the path that leads into from)
    s32 at = GrenadesVia(from, via, skip, {}, {}, from);
    for (s32 k = 0; at >= 0 && k < 64; k++)
    {
        const s32 n = NextHop(at, from);
        if (n == from)
        {
            const PathSummary* p = Summary(at);
            const auto cams = p ? p->mEntryCameras.find(from) : std::map<s32, std::set<s32>>::const_iterator{};
            return p && cams != p->mEntryCameras.end() ? cams->second : std::set<s32>{};
        }
        at = n;
    }
    return {};
}

s32 LevelGraph::NextHop(s32 from, s32 to, const ClosedExits& closed) const
{
    // (backwards from `to`, layer by layer: the first path next to `from` reached)
    std::map<s32, s32> dist{{to, 0}};
    std::vector<s32> layer{to};
    while (!layer.empty())
    {
        std::vector<s32> next;
        for (const s32 at : layer)
        {
            for (const PathSummary& p : mPaths)
            {
                const std::vector<s32> out = Next(p.mPath, closed);
                if (std::find(out.begin(), out.end(), at) != out.end() && dist.count(p.mPath) == 0)
                {
                    dist[p.mPath] = dist[at] + 1;
                    next.push_back(p.mPath);
                }
            }
        }
        layer = next;
    }
    s32 best = -1;
    for (const s32 n : dist.count(from) != 0 && from != to ? Next(from, closed) : std::vector<s32>())
    {
        const auto d = dist.find(n);
        if (d != dist.end() && (best < 0 || d->second < dist[best]))
        {
            best = n;
        }
    }
    return best;
}

s32 LevelGraph::Distance(s32 path) const
{
    const auto it = mDistance.find(path);
    return it == mDistance.end() ? -1 : it->second;
}

s32 LevelGraph::DistanceOn(s32 path, const std::set<s32>& levels) const
{
    std::map<s32, s32> distance;
    for (const PathSummary& p : mPaths)
    {
        for (const auto& exit : p.mExits)
        {
            if (exit.first != mLevel && levels.count(exit.first) == 0 && mShut.count(p.mPath) == 0)
            {
                distance[p.mPath] = 0;
            }
        }
    }
    bool grew = true;
    while (grew)
    {
        grew = false;
        for (const PathSummary& p : mPaths)
        {
            for (const auto& exit : p.mExits)
            {
                const auto to = distance.find(exit.second);
                if (exit.first != mLevel || to == distance.end())
                {
                    continue;
                }
                const auto from = distance.find(p.mPath);
                if (from == distance.end() || from->second > to->second + 1)
                {
                    distance[p.mPath] = to->second + 1;
                    grew = true;
                }
            }
        }
    }
    const auto it = distance.find(path);
    return it == distance.end() ? -1 : it->second;
}

s32 LevelGraph::Mudokons(s32 path, bool sick) const
{
    for (const PathSummary& p : mPaths)
    {
        if (p.mPath == path)
        {
            return p.mMudokons - (sick ? 0 : p.mSick);
        }
    }
    return 0;
}

const PathSummary* LevelGraph::Summary(s32 path) const
{
    for (const PathSummary& p : mPaths)
    {
        if (p.mPath == path)
        {
            return &p;
        }
    }
    return nullptr;
}

std::set<s32> LevelGraph::AllWants() const
{
    std::set<s32> out;
    for (const PathSummary& p : mPaths)
    {
        for (const PathSummary::Want& want : p.mWants)
        {
            out.insert(want.mSwitch);
        }
    }
    return out;
}

std::set<s32> LevelGraph::Wanters(s32 sw) const
{
    std::set<s32> out;
    for (const PathSummary& p : mPaths)
    {
        const s32 here = Distance(p.mPath);
        for (const PathSummary::Want& want : p.mWants)
        {
            // (the way on: out of the level, or into a path nearer its end)
            const bool on = want.mLevel != mLevel || (here >= 0 && Distance(want.mPath) >= 0 && Distance(want.mPath) < here);
            if (want.mSwitch == sw && on)
            {
                out.insert(p.mPath);
            }
        }
    }
    return out;
}

bool LevelGraph::WantsMet(s32 path, s32 dest, const std::function<bool(s32 sw)>& on) const
{
    bool any = false;
    for (const PathSummary& p : mPaths)
    {
        if (p.mPath != path)
        {
            continue;
        }
        for (const PathSummary::Want& w : p.mWants)
        {
            if (w.mLevel == mLevel && w.mPath == dest)
            {
                any = true;
                if (!on(w.mSwitch))
                {
                    return false;
                }
            }
        }
    }
    return any;
}

std::vector<s32> LevelGraph::Wanted(s32 path) const
{
    std::set<s32> all;
    const s32 here = Distance(path);
    for (const PathSummary& p : mPaths)
    {
        if (p.mPath == path)
        {
            continue;
        }
        // (a door he is past is none to set things for: the Mines' path 6, the last, has a lever for the switch
        // that the door from path 3 to 4 wants too)
        if (here < 0 || Distance(p.mPath) < 0 || Distance(p.mPath) > here)
        {
            continue;
        }
        for (const PathSummary::Want& want : p.mWants)
        {
            // (nor one its own path sets: a switch's number is used again from path to path. Brewery path 4's door
            // wants its own 49..51, and in path 6 those are Slog gates, opened again for it once he had them shut.)
            if (std::find(p.mSets.begin(), p.mSets.end(), want.mSwitch) != p.mSets.end())
            {
                continue;
            }
            if (Wanters(want.mSwitch).count(p.mPath) != 0)
            {
                all.insert(want.mSwitch);
            }
        }
    }
    return std::vector<s32>(all.begin(), all.end());
}

std::vector<s32> LevelGraph::Errands(s32 path) const
{
    std::vector<s32> out;
    const std::vector<s32> wanted = Wanted(path);
    for (const PathSummary& p : mPaths)
    {
        for (const s32 sw : p.mSets)
        {
            if (p.mPath == path && std::find(wanted.begin(), wanted.end(), sw) != wanted.end())
            {
                Goap::AddOnce(out, sw);
            }
        }
    }
    return out;
}

std::set<s32> LevelGraph::ErrandExits(s32 from, const std::function<bool(s32 path, s32 sw)>& open) const
{
    std::set<s32> out;
    const auto find = [&](s32 path) -> const PathSummary*
    {
        for (const PathSummary& p : mPaths)
        {
            if (p.mPath == path)
            {
                return &p;
            }
        }
        return nullptr;
    };
    const PathSummary* start = find(from);
    if (!start)
    {
        return out;
    }
    for (const auto& exit : start->mExits)
    {
        if (exit.first != mLevel || exit.second == from || out.count(exit.second) != 0)
        {
            continue;
        }
        // Outwards from that path, for each switch it or a path behind it sets
        std::set<s32> seen{from, exit.second};
        std::vector<s32> todo{exit.second};
        bool found = false;
        while (!todo.empty() && !found)
        {
            const s32 at = todo.back();
            todo.pop_back();
            const PathSummary* p = find(at);
            if (!p)
            {
                continue;
            }
            bool wants = false;
            for (const s32 sw : Errands(at))
            {
                found = found || open(at, sw);
            }
            // (not on through a path whose own door wants something: what is behind it is for when he is there)
            for (const PathSummary::Want& want : p->mWants)
            {
                wants = wants || Wanters(want.mSwitch).count(at) != 0;
            }
            for (const auto& next : p->mExits)
            {
                if (!wants && next.first == mLevel && seen.insert(next.second).second)
                {
                    todo.push_back(next.second);
                }
            }
        }
        if (found)
        {
            out.insert(exit.second);
        }
    }
    return out;
}

std::string LevelGraph::Text() const
{
    std::string out;
    for (const PathSummary& p : mPaths)
    {
        out += "path " + std::to_string(p.mPath) + " mudokons " + std::to_string(p.mMudokons) + " to the end " + std::to_string(Distance(p.mPath)) + " exits";
        for (const auto& exit : p.mExits)
        {
            out += " " + std::to_string(exit.first) + "/" + std::to_string(exit.second);
        }
        if (!p.mSets.empty())
        {
            out += " sets";
            for (const s32 sw : p.mSets)
            {
                out += " " + std::to_string(sw);
            }
        }
        if (!p.mWants.empty())
        {
            out += " wants";
            for (const PathSummary::Want& want : p.mWants)
            {
                out += " " + std::to_string(want.mSwitch) + ">" + std::to_string(want.mPath);
            }
        }
        out += "\n";
    }
    return out;
}

} // namespace Bot
