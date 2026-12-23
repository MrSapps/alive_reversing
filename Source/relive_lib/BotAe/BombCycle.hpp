#pragma once

#include "../Types.hpp"
#include <vector>

namespace BotAe {

struct NavInput;

// Where the flying mines (AE's MovingBomb) were seen to go, a frame at a time, and from that where they will be:
// one on a closed track with nothing to stop it comes round to where it was, at the pace it had. Nothing of the
// game's mine is modelled here: the bot watches each for a lap as a player does, and goes by what it saw.
//
// Such a mine (MovingBomb.cpp) follows its track at a fixed pace once it is up to speed and blows up when its box
// meets the box of anything alive at its scale. A lap is seldom a whole number of frames, so what is kept is the
// lap as the places it was at, and where on it the mine is now: that is found again each frame it is seen.
// Its box changes with its animation (18 to 25 wide): that comes round too, and is told ahead the same way; until
// it is known the box is taken as wide as it was ever seen.
//
// Where a mine can ever be is known sooner, from the map: the track its TLV sits on. A mine is only there while
// its screen is, so the places to wait at have to be known before it has been seen.
class BombCycle final
{
public:
    struct Seen final
    {
        // Which it is (the same number each frame)
        u32 mId = 0;
        // Where it is, x256
        s32 mX = 0;
        s32 mY = 0;
        // Its box about that place, in pixels
        s32 mLeft = 0;
        s32 mTop = 0;
        s32 mRight = 0;
        s32 mBottom = 0;
        bool mHalf = false;
        // Stopped at a stopper: the frames until it sets off again (-1: not known, or it isn't stopped). AO's MovingBomb
        // waits a random time there (between the stopper's least and most), which is only known by looking.
        s32 mWaitLeft = -1;
    };

    struct Box final
    {
        s32 mX1 = 0;
        s32 mY1 = 0;
        s32 mX2 = 0;
        s32 mY2 = 0;
        bool Meets(const Box& o) const
        {
            return mX1 <= o.mX2 && mX2 >= o.mX1 && mY1 <= o.mY2 && mY2 >= o.mY1;
        }
    };

    // A track of the map a mine goes along
    struct Track final
    {
        // Its corners, in pixels (a closed one ends where it starts)
        std::vector<s32> mXs;
        std::vector<s32> mYs;
        bool mHalf = false;
        // A stopper of the map is on it: it waits there a while each time round
        bool mStops = false;
        // Where on its round (Round: from its first corner, or past the lines that lead into it), a mine going round comes to its stoppers, the least it waits once stopped,
        // and its top pace (x256 a frame): where its laps come from the map (NavInput::mMapLaps), so that where it goes
        // between stops is worked out as AO's MovingBomb goes (BombCycle::Hover)
        std::vector<double> mStopAt;
        // (the same for one that goes round the other way: where it comes into each from that side)
        std::vector<double> mStopAtBack;
        s32 mMinStop = 0;
        // (and the most)
        s32 mMaxStop = 0;
        s32 mPace = 0;
        // The corner from which it goes round: 0 for one that is closed, one past the lines that lead into its
        // round (Scrabania's path 7's by the lever at 1389,2216), -1 for one that doesn't come round
        s32 mLoopFrom = -1;
        // One that waits where it is put until a switch is on (0: none; AO's, NavFeature::mA): where that is, and
        // its pace once it goes, x256 a frame (it starts at the first, and is up a half a frame, every frame, to the
        // second: AO's MovingBomb)
        s32 mWakeSwitch = 0;
        s32 mStartX = 0;
        s32 mStartY = 0;
        s32 mStartPace = 0;
        s32 mTopPace = 0;
        // Its mine (NavFeature::mId), and whether that has gone off: it is nowhere on its track from then on (AO,
        // SetGone)
        u32 mId = 0;
        bool mGone = false;

