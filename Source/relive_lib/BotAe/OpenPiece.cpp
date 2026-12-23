#include "OpenPiece.hpp"
#include "World.hpp"

#include <algorithm>
#include <cstdlib>

namespace BotAe {

OpenPiece::Phase OpenPiece::PhaseOf(s32 motion, bool atEnd)
{
    switch (motion)
    {
        case 1:
        case 2:
            return Phase::eWalk;
        case 0:
        case 18:
            return atEnd ? Phase::eStand : Phase::eWalk;
        case 5:
            return atEnd ? Phase::eTurn : Phase::eOther;
        default:
            return Phase::eOther;
    }
}

OpenPiece::Slig OpenPiece::From(const SligAt& s, s32 lo, s32 hi)
{
    Slig z;
    z.mX = s.mX;
    z.mHalf = s.mHalf;
    z.mFacingLeft = s.mFacingLeft;
    z.mLeftEnd = hi > lo ? lo : 0;
    z.mRightEnd = hi > lo ? hi : 0;
    const s32 near = s.mHalf ? kCell : kCell * 2;
    z.mPhase = PhaseOf(s.mMotion, hi > lo && (std::abs(s.mX - lo) <= near || std::abs(s.mX - hi) <= near));
    z.mIdleNow = s.mIdleLeftNow > 0 ? s.mIdleLeftNow : -1;
    // (a stand on the spot out by a timer: no beat to be at the end of)
    if (s.mMotion == 0 && (s.mPauseLeftNow > 0 || s.mIdleLeftNow > 0))
    {
        z.mPhase = Phase::eStand;
    }
    z.mPauseLeft = s.mPauseLeft;
    z.mPauseRight = s.mPauseRight;
    z.mPauseLeftMax = s.mPauseLeftMax;
    z.mPauseRightMax = s.mPauseRightMax;
    z.mPauseNow = s.mPauseLeftNow > 0 ? s.mPauseLeftNow : -1;
    return z;
}

s32 OpenPiece::MostCertain(const Slig& s, const Screen& screen)
{
    if (s.mRightEnd <= s.mLeftEnd)
    {
        // no beat known: nothing to say it never comes
        return kMargin;
    }
    const s32 cell = s.mHalf ? kCell : kCell * 2;
    // a beat that never comes on to the screen is no threat: nothing to say it never comes
    if (s.mLeftEnd + cell > screen.mHi - 1 || s.mRightEnd - cell < screen.mLo)
    {
        return kForever;
    }
    s32 most = 0;
    // the screen's edge the beat reaches at either end, and from the far end of the beat the way to it
    for (const bool right : {false, true})
    {
        const s32 edge = right ? screen.mHi - 1 : screen.mLo;
        const s32 end = right ? s.mRightEnd - cell : s.mLeftEnd + cell;
        if (right ? s.mLeftEnd + cell > edge : s.mRightEnd - cell < edge)
        {
            continue;
        }
        if (right ? end <= edge : end >= edge)
        {
            // the end is on the screen: it is back on it as soon as it has turned, so no window is certain from this side
            continue;
        }
        const s32 way = Walk(std::abs(end - edge), s.mHalf);
        const s32 least = std::max(0, right ? s.mPauseRight : s.mPauseLeft);
        const s32 mostPause = right ? s.mPauseRightMax : s.mPauseLeftMax;
        const s32 span = mostPause > 0 ? std::max(0, mostPause - least) : kPauseSpan;
        // walking away from just off the screen: on to its end, its least stand, back; or in the stand with all the pause left
        most = std::max(most, 2 * way + least + kTurn);
        most = std::max(most, least + span + kTurn + way);
    }
    // (a beat on the screen with no side to be away on is never certain: most is then 0)
    return most;
}

s32 OpenPiece::Walk(s32 px, bool half)
{
    if (px <= 0)
    {
        return 0;
    }
    return half ? px * 2 * kWalkDen / kWalkNum : px * kWalkDen / kWalkNum;
}

s32 OpenPiece::WalkFrames(s32 dx)
{
    return std::abs(dx) * kWalkDen / kWalkNum;
}

s32 OpenPiece::FramesCertain(const Slig& s, const Screen& screen)
{
    if (s.mPhase == Phase::eOther)
    {
        return 0;
    }
    if (s.mX >= screen.mLo && s.mX < screen.mHi)
    {
        // On the screen: certain only for a stand with its back to all of the piece, out by a timer that is read: what is left of it, and the turn
        const s32 timer = std::max(s.mPauseNow, s.mIdleNow);
        const bool back = s.mFacingLeft ? s.mX <= screen.mXa : s.mX >= screen.mXb;
        if (s.mPhase == Phase::eStand && timer > 0 && back && screen.mXb >= screen.mXa && screen.mXb != 0)
        {
            return timer + kTurn;
        }
        return 0;
    }
    const bool right = s.mX >= screen.mHi;
    if (s.mRightEnd <= s.mLeftEnd)
    {
        // no beat known: it has to walk on all the same, at the most speed and straight at the screen
        return Walk(std::abs(s.mX - (right ? screen.mHi - 1 : screen.mLo)), s.mHalf);
    }
    // The first place of the screen it can be at, and the end of its beat on that side of it
    const s32 edge = right ? screen.mHi - 1 : screen.mLo;
    const s32 short_ = s.mHalf ? kCell : kCell * 2;
    if (right ? s.mLeftEnd + short_ > edge : s.mRightEnd - short_ < edge)
    {
        // its beat does not reach the screen
        return kForever;
    }
    const bool atEnd = std::abs(s.mX - s.mLeftEnd) <= short_ || std::abs(s.mX - s.mRightEnd) <= short_;
    // Walking towards the screen, or standing or turning at an end (it then walks towards it after what is left of the stand)
    const bool toward = right ? s.mFacingLeft : !s.mFacingLeft;
    if (s.mPhase == Phase::eStand || s.mPhase == Phase::eTurn)
    {
        if (atEnd || toward)
        {
            const s32 stand = s.mPhase == Phase::eStand && s.mPauseNow > 0 ? s.mPauseNow : 0;
            // (out its stand, then the turn: blind, and it faces on only after it)
            return stand + (s.mPhase == Phase::eStand && !toward ? kTurn : 0) + Walk(std::abs(s.mX - edge), s.mHalf);
        }
    }
    if (toward)
    {
        return Walk(std::abs(s.mX - edge), s.mHalf);
    }
    // Walking away: on to its end, the least stand there (the turn is taken as 0), and back to the edge
    const s32 end = right ? std::max(s.mX, s.mRightEnd - short_) : std::min(s.mX, s.mLeftEnd + short_);
    const s32 stand = std::max(0, right ? s.mPauseRight : s.mPauseLeft);
    return Walk(std::abs(end - s.mX), s.mHalf) + stand + kTurn + Walk(std::abs(end - edge), s.mHalf);
}

s32 OpenPiece::FramesCertain(const std::vector<Slig>& sligs, const Screen& screen)
{
    s32 least = kForever;
    for (const Slig& s : sligs)
    {
        least = std::min(least, FramesCertain(s, screen));
    }
    return least;
}

} // namespace BotAe
