#include "ZWindow.hpp"

#include <algorithm>
#include <cstdlib>
#include <functional>

namespace BotAe {

// How near an end of its beat a stand counts as the stand of its pause (a stand elsewhere is a walk not yet begun)
static const s32 kEndNear = 40;

ZWindow::Phase ZWindow::PhaseOf(bool ae, s32 motion, bool atEnd)
{
    // AO: 0 stand, 1 stand to walk, 2 walking, 5 turn, 6 shoot, 19 walk to stand, 43 shoot Z. AE: the same to 6, 18 walk to stand, 42 shoot Z.
    if (motion == 5)
    {
        return Phase::eTurn;
    }
    if (motion == 6 || motion == (ae ? 42 : 43))
    {
        return Phase::eShoot;
    }
    if (motion == 2 || motion == 1)
    {
        return Phase::eWalk;
    }
    if (motion == 0 || motion == (ae ? 18 : 19))
    {
        return atEnd ? Phase::eStand : Phase::eWalk;
    }
    return Phase::eOther;
}

ZWindow::Slig ZWindow::From(const SligAt& s, bool ae, s32 stoodFor)
{
    Slig z;
    z.mX = s.mX;
    z.mFacingLeft = s.mFacingLeft;
    z.mLeftEnd = s.mBeatMin;
    z.mRightEnd = s.mBeatMax;
    // AO's pauses are filled for each end as AE's are; where only the one least is known it is both
    z.mPauseLeft = s.mPauseLeft > 0 ? s.mPauseLeft : s.mBeatPause;
    z.mPauseRight = s.mPauseRight > 0 ? s.mPauseRight : s.mBeatPause;
    z.mPauseLeftMax = s.mPauseLeftMax;
    z.mPauseRightMax = s.mPauseRightMax;
    const bool atEnd = s.mBeatMax > s.mBeatMin && (std::abs(s.mX - s.mBeatMin) <= kEndNear || std::abs(s.mX - s.mBeatMax) <= kEndNear);
    z.mPhase = PhaseOf(ae, s.mMotion, atEnd);
    z.mStoodFor = stoodFor;
    z.mPauseLeftNow = ae && s.mPauseLeftNow > 0 ? s.mPauseLeftNow : -1;
    return z;
}

s32 ZWindow::ToU(s32 x, const Params& p)
{
    s32 u = x;
    for (const std::pair<s32, s32>& g : p.mGaps)
    {
        u -= x >= g.second ? g.second - g.first : (x > g.first ? x - g.first : 0);
    }
    return u;
}

s32 ZWindow::ToX(s32 u, const Params& p)
{
    s32 x = u;
    for (const std::pair<s32, s32>& g : p.mGaps)
    {
        if (u > ZWindow::ToU(g.first, p))
        {
            x += g.second - g.first;
        }
    }
    return x;
}

// Whether, with the Slig at u (x100 hundredths) facing as it does, it looks at a place of the leg
template <typename T>
static bool Looks(s32 x100, bool left, const T& leg, const ZWindow::Params& p)
{
    const s32 x = ZWindow::ToX(x100 / 100, p);
    if (x < leg.mScreenLo || x > leg.mScreenHi)
    {
        return false;
    }
    return left ? x >= leg.mXa : x <= leg.mXb;
}

// His left edge (which 0), right edge (1) and own x (2) at frame t of a piece, from the marks either side
static s32 TrackAt(const ZWindow::Piece& piece, s32 t, s32 which)
{
    const std::vector<ZWindow::Piece::Mark>& k = piece.mTrack;
    const auto edge = [&](const ZWindow::Piece::Mark& m)
    {
        return which == 0 ? m.mLo : (which == 1 ? m.mHi : (m.mLo + m.mHi) / 2);
    };
    if (k.empty())
    {
        return which == 0 ? piece.mXa : (which == 1 ? piece.mXb : (piece.mXa + piece.mXb) / 2);
    }
    if (t <= k.front().mT)
    {
        return edge(k.front());
    }
    for (std::size_t i = 1; i < k.size(); i++)
    {
        if (t <= k[i].mT)
        {
            const s32 dt = std::max(1, k[i].mT - k[i - 1].mT);
            return edge(k[i - 1]) + (edge(k[i]) - edge(k[i - 1])) * (t - k[i - 1].mT) / dt;
        }
    }
    return edge(k.back());
}

// Whether the bullet fired at frame tau of a burst, with n bullets still to come after it, can touch him in the open (piece q) with the
// Slig at sligX. AO's ZBullet is aimed (Bullet.cpp, eZBullet_2) at his x moved 16 px for each bullet still to come towards the Slig and
// back 2 frames of his own speed: a rect 2 px wide. It touches if that is in his box; with the margin (the game's own figures are exact,
// the bot's frames and boxes are not). A piece with no track of his x (a hand-made one) is hit wherever he is in the open.
static bool BulletFinds(const ZWindow::Piece& q, s32 tau, s32 sligX, s32 n)
{
    if (q.mTrack.empty())
    {
        return true;
    }
    const s32 x = TrackAt(q, tau, 2);
    const s32 vel = TrackAt(q, tau + 1, 2) - TrackAt(q, tau - 1, 2);
    // (two frames of his speed: his velocity is per frame, the two-sided difference is two frames of it)
    const s32 aimed = (sligX >= x ? x + n * 16 : x - n * 16) - vel;
    return aimed + 2 >= TrackAt(q, tau, 0) - ZWindow::kAimMargin && aimed <= TrackAt(q, tau, 1) + ZWindow::kAimMargin;
}

// The most a pause can be later than its least at an end: its range (AO's 30..59 where the most is not known)
static s32 PauseSpan(s32 least, s32 most)
{
    return most > 0 ? std::max(0, most - least) : ZWindow::kPauseSpan;
}

// What a scan asks at each frame it looks: its x (hundredths), the way it faces, the frame t of its fastest schedule and how late the real
// frame can be (0 for the plain window). True stops the scan: the answer is that frame
typedef std::function<bool(s32 x100, bool left, s32 t, s32 span)> LookTest;

// Its fastest way from this state (walk on to the end ahead, the least stand, the turn, back), frame by frame, to the first frame t at
// which test says so. Looking happens when it neither stands out a pause nor turns. late: the pauses begun and not read (acc, grown at each
// end it stands at), 4 % of t and 2 are what the real frame can come after t. lookInStand: it looks while it stands (the stand it
// begins from, facing the leg). last: the last frame asked.
static s32 Scan(s32 x100, bool left, s32 standLeft, s32 turnLeft, s32 acc, bool lookInStand, const ZWindow::Slig& s, const ZWindow::Params& p, bool late, s32 last, const LookTest& test)
{
    s32 t = 0;
    s32 stand = standLeft;
    s32 turn = turnLeft;
    // Phases: turning (turn > 0), standing (stand > 0), else walking
    bool walking = standLeft <= 0 && turnLeft <= 0;
    const s32 horizon = ZWindow::kHorizon;
    last = std::min(last, horizon);
    while (t <= last)
    {
        if ((turn <= 0 && stand <= 0) || (lookInStand && turn >= p.mTurn))
        {
            const s32 span = late ? acc + t * 4 / 100 + 2 : 0;
            if (test(x100, left, t, span))
            {
                return t;
            }
        }
        if (walking)
        {
            x100 += left ? -p.mSpeed100 : p.mSpeed100;
            const s32 end100 = ZWindow::ToU(left ? s.mLeftEnd : s.mRightEnd, p) * 100;
            if (left ? x100 <= end100 : x100 >= end100)
            {
                x100 = end100;
                walking = false;
                // The least stand SEEN of this Slig (0 until one has): the pause of the level's data begins while it still walks on
                // to a stand, so the stand seen is much shorter (AO 15..50 for 30..59; AE's fixed 30 stood 11..22)
                stand = std::max(0, s.mLeastStand);
                turn = p.mTurn;
                lookInStand = false;
                acc += left ? PauseSpan(s.mPauseLeft, s.mPauseLeftMax) : PauseSpan(s.mPauseRight, s.mPauseRightMax);
            }
        }
        else if (stand > 0)
        {
            stand--;
        }
        else if (turn > 0)
        {
            turn--;
            if (turn == 0)
            {
                left = !left;
                walking = true;
            }
        }
        t++;
    }
    return ZWindow::kForever;
}

// Where the state begins and what it can add: the same for the first look and for the spans
static s32 FirstLook(const ZWindow::Slig& s, const ZWindow::Params& p, bool late, s32 last, const LookTest& test)
{
    // Nothing is known of a beat, or of what it is doing: nothing is certain
    if (s.mPhase == ZWindow::Phase::eOther || s.mRightEnd <= s.mLeftEnd)
    {
        return 0;
    }
    const s32 x100 = ZWindow::ToU(s.mX, p) * 100;
    switch (s.mPhase)
    {
        case ZWindow::Phase::eShoot:
        case ZWindow::Phase::eTurn:
            // In its shoot motion it looks again when that is over, as it is now; which way it faces in the turn is not known: either may be
            // the one
            return std::min(Scan(x100, s.mFacingLeft, 0, 0, 0, false, s, p, late, last, test), Scan(x100, !s.mFacingLeft, 0, 0, 0, false, s, p, late, last, test));
        case ZWindow::Phase::eStand:
        {
            // Out its stand at the end it is at, facing outward, then the turn
            const s32 least = s.mFacingLeft ? s.mPauseLeft : s.mPauseRight;
            const s32 most = s.mFacingLeft ? s.mPauseLeftMax : s.mPauseRightMax;
            s32 stand = std::max(0, s.mLeastStand) - std::max(0, s.mStoodFor);
            // Seen to begin its stand (AO): what is left of the range; else it may end at any frame up to the most
            s32 acc = s.mStoodFor >= 0 && s.mStoodFor < 1000 ? PauseSpan(least, most) : (most > 0 ? most : least + ZWindow::kPauseSpan);
            if (s.mPauseLeftNow >= 0)
            {
                stand = s.mPauseLeftNow;
                acc = 0;
            }
            stand = std::max(0, stand);
            // Facing a place of the leg while it stands: whether it looks then is the game's (AE does), so as if it did
            return Scan(x100, s.mFacingLeft, stand, p.mTurn, acc, true, s, p, late, last, test);
        }
        default:
            return Scan(x100, s.mFacingLeft, 0, 0, 0, false, s, p, late, last, test);
    }
}

s32 ZWindow::FramesCertain(const Slig& s, const Leg& leg, const Params& p)
{
    return FirstLook(s, p, false, kHorizon, [&](s32 x100, bool left, s32, s32)
                     {
                         return Looks(x100, left, leg, p);
                     });
}

bool ZWindow::MayHit(const Slig& s, const std::vector<Piece>& pieces, const Params& p, s32 shootDelay, s32 shots)
{
    s32 end = 0;
    for (const Piece& piece : pieces)
    {
        end = std::max(end, piece.mT1);
    }
    const s32 first = shootDelay + kBulletLag;
    // Whether a burst fired from the sight at real frame r finds him in the open on this screen
    const auto finds = [&](s32 screenLo, s32 r, s32 sligX)
    {
        for (s32 k = 0; k < shots; k++)
        {
            const s32 tau = r + first + 2 * k;
            for (const Piece& q : pieces)
            {
                if (q.mScreenLo == screenLo && q.mT0 <= tau && q.mT1 >= tau && BulletFinds(q, tau, sligX, shots - 1 - k))
                {
                    return true;
                }
            }
        }
        return false;
    };
    // One in its shoot motion has bullets still to come, at once; one in any other motion is not known to do anything: the first look is
    // now, wherever he is
    if (s.mPhase == Phase::eShoot)
    {
        for (const Piece& q : pieces)
        {
            if (q.mScreenLo <= s.mX && s.mX <= q.mScreenHi && q.mT0 <= 2 * std::max(1, shots) + 4)
            {
                return true;
            }
        }
    }
    if (s.mPhase == Phase::eOther || s.mRightEnd <= s.mLeftEnd)
    {
        for (const Piece& q : pieces)
        {
            if (q.mScreenLo <= s.mX && s.mX <= q.mScreenHi)
            {
                return true;
            }
        }
        // (it is on another screen, and walks on to one: nothing of it is known)
        return !pieces.empty();
    }
    // At each frame t of its fastest schedule that it looks: the real frame is some r in [t, t + span] and he is seen from r if he is in the
    // open at r, facing him; the burst is aimed from there: its bullets come from r + first to r + lastBullet, wherever the Slig stands then
    return FirstLook(s, p, true, end, [&](s32 x100, bool left, s32 t, s32 span)
                     {
                         const s32 sligX = ZWindow::ToX(x100 / 100, p);
                         for (const Piece& piece : pieces)
                         {
                             if (sligX < piece.mScreenLo || sligX > piece.mScreenHi)
                             {
                                 continue;
                             }
                             // The real frame r of this state, from t to t + span (and a frame or two before: his own steps are the bot's
                             // estimates): he is seen at r if he is in the open and it faces his x (it goes by his x, not his box)
                             const s32 ra = std::max(t - kStartSlack, piece.mT0);
                             const s32 rb = std::min(t + span, piece.mT1);
                             for (s32 r = ra; r <= rb; r++)
                             {
                                 const s32 x = TrackAt(piece, r, 2);
                                 if ((left ? sligX >= x : sligX <= x) && finds(piece.mScreenLo, r, sligX))
                                 {
                                     return true;
                                 }
                             }
                         }
                         return false;
                     }) != kForever;
}

s32 ZWindow::FramesCertain(const std::vector<Slig>& sligs, const Leg& leg, const Params& p)
{
    s32 least = kForever;
    for (const Slig& s : sligs)
    {
        least = std::min(least, FramesCertain(s, leg, p));
    }
    return least;
}

bool ZWindow::EverFits(const Slig& beat, const Leg& leg, const Params& p, s32 legFrames)
{
    if (beat.mRightEnd <= beat.mLeftEnd)
    {
        return false;
    }
    for (const bool left : {false, true})
    {
        for (s32 x = beat.mLeftEnd; x <= beat.mRightEnd; x += 5)
        {
            Slig z = beat;
            z.mX = x;
            z.mFacingLeft = left;
            z.mPhase = Phase::eWalk;
            z.mStoodFor = -1;
            if (Fits({z}, leg, p, legFrames))
            {
                return true;
            }
        }
        // (standing out the pause at the end it faces, just begun)
        Slig z = beat;
        z.mX = left ? beat.mLeftEnd : beat.mRightEnd;
        z.mFacingLeft = left;
        z.mPhase = Phase::eStand;
        z.mStoodFor = 0;
        if (Fits({z}, leg, p, legFrames))
        {
            return true;
        }
    }
    return false;
}

} // namespace BotAe