        // The corners of its round (`v` its mXs or mYs): from mLoopFrom on, past the lines that lead into it
        static std::vector<s32> Round(const std::vector<s32>& v, s32 loopFrom)
        {
            return loopFrom > 0 && static_cast<std::size_t>(loopFrom) < v.size() ? std::vector<s32>(v.begin() + loopFrom, v.end()) : v;
        }
    };
    // The tracks of a path's flying mines, one for each mine
    static std::vector<Track> Tracks(const NavInput& in);
    // Whether a mine going round one of the tracks comes within reach of a standing Abe at x,y
    static bool TrackReaches(const std::vector<Track>& tracks, bool half, s32 x, s32 y, s32 side = 32);
    // The tracks of the path `key`
    void SetTracks(s32 key, const std::vector<Track>& tracks);
    // Each frame: whether the mine of the track (its NavFeature::mId) has gone off for good. AO: Scrabania's path 6, the
    // one the ring blew up was still waited for on the beast under the fire of the Sligs in the background.
    void SetGone(u32 id, bool gone);
    bool HasTracks(s32 key) const
    {
        return mTrackKey == key;
    }

    // The frames one has to keep still for to count as one that stays where it is
    static const s32 kStill = 40;
    // The most frames a lap can take
    static const s32 kMaxLap = 1500;

    // Each frame: the mines there are in the path `key`. In another path it starts over. A lap that was watched
    // is kept while its mine is out of sight and over a frame missed (a rewind): the track is the same.
    // mapLaps: a mine on a closed track of the map with no stopper is lapped from the map at once, not watched for a
    // lap (for one who has nowhere to stand and watch: on the beast, which can neither duck nor stop under them)
    void Observe(u32 frame, s32 key, const std::vector<Seen>& bombs, bool mapLaps = false);

    // Each frame: whether a switch a mine waits for is on (the world's switches)
    void SetSwitch(s32 sw, bool on);
    // The switches mines still wait for (off), each once
    std::vector<s32> Sleepers() const;
    // A mine that waited for its switch is on the move now (it has been set going and is not still)
    bool Chasing() const;
    // A mine about is on a track with a stopper on it, worked out (Track::mStopAt): it waits there a random time, so
    // nothing that is no time now is no time for good
    bool Hovers() const;
    // A mine that the switch sets going (off now) meets the box that many frames after it is set going, going from
    // where it waits along its track of the map at the pace it has then
    bool WokenHits(s32 sw, bool half, s32 frames, const Box& box) const;
    // The most frames ahead WokenHits knows of
    static const s32 kWokenFrames = 600;

    // Whether there is anything to keep clear of in the path
    bool Any() const
    {
        return mSeen > 0 || (mTrackKey == mKey && !mTracks.empty());
    }
    // The mines there are now
    s32 Count() const
    {
        return mSeen;
    }
    // Where it will be is known: its lap has been watched and it is at its pace, or it keeps still
    bool Known(u32 id) const;
    // A mine is there and where each of them will be is known (Ready)
    bool AllKnown() const;
    // A mine whose track meets the box is being watched: where it will be isn't known yet
    bool Watching(bool half, const Box& box) const;
    // A track meets the box and no mine is on it now (its screen has yet to load, or it has blown up)
    bool Missing(bool half, const Box& box) const;
    // The frames a lap of it takes, x256 (0: not known, or it keeps still)
    s32 Lap256(u32 id) const;
    // Its box that many frames from the last one seen. False if there is no such mine.
    // (as it is now, while its lap isn't known)
    bool At(u32 id, s32 frames, Box& box) const;
    // One of them at that scale meets the box that many frames from now
    bool Hits(bool half, s32 frames, const Box& box) const;
    // The same with each stop of a mine with stoppers ahead of it waited any time it can be, not the least
    bool HitsAnyWait(bool half, s32 frames, const Box& box, u32* who = nullptr, Box* where = nullptr) const;
    // The same with the mine's own box as it was last seen (the rect its hit test uses), grown a pixel, no union over its animation or
    // any slack of time: for a check of a move whose start and poses are known to the frame. A mine with stoppers ahead is as HitsAnyWait.
    bool HitsExact(bool half, s32 frames, const Box& box, s32 grow = 0) const;
    // A mine at that scale can meet the box at some time: its track goes there (one that is on no track of the
    // map: its lap does, or while that isn't known it is within 150 pixels now)
    bool Ever(bool half, const Box& box) const;
    // The frames from `from` on until the box is first met, up to `within` (-1: not within that)
    s32 Next(bool half, const Box& box, s32 from, s32 within) const;

private:
    struct Pt final
    {
        s32 mX = 0;
        s32 mY = 0;
    };
    struct Bomb final
    {
        Seen mNow;
        // Where it was each frame since it has been at its pace (while the lap is watched), then the lap
        std::vector<Pt> mTrack;
        // Where it will be each frame from now on until it is on its lap (from the map: on the lines that lead to
        // it), the first place of which is mTrack[0]
        std::vector<Pt> mLead;
        // What it has moved each frame of late, x256
        std::vector<s32> mSteps;
        bool mLapped = false;
        // What it moves a frame at its pace, x256, and whether it does now
        s32 mPace = 0;
        bool mAtPace = false;
        // There now; and the track of the map it is on, or -1
        bool mSeen = false;
        bool mMissed = false;
        s32 mTrackAt = -1;
        // The frames from the last place of the lap back to the first, x256
        s32 mClose = 0;
        // Where on the lap it is now: frames past mTrack[0], x256
        s32 mPhase = 0;
        s32 mStill = 0;
        // Its box about where it is, each frame of late (it changes with its animation), and the frames after
        // which that comes round (0: not known)
        std::vector<Seen> mBoxes;
        s32 mBoxPeriod = 0;
        // On a track with stoppers worked out (Track::mStopAt): where it is each frame from now on, the way it goes round
        // (1 or -1), what it moved the last two frames (x256), where it was the frame before, and whether it is slowing to
        // a stop
        std::vector<Pt> mFuture;
        // (and how many of its stops it has come to by then: each waits a random time, the least of which mFuture has)
        std::vector<s32> mFutureStops;
        s32 mDir = 1;
        s32 mLastStep = 0;
        s32 mPrevStep = 0;
        Pt mPrev;
        bool mSlowing = false;
        // Where it was along its round the last time Hover placed it (-1: not yet): at a corner its track crosses itself, the
        // way it is on is the one it was on (Scrabania's path 9's stopper by the crossing at 1534,1262)
        double mHoverS = -1.0;
    };

