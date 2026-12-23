#include "BombCycle.hpp"
#include "NavGraph.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace BotAe {

s32 BombCycle::Dist(const Pt& a, const Pt& b)
{
    const double dx = static_cast<double>(a.mX - b.mX);
    const double dy = static_cast<double>(a.mY - b.mY);
    return static_cast<s32>(std::sqrt(dx * dx + dy * dy) + 0.5);
}

const BombCycle::Bomb* BombCycle::Find(u32 id) const
{
    for (const Bomb& b : mBombs)
    {
        if (b.mNow.mId == id)
        {
            return &b;
        }
    }
    return nullptr;
}

std::vector<BombCycle::Track> BombCycle::Tracks(const NavInput& in)
{
    // (OGData::eLineTypes: eTrackLine_8)
    const s32 kTrackLine = 8;
    std::vector<Track> out;
    for (const NavFeature& f : in.mFeatures)
    {
        if (f.mKind != FeatureKind::eFlyingMine)
        {
            continue;
        }
        // The line it is put on: the one a ray 24 down and right of it meets first (MovingBomb's constructor)
        const NavLine* first = nullptr;
        double bestT = 2.0;
        for (const NavLine& l : in.mLines)
        {
            if (l.mType != kTrackLine)
            {
                continue;
            }
            const double rx = 24.0;
            const double ry = 24.0;
            const double sx = static_cast<double>(l.mX2 - l.mX1);
            const double sy = static_cast<double>(l.mY2 - l.mY1);
            const double den = rx * sy - ry * sx;
            if (den == 0.0)
            {
                continue;
            }
            const double qx = static_cast<double>(l.mX1 - f.mX1);
            const double qy = static_cast<double>(l.mY1 - f.mY1);
            const double t = (qx * sy - qy * sx) / den;
            const double u = (qx * ry - qy * rx) / den;
            if (t >= 0.0 && t <= 1.0 && u >= 0.0 && u <= 1.0 && t < bestT)
            {
                bestT = t;
                first = &l;
            }
        }
        Track track;
        track.mHalf = f.mHalf;
        track.mId = f.mId;
        if (!first)
        {
            // (on no track: it stays where it is put)
            track.mXs.push_back(f.mX1);
            track.mYs.push_back(f.mY1);
            out.push_back(track);
            continue;
        }
        track.mXs = {first->mX1, first->mX2};
        track.mYs = {first->mY1, first->mY2};
        if (f.mA > 1)
        {
            track.mWakeSwitch = f.mA;
            track.mStartX = f.mX1 + static_cast<s32>(24.0 * bestT);
            track.mStartY = f.mY1 + static_cast<s32>(24.0 * bestT);
            track.mStartPace = f.mB;
            track.mTopPace = f.mC;
        }
        // And the lines that go on from it, end to end
        // (until it is back at a corner it has been at: from there it goes round)
        // (the one that starts at its end; with none, the line the map says is next, as the mine goes on along that
        // (MovingBomb::FollowLine): it may start a pixel or two off the end, Scrabania's path 7 at 3432,1734. Only
        // where its laps are taken from the map (NavInput::mMapLaps), which wants the very track: where they are
        // watched it is only where a mine may be, and AE's flying mines were timed with it as it was.)
        const NavLine* cur = first;
        for (s32 n = 0; n < 64 && track.mLoopFrom < 0; n++)
        {
            const s32 x = track.mXs.back();
            const s32 y = track.mYs.back();
            const NavLine* next = nullptr;
            for (const NavLine& l : in.mLines)
            {
                if (l.mType == kTrackLine && l.mX1 == x && l.mY1 == y && !(l.mX2 == l.mX1 && l.mY2 == l.mY1))
                {
                    next = &l;
                }
            }
            if (!next && in.mMapLaps && cur->mNext >= 0 && cur->mNext < static_cast<s32>(in.mLines.size()) && in.mLines[static_cast<std::size_t>(cur->mNext)].mType == kTrackLine)
            {
                next = &in.mLines[static_cast<std::size_t>(cur->mNext)];
            }
            // (with no next of the map, the first track line that starts within 8 of its end, as Collisions::NextLine has it:
            // Zulag 3's Door #2, path 5, the mine of 604 the lever of 329 sets going, from the end of 641..539,651 onto
            // 545,652..529,720 and round. Taken to stop at 539, it was nowhere else: "clear for 301 frames" at 440 on the
            // floor it comes along, and no rounds or stops worked out for it.)
            for (std::size_t i = 0; !next && in.mMapLaps && cur->mNext < 0 && i < in.mLines.size(); i++)
            {
                const NavLine& l = in.mLines[i];
                if (l.mType == kTrackLine && &l != cur && std::abs(l.mX1 - x) <= 8 && std::abs(l.mY1 - y) <= 8 && !(l.mX2 == l.mX1 && l.mY2 == l.mY1))
                {
                    next = &l;
                }
            }
            if (!next || (next->mX2 == next->mX1 && next->mY2 == next->mY1))
            {
                break;
            }
            cur = next;
            // (round at the corner it comes back to, the start of a line it went on to by the map's next too: Scrabania's
            // path 9, whose round is back at 1455,1202 from 1456,1201, and its stoppers are timed only on a round from
            // its first corner)
            const auto loops = [&track]()
            {
                for (std::size_t j = 0; j + 1 < track.mXs.size() && track.mLoopFrom < 0; j++)
                {
                    if (track.mXs[j] == track.mXs.back() && track.mYs[j] == track.mYs.back())
                    {
                        track.mLoopFrom = static_cast<s32>(j);
                    }
                }
                return track.mLoopFrom >= 0;
            };
            if (next->mX1 != x || next->mY1 != y)
            {
                track.mXs.push_back(next->mX1);
                track.mYs.push_back(next->mY1);
                if (loops())
                {
                    break;
                }
            }
            track.mXs.push_back(next->mX2);
            track.mYs.push_back(next->mY2);
            loops();
        }
        // (and those that lead to it, where it doesn't come round)
        for (s32 n = 0; n < 64 && !(track.mXs.back() == track.mXs[0] && track.mYs.back() == track.mYs[0]); n++)
        {
            const NavLine* before = nullptr;
            for (const NavLine& l : in.mLines)
            {
                if (l.mType == kTrackLine && l.mX2 == track.mXs[0] && l.mY2 == track.mYs[0] && !(l.mX2 == l.mX1 && l.mY2 == l.mY1))
                {
                    before = &l;
                }
            }
            if (!before)
            {
                break;
            }
            track.mXs.insert(track.mXs.begin(), before->mX1);
            track.mYs.insert(track.mYs.begin(), before->mY1);
            track.mLoopFrom += track.mLoopFrom > 0 ? 1 : 0;
        }
        // (where it comes to them, on one that goes round: AO's, NavInput::mMapLaps. Along its round only, from its corner
        // mLoopFrom, where lines lead into that: Zulag 3's Door #2, path 5, the mine of 604 the lever of 329 sets going,
        // along 641..539 into the round by its stopper at 533,649..673, where it waits a random time each lap. Watched as
        // a lap gone round at its pace it was never where it was taken to be, and he died by it at 565, 6 times.)
        const std::vector<s32> roundXs = Track::Round(track.mXs, track.mLoopFrom);
        const std::vector<s32> roundYs = Track::Round(track.mYs, track.mLoopFrom);
        if (in.mMapLaps && track.mLoopFrom >= 0 && roundXs.size() >= 3)
        {
            track.mPace = f.mC;
            std::vector<double> round{0.0};
            for (std::size_t i = 1; i < roundXs.size(); i++)
            {
                round.push_back(round.back() + std::hypot(static_cast<double>(roundXs[i] - roundXs[i - 1]), static_cast<double>(roundYs[i] - roundYs[i - 1])));
            }
            const double lap = round.back();
            const auto placeAt = [&](double s, double& x, double& y)
            {
                std::size_t i = 0;
                while (i + 2 < roundXs.size() && round[i + 1] < s)
                {
                    i++;
                }
                const double span = round[i + 1] - round[i];
                const double t = span > 0.0 ? (s - round[i]) / span : 0.0;
                x = roundXs[i] + t * (roundXs[i + 1] - roundXs[i]);
                y = roundYs[i] + t * (roundYs[i + 1] - roundYs[i]);
            };
            for (const NavFeature& stop : in.mFeatures)
            {
                if (stop.mKind != FeatureKind::eBombStopper)
                {
                    continue;
                }
                // (it stops wherever it comes into the stopper's rectangle, MovingBomb's VTLV_Get_At_Of_Type at its
                // place: on a track that crosses itself that is more than once a lap. Scrabania's path 9, the ring
                // Mudokon's room: its track goes by its stoppers on two lines each, and it stops on both.)
                const auto inside = [&](double s)
                {
                    double x = 0.0;
                    double y = 0.0;
                    placeAt(std::fmod(s + lap, lap), x, y);
                    const s32 px = static_cast<s32>(std::floor(x));
                    const s32 py = static_cast<s32>(std::floor(y));
                    return px >= stop.mX1 && px <= stop.mX2 && py >= stop.mY1 && py <= stop.mY2;
                };
                bool found = false;
                const double step = 0.5;
                for (double s = 0.0; lap > 0.0 && s < lap; s += step)
                {
                    if (inside(s) && !inside(s - step))
                    {
                        track.mStopAt.push_back(s);
                        found = true;
                    }
                    if (inside(s) && !inside(s + step))
                    {
                        track.mStopAtBack.push_back(s);
                    }
                }
                if (found)
                {
                    track.mMinStop = track.mMinStop == 0 ? stop.mA : std::min(track.mMinStop, static_cast<s32>(stop.mA));
                    track.mMaxStop = std::max(track.mMaxStop, static_cast<s32>(stop.mB));
                }
            }
        }
        // (a stopper by any of its corners' lines)
        for (const NavFeature& stop : in.mFeatures)
        {
            for (std::size_t i = 0; stop.mKind == FeatureKind::eBombStopper && i + 1 < track.mXs.size(); i++)
            {
                track.mStops = track.mStops || (std::max(track.mXs[i], track.mXs[i + 1]) >= stop.mX1 - 10 && std::min(track.mXs[i], track.mXs[i + 1]) <= stop.mX2 + 10 &&
                                                std::max(track.mYs[i], track.mYs[i + 1]) >= stop.mY1 - 10 && std::min(track.mYs[i], track.mYs[i + 1]) <= stop.mY2 + 10);
            }
        }
        out.push_back(track);
    }
    return out;
}

