#include "../GameViewHelpers.hpp"

namespace BotAe {

// AO: from what each bat did a round ago, the round it flies, to say where it will be.
void GameView::ReadTheRoundEachAoBatFlies(Reading& reading)
{
    World& world = reading.mWorld;

    // (and the round each flies, World::BatLap: from what it did a round ago, where it will be)
    if (world.mBatLaps.size() != world.mBats.size())
    {
        world.mBatLaps.assign(world.mBats.size(), World::BatLap());
    }
    for (std::size_t i = 0; i < world.mBats.size(); i++)
    {
        World::BatLap& lap = world.mBatLaps[i];
        const std::array<s32, 3>& bat = world.mBats[i];
        const s32 now = static_cast<s32>(sGnFrame);
        // (a rewind: what came after it never happened)
        while (!lap.mSeen.empty() && lap.mSeen.back()[2] >= now)
        {
            lap.mSeen.pop_back();
        }
        // (off its track, or a jump: another bat, another path, or a gap in what was seen. Started over.)
        if (bat[2] != 3 || (!lap.mSeen.empty() && (std::abs(lap.mSeen.back()[0] - bat[0]) > 30 || std::abs(lap.mSeen.back()[1] - bat[1]) > 30 || now - lap.mSeen.back()[2] > 2)))
        {
            lap.mSeen.clear();
            lap.mPeriod = 0;
        }
        if (bat[2] != 3)
        {
            continue;
        }
        lap.mSeen.push_back({bat[0], bat[1], now});
        if (lap.mSeen.size() > 900)
        {
            lap.mSeen.erase(lap.mSeen.begin(), lap.mSeen.begin() + 300);
        }
        // (the round: the one that the last 30 frames repeat at best, to within 5. A round is not a whole number of frames:
        // a round on, a bat is up to a frame's flight (3 or 4) off where it was.)
        const s32 n = static_cast<s32>(lap.mSeen.size());
        if (lap.mPeriod == 0 && n >= 120)
        {
            s32 best = 0;
            s32 bestOff = 6;
            for (s32 period = 60; period + 30 <= n - 1; period++)
            {
                s32 off = 0;
                for (s32 k = 0; k < 30 && off < bestOff; k++)
                {
                    const std::array<s32, 3>& a = lap.mSeen[static_cast<std::size_t>(n - 1 - k)];
                    const std::array<s32, 3>& b = lap.mSeen[static_cast<std::size_t>(n - 1 - k - period)];
                    off = a[2] - b[2] != period ? 99 : std::max(off, std::max(std::abs(a[0] - b[0]), std::abs(a[1] - b[1])));
                }
                if (off < bestOff)
                {
                    best = period;
                    bestOff = off;
                }
            }
            lap.mPeriod = best;
            // (and kept for the path, unless one kept already has where it is now)
            bool known = false;
            for (const std::vector<std::array<s32, 2>>& track : world.mBatTracks)
            {
                for (const std::array<s32, 2>& p : track)
                {
                    known = known || (std::abs(p[0] - bat[0]) <= 2 && std::abs(p[1] - bat[1]) <= 2);
                }
            }
            if (best > 0 && !known)
            {
                std::vector<std::array<s32, 2>> track;
                for (s32 k = n - best; k < n; k++)
                {
                    track.push_back({lap.mSeen[static_cast<std::size_t>(k)][0], lap.mSeen[static_cast<std::size_t>(k)][1]});
                }
                world.mBatTracks.push_back(track);
            }
        }
        // (its round not known yet: on one known from before, by where it has been the last three frames)
        lap.mTrack = -1;
        if (lap.mPeriod == 0 && n >= 3)
        {
            for (std::size_t t = 0; t < world.mBatTracks.size() && lap.mTrack < 0; t++)
            {
                const std::vector<std::array<s32, 2>>& track = world.mBatTracks[t];
                const s32 size = static_cast<s32>(track.size());
                for (s32 j = 0; j < size && lap.mTrack < 0; j++)
                {
                    bool same = true;
                    for (s32 k = 0; k < 3 && same; k++)
                    {
                        const std::array<s32, 2>& p = track[static_cast<std::size_t>((j - k + size) % size)];
                        const std::array<s32, 3>& s = lap.mSeen[static_cast<std::size_t>(n - 1 - k)];
                        same = std::abs(p[0] - s[0]) <= 4 && std::abs(p[1] - s[1]) <= 4;
                    }
                    if (same)
                    {
                        lap.mTrack = static_cast<s32>(t);
                        lap.mTrackAt = j;
                    }
                }
            }
        }
    }
}

} // namespace BotAe