    static s32 Dist(const Pt& a, const Pt& b);
    void Watch(Bomb& bomb, const Seen& seen);
    // The lap of one on a closed track of the map, gone round at `pace` (x256 a frame) from where it is now the way
    // it went from `was`: false if it is on none
    bool LapFromMap(Bomb& bomb, const Pt& was, const Pt& now, s32 pace);
    // (and how far off the lap it is, in pixels)
    static s32 Locate(Bomb& bomb);
    static Pt Place(const Bomb& bomb, s32 frames);
    // Where it will be, gone round a track with stoppers as AO's MovingBomb goes: up to its pace half a pixel a frame
    // faster each frame, slowing as much from a stopper on till it stops, there the least it waits, and on again
    void Hover(Bomb& bomb, const Track& track) const;
    static Box BoxAt(const Bomb& bomb, const Pt& at, s32 frames);
    static void WatchBox(Bomb& bomb, const Seen& seen, bool fresh);
    const Bomb* Find(u32 id) const;

    static bool Ready(const Bomb& bomb)
    {
        return bomb.mSeen && ((bomb.mLapped && bomb.mAtPace) || bomb.mStill >= kStill || !bomb.mFuture.empty());
    }
    // (loopOnly: only its round, from Track::mLoopFrom on)
    bool TrackMeets(std::size_t track, bool half, const Box& box, bool loopOnly = false) const;

    std::vector<Bomb> mBombs;
    s32 mSeen = 0;
    std::vector<Track> mTracks;
    // Whether a mine of this track, set going and not yet round it, is on the track itself within the box (its box about each place along the track)
    bool OnTrackMeets(const Bomb& bomb, const Box& box) const;
    // Places along each track, a few pixels apart
    std::vector<std::vector<Pt>> mAlong;
    // Where in mAlong each track's round starts
    std::vector<std::size_t> mAlongLoop;
    // For each track whose mine waits for a switch: where it is each frame after the switch is on, in pixels
    std::vector<std::vector<Box>> mWoken;
    // The switches mines wait for that are on
    std::vector<s32> mSwitchesOn;
    s32 mTrackKey = -1;
    u32 mFrame = 0;
    s32 mKey = -1;
    bool mMapLaps = false;
};

} // namespace BotAe