// Where a mine that waits for its switch is each frame after it is on: from where it waits along its track, up to its
// pace from the one it starts at, and on round where its track comes round (or still at the end of one that doesn't)
static std::vector<BombCycle::Box> WokenWay(const BombCycle::Track& track, s32 frames)
{
    std::vector<BombCycle::Box> out;
    const std::size_t corners = track.mXs.size();
    if (track.mWakeSwitch <= 1 || corners < 2 || track.mTopPace <= 0)
    {
        return out;
    }
    std::vector<double> round{0.0};
    for (std::size_t i = 1; i < corners; i++)
    {
        round.push_back(round.back() + std::hypot(static_cast<double>(track.mXs[i] - track.mXs[i - 1]), static_cast<double>(track.mYs[i] - track.mYs[i - 1])));
    }
    // (where it waits: the nearest place of the track)
    double s = 0.0;
    double best = -1.0;
    for (std::size_t i = 0; i + 1 < corners; i++)
    {
        const double sx = static_cast<double>(track.mXs[i + 1] - track.mXs[i]);
        const double sy = static_cast<double>(track.mYs[i + 1] - track.mYs[i]);
        const double len2 = sx * sx + sy * sy;
        if (len2 <= 0.0)
        {
            continue;
        }
        const double along = std::max(0.0, std::min(1.0, (static_cast<double>(track.mStartX - track.mXs[i]) * sx + static_cast<double>(track.mStartY - track.mYs[i]) * sy) / len2));
        const double px = static_cast<double>(track.mXs[i]) + along * sx - static_cast<double>(track.mStartX);
        const double py = static_cast<double>(track.mYs[i]) + along * sy - static_cast<double>(track.mStartY);
        const double d = px * px + py * py;
        if (best < 0.0 || d < best)
        {
            best = d;
            s = round[i] + along * std::sqrt(len2);
        }
    }
    const double loopStart = track.mLoopFrom >= 0 ? round[static_cast<std::size_t>(track.mLoopFrom)] : 0.0;
    const double lap = round.back() - loopStart;
    const double accel = track.mHalf ? 64.0 : 128.0;
    double pace = static_cast<double>(track.mStartPace);
    const s32 scale = track.mHalf ? 2 : 1;
    for (s32 t = 0; t <= frames; t++)
    {
        double at = s;
        if (at > round.back())
        {
            at = track.mLoopFrom >= 0 && lap > 0.0 ? loopStart + std::fmod(at - loopStart, lap) : round.back();
        }
        std::size_t i = 0;
        while (i + 2 < corners && round[i + 1] < at)
        {
            i++;
        }
        const double span = round[i + 1] - round[i];
        const double k = span > 0.0 ? (at - round[i]) / span : 0.0;
        const s32 x = track.mXs[i] + static_cast<s32>(k * static_cast<double>(track.mXs[i + 1] - track.mXs[i]));
        const s32 y = track.mYs[i] + static_cast<s32>(k * static_cast<double>(track.mYs[i + 1] - track.mYs[i]));
        // (its box about where it is, as it mostly is: 11 to the left, 13 to the right, from 26 to 2 above)
        out.push_back(BombCycle::Box{x - 13 / scale, y - 26 / scale, x + 13 / scale, y - 2 / scale});
        pace = std::min(static_cast<double>(track.mTopPace), pace + accel);
        s += pace / 256.0;
    }
    return out;
}

void BombCycle::SetSwitch(s32 sw, bool on)
{
    const auto it = std::find(mSwitchesOn.begin(), mSwitchesOn.end(), sw);
    if (on && it == mSwitchesOn.end())
    {
        mSwitchesOn.push_back(sw);
    }
    else if (!on && it != mSwitchesOn.end())
    {
        mSwitchesOn.erase(it);
    }
}

