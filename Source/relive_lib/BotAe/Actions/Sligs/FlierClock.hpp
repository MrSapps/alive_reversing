#pragma once
#include "../TaskBase.hpp"

namespace BotAe {

// A flying Slig that goes round and round its track: where it was each frame, and from that where it will be.
// (It turns corners and waits at ends, so where it is going now says little about where it is half a second on;
// but left alone it does the same round again, to the pixel.)
class FlierWatch final
{
public:
    // Every frame, with the one watched (nullptr: not to be seen, and what was seen is forgotten)
    void See(s32 frame, const FlierAt* flier);
    // Where it is and faces `ahead` frames on. False while it has not been seen to do a round twice.
    bool Ahead(s32 ahead, s32& x, s32& y, bool& left) const;

private:
    struct Seen final
    {
        s32 mX = 0;
        s32 mY = 0;
        bool mLeft = false;
    };
    std::vector<Seen> mSeen;
    s32 mFrame = -1;
};

// The map's flying Sligs that go round a track, each on its own (FlierAt::mEntity): what was seen of each, with frames
// missed or not, gives where it is so many frames on: where it went on from last time it went as it goes now (Period),
// and the length of its usual round. Seen further off than it flies in the time, what was seen of it before is let go;
// back to an earlier frame (a rewind), what was seen after it. The Mines' path 7: the one of camera 12 goes round in
// 302 or 303 frames, or some 460 when it stops on the way.
class FlierClock final
{
public:
    // Whenever it can, with the flying Sligs there are now (a frame earlier than the last: the game went back)
    void See(s32 frame, const std::vector<FlierAt>& fliers);
    // All of it let go (another path)
    void Clear()
    {
        mSeen.clear();
        mRound.clear();
        mPeriod.clear();
        mLast = -1;
    }
    // Where that one is at frame (now or later): false while its round isn't known
    bool At(u32 entity, s32 frame, s32& x, s32& y, bool& left) const;
    // The length of its round as now seen, or 0
    s32 Round(u32 entity) const;

    struct Seen final
    {
        s32 mFrame = 0;
        s32 mX = 0;
        s32 mY = 0;
        bool mLeft = false;
    };
    // The round of what was seen (in frame order), from the last 200 frames of it: 0 if none fits
    static s32 RoundOf(const std::vector<Seen>& seen);

    // Where it was matched to where it was before, a round or more back: the frames from then to now (0: no match)
    s32 Period(u32 entity) const;

private:
    static const Seen* Find(const std::vector<Seen>& seen, s32 frame);
    static bool Sample(const std::vector<Seen>& all, s32 frame, Seen& out);
    mutable std::map<u32, std::pair<s32, s32>> mPeriod;
    std::map<u32, std::vector<Seen>> mSeen;
    // (each one's round, and the frame it was found at)
    mutable std::map<u32, std::pair<s32, s32>> mRound;
    s32 mLast = -1;
};

} // namespace BotAe
