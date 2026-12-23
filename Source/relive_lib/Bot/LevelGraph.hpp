#pragma once

#include "../Types.hpp"
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Bot {

// What a path of a level has that matters for choosing where to go next
struct PathSummary final
{
    s32 mPath = 0;
    s32 mMudokons = 0;
    // Of them, the ones the map makes sick: saved only once Abe can heal (AE, Necrum)
    s32 mSick = 0;
    // Where its doors, wells and other ways out lead: level and path (a path of another level ends this one)
    std::vector<std::pair<s32, s32>> mExits;
    // The switches its things can set (levers, wheels, a tasks door's own switch)
    std::vector<s32> mSets;
    // The switches its shut doors need on to open, with where each door leads (level and path, as mExits)
    struct Want final
    {
        s32 mLevel = 0;
        s32 mPath = 0;
        s32 mSwitch = 0;
    };
    std::vector<Want> mWants;
    // The switches a zone of it sets to on for good: a set-on zone, and nothing of the path that sets it back (the invisible switches of the
    // Rupture Farms return's path 15 that shut the electric walls of path 18)
    std::vector<s32> mSetsForGood;
    // A barrier (an electric wall) on the screen of one of its ways out, in the way to it, as the way out is read: where the way out leads, the
    // switch of the barrier and the value of it that shuts it
    struct Guard final
    {
        s32 mLevel = 0;
        s32 mPath = 0;
        s32 mSwitch = 0;
        s32 mShutValue = 0;
    };
    std::vector<Guard> mGuards;
    // AO: its mines, and its sacks that give rocks (Bot::RockReserve)
    s32 mMines = 0;
    s32 mRockSacks = 0;
    // AO: its boom machines (they give grenades, whatever the level's throwable: GrenadeHops)
    s32 mBoomMachines = 0;
    // AO: its Mudokons that give the ring's power (RingMud, mInputs[0] 1)
    s32 mRingGivers = 0;
    // AO: the screens (x / width + 1000 * (y / height)) its ring givers stand on, and the screens of its ways out into each
    // path: a ring fetched from here is had by the way in where one of them is the other (RingByTheWayIn)
    std::set<s32> mRingGiverScreens;
    std::map<s32, std::set<s32>> mExitScreens;
    // The cameras of each path its ways out lead into that they come in on there (the transition's camera)
    std::map<s32, std::set<s32>> mEntryCameras;
    // Whether coming in from path from, a ring giver stands on the screen he comes in on: the ring and the way back are
    // known before he sets out (Bot's ring fetches)
    bool RingByTheWayIn(s32 from) const
    {
        const auto in = mExitScreens.find(from);
        for (const s32 screen : in != mExitScreens.end() ? in->second : std::set<s32>{})
        {
            if (mRingGiverScreens.count(screen) != 0)
            {
                return true;
            }
        }
        return false;
    }
    // AO: whether a ring is worth bringing in: it has mines and no giver of its own (Bot's leave, "Get the ring before leaving")
    bool WantsRingBrought() const
    {
        return mMines > 0 && mRingGivers == 0;
    }
};

// The paths of a level and how they lead to each other
// Exits (from path, to path) that can't be taken from where he is as things are: the way to a boom machine goes round them (Bot's grenade errands)
using ClosedExits = std::set<std::pair<s32, s32>>;

class LevelGraph final
{
public:
    // been: the levels Abe has been in already. A way back to one of them is no way out of this one.
    void Build(s32 level, const std::vector<PathSummary>& paths, const std::set<s32>& been = {});
    s32 Level() const
    {
        return mLevel;
    }
    // How many paths away the way out of the level is: 0 for a path with an exit to another level, -1 if there's
    // no way from it
    s32 Distance(s32 path) const;
    // The same, to a way out into none of `levels` (those been in: the way on, not back): -1 for none
    s32 DistanceOn(s32 path, const std::set<s32>& levels) const;
    // The ways towards the level's end this path has can't be taken as things are (Feeco's lobby: its door to the
    // executive offices, and the one to the path that leads to the Brewery, are behind gates the level's other
    // ends open): they are no ways on any more, and the distances are measured again without them. False, and
    // nothing changed, if it had none or there is no other way from it.
    bool Shut(s32 path);
    // sick: with the sick ones (PathSummary::mSick)
    s32 Mudokons(s32 path, bool sick = true) const;
    // What the map has of a path of this level, or null
    const PathSummary* Summary(s32 path) const;
    // The switches a door of another path wants, where that door is the way on from its path towards the level's
    // end (a hub's door that opens once the paths around it are done): what Abe is in a side path for. Only doors
    // of paths no farther from the end than this one: the others he is past.
    std::vector<s32> Wanted(s32 path) const;
    // The paths `from` leads straight into through which such a switch can be got at, without going through the
    // path whose door wants it. open: whether a switch is still to be set in a path (off, and not given up there)
    std::set<s32> ErrandExits(s32 from, const std::function<bool(s32 path, s32 sw)>& open) const;
    // Every switch a shut door of any of the level's paths wants on, whichever way it leads
    std::set<s32> AllWants() const;
    // The switches of `path` that Wanted is about for some other path
    std::vector<s32> Errands(s32 path) const;
    // Whether `path` has a shut door into `dest` (of this level) and every switch it wants is on
    bool WantsMet(s32 path, s32 dest, const std::function<bool(s32 sw)>& on) const;
    std::string Text() const;
    // AO: how many paths away the nearest path with a boom machine is from `from` by way of `via` (a path `from` leads straight
    // into) first, never back through `from` nor into one of `skip`: 1 for `via` itself, -1 for none (Bot's grenade errands)
    // (pass: paths gone through whose machines don't count)
    s32 GrenadeHops(s32 from, s32 via, const std::set<s32>& skip = {}, const std::set<s32>& pass = {}, const ClosedExits& closed = {}, s32 back = -1) const;
    // AO: the nearest path with a boom machine other than `from` and those of `skip`, or -1
    s32 NearestGrenades(s32 from, const std::set<s32>& skip = {}, const std::set<s32>& pass = {}, const ClosedExits& closed = {}, s32 back = -1) const;
    // The path `from` leads straight into on the fewest paths to `to`, or -1 (`to` itself when next door)
    s32 NextHop(s32 from, s32 to, const ClosedExits& closed = {}) const;
    // AO: the path with a boom machine found first out of `from` by way of `via` (as GrenadeHops), or -1
    s32 GrenadesVia(s32 from, s32 via, const std::set<s32>& skip = {}, const std::set<s32>& pass = {}, const ClosedExits& closed = {}, s32 back = -1) const;
    // The exits (from path, to path) that going through the paths of `route` shuts for good: a path of it sets a switch for good that shuts a
    // barrier on the way out of another into a third, as the map has it (PathSummary::mSetsForGood, mGuards)
    ClosedExits ShutBy(const std::vector<s32>& route) const;
    // Whether going through `path` shuts a way back into `owed` (an exit into it)
    bool ShutsAWayInto(s32 path, s32 owed) const;
    // The paths whose map has Mudokons
    std::set<s32> WithMudokons() const;
    // AO: the cameras of `from` he comes back in on from a grenade errand out by way of `via`: those the path the way back from
    // its boom machine comes in by lead to (empty: not known)
    std::set<s32> GrenadeBackCameras(s32 from, s32 via, const std::set<s32>& skip = {}) const;

private:
    // Whether a trip out of `from` to the boom machine of `machine` and back to `owed` closes: the way back is there with what the way out shut
    bool TripCloses(s32 from, s32 machine, s32 owed, const ClosedExits& closed) const;
    // Whether the level's own exits lead from path `from` to path `to`
    bool Leads(s32 from, s32 to) const;
    // The paths of the level `at` leads straight into
    std::vector<s32> Next(s32 at, const ClosedExits& closed = {}) const;
    void Measure();
    // The paths with a door on the way on that wants the switch
    std::set<s32> Wanters(s32 sw) const;
    std::set<s32> mShut;
    // Paths that lead back into a path whose way out of the level (the level's only one) is shut: counted as ends
    // while that is so. He comes back into it somewhere else, or with what he did on the way. Cleared by Build.
    std::set<s32> mBackIn;
    s32 mLevel = -1;
    std::vector<PathSummary> mPaths;
    std::map<s32, s32> mDistance;
};

} // namespace Bot