std::vector<s32> BombCycle::Sleepers() const
{
    std::vector<s32> out;
    for (std::size_t t = 0; mTrackKey == mKey && t < mTracks.size(); t++)
    {
        const s32 sw = mTracks[t].mWakeSwitch;
        if (sw > 1 && !mWoken[t].empty() && std::find(mSwitchesOn.begin(), mSwitchesOn.end(), sw) == mSwitchesOn.end() && std::find(out.begin(), out.end(), sw) == out.end())
        {
            out.push_back(sw);
        }
    }
    return out;
}

bool BombCycle::Hovers() const
{
    for (const Bomb& b : mBombs)
    {
        if (b.mSeen && b.mTrackAt >= 0 && b.mTrackAt < static_cast<s32>(mTracks.size()) && !mTracks[static_cast<std::size_t>(b.mTrackAt)].mStopAt.empty())
        {
            return true;
        }
    }
    return false;
}

bool BombCycle::Chasing() const
{
    for (const Bomb& b : mBombs)
    {
        if (!b.mSeen || b.mTrackAt < 0 || b.mTrackAt >= static_cast<s32>(mTracks.size()) || b.mStill > 0)
        {
            continue;
        }
        const s32 sw = mTracks[static_cast<std::size_t>(b.mTrackAt)].mWakeSwitch;
        if (sw > 1 && std::find(mSwitchesOn.begin(), mSwitchesOn.end(), sw) != mSwitchesOn.end())
        {
            return true;
        }
    }
    return false;
}

bool BombCycle::WokenHits(s32 sw, bool half, s32 frames, const Box& box) const
{
    for (std::size_t t = 0; mTrackKey == mKey && t < mTracks.size(); t++)
    {
        if (mTracks[t].mWakeSwitch != sw || mTracks[t].mHalf != half || mWoken[t].empty() || frames < 0)
        {
            continue;
        }
        const std::vector<Box>& way = mWoken[t];
        if (way[static_cast<std::size_t>(std::min<s32>(frames, static_cast<s32>(way.size()) - 1))].Meets(box))
        {
            return true;
        }
    }
    return false;
}

void BombCycle::SetGone(u32 id, bool gone)
{
    for (Track& track : mTracks)
    {
        track.mGone = track.mId == id ? gone : track.mGone;
    }
}

void BombCycle::SetTracks(s32 key, const std::vector<Track>& tracks)
{
    mTrackKey = key;
    mTracks = tracks;
    mAlong.clear();
    mAlongLoop.clear();
    mWoken.clear();
    for (const Track& track : mTracks)
    {
        mWoken.push_back(WokenWay(track, kWokenFrames));
    }
    for (const Track& track : mTracks)
    {
        std::vector<Pt> along;
        mAlongLoop.push_back(0);
        for (std::size_t i = 0; i < track.mXs.size(); i++)
        {
            if (track.mLoopFrom >= 0 && i == static_cast<std::size_t>(track.mLoopFrom))
            {
                mAlongLoop.back() = along.size();
            }
            along.push_back(Pt{track.mXs[i], track.mYs[i]});
            if (i + 1 < track.mXs.size())
            {
                const s32 dx = track.mXs[i + 1] - track.mXs[i];
                const s32 dy = track.mYs[i + 1] - track.mYs[i];
                const s32 steps = std::max(std::abs(dx), std::abs(dy)) / 4;
                for (s32 k = 1; k < steps; k++)
                {
                    along.push_back(Pt{track.mXs[i] + dx * k / steps, track.mYs[i] + dy * k / steps});
                }
            }
        }
        mAlong.push_back(std::move(along));
    }
    for (Bomb& bomb : mBombs)
    {
        bomb.mTrackAt = -1;
    }
}

void BombCycle::Observe(u32 frame, s32 key, const std::vector<Seen>& bombs, bool mapLaps)
{
    mMapLaps = mapLaps;
    if (key != mKey)
    {
        mBombs.clear();
    }
    const bool gap = frame != mFrame + 1;
    mKey = key;
    mFrame = frame;
    for (Bomb& bomb : mBombs)
    {
        bomb.mSeen = false;
    }
    mSeen = 0;
    for (const Seen& seen : bombs)
    {
        Bomb* bomb = nullptr;
        for (Bomb& old : mBombs)
        {
            if (old.mNow.mId == seen.mId)
            {
                bomb = &old;
            }
        }
        if (!bomb)
        {
            mBombs.emplace_back();
            bomb = &mBombs.back();
            bomb->mNow = seen;
            bomb->mSeen = true;
            WatchBox(*bomb, seen, true);
            mSeen++;
            continue;
        }
        if (gap || bomb->mMissed)
        {
            // Not seen the frame before: where it is, and nothing of how it moves
            // (where it was to come into its round from isn't known now)
            if (!bomb->mLead.empty())
            {
                bomb->mLapped = false;
                bomb->mLead.clear();
            }
            if (!bomb->mLapped)
            {
                bomb->mTrack.clear();
            }
            bomb->mSteps.clear();
            bomb->mStill = 0;
            bomb->mAtPace = false;
            bomb->mNow = seen;
            WatchBox(*bomb, seen, true);
            // (a lap kept only while it is on it: back at where it waits after a rewind to before a switch set it
            // going, it is not. Scrabania's path 7, the mine of the zone at 2427..2503.)
            const bool waits = bomb->mTrackAt >= 0 && bomb->mTrackAt < static_cast<s32>(mTracks.size()) && mTracks[static_cast<std::size_t>(bomb->mTrackAt)].mWakeSwitch > 1;
            if (bomb->mLapped && Locate(*bomb) > 8 && waits)
            {
                bomb->mLapped = false;
                bomb->mLead.clear();
                bomb->mTrack.clear();
            }
        }
        else
        {
            Watch(*bomb, seen);
            WatchBox(*bomb, seen, false);
        }
        bomb->mSeen = true;
        bomb->mMissed = false;
        mSeen++;
    }
    for (std::size_t i = 0; i < mBombs.size();)
    {
        Bomb& bomb = mBombs[i];
        if (!bomb.mSeen)
        {
            bomb.mMissed = true;
            if (!bomb.mLapped)
            {
                mBombs.erase(mBombs.begin() + static_cast<std::ptrdiff_t>(i));
                continue;
            }
        }
        else if (bomb.mTrackAt >= 0 && bomb.mTrackAt < static_cast<s32>(mTracks.size()) && !mTracks[static_cast<std::size_t>(bomb.mTrackAt)].mStopAt.empty() &&
                 mTracks[static_cast<std::size_t>(bomb.mTrackAt)].mPace > 0)
        {
            Hover(bomb, mTracks[static_cast<std::size_t>(bomb.mTrackAt)]);
        }
        else if (bomb.mTrackAt < 0 && mTrackKey == mKey)
        {
            // The track of the map it is on
            const Pt at{bomb.mNow.mX / 256, bomb.mNow.mY / 256};
            for (std::size_t t = 0; t < mAlong.size() && bomb.mTrackAt < 0; t++)
            {
                for (const Pt& p : mAlong[t])
                {
                    if (std::abs(p.mX - at.mX) <= 4 && std::abs(p.mY - at.mY) <= 4)
                    {
                        bomb.mTrackAt = static_cast<s32>(t);
                        break;
                    }
                }
            }
        }
        i++;
    }
}

