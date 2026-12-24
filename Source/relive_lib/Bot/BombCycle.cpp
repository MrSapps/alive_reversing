#include "BombCycle.hpp"
#include "Goap.hpp"
#include "NavGraph.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace Bot {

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

} // namespace Bot
