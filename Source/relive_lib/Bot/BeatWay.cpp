#include "BeatWay.hpp"
#include "Bot.hpp"
#include "Domain.hpp"
#include <algorithm>
#include <cstdlib>
#include <set>

namespace Bot {

// How far ahead a stretch is looked at, in frames
static const s32 kHorizon = 480;
// The frames a Slig may be early or late by on its beat, against the walk below
static const s32 kSlack = 8;
// ... while it walks on, before it has stopped at an end of its beat (BeatTrack::mSure)
static const s32 kSure = 2;
// A Slig's walk, in hundredths of a pixel a frame (the hub's Sligs: 1364 to 1269 in 35 frames)
static const s32 kSligStep = 275;
// At an end of its beat: the stop, then its pause there, then the turn, its face going round half way through it
static const s32 kStopFrames = 8;
static const s32 kTurnFrames = 12;

// Where a Slig will be each frame from now on, and which way it will face
struct BeatTrack final
{
    s32 mY = 0;
    bool mHalf = false;
    std::vector<s32> mX;
    std::vector<u8> mLeft;
    // AO: the frames it waits before it shoots at what it has seen (0: it shoots at once), and whether it comes after him onto
    // another screen once it has (Slig::Brain_SpottedEnemy's ToChase)
    s32 mDelay = 0;
    bool mChase = true;
    // The frames from now that it walks on along its beat before it first stops at an end of it: up to then where it is is known
    // within a frame or two (kSure), and only after that a little early or late (kSlack), as its stops and turns are
    s32 mSure = 0;
};

// The screens a Slig's beat takes it to, by the floor it walks (the rest of its screen sees that floor too)
struct BeatWatch final
{
    s32 mY = 0;
    bool mHalf = false;
    std::set<s32> mCams;
    // Its object isn't there yet (its screen isn't loaded): what it does on the screen he comes onto isn't known
    bool mUnknown = false;
};

// Where Abe will be each frame of a stretch
using BeatPose = BeatWayTask::Pose;

// The cells of the floor at (x, y) in the order walked, over screens' edges: the cell nearest x and out from it each way
static bool FloorChain(const NavGraph& nav, s32 x, s32 y, bool half, std::vector<s32>& xs, s32& at)
{
    s32 start = -1;
    for (std::size_t n = 0; n < nav.Nodes().size(); n++)
    {
        const NavNode& c = nav.Nodes()[n];
        if (c.mHalf != half || c.mRide || std::abs(c.mY - y) > 12 || std::abs(c.mX - x) > 80)
        {
            continue;
        }
        if (start < 0 || std::abs(c.mX - x) < std::abs(nav.Nodes()[start].mX - x))
        {
            start = static_cast<s32>(n);
        }
    }
    if (start < 0)
    {
        return false;
    }
    const auto next = [&nav](s32 n, bool left) -> s32
    {
        const NavNode& c = nav.Nodes()[n];
        for (s32 k = c.mFirstEdge; k < c.mFirstEdge + c.mEdgeCount; k++)
        {
            const NavEdge& e = nav.Edges()[k];
            const NavNode& to = nav.Nodes()[e.mTo];
            if (e.mKind == EdgeKind::eWalk && e.mLeft == left && !to.mRide && std::abs(to.mY - c.mY) <= 12 && (to.mX < c.mX) == left)
            {
                return e.mTo;
            }
        }
        return -1;
    };
    std::vector<s32> left;
    for (s32 n = next(start, true); n >= 0 && left.size() < 200; n = next(n, true))
    {
        left.push_back(n);
    }
    std::vector<s32> right;
    for (s32 n = next(start, false); n >= 0 && right.size() < 200; n = next(n, false))
    {
        right.push_back(n);
    }
    xs.clear();
    for (auto it = left.rbegin(); it != left.rend(); ++it)
    {
        xs.push_back(nav.Nodes()[*it].mX);
    }
    at = static_cast<s32>(xs.size());
    xs.push_back(nav.Nodes()[start].mX);
    for (s32 n : right)
    {
        xs.push_back(nav.Nodes()[n].mX);
    }
    return true;
}

// The world x of a place along such a floor, u pixels walked from its first cell (over a screen's edge: on the near
// side until half way, as the game moves it over the gap)
static s32 ChainX(const std::vector<s32>& xs, s32 u, s32 g)
{
    const s32 n = static_cast<s32>(xs.size());
    const s32 i = std::clamp(std::max(0, u) / g, 0, n - 1);
    const s32 f = std::max(0, u) - i * g;
    if (i + 1 >= n)
    {
        return xs[i] + std::min(f, g / 2);
    }
    if (std::abs(xs[i + 1] - xs[i]) <= 2 * g)
    {
        return xs[i] + f * (xs[i + 1] - xs[i]) / g;
    }
    return f < g / 2 ? xs[i] + f : xs[i + 1] - (g - f);
}

// Where an awake Slig will be from now on. Walking, on along its beat; at its end it stops, pauses (its least) and turns
// back (measured in the hub: 1388 to 1363 for a beat bound of 1402, 365 to 390 for 362; 20 to 32 frames from the stop to
// the walk back). Stood at an end of its beat, it may turn at once or after its whole pause: both are made.
// (one with no beat known, or off any floor: where it is, facing as it does)
static void Tracks(const NavGraph& nav, const SligAt& s, std::vector<BeatTrack>& out)
{
    BeatTrack still;
    still.mY = s.mY;
    still.mHalf = s.mHalf;
    still.mX.assign(kHorizon, s.mX);
    still.mLeft.assign(kHorizon, s.mFacingLeft ? 1 : 0);
    const s32 g = NavGraph::GridStep(s.mHalf);
    std::vector<s32> xs;
    s32 at = 0;
    if (s.mBeatMax <= s.mBeatMin || !FloorChain(nav, s.mX, s.mY, s.mHalf, xs, at))
    {
        out.push_back(still);
        return;
    }
    const s32 n = static_cast<s32>(xs.size());
    s32 iR = n - 1;
    for (s32 i = 0; i < n; i++)
    {
        if (xs[i] >= s.mBeatMax - 2 * g)
        {
            iR = i;
            break;
        }
    }
    s32 iL = 0;
    for (s32 i = n - 1; i >= 0; i--)
    {
        if (xs[i] <= s.mBeatMin + 2 * g)
        {
            iL = i;
            break;
        }
    }
    if (iL >= iR)
    {
        out.push_back(still);
        return;
    }
    const s32 uL = iL * g;
    const s32 uR = iR * g;
    const s32 u0 = at * g + std::clamp(s.mX - xs[at], -g / 2, g / 2);
    const auto pauseAt = [&s](s32 dir)
    {
        return std::max(0, dir > 0 ? s.mPauseRight : s.mPauseLeft);
    };
    // end: frames into the stop at an end of its beat (-1: walking); delay: frames stood before it walks
    const auto run = [&](s32 dir, s32 end, s32 delay)
    {
        BeatTrack t;
        t.mY = s.mY;
        t.mHalf = s.mHalf;
        t.mSure = end < 0 && delay == 0 ? kHorizon : 0;
        s32 u100 = u0 * 100;
        for (s32 f = 0; f < kHorizon; f++)
        {
            const s32 flip = kStopFrames + pauseAt(dir) + kTurnFrames / 2;
            const bool turned = end >= 0 && end >= flip;
            t.mX.push_back(ChainX(xs, u100 / 100, g));
            t.mLeft.push_back((turned ? dir > 0 : dir < 0) ? 1 : 0);
            if (delay > 0)
            {
                delay--;
                continue;
            }
            if (end >= 0)
            {
                if (++end >= kStopFrames + pauseAt(dir) + kTurnFrames)
                {
                    dir = -dir;
                    end = -1;
                }
                continue;
            }
            u100 += dir * kSligStep;
            if (dir > 0 && u100 >= uR * 100)
            {
                u100 = uR * 100;
                end = 0;
            }
            else if (dir < 0 && u100 <= uL * 100)
            {
                u100 = uL * 100;
                end = 0;
            }
            t.mSure = end == 0 && t.mSure == kHorizon ? f : t.mSure;
        }
        out.push_back(std::move(t));
    };
    const s32 dir = s.mFacingLeft ? -1 : 1;
    const bool walking = s.mMotion == 1 || s.mMotion == 2;
    if (walking)
    {
        run(dir, -1, 0);
        return;
    }
    // (turning, Motion_5_TurnAroundStanding: it faces the way it turns from until the turn is done)
    if (s.mMotion == 5)
    {
        run(dir, kStopFrames + pauseAt(dir) + kTurnFrames / 2 - 4, 0);
        return;
    }
    const bool atEnd = (dir > 0 && u0 >= uR - g) || (dir < 0 && u0 <= uL + g);
    if (atEnd)
    {
        run(dir, 0, 0);
        run(dir, kStopFrames + pauseAt(dir) + kTurnFrames / 2 - 2, 0);
        return;
    }
    // (stood anywhere else, as one is where it is put when its screen loads: it walks on the way it faces)
    run(dir, -1, 12);
    run(dir, -1, 0);
}

// The screens whose floor at its height a Slig walks: its beat's (or, not known, the one it is on)
static BeatWatch WatchOf(const NavGraph& nav, s32 x, s32 y, bool half, s32 beatMin, s32 beatMax, bool unknown)
{
    BeatWatch w;
    w.mY = y;
    w.mHalf = half;
    w.mUnknown = unknown;
    w.mCams.insert(nav.CameraOf(x, y - 5));
    if (beatMax > beatMin)
    {
        for (s32 bx = beatMin; bx <= beatMax; bx += 32)
        {
            w.mCams.insert(nav.CameraOf(bx, y - 5));
        }
        w.mCams.insert(nav.CameraOf(beatMax, y - 5));
    }
    return w;
}

// Whether a Slig there now walks a beat: not one the map has stand and listen (Slig::Brain_Idle, Entity mInputs[6]), and not
// one stood off its beat (one that came after him from another path, or ran: it stands and turns where it is). The Rupture
// Farms return's path 18: the Slig of path 19's bounds stood at 2612,313 turning, and he waited 12000 frames at 1614 for it
// to walk on.
static bool Patrols(const World& world, const SligAt& s)
{
    const Entity* e = world.Find(s.mId);
    if (e && e->mKind == EntityKind::eSlig && e->mInputs[6] == 1)
    {
        return false;
    }
    const s32 g = NavGraph::GridStep(s.mHalf);
    return s.mBeatMax > s.mBeatMin && s.mX >= s.mBeatMin - 2 * g && s.mX <= s.mBeatMax + 2 * g;
}

// The frames a Slig there now takes to walk its beat there and back, with its stops and turns (0: it walks none)
static s32 BeatCycle(const World& world, const SligAt& s)
{
    if (!Patrols(world, s))
    {
        return 0;
    }
    return 2 * (s.mBeatMax - s.mBeatMin) * 100 / kSligStep + 2 * (kStopFrames + kTurnFrames) + std::max(0, s.mPauseLeft) + std::max(0, s.mPauseRight);
}

// The Sligs of this path that look about: the ones there now, and the ones of the map whose screens aren't loaded
static void Watches(const NavGraph& nav, const World& world, std::vector<BeatWatch>& out, bool patrolsOnly = false)
{
    std::set<u32> live;
    for (const SligAt& s : world.mSligs)
    {
        live.insert(s.mId);
        if (s.mAsleep || s.mPossessed || (patrolsOnly && !Patrols(world, s)))
        {
            continue;
        }
        out.push_back(WatchOf(nav, s.mX, s.mY, s.mHalf, s.mBeatMin, s.mBeatMax, false));
    }
    for (const Entity& e : world.mEntities)
    {
        // (by the Sligs there now, not the map's mLive: a rewind can leave that set for one whose screen has gone. After
        // the hub's first deaths a stretch went on past camera 2's first cell with no Slig known, and was shot.)
        if (e.mKind != EntityKind::eSlig || e.mGone || e.mSwitch > 1 || e.mState == 1 || live.count(e.mId) != 0 || (patrolsOnly && e.mInputs[6] == 1))
        {
            continue;
        }
        out.push_back(WatchOf(nav, e.CentreX(), e.mY2, e.mHalf, e.mBeatMin, e.mBeatMax, true));
    }
}

static bool Watched(const NavGraph& nav, const std::vector<BeatWatch>& watches, const NavNode& n)
{
    const s32 cam = nav.CameraOf(n.mX, n.mY - 5);
    for (const BeatWatch& w : watches)
    {
        if (w.mHalf == n.mHalf && std::abs(w.mY - n.mY) <= 45 && w.mCams.count(cam) != 0)
        {
            return true;
        }
    }
    return false;
}

// Coming onto that screen, a Slig whose screen isn't loaded yet may be on it or the next: what it does is seen only there
static bool Unknown(const NavGraph& nav, const std::vector<BeatWatch>& watches, const NavNode& n)
{
    const s32 cam = nav.CameraOf(n.mX, n.mY - 5);
    for (const BeatWatch& w : watches)
    {
        if (!w.mUnknown || w.mHalf != n.mHalf || std::abs(w.mY - n.mY) > nav.Input().mCamH)
        {
            continue;
        }
        for (s32 c : w.mCams)
        {
            if (c == cam || c == cam - 1 || c == cam + 1)
            {
                return true;
            }
        }
    }
    return false;
}

// Frames to crouch down or get up again, in sight of what is out there
static const s32 kCrouchFrames = 12;

// Where he is each frame of the first `count` edges of a way and `dwell` frames after, sneaking (or running: run) from a
// stand. Measured in the hub: a cell sneaked in 10 frames, run in 4; a running jump over the gap of 1414..1514 with its
// run-up 47; a hoist from a stand facing away 52, the first 26 of them on the floor below.
static void Poses(const NavGraph& nav, const std::vector<s32>& path, std::size_t count, bool run, bool facingLeft, s32 dwell, std::vector<BeatPose>& out)
{
    const auto stay = [&](const NavNode& at, s32 frames, bool noisy)
    {
        for (s32 f = 0; f < frames; f++)
        {
            out.push_back({at.mX, at.mY, at.mHidden, noisy});
        }
    };
    const auto along = [&](const NavNode& a, const NavNode& b, s32 frames, bool noisy)
    {
        const bool gap = std::abs(b.mX - a.mX) > 3 * NavGraph::GridStep(a.mHalf);
        for (s32 f = 0; f < frames; f++)
        {
            const bool second = f * 2 >= frames;
            const s32 x = gap ? (second ? b.mX : a.mX) : a.mX + (b.mX - a.mX) * f / frames;
            out.push_back({x, a.mY + (b.mY - a.mY) * f / frames, second ? b.mHidden : a.mHidden, noisy});
        }
    };
    if (count == 0 || path.empty())
    {
        return;
    }
    stay(nav.Nodes()[nav.Edges()[path[0]].mFrom], 4, false);
    for (std::size_t i = 0; i < count && i < path.size(); i++)
    {
        const NavEdge& e = nav.Edges()[path[i]];
        const NavNode& a = nav.Nodes()[e.mFrom];
        const NavNode& b = nav.Nodes()[e.mTo];
        const bool sideways = e.mKind == EdgeKind::eWalk || e.mKind == EdgeKind::eRunJump || e.mKind == EdgeKind::eHop || e.mKind == EdgeKind::eRoll || e.mKind == EdgeKind::eFall;
        if (sideways && e.mLeft != facingLeft)
        {
            stay(a, kTurnFrames, false);
            facingLeft = e.mLeft;
        }
        switch (e.mKind)
        {
            case EdgeKind::eWalk:
                along(a, b, run ? 5 : 10, run);
                break;
            case EdgeKind::eRoll:
                along(a, b, 10, false);
                break;
            case EdgeKind::eRunJump:
                along(a, b, 47, true);
                break;
            case EdgeKind::eHop:
            case EdgeKind::eFall:
                along(a, b, 30, true);
                break;
            case EdgeKind::eHoistUp:
                stay(a, 26, false);
                stay(b, 29, false);
                break;
            case EdgeKind::eHoistDown:
                stay(a, 20, false);
                stay(b, 20, false);
                break;
            default:
                along(a, b, 40, false);
                break;
        }
    }
    const NavNode& last = nav.Nodes()[nav.Edges()[path[std::min(count, path.size()) - 1]].mTo];
    if (last.mHiddenLow && !last.mHidden)
    {
        // (a shadow that takes him crouched only: the first 12 frames of the stay he is going down, in the open)
        for (s32 f = 0; f < dwell; f++)
        {
            out.push_back({last.mX, last.mY, f >= kCrouchFrames, false});
        }
        return;
    }
    stay(last, dwell, false);
}

// Whether the Slig of that track has him in sight at frame t of it, him as he is then: on its screen and level with it,
// out of the shadows and in front of it with no wall between, or heard (moving noisily on its screen at its height:
// it turns to that, as the walk into the hub's camera 2 turned the Slig of 1364)
static bool Sees(const NavGraph& nav, const BeatTrack& track, s32 t, const BeatPose& p)
{
    t = std::clamp(t, 0, kHorizon - 1);
    const s32 sx = track.mX[t];
    if (nav.CameraOf(sx, track.mY - 5) != nav.CameraOf(p.mX, p.mY - 5) || std::abs(p.mY - track.mY) > 45 || p.mHidden)
    {
        return false;
    }
    if (p.mNoisy)
    {
        return true;
    }
    const bool front = track.mLeft[t] ? p.mX <= sx + 12 : p.mX >= sx - 12;
    return front && !Domain::WallBetween(nav, sx, p.mX, track.mY, track.mHalf);
}

// Whether the Slig of that track, that many frames early or late on it, lets him through on those poses (BeatWayTask::Unshot)
static bool LetsThrough(const NavGraph& nav, const BeatTrack& track, s32 shift, const std::vector<BeatPose>& poses)
{
    s32 t0 = -1;
    for (std::size_t t = 0; t < poses.size() && t0 < 0; t++)
    {
        const s32 off = static_cast<s32>(t) < track.mSure ? std::clamp(shift, -kSure, kSure) : shift;
        t0 = Sees(nav, track, static_cast<s32>(t) + off, poses[t]) ? static_cast<s32>(t) : -1;
    }
    if (t0 < 0)
    {
        return true;
    }
    if (track.mDelay <= 0)
    {
        return false;
    }
    // It stands where it saw him (heard him behind it: it turns to him first), and waits
    const s32 at = std::clamp(t0 + (t0 < track.mSure ? std::clamp(shift, -kSure, kSure) : shift), 0, kHorizon - 1);
    const s32 sx = track.mX[at];
    const s32 cam = nav.CameraOf(sx, track.mY - 5);
    const s32 g = NavGraph::GridStep(track.mHalf);
    bool left = track.mLeft[at] != 0;
    s32 from = t0;
    if (left ? poses[t0].mX > sx + 12 : poses[t0].mX < sx - 12)
    {
        left = !left;
        from += kTurnFrames;
    }
    const s32 end = from + track.mDelay;
    const s32 n = static_cast<s32>(poses.size());
    s32 closing = 0;
    for (s32 t = t0 + 1; t < std::max(n, end + kTurnFrames + 1); t++)
    {
        const BeatPose& p = poses[std::min(t, n - 1)];
        const BeatPose& was = poses[std::min(t - 1, n - 1)];
        const bool sameCam = nav.CameraOf(p.mX, p.mY - 5) == cam;
        const bool line = sameCam && std::abs(p.mY - track.mY) <= 45 && !p.mHidden && !Domain::WallBetween(nav, sx, p.mX, track.mY, track.mHalf);
        const bool front = left ? p.mX <= sx + 12 : p.mX >= sx - 12;
        // (run at from within three cells: it shoots, wait or none)
        closing = line && front && std::abs(p.mX - sx) <= 3 * g && std::abs(p.mX - sx) < std::abs(was.mX - sx) ? closing + 1 : 0;
        if (closing >= BeatWayTask::kShootReact)
        {
            return false;
        }
        // (off its screen while it waits: one that comes after him does)
        if (t < end && track.mChase && !sameCam)
        {
            return false;
        }
        // (in its line when its wait is over: it shoots, or it turns to him and sees him again)
        if (line && ((front && t >= end - kSlack) || t >= end + kTurnFrames))
        {
            return false;
        }
    }
    return true;
}

// Whether every Slig lets him through on those poses, a little early or late on its beat
static bool Clear(const NavGraph& nav, const std::vector<BeatTrack>& tracks, const std::vector<BeatPose>& poses)
{
    for (const BeatTrack& track : tracks)
    {
        for (s32 shift = -kSlack; shift <= kSlack; shift += kSlack)
        {
            if (!LetsThrough(nav, track, shift, poses))
            {
                return false;
            }
        }
    }
    return true;
}

// The tracks of the awake Sligs of that scale, and the longest frames one takes to walk its beat there and back
static void AllTracks(const NavGraph& nav, const World& world, bool half, std::vector<BeatTrack>& tracks, s32& cycle)
{
    cycle = 0;
    for (const SligAt& s : world.mSligs)
    {
        if (s.mAsleep || s.mPossessed || s.mHalf != half)
        {
            continue;
        }
        // (one that walks no beat stays where it is: Patrols)
        SligAt still = s;
        if (!Patrols(world, s))
        {
            still.mBeatMin = s.mX;
            still.mBeatMax = s.mX;
        }
        const std::size_t first = tracks.size();
        Tracks(nav, still, tracks);
        const Entity* e = world.Find(s.mId);
        for (std::size_t i = first; i < tracks.size(); i++)
        {
            tracks[i].mDelay = nav.Input().mIsAe ? 0 : s.mSightDelay;
            tracks[i].mChase = !e || e->mKind != EntityKind::eSlig || e->mInputs[1] != 0;
        }
        cycle = std::max(cycle, BeatCycle(world, s));
    }
}

bool BeatWayTask::Unshot(const NavGraph& nav, const World& world, bool half, const std::vector<Pose>& poses)
{
    std::vector<BeatTrack> tracks;
    s32 cycle = 0;
    AllTracks(nav, world, half, tracks, cycle);
    return Clear(nav, tracks, poses);
}

BeatWayTask::BeatWayTask(std::string name, s32 goal, std::unique_ptr<Task> then)
    : mName(std::string(Prefix()) + " to " + std::move(name))
    , mGoal(goal)
    , mThen(std::move(then))
{
}

BeatWayTask::~BeatWayTask() = default;

bool BeatWayTask::Wanted(Bot& bot, s32 goal)
{
    if (bot.IsAe() || goal < 0)
    {
        return false;
    }
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32 cur = bot.AbeNode();
    if (cur < 0 || cur == goal || goal >= static_cast<s32>(nav.Nodes().size()))
    {
        return false;
    }
    bool fled = false;
    for (const std::pair<const u32, s32>& f : world.mSligsFled)
    {
        fled = fled || f.second >= 1;
    }
    if (!fled)
    {
        return false;
    }
    std::vector<s32> path;
    if (!nav.FindPath(cur, goal, bot.EdgeCostFn(), path))
    {
        return false;
    }
    std::vector<BeatWatch> all;
    Watches(nav, world, all, true);
    std::vector<BeatWatch> roaming;
    for (const BeatWatch& w : all)
    {
        if (w.mCams.size() >= 2)
        {
            roaming.push_back(w);
        }
    }
    for (s32 idx : path)
    {
        const NavNode& n = nav.Nodes()[nav.Edges()[idx].mTo];
        if (!n.mHidden && Watched(nav, roaming, n))
        {
            return true;
        }
    }
    return false;
}

TaskStep BeatWayTask::Next(Bot& bot, const std::string& lastFailed)
{
    if (mThere)
    {
        return mThen ? mThen->Next(bot, lastFailed) : TaskStep::Done();
    }
    if (++mSteps > 20000)
    {
        return TaskStep::Failed("too many steps past the Sligs' beats");
    }
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    if (mGo)
    {
        // (a sneaked stretch over a screen's edge: held at a sneak that way until he is over it. GoToTask goes over one at a
        // walk, and the walk into the hub's camera 2 turned the Slig of 1364, which shot him at 1614.)
        const s32 at = bot.AbeNode();
        if (!mLegRun && at >= 0 && at != mLegEnd && abe.mOnGround && !abe.mTransition && mEdgeHolds < 150)
        {
            std::vector<s32> rest;
            if (nav.FindPath(at, mLegEnd, bot.EdgeCostFn(), rest))
            {
                for (std::size_t k = 0; k < rest.size(); k++)
                {
                    const NavEdge& e = nav.Edges()[rest[k]];
                    if (e.mKind != EdgeKind::eWalk || e.mLeft != nav.Edges()[rest[0]].mLeft)
                    {
                        break;
                    }
                    if (std::abs(nav.Nodes()[e.mTo].mX - nav.Nodes()[e.mFrom].mX) > 3 * NavGraph::GridStep(nav.Nodes()[e.mFrom].mHalf))
                    {
                        mEdgeHolds += 2;
                        return TaskStep::Do(Prim::Wait(2, static_cast<u32>(e.mLeft ? Btn::eLeft : Btn::eRight) | static_cast<u32>(Btn::eSneak)));
                    }
                }
            }
        }
        const TaskStep step = mGo->Next(bot, lastFailed);
        if (step.mKind == TaskStep::Kind::ePrim)
        {
            return step;
        }
        mGo.reset();
        mLowRest = false;
        mRising = false;
        if (step.mKind == TaskStep::Kind::eDone && mLegEnd >= 0 && mLegEnd != mGoal && nav.Nodes()[mLegEnd].mHiddenLow && !nav.Nodes()[mLegEnd].mHidden)
        {
            mLowRest = true;
            mCrouchTries = 0;
        }
        if (step.mKind == TaskStep::Kind::eFailed)
        {
            bot.Log("the stretch to " + std::to_string(nav.Nodes()[mLegEnd].mX) + "," + std::to_string(nav.Nodes()[mLegEnd].mY) + " failed: " + step.mWhy);
            if (++mFails > 8)
            {
                return TaskStep::Failed("the stretches past the Sligs' beats keep failing");
            }
        }
    }
    const s32 cur = bot.AbeNode();
    if (cur < 0 || !abe.Settled() || abe.mMove == Move::eHang)
    {
        return TaskStep::Do(Prim::Wait(1));
    }
    if (mLowRest && mRising && abe.mMove == Move::eCrouch && mCrouchTries++ < 30)
    {
        return TaskStep::Do(Prim::Press(Btn::eUp));
    }
    if (mLowRest && mRising)
    {
        mLowRest = false;
        mRising = false;
    }
    if (mLowRest && abe.mMove != Move::eCrouch && cur == mLegEnd && mCrouchTries++ < 30)
    {
        if (mCrouchTries == 1)
        {
            bot.Log("crouched in the low shadow at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY));
        }
        return TaskStep::Do(Prim::Press(Btn::eDown));
    }
    if (mLowRest && !mRising && abe.mMove != Move::eCrouch)
    {
        // (could not crouch: no cover to count on)
        mLowRest = false;
    }
    if (cur == mGoal)
    {
        mThere = true;
        bot.Log("past the Sligs' beats at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " (" + std::to_string(mLegs) + " stretches, " + std::to_string(mWaited) + " frames waited)");
        return mThen ? mThen->Next(bot, "") : TaskStep::Done();
    }
    std::vector<s32> path;
    if (!nav.FindPath(cur, mGoal, bot.EdgeCostFn(), path) || path.empty())
    {
        return TaskStep::Failed("no way past the Sligs' beats");
    }
    const World& world = bot.GetWorld();
    std::vector<BeatWatch> watches;
    Watches(nav, world, watches);
    std::vector<BeatTrack> tracks;
    s32 cycle = 0;
    AllTracks(nav, world, abe.mHalfScale, tracks, cycle);
    const auto rest = [&](s32 n)
    {
        const NavNode& c = nav.Nodes()[n];
        // (mHiddenLow: a shadow that takes him crouched, rested in crouched)
        return !nav.AtScreenEdge(n) && (c.mHidden || c.mHiddenLow || !Watched(nav, watches, c));
    };
    const auto shade = [&nav](s32 n)
    {
        return nav.Nodes()[n].mHidden || nav.Nodes()[n].mHiddenLow;
    };
    // Where a stretch may end: the goal, a cell no Slig sees (in a shadow, the last of it along the way that is not at a
    // screen's edge), and the first cell onto a screen whose Sligs aren't there yet (it ends there: the rest is looked at
    // once they are)
    struct Stop final
    {
        std::size_t mCount = 0;
        bool mPeek = false;
    };
    std::vector<Stop> stops;
    for (std::size_t k = 0; k < path.size(); k++)
    {
        const NavEdge& e = nav.Edges()[path[k]];
        const s32 n = e.mTo;
        if (n == mGoal)
        {
            stops.push_back({k + 1, false});
            break;
        }
        const bool crossed = e.mKind == EdgeKind::eWalk && std::abs(nav.Nodes()[n].mX - nav.Nodes()[e.mFrom].mX) > 3 * NavGraph::GridStep(nav.Nodes()[n].mHalf);
        if (crossed && Unknown(nav, watches, nav.Nodes()[n]))
        {
            std::size_t j = k;
            while (j + 1 < path.size() && nav.AtScreenEdge(nav.Edges()[path[j]].mTo) && nav.Edges()[path[j]].mTo != mGoal)
            {
                j++;
            }
            stops.push_back({j + 1, true});
            break;
        }
        if (rest(n))
        {
            std::size_t j = k;
            while (shade(n) && j + 1 < path.size() && shade(nav.Edges()[path[j + 1]].mTo) && nav.Nodes()[nav.Edges()[path[j + 1]].mTo].mLine == nav.Nodes()[n].mLine &&
                   !nav.AtScreenEdge(nav.Edges()[path[j + 1]].mTo) && nav.Edges()[path[j + 1]].mTo != mGoal)
            {
                j++;
            }
            stops.push_back({j + 1, false});
            k = j;
        }
    }
    const auto start = [&](std::size_t count, bool run, const std::string& what)
    {
        if (mLowRest && !mRising)
        {
            // (up from the crouch first: its frames are in the poses the leg was chosen by)
            mRising = true;
            mCrouchTries = 0;
            return TaskStep::Do(Prim::Press(Btn::eUp));
        }
        mLowRest = false;
        mRising = false;
        // (on toward the goal back to where a stretch began, again and again: the Rupture Farms return's path 5, between
        // 2338,693 and 2538,694 by the Slig of 1627..2527 for 40000 frames, the way down to 1639,795 taken by one end of
        // the ledge, then by the other)
        const s32 legEnd = nav.Edges()[path[count - 1]].mTo;
        if (what == "past the Sligs' beats" && GoesBack(mLegStarts, legEnd) && ++mBacks > kMaxBacks)
        {
            return TaskStep::Failed("the stretches past the Sligs' beats go back and forth");
        }
        if (what == "past the Sligs' beats")
        {
            mLegStarts.push_back(cur);
        }
        mLegEnd = legEnd;
        const NavNode& end = nav.Nodes()[mLegEnd];
        bot.Log(what + " from " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " to " + std::to_string(end.mX) + "," + std::to_string(end.mY) + (run ? " at a run" : " at a sneak") +
                ": no Slig shoots him on the way" + (mWaitSince > 0 ? " (waited " + std::to_string(mWaitSince) + " frames)" : ""));
        mWaitSince = 0;
        mStoodFrames = 0;
        mLegs++;
        mLegRun = run;
        mEdgeHolds = 0;
        const s32 to = mLegEnd;
        mGo = std::make_unique<GoToTask>(mName, [to](s32 n)
                                         { return n == to; });
        if (run)
        {
            mGo->SetTopGait(Gait::eRun);
        }
        else
        {
            mGo->SetQuiet(true);
        }
        return mGo->Next(bot, "");
    };
    // The furthest stop he gets to, sneaking or else running: unseen (blind: as if each Slig shot at once), or (dash) where the
    // Sligs that see him wait long enough to let him through. A dash is the last thing before going back: a Slig that sees him
    // speaks or shoots, and that scares off the doves of a bird portal on that screen (Dove.cpp: a word anywhere, a noise near).
    std::vector<BeatTrack> blind = tracks;
    for (BeatTrack& t : blind)
    {
        t.mDelay = 0;
    }
    std::vector<BeatPose> poses;
    TaskStep found = TaskStep::Done();
    // (lead: that many frames stood where he is first, as he is)
    const auto stand = [&](s32 lead)
    {
        for (s32 f = 0; f < lead; f++)
        {
            poses.push_back({nav.Nodes()[cur].mX, nav.Nodes()[cur].mY, nav.Nodes()[cur].mHidden || (mLowRest && nav.Nodes()[cur].mHiddenLow), false});
        }
    };
    const auto later = [&](s32 lead)
    {
        if (mWaitSince++ == 0)
        {
            bot.Log("at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": a way on out of the Sligs' sight in " + std::to_string(lead) + " frames, stood here unseen till then");
        }
        mStoodFrames += 2;
        return TaskStep::Do(Prim::Wait(2));
    };
    const auto onWay = [&](const std::vector<BeatTrack>& tr, bool dash, s32 lead)
    {
        for (auto it = stops.rbegin(); it != stops.rend(); ++it)
        {
            for (const bool run : {false, true})
            {
                // (onto a screen whose Sligs aren't known: sneaked)
                if (run && it->mPeek)
                {
                    continue;
                }
                poses.clear();
                if (mLowRest)
                {
                    for (s32 f = 0; f < kCrouchFrames; f++)
                    {
                        poses.push_back({nav.Nodes()[cur].mX, nav.Nodes()[cur].mY, false, false});
                    }
                }
                stand(lead);
                Poses(nav, path, it->mCount, run, abe.mFacingLeft, 12, poses);
                if (Clear(nav, tr, poses))
                {
                    found = lead > 0 ? later(lead) : start(it->mCount, run, dash ? "past the Sligs' beats inside a Slig's wait to shoot" : "past the Sligs' beats");
                    return true;
                }
            }
        }
        return false;
    };
    // None: AO, the way on as far as a cell of it, then up off it to a floor no Slig looks at (a hoist, a jump up), if that gets him
    // through: there he waits for the rest. The Stock Yards' path 2: past the Slig of 2538 as it crosses to the screen he
    // leaves, and up the column at 3487 before it is back ("run to the next screen and jump, grab and pull up to the center
    // column"); the way on to the portal under it stayed in its line.
    const auto upOff = [&](const std::vector<BeatTrack>& tr, bool dash, s32 lead)
    {
        if (bot.IsAe())
        {
            return false;
        }
        const std::set<s32> wayCells = [&]()
        {
            std::set<s32> on;
            for (s32 idx : path)
            {
                on.insert(nav.Edges()[idx].mTo);
            }
            return on;
        }();
        const NavGraph::EdgeCost cost = bot.EdgeCostFn();
        for (std::size_t k = path.size(); k-- > 0;)
        {
            const s32 m = k == 0 ? cur : nav.Edges()[path[k - 1]].mTo;
            const NavNode& at = nav.Nodes()[m];
            for (s32 i = at.mFirstEdge; i < at.mFirstEdge + at.mEdgeCount; i++)
            {
                const NavEdge& e = nav.Edges()[i];
                const NavNode& up = nav.Nodes()[e.mTo];
                if ((e.mKind != EdgeKind::eHoistUp && e.mKind != EdgeKind::eRunJump && e.mKind != EdgeKind::eHop) || up.mY >= at.mY - 20 || wayCells.count(e.mTo) != 0 || e.mTo == cur ||
                    !rest(e.mTo) || cost(e) < 0)
                {
                    continue;
                }
                std::vector<s32> getaway(path.begin(), path.begin() + static_cast<std::ptrdiff_t>(k));
                getaway.push_back(i);
                for (const bool run : {false, true})
                {
                    poses.clear();
                    if (mLowRest)
                    {
                        for (s32 f = 0; f < kCrouchFrames; f++)
                        {
                            poses.push_back({nav.Nodes()[cur].mX, nav.Nodes()[cur].mY, false, false});
                        }
                    }
                    stand(lead);
                    Poses(nav, getaway, getaway.size(), run, abe.mFacingLeft, 12, poses);
                    if (Clear(nav, tr, poses))
                    {
                        if (lead > 0)
                        {
                            found = later(lead);
                            return true;
                        }
                        path = getaway;
                        found = start(getaway.size(), run, dash ? "up off the way past the Sligs' beats inside a Slig's wait to shoot" : "up off the way past the Sligs' beats");
                        return true;
                    }
                }
            }
        }
        return false;
    };
    if (onWay(blind, false, 0) || (!rest(cur) && upOff(blind, false, 0)))
    {
        return found;
    }
    // (AO: one that opens unseen a little later, stood here unseen till then: before a dash, whose Slig speaks)
    for (s32 lead = 4; !bot.IsAe() && !rest(cur) && lead <= 40; lead += 4)
    {
        if (upOff(blind, false, lead))
        {
            return found;
        }
    }
    // (no way on over a whole cycle of their beats, as they are now: none to come. 600 frames at least (the Zulag 4 hub waits a few hundred), and
    // 1200 at most: it was 6000 waits of 2, and he stood 12000 frames at 1614,315 on the Rupture Farms return's path 18.)
    const s32 waitFor = std::min(1200, std::max(600, cycle + 60));
    if (mStoodFrames > waitFor)
    {
        return TaskStep::Failed("the Sligs' beats never left a way (" + std::to_string(mStoodFrames) + " frames, a beat cycle of " + std::to_string(cycle) + ")");
    }
    mWaited++;
    // None: where he is, if no Slig will see him there for a while
    poses.clear();
    for (s32 f = 0; f < 40; f++)
    {
        poses.push_back({nav.Nodes()[cur].mX, nav.Nodes()[cur].mY, nav.Nodes()[cur].mHidden || (mLowRest && nav.Nodes()[cur].mHiddenLow), false});
    }
    if (Clear(nav, tracks, poses))
    {
        if (mWaitSince++ == 0)
        {
            bot.Log("at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + " for the Sligs' beats to leave a way on (" + std::to_string(stops.size()) + " stops on the way, " + std::to_string(tracks.size()) + " Slig tracks)");
        }
        mStoodFrames += 2;
        return TaskStep::Do(Prim::Wait(2));
    }
    if (onWay(tracks, true, 0) || upOff(tracks, true, 0))
    {
        return found;
    }
    // Or back to the nearest cell no Slig sees, if he gets there unseen
    std::vector<s32> back;
    if (nav.FindPath(cur, [&rest, cur](s32 n)
                     { return n != cur && rest(n); }, bot.EdgeCostFn(), back) &&
        !back.empty())
    {
        poses.clear();
        if (mLowRest)
        {
            for (s32 f = 0; f < kCrouchFrames; f++)
            {
                poses.push_back({nav.Nodes()[cur].mX, nav.Nodes()[cur].mY, false, false});
            }
        }
        Poses(nav, back, back.size(), false, abe.mFacingLeft, 12, poses);
        if (Clear(nav, tracks, poses))
        {
            path = back;
            return start(back.size(), false, "a Slig is about to see him: back");
        }
    }
    if (mWaitSince++ == 0)
    {
        bot.Log("at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": no stretch on or back is out of the Sligs' sight");
    }
    mStoodFrames += 1;
    return TaskStep::Do(Prim::Wait(1));
}

} // namespace Bot