void BombCycle::Watch(Bomb& bomb, const Seen& seen)
{
    const Pt was{bomb.mNow.mX, bomb.mNow.mY};
    const Pt now{seen.mX, seen.mY};
    const s32 step = Dist(was, now);
    bomb.mStill = step == 0 ? bomb.mStill + 1 : 0;
    // (for Hover: the last two steps, and slowing: less than the one before and short of its pace, till it stops)
    bomb.mPrevStep = bomb.mLastStep;
    bomb.mLastStep = step;
    bomb.mPrev = was;
    if (step == 0)
    {
        bomb.mSlowing = false;
    }
    else if (step < bomb.mPrevStep)
    {
        bomb.mSlowing = true;
    }
    else if (step > bomb.mPrevStep)
    {
        bomb.mSlowing = false;
    }
    bomb.mNow = seen;
    if (bomb.mLapped && !bomb.mLead.empty())
    {
        // (still on the lines that lead into its round: where it goes from here, again)
        if (!LapFromMap(bomb, was, now, bomb.mPace))
        {
            bomb.mLapped = false;
            bomb.mLead.clear();
            bomb.mTrack.clear();
            bomb.mSteps.clear();
        }
        return;
    }
    if (bomb.mLapped)
    {
        // (round a corner it moves less as the crow flies)
        bomb.mAtPace = step * 4 >= bomb.mPace * 3;
        Locate(bomb);
        return;
    }
    if (step == 0)
    {
        bomb.mTrack.clear();
        bomb.mSteps.clear();
        return;
    }
    // At its pace: it moved as far over the last four frames as over the four before
    bomb.mSteps.push_back(step);
    if (bomb.mTrack.empty())
    {
        const std::size_t n = bomb.mSteps.size();
        if (n < 8)
        {
            return;
        }
        s32 late = 0;
        s32 early = 0;
        for (std::size_t i = 0; i < 4; i++)
        {
            late += bomb.mSteps[n - 1 - i];
            early += bomb.mSteps[n - 5 - i];
        }
        if (std::abs(late - early) > 256)
        {
            return;
        }
        // (on a closed track of the map: the lap is that, gone round at this pace, with no need to watch it)
        if (mMapLaps && LapFromMap(bomb, was, now, late / 4))
        {
            return;
        }
        bomb.mTrack.push_back(was);
        bomb.mTrack.push_back(now);
        return;
    }
    // Round once it passes where the lap began, going the way it went then
    const std::size_t n = bomb.mTrack.size();
    const Pt& first = bomb.mTrack[0];
    const Pt& second = bomb.mTrack[1];
    const Pt& last = bomb.mTrack[n - 1];
    const double sx = static_cast<double>(now.mX - last.mX);
    const double sy = static_cast<double>(now.mY - last.mY);
    const double len2 = sx * sx + sy * sy;
    const double along = (static_cast<double>(first.mX - last.mX) * sx + static_cast<double>(first.mY - last.mY) * sy) / len2;
    const double px = static_cast<double>(last.mX) + along * sx - static_cast<double>(first.mX);
    const double py = static_cast<double>(last.mY) + along * sy - static_cast<double>(first.mY);
    const double sameWay = sx * static_cast<double>(second.mX - first.mX) + sy * static_cast<double>(second.mY - first.mY);
    if (n >= 6 && along > 0.0 && along <= 1.0 && px * px + py * py < 3.0 * 256.0 * 3.0 * 256.0 && sameWay > 0.0)
    {
        bomb.mLapped = true;
        bomb.mClose = static_cast<s32>(along * 256.0);
        s32 sum = 0;
        for (std::size_t i = 1; i < n; i++)
        {
            sum += Dist(bomb.mTrack[i - 1], bomb.mTrack[i]);
        }
        bomb.mPace = sum / static_cast<s32>(n - 1);
        bomb.mAtPace = true;
        bomb.mSteps.clear();
        Locate(bomb);
        return;
    }
    bomb.mTrack.push_back(now);
    if (bomb.mTrack.size() > static_cast<std::size_t>(kMaxLap))
    {
        bomb.mTrack.clear();
        bomb.mSteps.clear();
    }
}

bool BombCycle::LapFromMap(Bomb& bomb, const Pt& was, const Pt& now, s32 pace)
{
    if (bomb.mTrackAt < 0 || bomb.mTrackAt >= static_cast<s32>(mTracks.size()) || pace <= 0)
    {
        return false;
    }
    const Track& track = mTracks[static_cast<std::size_t>(bomb.mTrackAt)];
    const std::size_t corners = track.mXs.size();
    const std::size_t from = static_cast<std::size_t>(std::max(0, track.mLoopFrom));
    if (corners < 3 || track.mStops || track.mLoopFrom < 0 || corners - from < 3)
    {
        return false;
    }
    // Its corners x256, how far along each is, and where on it the mine is now (the nearest place)
    std::vector<Pt> at;
    std::vector<double> round{0.0};
    for (std::size_t i = 0; i < corners; i++)
    {
        at.push_back(Pt{track.mXs[i] * 256, track.mYs[i] * 256});
        if (i > 0)
        {
            round.push_back(round.back() + std::hypot(static_cast<double>(at[i].mX - at[i - 1].mX), static_cast<double>(at[i].mY - at[i - 1].mY)));
        }
    }
    // (the round is from the corner `from` on: all of it for one that is closed)
    const double start = round[from];
    const double lap = round.back() - start;
    double best = -1.0;
    double here = 0.0;
    double way = 0.0;
    for (std::size_t i = 0; i + 1 < corners; i++)
    {
        const double sx = static_cast<double>(at[i + 1].mX - at[i].mX);
        const double sy = static_cast<double>(at[i + 1].mY - at[i].mY);
        const double len2 = sx * sx + sy * sy;
        if (len2 <= 0.0)
        {
            continue;
        }
        const double along = std::max(0.0, std::min(1.0, (static_cast<double>(now.mX - at[i].mX) * sx + static_cast<double>(now.mY - at[i].mY) * sy) / len2));
        const double px = static_cast<double>(at[i].mX) + along * sx - static_cast<double>(now.mX);
        const double py = static_cast<double>(at[i].mY) + along * sy - static_cast<double>(now.mY);
        const double d = px * px + py * py;
        if (best < 0.0 || d < best)
        {
            best = d;
            here = round[i] + along * std::sqrt(len2);
            way = static_cast<double>(now.mX - was.mX) * sx + static_cast<double>(now.mY - was.mY) * sy;
        }
    }
    // (not on it, as near as a few pixels: not its track after all)
    if (best < 0.0 || best > 6.0 * 256.0 * 6.0 * 256.0 || lap < pace * 4.0)
    {
        return false;
    }
    const double dir = way >= 0.0 ? 1.0 : -1.0;
    // (on the lines that lead into the round it only goes on into it)
    const bool lead = here < start;
    if (lead && dir < 0.0)
    {
        return false;
    }
    const auto place = [&](double s)
    {
        if (s >= start || !lead)
        {
            s = std::fmod(s - start, lap);
            if (s < 0.0)
            {
                s += lap;
            }
            s += start;
        }
        std::size_t i = s >= start ? from : 0;
        while (i + 2 < corners && round[i + 1] < s)
        {
            i++;
        }
        const double span = round[i + 1] - round[i];
        const double t = span > 0.0 ? (s - round[i]) / span : 0.0;
        return Pt{at[i].mX + static_cast<s32>(t * static_cast<double>(at[i + 1].mX - at[i].mX)), at[i].mY + static_cast<s32>(t * static_cast<double>(at[i + 1].mY - at[i].mY))};
    };
    bomb.mLead.clear();
    double first = here;
    if (lead)
    {
        s32 k = 0;
        for (; here + pace * k < start; k++)
        {
            bomb.mLead.push_back(place(here + pace * k));
        }
        first = here + pace * k;
    }
    const s32 frames = static_cast<s32>(lap / pace);
    bomb.mTrack.clear();
    for (s32 k = 0; k <= frames; k++)
    {
        bomb.mTrack.push_back(place(first + dir * pace * k));
    }
    bomb.mClose = static_cast<s32>((lap - pace * static_cast<double>(frames)) * 256.0 / pace);
    bomb.mPace = pace;
    bomb.mLapped = true;
    bomb.mAtPace = true;
    bomb.mSteps.clear();
    if (bomb.mLead.empty())
    {
        Locate(bomb);
    }
    else
    {
        bomb.mPhase = 0;
    }
    return true;
}

