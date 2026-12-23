#include <cmath>
#include "../TaskBase.hpp"
#include "FlierClock.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../TaskHelpers.hpp"

namespace BotAe {

void FlierWatch::See(s32 frame, const FlierAt* flier)
{
    if (frame == mFrame)
    {
        return;
    }
    // (a frame missed, or a jump no flying Slig makes: another one, or a load. From the start again.)
    if (!flier || frame != mFrame + 1 || (!mSeen.empty() && std::abs(flier->mX - mSeen.back().mX) + std::abs(flier->mY - mSeen.back().mY) > 30))
    {
        mSeen.clear();
    }
    mFrame = frame;
    if (flier)
    {
        if (mSeen.size() >= 2400)
        {
            mSeen.erase(mSeen.begin(), mSeen.begin() + 1200);
        }
        mSeen.push_back({flier->mX, flier->mY, flier->mFacingLeft});
    }
}

bool FlierWatch::Ahead(s32 ahead, s32& x, s32& y, bool& left) const
{
    // The round: how far back the last frames were seen before, as they are now. Not from frames it hung still
    // in (those are alike however far back).
    const s32 kLast = 14;
    const s32 count = static_cast<s32>(mSeen.size());
    if (count < kLast + 40 || ahead < 0)
    {
        return false;
    }
    const Seen& now = mSeen[count - 1];
    const Seen& then = mSeen[count - kLast];
    if (std::abs(now.mX - then.mX) + std::abs(now.mY - then.mY) < 20)
    {
        return false;
    }
    for (s32 round = 40; round + kLast <= count; round++)
    {
        bool same = true;
        for (s32 i = 0; i < kLast && same; i++)
        {
            const Seen& a = mSeen[count - kLast + i];
            const Seen& b = mSeen[count - kLast + i - round];
            // (it bobs a pixel or two as it flies)
            same = std::abs(a.mX - b.mX) <= 3 && std::abs(a.mY - b.mY) <= 4 && a.mLeft == b.mLeft;
        }
        if (same)
        {
            if (ahead > round)
            {
                return false;
            }
            const Seen& at = mSeen[count - 1 - round + ahead];
            x = at.mX;
            y = at.mY;
            left = at.mLeft;
            return true;
        }
    }
    return false;
}

const FlierClock::Seen* FlierClock::Find(const std::vector<Seen>& seen, s32 frame)
{
    // (that frame, or one next to it)
    const auto it = std::lower_bound(seen.begin(), seen.end(), frame - 1, [](const Seen& a, s32 f)
                                     { return a.mFrame < f; });
    const Seen* best = nullptr;
    for (auto at = it; at != seen.end() && at->mFrame <= frame + 1; ++at)
    {
        if (!best || std::abs(at->mFrame - frame) < std::abs(best->mFrame - frame))
        {
            best = &*at;
        }
    }
    return best;
}

s32 FlierClock::RoundOf(const std::vector<Seen>& seen)
{
    if (seen.empty())
    {
        return 0;
    }
    const s32 now = seen.back().mFrame;
    s32 count = 0;
    s32 minX = 100000;
    s32 maxX = -100000;
    s32 minY = 100000;
    s32 maxY = -100000;
    for (const Seen& at : seen)
    {
        if (at.mFrame >= now - 200)
        {
            count++;
            minX = std::min(minX, at.mX);
            maxX = std::max(maxX, at.mX);
            minY = std::min(minY, at.mY);
            maxY = std::max(maxY, at.mY);
        }
    }
    // (one that hangs still is alike at any length)
    if (count < 25 || maxX - minX + maxY - minY < 40)
    {
        return 0;
    }
    s32 best = 0;
    s32 last = 0;
    for (s32 round = 80; round <= 900; round++)
    {
        s32 ok = 0;
        s32 all = 0;
        for (auto it = seen.rbegin(); it != seen.rend() && it->mFrame >= now - 200; ++it)
        {
            const Seen* then = Find(seen, it->mFrame - round);
            if (!then)
            {
                continue;
            }
            all++;
            // (it bobs a pixel or two, and its round is not a whole number of frames)
            ok += std::abs(then->mX - it->mX) <= 6 && std::abs(then->mY - it->mY) <= 6 ? 1 : 0;
        }
        if (all >= 25 && ok * 100 >= all * 85)
        {
            // (the first lengths that fit: twice the round fits too)
            if (best == 0)
            {
                best = round;
            }
            last = round;
        }
        else if (best != 0)
        {
            break;
        }
    }
    // (the middle of them: as far off as it may be either way, the frames a few pixels make)
    return best == 0 ? 0 : (best + last + 1) / 2;
}

void FlierClock::See(s32 frame, const std::vector<FlierAt>& fliers)
{
    if (frame == mLast)
    {
        return;
    }
    // (back to an earlier frame, a rewind: what was seen after it is let go. What was before it holds, the game goes the
    // same way again)
    if (frame < mLast)
    {
        for (auto& entry : mSeen)
        {
            std::vector<Seen>& seen = entry.second;
            while (!seen.empty() && seen.back().mFrame >= frame)
            {
                seen.pop_back();
            }
        }
        mRound.clear();
    }
    mLast = frame;
    for (const FlierAt& f : fliers)
    {
        if (f.mEntity == 0)
        {
            continue;
        }
        std::vector<Seen>& seen = mSeen[f.mEntity];
        // (further from where it was last seen than it flies in the time: another one, or put back by the game. What was
        // seen of it before is let go. Not for being off its round: it stops on the way now and then, and goes on the
        // same way, Period)
        if (!seen.empty() && std::abs(seen.back().mX - f.mX) + std::abs(seen.back().mY - f.mY) > 24 + 12 * std::min<s32>(40, frame - seen.back().mFrame))
        {
            seen.clear();
            mRound.erase(f.mEntity);
        }
        if (!seen.empty() && frame - seen.front().mFrame > 2400)
        {
            seen.erase(seen.begin(), seen.begin() + static_cast<std::ptrdiff_t>(seen.size() / 3));
        }
        seen.push_back({frame, f.mX, f.mY, f.mFacingLeft});
    }
}

s32 FlierClock::Round(u32 entity) const
{
    const auto seen = mSeen.find(entity);
    if (seen == mSeen.end() || seen->second.empty())
    {
        return 0;
    }
    const s32 now = seen->second.back().mFrame;
    auto known = mRound.find(entity);
    if (known == mRound.end() || now - known->second.second >= 30 || now < known->second.second)
    {
        mRound[entity] = {RoundOf(seen->second), now};
        known = mRound.find(entity);
    }
    return known->second.first;
}

bool FlierClock::Sample(const std::vector<Seen>& all, s32 frame, Seen& out)
{
    // (that frame, or between the ones seen either side of it, a few frames apart at most: some frames are missed)
    const auto after = std::lower_bound(all.begin(), all.end(), frame, [](const Seen& a, s32 f)
                                        { return a.mFrame < f; });
    if (after != all.end() && after->mFrame == frame)
    {
        out = *after;
        return true;
    }
    if (after != all.end() && after != all.begin() && after->mFrame - (after - 1)->mFrame <= 8)
    {
        const Seen& a = *(after - 1);
        const Seen& b = *after;
        const s32 span = b.mFrame - a.mFrame;
        out.mFrame = frame;
        out.mX = a.mX + (b.mX - a.mX) * (frame - a.mFrame) / span;
        out.mY = a.mY + (b.mY - a.mY) * (frame - a.mFrame) / span;
        out.mLeft = frame - a.mFrame < b.mFrame - frame ? a.mLeft : b.mLeft;
        return true;
    }
    return false;
}

s32 FlierClock::Period(u32 entity) const
{
    const auto seen = mSeen.find(entity);
    if (seen == mSeen.end() || seen->second.size() < 25)
    {
        return 0;
    }
    const std::vector<Seen>& all = seen->second;
    const s32 now = all.back().mFrame;
    const auto known = mPeriod.find(entity);
    if (known != mPeriod.end() && known->second.first == now)
    {
        return known->second.second;
    }
    // Where it was last time it went as it has the last 33 frames: from there on is where it goes now. Its round is
    // not the same each time (measured, the Mines' path 7's of camera 12: 302 frames, or some 460 with a stop on the
    // way), but its way round is, so it is matched by where it is, not by the time.
    const s32 round = Round(entity);
    Seen current[12];
    for (s32 j = 0; j < 12; j++)
    {
        if (!Sample(all, now - 3 * j, current[j]))
        {
            mPeriod[entity] = {now, 0};
            return 0;
        }
    }
    s32 best = 0;
    s32 bestScore = 0;
    for (const Seen& then : all)
    {
        const s32 period = now - then.mFrame;
        if (period < 80 || period > 1000 || then.mLeft != current[0].mLeft)
        {
            continue;
        }
        s32 sum = 0;
        s32 count = 0;
        s32 missed = 0;
        for (s32 j = 0; j < 12 && missed <= 3; j++)
        {
            Seen at;
            if (!Sample(all, then.mFrame - 3 * j, at))
            {
                missed++;
                continue;
            }
            sum += std::abs(at.mX - current[j].mX) + std::abs(at.mY - current[j].mY);
            count++;
        }
        if (missed > 3 || count == 0 || sum > 8 * count)
        {
            continue;
        }
        // (the nearest to its usual round, if that is known, else the latest)
        const s32 score = sum * 100 / count + (round > 0 ? std::abs(period - round) / 4 : 0);
        if (best == 0 || score < bestScore || (score == bestScore && period < best))
        {
            best = period;
            bestScore = score;
        }
    }
    mPeriod[entity] = {now, best};
    return best;
}

bool FlierClock::At(u32 entity, s32 frame, s32& x, s32& y, bool& left) const
{
    const auto seen = mSeen.find(entity);
    if (seen == mSeen.end() || seen->second.empty())
    {
        return false;
    }
    const std::vector<Seen>& all = seen->second;
    const s32 now = all.back().mFrame;
    s32 back = frame;
    if (frame > now)
    {
        const s32 period = Period(entity);
        if (period <= 0)
        {
            return false;
        }
        back = frame - period;
        while (back > now)
        {
            back -= period;
        }
    }
    Seen at;
    if (!Sample(all, back, at))
    {
        return false;
    }
    x = at.mX;
    y = at.mY;
    left = at.mLeft;
    return true;
}

} // namespace BotAe