// Where on its lap it is: the nearest place of it
s32 BombCycle::Locate(Bomb& bomb)
{
    const Pt now{bomb.mNow.mX, bomb.mNow.mY};
    const std::size_t n = bomb.mTrack.size();
    double best = -1.0;
    for (std::size_t i = 0; i < n; i++)
    {
        const Pt& a = bomb.mTrack[i];
        const Pt& b = bomb.mTrack[(i + 1) % n];
        const double sx = static_cast<double>(b.mX - a.mX);
        const double sy = static_cast<double>(b.mY - a.mY);
        const double len2 = sx * sx + sy * sy;
        double along = len2 > 0.0 ? (static_cast<double>(now.mX - a.mX) * sx + static_cast<double>(now.mY - a.mY) * sy) / len2 : 0.0;
        along = std::max(0.0, std::min(1.0, along));
        const double px = static_cast<double>(a.mX) + along * sx - static_cast<double>(now.mX);
        const double py = static_cast<double>(a.mY) + along * sy - static_cast<double>(now.mY);
        const double d = px * px + py * py;
        if (best < 0.0 || d < best)
        {
            best = d;
            const s32 span = i + 1 == n ? bomb.mClose : 256;
            bomb.mPhase = static_cast<s32>(i) * 256 + static_cast<s32>(along * static_cast<double>(span));
        }
    }
    return best < 0.0 ? 0 : static_cast<s32>(std::sqrt(best) / 256.0);
}

void BombCycle::Hover(Bomb& bomb, const Track& track) const
{
    // (its round: the lines that lead into it are gone along once, and Tracks' stoppers are along the round)
    const std::vector<s32> xs = Track::Round(track.mXs, track.mLoopFrom);
    const std::vector<s32> ys = Track::Round(track.mYs, track.mLoopFrom);
    const std::size_t n = xs.size();
    std::vector<double> round{0.0};
    for (std::size_t i = 1; i < n; i++)
    {
        round.push_back(round.back() + std::hypot(static_cast<double>(xs[i] - xs[i - 1]), static_cast<double>(ys[i] - ys[i - 1])));
    }
    const double lap = round.back();
    if (lap <= 0.0)
    {
        bomb.mFuture.clear();
        return;
    }
    // (where it is along the round: the nearest place on the track, or with `hint` of where it was, of the places
    // nearly as near the one nearest that, round the way)
    const auto along = [&](double x, double y, double hint)
    {
        std::vector<std::pair<double, double>> near;
        double best = -1.0;
        for (std::size_t i = 0; i + 1 < n; i++)
        {
            const double sx = xs[i + 1] - xs[i];
            const double sy = ys[i + 1] - ys[i];
            const double len2 = sx * sx + sy * sy;
            if (len2 <= 0.0)
            {
                continue;
            }
            const double t = std::max(0.0, std::min(1.0, ((x - xs[i]) * sx + (y - ys[i]) * sy) / len2));
            const double d = std::hypot(xs[i] + t * sx - x, ys[i] + t * sy - y);
            near.push_back({d, round[i] + t * std::sqrt(len2)});
            best = best < 0.0 || d < best ? d : best;
        }
        double at = 0.0;
        double bestKey = -1.0;
        for (const std::pair<double, double>& c : near)
        {
            if (c.first > best + (hint >= 0.0 ? 8.0 : 0.0))
            {
                continue;
            }
            double gap = std::fabs(c.second - hint);
            gap = std::min(gap, lap - gap);
            const double key = hint >= 0.0 ? gap : c.first;
            if (bestKey < 0.0 || key < bestKey)
            {
                bestKey = key;
                at = c.second;
            }
        }
        return at;
    };
    const auto place = [&](double s)
    {
        s = std::fmod(s, lap);
        if (s < 0.0)
        {
            s += lap;
        }
        std::size_t i = 0;
        while (i + 2 < n && round[i + 1] < s)
        {
            i++;
        }
        const double span = round[i + 1] - round[i];
        const double t = span > 0.0 ? (s - round[i]) / span : 0.0;
        return Pt{static_cast<s32>((xs[i] + t * (xs[i + 1] - xs[i])) * 256.0), static_cast<s32>((ys[i] + t * (ys[i + 1] - ys[i])) * 256.0)};
    };
    const double top = track.mPace / 256.0;
    const double accel = track.mHalf ? 0.25 : 0.5;
    // Gone on from a place on the round with a pace and a state (0 going, 1 slowing, 2 stopped), for the frames left
    const auto run = [&](double s, double v, s32 state, s32 wait, s32 stops)
    {
        while (bomb.mFuture.size() <= 700)
        {
            bomb.mFuture.push_back(place(s));
            bomb.mFutureStops.push_back(stops);
            if (state == 2)
            {
                if (wait-- <= 0)
                {
                    state = 0;
                    v = 0.0;
                }
                continue;
            }
            if (state == 1)
            {
                v -= accel;
                if (v <= 0.0)
                {
                    state = 2;
                    wait = track.mMinStop;
                    stops++;
                    continue;
                }
                s += bomb.mDir * v;
                continue;
            }
            v = std::min(top, v + accel);
            const double from = s;
            s += bomb.mDir * v;
            for (const double stop : bomb.mDir >= 0 ? track.mStopAt : track.mStopAtBack)
            {
                // (past one this frame, round the lap either way)
                for (s32 wrap = -1; wrap <= 1 && state == 0; wrap++)
                {
                    const double at = stop + wrap * lap;
                    if ((from - at) * (s - at) <= 0.0 && from != at)
                    {
                        state = 1;
                    }
                }
            }
        }
    };
    bomb.mFuture.clear();
    bomb.mFutureStops.clear();
    // (not yet on it: on the lines that lead into it, gone along at its pace into the round at its first corner. Zulag 3's
    // Door #2, path 5: the mine the lever of 329 sets going is on 641..539,651 for its first 20 frames or so, and with
    // where it went from there not worked out, every cell its track comes near counted as never clear: there was nowhere
    // to run to from under the other mine, and he went on into it.)
    double off = -1.0;
    for (std::size_t i = 0; i + 1 < n; i++)
    {
        const double sx = xs[i + 1] - xs[i];
        const double sy = ys[i + 1] - ys[i];
        const double len2 = sx * sx + sy * sy;
        const double t = len2 > 0.0 ? std::max(0.0, std::min(1.0, ((bomb.mNow.mX / 256.0 - xs[i]) * sx + (bomb.mNow.mY / 256.0 - ys[i]) * sy) / len2)) : 0.0;
        const double d = std::hypot(xs[i] + t * sx - bomb.mNow.mX / 256.0, ys[i] + t * sy - bomb.mNow.mY / 256.0);
        off = off < 0.0 || d < off ? d : off;
    }
    if (off > 4.0)
    {
        bomb.mHoverS = -1.0;
        const std::size_t leadCorners = track.mLoopFrom > 0 ? static_cast<std::size_t>(track.mLoopFrom) + 1 : 0;
        if (leadCorners < 2 || leadCorners > track.mXs.size())
        {
            return;
        }
        std::vector<double> lead{0.0};
        for (std::size_t i = 1; i < leadCorners; i++)
        {
            lead.push_back(lead.back() + std::hypot(static_cast<double>(track.mXs[i] - track.mXs[i - 1]), static_cast<double>(track.mYs[i] - track.mYs[i - 1])));
        }
        double sl = 0.0;
        double dl = -1.0;
        for (std::size_t i = 0; i + 1 < leadCorners; i++)
        {
            const double sx = track.mXs[i + 1] - track.mXs[i];
            const double sy = track.mYs[i + 1] - track.mYs[i];
            const double len2 = sx * sx + sy * sy;
            const double t = len2 > 0.0 ? std::max(0.0, std::min(1.0, ((bomb.mNow.mX / 256.0 - track.mXs[i]) * sx + (bomb.mNow.mY / 256.0 - track.mYs[i]) * sy) / len2)) : 0.0;
            const double d = std::hypot(track.mXs[i] + t * sx - bomb.mNow.mX / 256.0, track.mYs[i] + t * sy - bomb.mNow.mY / 256.0);
            if (dl < 0.0 || d < dl)
            {
                dl = d;
                sl = lead[i] + t * std::sqrt(len2);
            }
        }
        if (dl > 8.0)
        {
            return;
        }
        const auto placeLead = [&](double at)
        {
            std::size_t i = 0;
            while (i + 2 < leadCorners && lead[i + 1] < at)
            {
                i++;
            }
            const double span = lead[i + 1] - lead[i];
            const double t = span > 0.0 ? std::min(1.0, (at - lead[i]) / span) : 0.0;
            return Pt{static_cast<s32>((track.mXs[i] + t * (track.mXs[i + 1] - track.mXs[i])) * 256.0), static_cast<s32>((track.mYs[i] + t * (track.mYs[i + 1] - track.mYs[i])) * 256.0)};
        };
        // (it sets off from a stand, up half a pixel a frame to its pace: AO's MovingBomb, eMoving_2)
        double v = bomb.mLastStep / 256.0;
        while (sl < lead.back() && bomb.mFuture.size() <= 700)
        {
            bomb.mFuture.push_back(placeLead(sl));
            bomb.mFutureStops.push_back(0);
            v = std::min(top, v + accel);
            sl += v;
        }
        bomb.mDir = 1;
        run(sl - lead.back(), v, 0, 0, 0);
        return;
    }
    const double was = bomb.mHoverS;
    double s = along(bomb.mNow.mX / 256.0, bomb.mNow.mY / 256.0, was);
    bomb.mHoverS = s;
    if (bomb.mLastStep > 0)
    {
        double ds = s - (was >= 0.0 ? was : along(bomb.mPrev.mX / 256.0, bomb.mPrev.mY / 256.0, -1.0));
        ds = ds > lap / 2.0 ? ds - lap : ds < -lap / 2.0 ? ds + lap : ds;
        // (not from a step of next to nothing: the last as it stops is back a little, MovingBomb's speed going under
        // nothing before it waits; that was taken for it turning round, at the stopper by 1526,1264 of Scrabania's path 9)
        if (std::fabs(ds) >= 0.75)
        {
            bomb.mDir = ds >= 0.0 ? 1 : -1;
        }
    }
    double v = bomb.mLastStep / 256.0;
    // (0 going, 1 slowing, 2 stopped)
    // (slowing only past a stopper it has come into, within the way it takes to stop from its top pace: AO's MovingBomb
    // slows only there (eStopMoving_3). Round a corner it moves less as the crow flies too, which was taken for slowing:
    // Zulag 3's Door #2, path 5, the mine of 393,652 worked out to stop for 30 frames at each corner of its bottom, and
    // up its right side half a lap late. The lever of 329 and the climbs by it timed to that killed him.)
    bool nearStop = false;
    {
        const double reach = top * top / (2.0 * accel) + 8.0;
        for (const double stop : bomb.mDir >= 0 ? track.mStopAt : track.mStopAtBack)
        {
            double past = (s - stop) * (bomb.mDir >= 0 ? 1.0 : -1.0);
            past = std::fmod(std::fmod(past, lap) + lap, lap);
            nearStop = nearStop || past <= reach;
        }
    }
    s32 state = bomb.mStill > 0 || bomb.mNow.mWaitLeft >= 0 ? 2 : bomb.mSlowing && nearStop ? 1 : 0;
    // (the wait at the stop it is at as it is seen to be, else the least it can be, and that it can be longer)
    const bool knownWait = state == 2 && bomb.mNow.mWaitLeft >= 0;
    s32 wait = knownWait ? bomb.mNow.mWaitLeft : state == 2 ? std::max(0, track.mMinStop - bomb.mStill) : 0;
    s32 stops = state == 2 && !knownWait ? 1 : 0;
    run(s, v, state, wait, stops);
}

BombCycle::Pt BombCycle::Place(const Bomb& bomb, s32 frames)
{
    if (!bomb.mFuture.empty())
    {
        return bomb.mFuture[static_cast<std::size_t>(std::max(0, std::min(frames, static_cast<s32>(bomb.mFuture.size()) - 1)))];
    }
    if (!bomb.mLapped || bomb.mStill > 0)
    {
        return Pt{bomb.mNow.mX, bomb.mNow.mY};
    }
    // (on the way into its round: there, then round it from its first place)
    const s32 leading = static_cast<s32>(bomb.mLead.size());
    if (leading > 0 && frames < leading)
    {
        return bomb.mLead[static_cast<std::size_t>(std::max(0, frames))];
    }
    frames -= leading;
    const s32 n = static_cast<s32>(bomb.mTrack.size());
    const s32 lap = (n - 1) * 256 + bomb.mClose;
    s32 phase = static_cast<s32>((static_cast<s64>(bomb.mPhase) + static_cast<s64>(frames) * 256) % lap);
    if (phase < 0)
    {
        phase += lap;
    }
    const s32 i = std::min(phase / 256, n - 1);
    const s32 span = i == n - 1 ? bomb.mClose : 256;
    const s32 part = phase - i * 256;
    const Pt& a = bomb.mTrack[i];
    const Pt& b = bomb.mTrack[(i + 1) % n];
    if (span <= 0)
    {
        return a;
    }
    return Pt{a.mX + static_cast<s32>(static_cast<s64>(b.mX - a.mX) * part / span), a.mY + static_cast<s32>(static_cast<s64>(b.mY - a.mY) * part / span)};
}

BombCycle::Box BombCycle::BoxAt(const Bomb& bomb, const Pt& at, s32 frames)
{
    const s32 x = at.mX / 256;
    const s32 y = at.mY / 256;
    const s32 n = static_cast<s32>(bomb.mBoxes.size());
    if (bomb.mBoxPeriod > 0 && frames >= 0)
    {
        // As it was the last time its animation was where it will be then
        const Seen& then = bomb.mBoxes[static_cast<std::size_t>(n - 1 - (bomb.mBoxPeriod - frames % bomb.mBoxPeriod) % bomb.mBoxPeriod)];
        return Box{x + then.mLeft, y + then.mTop, x + then.mRight, y + then.mBottom};
    }
    Box box{x + bomb.mNow.mLeft, y + bomb.mNow.mTop, x + bomb.mNow.mRight, y + bomb.mNow.mBottom};
    for (const Seen& was : bomb.mBoxes)
    {
        box.mX1 = std::min(box.mX1, x + was.mLeft);
        box.mY1 = std::min(box.mY1, y + was.mTop);
        box.mX2 = std::max(box.mX2, x + was.mRight);
        box.mY2 = std::max(box.mY2, y + was.mBottom);
    }
    return box;
}

void BombCycle::WatchBox(Bomb& bomb, const Seen& seen, bool fresh)
{
    const std::size_t kKept = 160;
    if (fresh)
    {
        bomb.mBoxes.clear();
        bomb.mBoxPeriod = 0;
    }
    bomb.mBoxes.push_back(seen);
    if (bomb.mBoxes.size() > kKept)
    {
        bomb.mBoxes.erase(bomb.mBoxes.begin());
    }
    const auto same = [&bomb](std::size_t i, std::size_t k)
    {
        const Seen& a = bomb.mBoxes[i];
        const Seen& b = bomb.mBoxes[k];
        return a.mLeft == b.mLeft && a.mTop == b.mTop && a.mRight == b.mRight && a.mBottom == b.mBottom;
    };
    // The fewest frames after which the last two rounds of it were the same
    const std::size_t n = bomb.mBoxes.size();
    bomb.mBoxPeriod = 0;
    for (std::size_t period = 1; period * 3 <= n && period <= 50; period++)
    {
        bool round = true;
        for (std::size_t i = n - 2 * period; i < n && round; i++)
        {
            round = same(i, i - period);
        }
        if (round)
        {
            bomb.mBoxPeriod = static_cast<s32>(period);
            break;
        }
    }
}

bool BombCycle::Known(u32 id) const
{
    const Bomb* bomb = Find(id);
    return bomb && Ready(*bomb);
}

bool BombCycle::TrackMeets(std::size_t track, bool half, const Box& box, bool loopOnly) const
{
    if (mTracks[track].mHalf != half || mTracks[track].mGone)
    {
        return false;
    }
    // (its box about where it is, as it mostly is: 11 to the left, 13 to the right, from 26 to 4 above)
    const s32 scale = half ? 2 : 1;
    const Box wide{box.mX1 - 13 / scale, box.mY1 + 4 / scale, box.mX2 + 11 / scale, box.mY2 + 26 / scale};
    for (std::size_t i = loopOnly ? mAlongLoop[track] : 0; i < mAlong[track].size(); i++)
    {
        const Pt& p = mAlong[track][i];
        if (p.mX >= wide.mX1 && p.mX <= wide.mX2 && p.mY >= wide.mY1 && p.mY <= wide.mY2)
        {
            return true;
        }
    }
    return false;
}

bool BombCycle::AllKnown() const
{
    bool any = false;
    for (const Bomb& b : mBombs)
    {
        if (b.mSeen)
        {
            any = true;
            if (!Ready(b))
            {
                return false;
            }
        }
    }
    return any;
}

bool BombCycle::Watching(bool half, const Box& box) const
{
    for (const Bomb& b : mBombs)
    {
        if (!b.mSeen || Ready(b) || b.mNow.mHalf != half)
        {
            continue;
        }
        if (b.mTrackAt >= 0 ? TrackMeets(static_cast<std::size_t>(b.mTrackAt), half, box) : Ever(half, box))
        {
            return true;
        }
    }
    return false;
}

bool BombCycle::Missing(bool half, const Box& box) const
{
    for (std::size_t t = 0; mTrackKey == mKey && t < mTracks.size(); t++)
    {
        if (!TrackMeets(t, half, box))
        {
            continue;
        }
        bool on = false;
        for (const Bomb& b : mBombs)
        {
            on = on || (b.mSeen && b.mTrackAt == static_cast<s32>(t));
        }
        if (!on)
        {
            return true;
        }
    }
    return false;
}

s32 BombCycle::Lap256(u32 id) const
{
    const Bomb* bomb = Find(id);
    return bomb && bomb->mLapped ? (static_cast<s32>(bomb->mTrack.size()) - 1) * 256 + bomb->mClose : 0;
}

bool BombCycle::At(u32 id, s32 frames, Box& box) const
{
    const Bomb* bomb = Find(id);
    if (!bomb)
    {
        return false;
    }
    box = BoxAt(*bomb, Place(*bomb, frames), frames);
    return true;
}

bool BombCycle::Hits(bool half, s32 frames, const Box& box) const
{
    // (a mine with stoppers ahead waits at each a random time: as late as it can be too, HitsAnyWait)
    return HitsAnyWait(half, frames, box);
}

bool BombCycle::OnTrackMeets(const Bomb& bomb, const Box& box) const
{
    // (as Watching has it: its box about each place on the track as it mostly is. The box it was last seen in is a pixel or two taller, and that
    // is not a reason to say he is hit where he is not waited for.)
    return bomb.mTrackAt < 0 || bomb.mTrackAt >= static_cast<s32>(mAlong.size()) || TrackMeets(static_cast<std::size_t>(bomb.mTrackAt), bomb.mNow.mHalf, box);
}

bool BombCycle::HitsAnyWait(bool half, s32 frames, const Box& box, u32* who, Box* where) const
{
    for (const Bomb& b : mBombs)
    {
        if (!b.mSeen || b.mNow.mHalf != half)
        {
            continue;
        }
        const Track* track = b.mTrackAt >= 0 && b.mTrackAt < static_cast<s32>(mTracks.size()) ? &mTracks[static_cast<std::size_t>(b.mTrackAt)] : nullptr;
        const s32 k = std::min(frames, static_cast<s32>(b.mFutureStops.size()) - 1);
        // (each stop it comes to before then may be up to that much longer than the least: as late as that; and the
        // stop it is at may end a little sooner than worked out, it isn't seen to stop the frame it does)
        const bool stops = track && k >= 0 && !b.mFuture.empty();
        // (AO: one a switch has set going that hasn't been round its track yet, its way on not worked out: anywhere on that
        // track (not one that goes from the start: its laps are worked out as they go). Zulag 3's
        // Door #2, path 5, the mine of 604 that the lever of 329 sets going, worked out to stay where it was, and up onto
        // the ledge of 565 he came into it)
        // (not once Hover has worked out where it goes from here, along the lines into its round too)
        if (mMapLaps && track && track->mWakeSwitch > 1 && std::find(mSwitchesOn.begin(), mSwitchesOn.end(), track->mWakeSwitch) != mSwitchesOn.end() && !b.mLapped && !track->mXs.empty() &&
            b.mFuture.empty())
        {
            Box area{*std::min_element(track->mXs.begin(), track->mXs.end()) + b.mNow.mLeft, *std::min_element(track->mYs.begin(), track->mYs.end()) + b.mNow.mTop,
                     *std::max_element(track->mXs.begin(), track->mXs.end()) + b.mNow.mRight, *std::max_element(track->mYs.begin(), track->mYs.end()) + b.mNow.mBottom};
            // (not the whole box about its track: anywhere along the track itself, its box about each place on it. A track that is not a
            // square leaves most of its box free: the rolled Abe's 1 px under the lowest corner of the round was not the whole box's)
            if (area.Meets(box) && OnTrackMeets(b, box))
            {
                if (who)
                {
                    *who = b.mNow.mId;
                    *where = area;
                }
                return true;
            }
            continue;
        }
        const s32 spread = stops ? (track->mMaxStop - track->mMinStop) * b.mFutureStops[static_cast<std::size_t>(k)] : 0;
        const s32 early = stops && b.mFutureStops[static_cast<std::size_t>(k)] > 0 ? 10 : 0;
        for (s32 d = -early; d <= std::max(0, spread) && frames - d >= 0; d++)
        {
            const Box at = BoxAt(b, Place(b, frames - d), frames - d);
            if (at.Meets(box))
            {
                if (who)
                {
                    *who = b.mNow.mId;
                    *where = at;
                }
                return true;
            }
        }
    }
    return false;
}

bool BombCycle::HitsExact(bool half, s32 frames, const Box& box, s32 grow) const
{
    for (const Bomb& b : mBombs)
    {
        if (!b.mSeen || b.mNow.mHalf != half)
        {
            continue;
        }
        const Track* track = b.mTrackAt >= 0 && b.mTrackAt < static_cast<s32>(mTracks.size()) ? &mTracks[static_cast<std::size_t>(b.mTrackAt)] : nullptr;
        if (!track || track->mStops || track->mWakeSwitch > 1)
        {
            if (HitsAnyWait(half, frames, Box{box.mX1 - grow, box.mY1 - grow, box.mX2 + grow, box.mY2 + grow}))
            {
                return true;
            }
            continue;
        }
        const Pt p = Place(b, frames);
        Box at = b.mBoxPeriod > 0 ? BoxAt(b, p, frames) : Box{p.mX / 256 + b.mNow.mLeft, p.mY / 256 + b.mNow.mTop, p.mX / 256 + b.mNow.mRight, p.mY / 256 + b.mNow.mBottom};
        at = Box{at.mX1 - grow, at.mY1 - grow, at.mX2 + grow, at.mY2 + grow};
        if (at.Meets(box))
        {
            return true;
        }
    }
    return false;
}

bool BombCycle::Ever(bool half, const Box& box) const
{
    for (std::size_t t = 0; mTrackKey == mKey && t < mTracks.size(); t++)
    {
        // (a mine come round onto the round its track leads into is only ever on that from then on)
        bool round = false;
        for (const Bomb& b : mBombs)
        {
            round = round || (b.mSeen && b.mTrackAt == static_cast<s32>(t) && b.mLapped && b.mLead.empty() && mTracks[t].mLoopFrom > 0);
        }
        if (TrackMeets(t, half, box, round))
        {
            return true;
        }
    }
    for (const Bomb& b : mBombs)
    {
        if (!b.mSeen || b.mNow.mHalf != half || b.mTrackAt >= 0)
        {
            continue;
        }
        if (!b.mLapped)
        {
            const Box wide{box.mX1 - 150, box.mY1 - 150, box.mX2 + 150, box.mY2 + 150};
            if (BoxAt(b, Pt{b.mNow.mX, b.mNow.mY}, -1).Meets(b.mStill >= kStill ? box : wide))
            {
                return true;
            }
            continue;
        }
        for (const Pt& p : b.mTrack)
        {
            if (BoxAt(b, p, -1).Meets(box))
            {
                return true;
            }
        }
    }
    return false;
}

s32 BombCycle::Next(bool half, const Box& box, s32 from, s32 within) const
{
    for (s32 t = from; t <= from + within; t++)
    {
        if (Hits(half, t, box))
        {
            return t - from;
        }
    }
    return -1;
}

// Whether a mine going round one of the tracks comes within reach of a standing Abe at x,y (his box about 32 to a side, 55 tall)
bool BombCycle::TrackReaches(const std::vector<BombCycle::Track>& tracks, bool half, s32 x, s32 y, s32 side)
{
    const s32 scale = half ? 2 : 1;
    const BombCycle::Box him{x - side / scale, y - 55 / scale, x + side / scale, y};
    for (const BombCycle::Track& track : tracks)
    {
        // (the round of one whose lines lead into one: those it goes along once, as it sets off)
        const std::vector<s32> xs = BombCycle::Track::Round(track.mXs, track.mLoopFrom);
        const std::vector<s32> ys = BombCycle::Track::Round(track.mYs, track.mLoopFrom);
        for (std::size_t i = 0; track.mHalf == half && i < xs.size(); i++)
        {
            const std::size_t j = i + 1 < xs.size() ? i + 1 : i;
            const s32 steps = std::max(1, std::max(std::abs(xs[j] - xs[i]), std::abs(ys[j] - ys[i])) / 2);
            for (s32 k = 0; k <= steps; k++)
            {
                const s32 mx = xs[i] + (xs[j] - xs[i]) * k / steps;
                const s32 my = ys[i] + (ys[j] - ys[i]) * k / steps;
                // (its box about where it is, as BombCycle's WokenWay has it)
                if (BombCycle::Box{mx - 13 / scale, my - 26 / scale, mx + 13 / scale, my - 2 / scale}.Meets(him))
                {
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace BotAe
