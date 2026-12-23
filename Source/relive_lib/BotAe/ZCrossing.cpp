#include "ZCrossing.hpp"
#include "Pilot.hpp"

#include <algorithm>
#include <cstdlib>
#include <set>

namespace BotAe {

s32 ZCrossing::WalkedPx(s32 x1, s32 x2, const std::vector<std::pair<s32, s32>>& gaps)
{
    const s32 lo = std::min(x1, x2);
    const s32 hi = std::max(x1, x2);
    s32 dx = hi - lo;
    for (const std::pair<s32, s32>& g : gaps)
    {
        // (AO: put on the next screen in the frame he walks into the margin; the step over costs one cell)
        if (lo <= g.first && hi >= g.second)
        {
            dx -= (g.second - g.first) - kCell;
        }
    }
    return std::max(dx, 0);
}

s32 ZCrossing::EdgeFrames(const NavEdge& e, const NavNode& from, const NavNode& to, const std::vector<std::pair<s32, s32>>& gaps)
{
    const s32 dx = WalkedPx(from.mX, to.mX, gaps);
    switch (e.mKind)
    {
        case EdgeKind::eWalk:
            return 3 + dx * 9 / 25;
        case EdgeKind::eRoll:
            return 1 + dx * 4 / 25;
        case EdgeKind::eRunJump:
            return dx * 100 / 624 + 4;
        case EdgeKind::eHop:
            return 33;
        case EdgeKind::eFall:
            // (measured, Scrabanian Temple's 1514,1176 -> 1464,1296: 28 frames)
            return 20 + std::abs(to.mY - from.mY) / 15;
        case EdgeKind::eHoistUp:
        case EdgeKind::eHoistDown:
            return 40;
        default:
            return 40;
    }
}

bool ZCrossing::Covered(const NavGraph& nav, const NavNode& n)
{
    // His whole box standing still: 22 to the left and 23 to the right (measured; the nav's cover cells take 13: a cell at a cover's edge
    // that shows 4 px of him is shot at: Scrabanian Temple 1's 7783)
    return !n.mHalf && !n.mHazard && StandingCovered(nav, n.mX, n.mY);
}

bool ZCrossing::BoxCovered(const NavGraph& nav, s32 x, s32 y, s32 left, s32 right)
{
    // NavGraph::ZCovered scales what it is given by the body scale (AO: 1.7 of the half-size 13 and 14): so it is given the unscaled
    // size, rounded up
    const s32 scale = std::max(1, nav.Input().mZBodyScale);
    return nav.ZCovered(x, y, -((left * 100 + scale - 1) / scale), (right * 100 + scale - 1) / scale, 52);
}

bool ZCrossing::StandingCovered(const NavGraph& nav, s32 x, s32 y)
{
    // His box standing still is 22 to the left and 23 to the right in px of the game
    return BoxCovered(nav, x, y, 22, 23);
}

s32 ZCrossing::AimOf(s32 fromX, s32 stopX, Gait gait, bool direct, const std::vector<std::pair<s32, s32>>& gaps)
{
    if (gait != Gait::eWalk || !direct)
    {
        return stopX;
    }
    const s32 walked = WalkedPx(fromX, stopX, gaps);
    return fromX + (stopX > fromX ? 1 : -1) * walked;
}

std::vector<std::pair<s32, s32>> ZCrossing::Gaps(const NavGraph& nav)
{
    // The extent of the floor on each screen along x
    std::map<s32, std::pair<s32, s32>> extent;
    const s32 w = std::max(1, nav.Input().mCamW);
    for (const NavNode& n : nav.Nodes())
    {
        if (n.mHalf || n.mRide)
        {
            continue;
        }
        const s32 col = n.mX / w;
        const auto it = extent.find(col);
        if (it == extent.end())
        {
            extent[col] = {n.mX, n.mX};
        }
        else
        {
            it->second.first = std::min(it->second.first, n.mX);
            it->second.second = std::max(it->second.second, n.mX);
        }
    }
    std::vector<std::pair<s32, s32>> gaps;
    for (auto it = extent.begin(); it != extent.end(); ++it)
    {
        const auto next = std::next(it);
        if (next != extent.end() && next->first == it->first + 1 && next->second.first - it->second.second >= 100)
        {
            gaps.push_back({it->second.second, next->second.first});
        }
    }
    return gaps;
}

bool ZCrossing::PlanLeg(const NavGraph& nav, const std::vector<s32>& path, std::size_t end, Gait gait, const std::vector<std::pair<s32, s32>>& gaps, s32 work, Plan& out)
{
    out = Plan();
    out.mGait = gait;
    const std::size_t edges = end + 1;
    const auto from = [&](std::size_t i) -> const NavNode&
    {
        return nav.Nodes()[nav.Edges()[path[i]].mFrom];
    };
    const auto to = [&](std::size_t i) -> const NavNode&
    {
        return nav.Nodes()[nav.Edges()[path[i]].mTo];
    };
    // On foot along one floor one way: it can be gone at a gait straight to the stop's cell
    bool direct = true;
    s32 dir = 0;
    for (std::size_t i = 0; i < edges; i++)
    {
        const s32 d = to(i).mX < from(i).mX ? -1 : 1;
        dir = dir == 0 ? d : dir;
        direct = direct && nav.Edges()[path[i]].mKind == EdgeKind::eWalk && d == dir && std::abs(to(i).mY - from(i).mY) <= 12;
    }
    // (a run is let go a stop short of its cell, which it cannot be over the gap between two screens: his x jumps. Run: one floor)
    // (a run over the gap between two screens is one move: his x jumps, and the stop's cell is aimed at; measured, a run to 565 over the edge)
    if (gait == Gait::eRun && !direct)
    {
        return false;
    }
    std::vector<s32> du(edges + 1, 0);
    for (std::size_t i = 0; i < edges; i++)
    {
        du[i + 1] = du[i] + WalkedPx(from(i).mX, to(i).mX, gaps);
    }
    out.mAt.assign(edges + 1, 0);
    if (direct)
    {
        const s32 length = du[edges];
        s32 letGo = length;
        if (gait == Gait::eRun)
        {
            // A run is let go a stop's length short of the cell and comes to rest on it
            if (length < kRunStop + kCell)
            {
                return false;
            }
            letGo = length - kRunStop;
        }
        for (std::size_t k = 1; k <= edges; k++)
        {
            const s32 ran = std::min(du[k], letGo);
            const s32 walked = du[k] - ran;
            out.mAt[k] = (gait == Gait::eRun ? kRunStart : 3) + (gait == Gait::eRun ? ran * 100 / 624 : 0) + (gait == Gait::eRun ? walked : du[k]) * 9 / 25;
        }
    }
    else
    {
        for (std::size_t i = 0; i < edges; i++)
        {
            out.mAt[i + 1] = out.mAt[i] + EdgeFrames(nav.Edges()[path[i]], from(i), to(i), gaps);
        }
    }
    out.mDirect = direct;
    out.mFrames = out.mAt[edges] + kRest;
    // The pieces: a run of nodes his whole box is not in a cover at, cut where the screen changes
    const s32 w = std::max(1, nav.Input().mCamW);
    const auto col = [&](const NavNode& n)
    {
        return n.mX >= 0 ? n.mX / w : -((-n.mX + w - 1) / w);
    };
    const auto node = [&](std::size_t k) -> const NavNode&
    {
        return k == 0 ? from(0) : to(k - 1);
    };
    const s32 box = 26;
    std::size_t k = 0;
    while (k <= edges)
    {
        if (Covered(nav, node(k)))
        {
            k++;
            continue;
        }
        std::size_t b = k;
        while (b + 1 <= edges && !Covered(nav, node(b + 1)))
        {
            b++;
        }
        std::size_t s = k;
        while (s <= b)
        {
            std::size_t e2 = s;
            while (e2 + 1 <= b && col(node(e2 + 1)) == col(node(s)))
            {
                e2++;
            }
            ZWindow::Piece piece;
            piece.mT0 = s > 0 ? out.mAt[s - 1] : 0;
            piece.mT1 = e2 + 1 <= edges ? out.mAt[e2 + 1] : out.mAt[edges] + kRest;
            // His box leaves a cover, and is wholly in the next, between the cells: where, by the way's own times
            s32 enterX = 0;
            s32 exitX = 0;
            bool enterRefined = false;
            bool exitRefined = false;
            const auto between = [&](const NavNode& from, const NavNode& to2, s32 tFrom, s32 tTo, bool intoCover, s32& atX) -> s32
            {
                const s32 dir = to2.mX > from.mX ? 1 : -1;
                s32 x = from.mX;
                while (x != to2.mX && BoxCovered(nav, x, to2.mY, dir > 0 ? 23 : 26, dir > 0 ? 26 : 23) != intoCover)
                {
                    x += dir;
                }
                const s32 span = std::max(1, std::abs(to2.mX - from.mX));
                atX = x;
                return tFrom + (tTo - tFrom) * std::abs(x - from.mX) / span;
            };
            if (s > 0 && col(node(s - 1)) == col(node(s)) && Covered(nav, node(s - 1)))
            {
                piece.mT0 = between(node(s - 1), node(s), out.mAt[s - 1], out.mAt[s], false, enterX);
                enterRefined = true;
            }
            if (e2 + 1 <= edges && col(node(e2 + 1)) == col(node(s)) && Covered(nav, node(e2 + 1)))
            {
                piece.mT1 = between(node(e2), node(e2 + 1), out.mAt[e2], out.mAt[e2 + 1], true, exitX);
                exitRefined = true;
            }
            piece.mXa = 1 << 28;
            piece.mXb = -(1 << 28);
            for (std::size_t m = s; m <= e2; m++)
            {
                piece.mXa = std::min(piece.mXa, node(m).mX - box);
                piece.mXb = std::max(piece.mXb, node(m).mX + box);
            }
            // (the cells either side of it, if on that screen: where his box leaves the cover and goes into the next)
            if (s > 0 && col(node(s - 1)) == col(node(s)))
            {
                piece.mXa = std::min(piece.mXa, node(s - 1).mX);
                piece.mXb = std::max(piece.mXb, node(s - 1).mX);
            }
            if (e2 + 1 <= edges && col(node(e2 + 1)) == col(node(s)))
            {
                piece.mXa = std::min(piece.mXa, node(e2 + 1).mX);
                piece.mXb = std::max(piece.mXb, node(e2 + 1).mX);
            }
            // Where he is when: the cells of the open (his box with them); where the box leaves a cover and goes into the next, at its own
            // time; a cell beside it on that screen otherwise, with no box
            if (enterRefined)
            {
                piece.mTrack.push_back({piece.mT0, enterX - box, enterX + box});
            }
            for (std::size_t m = s > 0 ? s - 1 : s; m <= e2 + 1 && m <= edges; m++)
            {
                if (col(node(m)) != col(node(s)))
                {
                    continue;
                }
                const bool shown = m >= s && m <= e2;
                if (!shown && ((m < s && enterRefined) || (m > e2 && exitRefined)))
                {
                    continue;
                }
                piece.mTrack.push_back({out.mAt[m], node(m).mX - (shown ? box : 0), node(m).mX + (shown ? box : 0)});
            }
            if (exitRefined)
            {
                piece.mTrack.push_back({piece.mT1, exitX - box, exitX + box});
            }
            piece.mScreenLo = col(node(s)) * w;
            piece.mScreenHi = piece.mScreenLo + w - 1;
            // The work in the open where the way ends, and the way back to where it began: all one piece of it
            if (work > 0 && e2 == edges)
            {
                piece.mT1 += work + out.mAt[edges];
                out.mFrames = std::max(out.mFrames, piece.mT1);
            }
            out.mPieces.push_back(piece);
            s = e2 + 1;
        }
        k = b + 1;
    }
    return true;
}

void ZCrossing::Note(const std::vector<SligAt>& sligs, s32 frame)
{
    for (std::size_t i = 0; i < sligs.size(); i++)
    {
        const SligAt& s = sligs[i];
        const s32 key = s.mId != 0 ? static_cast<s32>(s.mId) : 0x40000000 + static_cast<s32>(i);
        Watch& w = mWatch[key];
        const ZWindow::Phase phase = ZWindow::PhaseOf(false, s.mMotion, s.mBeatMax > s.mBeatMin && (std::abs(s.mX - s.mBeatMin) <= 40 || std::abs(s.mX - s.mBeatMax) <= 40));
        const bool seenBefore = frame - w.mLast <= 6;
        // A stand seen from its first frame to the turn that ends it: its frames in motion 0
        if (s.mMotion == 0 && phase == ZWindow::Phase::eStand)
        {
            w.mZeroFrames++;
        }
        else if (s.mMotion == 5 && seenBefore && w.mPhase == ZWindow::Phase::eStand && w.mStoodSince >= 0 && w.mZeroFrames > 0)
        {
            w.mLeast = w.mLeast < 0 ? w.mZeroFrames : std::min(w.mLeast, w.mZeroFrames);
            w.mZeroFrames = 0;
        }
        else if (phase != ZWindow::Phase::eStand)
        {
            w.mZeroFrames = 0;
        }
        if (phase == ZWindow::Phase::eStand)
        {
            if (!seenBefore || w.mPhase != ZWindow::Phase::eStand)
            {
                // Its stand was seen to begin only if it was walking the frame before
                // (a Slig that only turns on a ledge begins its stand out of the turn)
                w.mStoodSince = seenBefore && (w.mPhase == ZWindow::Phase::eWalk || w.mPhase == ZWindow::Phase::eTurn) ? frame : -1;
            }
        }
        else
        {
            w.mStoodSince = -1;
        }
        w.mPhase = phase;
        w.mX = s.mX;
        w.mLast = frame;
    }
}

s32 ZCrossing::StoodFor(const SligAt& s, s32 index, s32 frame) const
{
    const s32 key = s.mId != 0 ? static_cast<s32>(s.mId) : 0x40000000 + index;
    const auto it = mWatch.find(key);
    // Not seen to begin its stand: it may be about to end it
    if (it == mWatch.end() || it->second.mStoodSince < 0)
    {
        return 1000;
    }
    return frame - it->second.mStoodSince;
}

s32 ZCrossing::LeastStand(const SligAt& s, s32 index) const
{
    const s32 key = s.mId != 0 ? static_cast<s32>(s.mId) : 0x40000000 + index;
    const auto it = mWatch.find(key);
    return it == mWatch.end() ? 0 : std::max(0, it->second.mLeast);
}

// Whether a Slig of the background is one that can look at x's screen column some time (its beat touches it)
static bool Reaches(const SligAt& s, s32 lo, s32 hi)
{
    if (s.mBeatMax > s.mBeatMin)
    {
        return s.mBeatMax >= lo && s.mBeatMin <= hi;
    }
    return s.mX >= lo - 1024 && s.mX <= hi + 1024;
}

bool ZCrossing::RunSlideStaysCovered(const NavGraph& nav, const NavNode& stop, s32 dir)
{
    if (!Covered(nav, stop))
    {
        return true;
    }
    NavNode slid = stop;
    slid.mX += dir * kRunStop;
    return Covered(nav, slid);
}

bool ZCrossing::LeadEverFits(const NavGraph& nav, const std::vector<s32>& path, const SligAt& slig)
{
    if (path.empty())
    {
        return true;
    }
    const std::vector<std::pair<s32, s32>> gaps = Gaps(nav);
    Plan plan;
    if (!PlanLeg(nav, path, path.size() - 1, Gait::eWalk, gaps, 0, plan))
    {
        return true;
    }
    ZWindow::Params p = ZWindow::ParamsFor(false);
    p.mGaps = gaps;
    const ZWindow::Slig z = ZWindow::From(slig, false, -1);
    for (const ZWindow::Piece& piece : plan.mPieces)
    {
        if (!Reaches(slig, piece.mScreenLo, piece.mScreenHi))
        {
            continue;
        }
        // (the first stretch begins where the pair stands to be talked to: two cells short of the Mudokon, the hello and the follow me said there, the
        // Mudokon not yet on its way. Rupture Farms' path 18: said at 390 for the Mudokon at 440, 52 frames, led on from 42931 to 42948.)
        const bool first = piece.mT0 == 0;
        ZWindow::Leg leg;
        leg.mXa = first ? piece.mXa - 2 * kCell : piece.mXa;
        leg.mXb = piece.mXb;
        leg.mScreenLo = piece.mScreenLo;
        leg.mScreenHi = piece.mScreenHi;
        if (!ZWindow::EverFits(z, leg, p, piece.mT1 - piece.mT0 + 1 + (first ? kTalk : 0)))
        {
            return false;
        }
    }
    return true;
}

// The Sligs of the background that can shoot into the foreground: z-shooters of half size, awake, not taken over, and not one that stays wholly in cover
std::vector<const SligAt*> ZCrossing::Shooters(const NavGraph& nav, const std::vector<SligAt>& sligs, std::vector<std::size_t>* index)
{
    std::vector<const SligAt*> shooters;
    for (std::size_t i = 0; i < sligs.size(); i++)
    {
        const SligAt& s = sligs[i];
        // (the geometry: it never shoots only if its box is inside one cover at every x of its beat)
        const s32 scale = std::max(1, nav.Input().mZBodyScale);
        bool staysCovered = s.mSelfCover && s.mBeatMax >= s.mBeatMin;
        for (s32 x = s.mBeatMin; staysCovered && x <= s.mBeatMax; x += 5)
        {
            staysCovered = nav.ZCovered(x, s.mY, -((kSligHalfBox * 100 + scale - 1) / scale), (kSligHalfBox * 100 + scale - 1) / scale, (kSligHeight * 100 + scale - 1) / scale);
        }
        if (s.mZShoot && s.mHalf && !s.mPossessed && !s.mAsleep && !staysCovered)
        {
            shooters.push_back(&s);
            if (index)
            {
                index->push_back(i);
            }
        }
    }
    return shooters;
}

bool ZCrossing::Watched(const std::vector<const SligAt*>& shooters, s32 x, s32 camW)
{
    const s32 w = std::max(1, camW);
    const s32 lo = (x / w) * w;
    for (const SligAt* s : shooters)
    {
        if (Reaches(*s, lo, lo + w - 1))
        {
            return true;
        }
    }
    return false;
}

// A cell his standing box overlaps the box of a z-shooter at the place it turns (the ends of its beat, short by kTurnShort): standing there he PINS it, its
// turn is undone while the boxes overlap (Slig.cpp Brain_Turning), and no go from there is certain
static bool PinsAShooter(const std::vector<const SligAt*>& shooters, const NavNode& n)
{
    for (const SligAt* s : shooters)
    {
        for (const s32 turnX : {s->mBeatMin + ZCrossing::kTurnShort, s->mBeatMax - ZCrossing::kTurnShort})
        {
            if (s->mBeatMax > s->mBeatMin && n.mX - 22 <= turnX + ZCrossing::kSligHalfBox && n.mX + 23 >= turnX - ZCrossing::kSligHalfBox && n.mY - 52 <= s->mY && n.mY >= s->mY - ZCrossing::kSligHeight)
            {
                return true;
            }
        }
    }
    return false;
}

// The one test of a place to stand on a screen with Sligs in the background: his whole box in one cover that pins none of them, or a screen none of them reaches.
// Every stand an action makes there (a lure, a throw, a talk, a chant) and every stop of a leg is asked this.
bool ZCrossing::IsStop(const NavGraph& nav, const std::vector<const SligAt*>& shooters, const NavNode& n)
{
    return (Covered(nav, n) && !PinsAShooter(shooters, n)) || !Watched(shooters, n.mX, nav.Input().mCamW);
}

// The moving bomb's widest box is 16 to the left, 14 to the right, 30 up and 2 up (down) of where it is; BombCycle's tracks have it as it mostly is: 11, 13, 26, 4
static BombCycle::Box MineWide(const BombCycle::Box& box)
{
    return BombCycle::Box{box.mX1 - 1, box.mY1 - 2, box.mX2 + 5, box.mY2 + 4};
}

bool ZCrossing::MineTouchesStand(const BombCycle& bombs, bool half, s32 x, s32 y)
{
    return bombs.Ever(half, MineWide(BombCycle::Box{x - 22, y - kStandTall, x + 23, y}));
}

bool ZCrossing::MineTouchesStop(const BombCycle& bombs, bool half, s32 x, s32 y, s32 dir)
{
    // (he slows over the last kRunStop before the stop, and stands in it)
    const s32 from = dir > 0 ? x - kRunStop - 22 : x - 23;
    const s32 to = dir > 0 ? x + 23 : x + kRunStop + 22;
    return bombs.Ever(half, MineWide(BombCycle::Box{from, y - kStandTall, to, y}));
}

bool ZCrossing::MineOnWay(const BombCycle& bombs, bool half, s32 x1, s32 x2, s32 y)
{
    return bombs.Ever(half, MineWide(BombCycle::Box{std::min(x1, x2) - 22, y - kStandTall, std::max(x1, x2) + 23, y}));
}

bool ZCrossing::RunClearOfMines(const BombCycle& bombs, bool half, s32 x, s32 y, s32 toX, s32 delay, s32 back, s32 front)
{
    const s32 dir = toX >= x ? 1 : -1;
    double pos = static_cast<double>(x);
    s32 settled = 0;
    for (s32 k = 0; k < 400 && settled < 12; k++)
    {
        bool moving = false;
        if (k >= kFirstStep && (toX - pos) * dir > 1.0)
        {
            const double left = (toX - pos) * dir;
            // (the pilot lets go of the run 48 before the stop and walks the rest: 3639 for 3687, measured)
            pos += dir * (left > 48.0 ? 6.24 : 2.77);
            moving = true;
        }
        else if (k >= kFirstStep)
        {
            settled++;
        }
        const s32 px = static_cast<s32>(pos);
        if (bombs.HitsExact(half, std::max(0, delay + k), BombCycle::Box{dir > 0 ? px - back : px - front, y - (moving ? kRunTall : kStandTall), dir > 0 ? px + front : px + back, y}, 0))
        {
            return false;
        }
    }
    return true;
}

ZCrossing::Answer ZCrossing::Ask(const NavGraph& nav, const AbeState& abe, const std::vector<SligAt>& sligs, const std::vector<s32>& offered, s32 cur, s32 work, bool leading, const BombCycle* bombs)
{
    Answer none;
    const s32 frame = static_cast<s32>(abe.mFrame);
    // (a rewind: a leg begun is not one that goes on)
    if (mStop >= 0 && (frame < mLegStart || frame > mLegStart + mLegFrames + 400))
    {
        Reset();
    }
    std::vector<std::size_t> shooterIndex;
    const std::vector<const SligAt*> shooters = Shooters(nav, sligs, &shooterIndex);
    if (shooters.empty() || offered.empty() || abe.mHalfScale || abe.mRiding || cur < 0)
    {
        Reset();
        return none;
    }
    // (a leg handed to the older tactic stays its own while he is at the cell it was handed from)
    if (mHandedCur == cur && frame < mHandedUntil)
    {
        return none;
    }
    Note(sligs, frame);
    // (rule 16) where he stands in the open on a screen a shooter reaches, its sight may begin
    for (std::size_t k = 0; k < shooters.size(); k++)
    {
        const s32 key = shooters[k]->mId != 0 ? static_cast<s32>(shooters[k]->mId) : 0x40000000 + static_cast<s32>(shooterIndex[k]);
        std::map<s32, s32>::iterator it = mLastOpen.find(key);
        if (it != mLastOpen.end() && it->second > frame)
        {
            mLastOpen.erase(it);
        }
        const s32 camW = std::max(1, nav.Input().mCamW);
        const s32 lo = (abe.mX >= 0 ? abe.mX / camW : (abe.mX - camW + 1) / camW) * camW;
        if (Reaches(*shooters[k], lo, lo + camW - 1) && !StandingCovered(nav, abe.mX, abe.mY))
        {
            mLastOpen[key] = frame;
        }
    }
    if (mGapsFor != &nav || mGapNodes != nav.Nodes().size())
    {
        mGaps = Gaps(nav);
        mGapsFor = &nav;
        mGapNodes = nav.Nodes().size();
    }
    // A way held for (rule 10) is the way, whatever the task offers each frame: while he is where the hold began and the Sligs are the same
    std::vector<s32> sligKeys;
    for (std::size_t k = 0; k < shooters.size(); k++)
    {
        sligKeys.push_back(shooters[k]->mId != 0 ? static_cast<s32>(shooters[k]->mId) : 0x40000000 + static_cast<s32>(shooterIndex[k]));
    }
    std::sort(sligKeys.begin(), sligKeys.end());
    if (!mHeldWay.empty() && (cur != mHeldFrom || sligKeys != mHeldSligs || mHeldNodes != nav.Nodes().size() || nav.Edges()[mHeldWay[0]].mFrom != cur))
    {
        mHeldWay.clear();
    }
    std::vector<s32> path = mHeldWay.empty() ? offered : mHeldWay;
    const s32 w = std::max(1, nav.Input().mCamW);
    const auto to = [&](std::size_t i) -> const NavNode&
    {
        return nav.Nodes()[nav.Edges()[path[i]].mTo];
    };
    // A leg begun: on to its stop, at rest on its cell (or within half of it, in the cover)
    if (mStop >= 0)
    {
        const NavNode& stop = nav.Nodes()[mStop];
        const s32 off = std::abs(abe.mX - stop.mX);
        const bool there = abe.Settled() && ((cur == mStop && off <= 4) || (off <= 2 * kCell && std::abs(abe.mX - mLegFromX) >= 3 * kCell && StandingCovered(nav, abe.mX, abe.mY)));
        if (!there)
        {
            Answer go;
            go.mKind = Kind::eGo;
            go.mStop = mStop;
            go.mDirect = mDirect;
            go.mAim = mAim;
            go.mGait = mGait;
            go.mMine = mMineLeg;
            return go;
        }
        Answer done;
        mSaid = "";
        mMineLeg = false;
        mStop = -1;
        mCarry = false;
        done.mSay = "ZCrossing: at rest at " + std::to_string(stop.mX) + "," + std::to_string(stop.mY) + " after " + std::to_string(frame - mLegStart) + " frames (timed " + std::to_string(mLegFrames) + ")";
        // (and what comes next is asked on, below)
        Answer next = Ask(nav, abe, sligs, offered, cur, work, leading, bombs);
        next.mSay = done.mSay + (next.mSay.empty() ? "" : "; " + next.mSay);
        return next;
    }
    // A stop: his whole box in one cover that does not pin a shooter, or a screen of no such Slig (IsStop)
    // (the map's tracks stand for the mines until they are in the world)
    if (mGeoFor != &nav || mGeoNodes != nav.Nodes().size())
    {
        mGeo = BombCycle();
        mGeo.SetTracks(0, BombCycle::Tracks(nav.Input()));
        mGeo.Observe(0, 0, {});
        mGeoFor = &nav;
        mGeoNodes = nav.Nodes().size();
    }
    const BombCycle* geo = bombs && bombs->Any() ? bombs : mGeo.Any() ? &mGeo : nullptr;
    const auto stops = [&](const NavNode& n)
    {
        return IsStop(nav, shooters, n);
    };
    const auto watched = [&](const NavNode& n)
    {
        return Watched(shooters, n.mX, w);
    };
    // The way as far as it is on foot (and by hops, falls, hoists and jumps), as many as it takes to be at the next stop after an open
    const std::size_t limit = std::min<std::size_t>(path.size(), 40);
    std::size_t reach = 0;
    while (reach < limit)
    {
        const EdgeKind k = nav.Edges()[path[reach]].mKind;
        if (k != EdgeKind::eWalk && k != EdgeKind::eRoll && k != EdgeKind::eHop && k != EdgeKind::eFall && k != EdgeKind::eRunJump && k != EdgeKind::eHoistUp && k != EdgeKind::eHoistDown)
        {
            break;
        }
        reach++;
    }
    if (reach == 0)
    {
        return none;
    }
    const NavNode& here = nav.Nodes()[cur];
    const bool atStop = stops(here);
    // The first node of the way that is not a stop
    std::size_t open = reach;
    for (std::size_t i = 0; i < reach; i++)
    {
        if (!stops(to(i)))
        {
            open = i;
            break;
        }
    }
    if (atStop && open == reach)
    {
        // No open on the way as far as it is known
        mHoldSince = -1;
        return none;
    }
    Answer ans;
    // The stops the way comes to after the open, nearest first (the end of what is known of the way where there is none)
    std::vector<std::size_t> ends;
    // (the first three, and the first of each stretch of stops after: past a cover to the next, a run on may be the one that passes)
    bool inStop = false;
    for (std::size_t i = open; i < reach && ends.size() < 6; i++)
    {
        const bool stop = stops(to(i));
        if (stop && (ends.size() < 3 || !inStop))
        {
            ends.push_back(i);
        }
        inStop = stop;
    }
    // The way ends by a fall into the open (a floor no cover is on, on a screen they watch) and nothing is worked there: the leg does not end
    // there, for there is no way back up. It goes on to the nearest stop, on the one side that is nearest (the other side is not the way he
    // takes), and the next task finishes it (mCarry: the Bot hands the leg on). (A walk to a cell in the open may be gone back from.)
    bool beyond = !mHeldWay.empty() && mHeldBeyond;
    if (ends.empty() && work == 0 && reach == path.size() && nav.Edges()[path[reach - 1]].mKind == EdgeKind::eFall && !stops(to(reach - 1)))
    {
        const s32 endNode = nav.Edges()[path[reach - 1]].mTo;
        const NavGraph::EdgeCost onFoot = [](const NavEdge& e) -> s32
        {
            return e.mKind == EdgeKind::eWalk ? std::max<s32>(1, e.mCost) : -1;
        };
        std::vector<s32> onward;
        if (nav.FindPath(endNode, [&](s32 n)
                         {
                             return n != endNode && stops(nav.Nodes()[n]);
                         }, onFoot, onward) && !onward.empty() && reach + onward.size() <= 40)
        {
            path.insert(path.end(), onward.begin(), onward.end());
            reach = path.size();
            ends.push_back(reach - 1);
            beyond = true;
        }
    }
    if (ends.empty())
    {
        ends.push_back(reach - 1);
    }
    const auto timed = [&](std::size_t last)
    {
        s32 frames = 0;
        for (std::size_t i = 0; i <= last; i++)
        {
            frames += EdgeFrames(nav.Edges()[path[i]], nav.Nodes()[nav.Edges()[path[i]].mFrom], to(i), mGaps);
        }
        return frames;
    };
    // In cover and the open not at once: on to the last stop before it, no window for that
    // (not into a cell a mine of this map can touch his standing box in at any place of its lap: Scrabanian Temple's path 6, 3437 is touched by the moving bomb's left
    // side. The last stop before the open that none touches; where it is the cell he is at, he stays and the leg over the open is asked from here)
    std::size_t cover = open;
    // (at most two cells back, the edge of a sweep: a cover a mine sweeps right through is the mine code's, as it was)
    while (geo && cover > 0 && open - cover < 2 && MineTouchesStand(*geo, to(cover - 1).mHalf, to(cover - 1).mX, to(cover - 1).mY))
    {
        cover--;
    }
    if (geo && open > 0 && cover > 0 && MineTouchesStand(*geo, to(cover - 1).mHalf, to(cover - 1).mX, to(cover - 1).mY))
    {
        cover = open;
    }
    if (geo && cover == 0 && open > 0 && MineTouchesStand(*geo, here.mHalf, here.mX, here.mY))
    {
        cover = open;
    }
    if (atStop && open > 0 && cover > 0)
    {
        mStop = nav.Edges()[path[cover - 1]].mTo;
        mLegStart = frame;
        mLegFromX = abe.mX;
        mLegFrames = timed(cover - 1);
        mDirect = false;
        mGait = Gait::eWalk;
        ans.mKind = Kind::eGo;
        ans.mStop = mStop;
        ans.mSay = "ZCrossing: on in cover from " + std::to_string(here.mX) + " to the stop " + std::to_string(nav.Nodes()[mStop].mX) + "," + std::to_string(nav.Nodes()[mStop].mY);
        return ans;
    }
    // Out in the open on a screen they watch: the leg is the way out of it
    if (!atStop)
    {
        mStop = nav.Edges()[path[ends[0]]].mTo;
        mLegStart = frame;
        mLegFromX = abe.mX;
        mLegFrames = timed(ends[0]);
        mDirect = false;
        mGait = Gait::eWalk;
        mHoldSince = -1;
        ans.mKind = Kind::eGo;
        ans.mStop = mStop;
        ans.mSay = "ZCrossing: out of the open at " + std::to_string(here.mX) + " to the stop " + std::to_string(nav.Nodes()[mStop].mX) + "," + std::to_string(nav.Nodes()[mStop].mY);
        return ans;
    }
    // The leg from here over the open to a stop. W6, per Slig: for every frame it can first see him, he is wholly covered or off its screen
    // at each of its bullet frames, or it has no such frame (ZWindow::MayHit). Each stop in turn, nearest first, at the fastest gait that
    // can be had with its arrival solved; it goes at the first that passes. Without one the way is HELD (mHeldWay): the task may offer
    // another each frame and it is not taken, until the leg is played, or fails at its deadline.
    s32 lap = 0;
    for (std::size_t k = 0; k < shooters.size(); k++)
    {
        const SligAt& s = *shooters[k];
        const s32 beat = std::max(0, ZWindow::ToU(s.mBeatMax, ZWindow::Params()) - ZWindow::ToU(s.mBeatMin, ZWindow::Params()));
        lap = std::max(lap, 2 * beat * 100 / 150 + std::max(s.mPauseLeftMax, s.mPauseLeft) + std::max(s.mPauseRightMax, s.mPauseRight) + 2 * 9);
    }
    ZWindow::Params p = ZWindow::ParamsFor(false);
    p.mGaps = mGaps;
    const std::vector<s32>& route = path;
    std::string who;
    std::string what;
    bool sawReal = false;
    bool sawUnmade = false;
    for (std::size_t c = 0; c < ends.size(); c++)
    {
        const std::size_t last = ends[c];
        // A mine's track over the leg: the leg is run, ends clear of its sweep and his slowing down, and goes only when RunClearOfMines
        const NavNode& endNode = nav.Nodes()[nav.Edges()[path[last]].mTo];
        const bool mineOn = geo && MineOnWay(*geo, here.mHalf, here.mX, endNode.mX, here.mY);
        const bool slowsInMine = mineOn && MineTouchesStop(*geo, here.mHalf, endNode.mX, endNode.mY, endNode.mX < here.mX ? -1 : 1);
        // (a run is let go only above the pilot's threshold, and its slide of kRunStop behind the stop has to end in the stop's cover when the
        // stop is a cover: a leg over the cover's edge is a fall. The walk first: a run only when no walk fits the window)
        const NavNode& legStop = nav.Nodes()[nav.Edges()[route[last]].mTo];
        const s32 runDir = legStop.mX < here.mX ? -1 : 1;
        bool runPlanned = false;
        {
            Plan probe;
            runPlanned = std::abs(legStop.mX - here.mX) > Kinematics{}.RunFromPx(kCell) && PlanLeg(nav, route, last, Gait::eRun, mGaps, last + 1 == reach || !stops(legStop) ? work : 0, probe);
            runPlanned = runPlanned && (!watched(legStop) || RunSlideStaysCovered(nav, legStop, runDir));
        }
        for (const Gait gait : {Gait::eWalk, Gait::eRun})
        {
            Plan plan;
            const NavNode& stopAt = legStop;
            if (gait == Gait::eRun && !runPlanned)
            {
                continue;
            }
            // (a run over a mine's track ends clear of its sweep and of his slowing down)
            if (gait == Gait::eRun && slowsInMine)
            {
                continue;
            }
            if (!PlanLeg(nav, route, last, gait, mGaps, last + 1 == reach || !stops(stopAt) ? work : 0, plan))
            {
                continue;
            }
            // A walk over the gap between two screens is the pilot's own business (its target is counted in the px he walks and is behind him
            // once his x has jumped): where a run can be had over it, it is that run or none
            if (gait == Gait::eWalk && runPlanned && plan.mDirect && WalkedPx(nav.Nodes()[nav.Edges()[route[0]].mFrom].mX, stopAt.mX, mGaps) != std::abs(stopAt.mX - nav.Nodes()[nav.Edges()[route[0]].mFrom].mX))
            {
                continue;
            }
            // Facing the other way from the first step: the turn first, his box in place (measured, a run left from a stop he walked into
            // facing right: 12 frames from the go to the first step)
            if (nav.Edges()[route[0]].mKind != EdgeKind::eHoistUp && nav.Edges()[route[0]].mKind != EdgeKind::eHoistDown && nav.Edges()[route[0]].mLeft != abe.mFacingLeft)
            {
                for (std::size_t k = 1; k < plan.mAt.size(); k++)
                {
                    plan.mAt[k] += kTurnFrames;
                }
                plan.mFrames += kTurnFrames;
                for (ZWindow::Piece& piece : plan.mPieces)
                {
                    piece.mT0 += piece.mT0 > 0 ? kTurnFrames : 0;
                    piece.mT1 += kTurnFrames;
                    for (ZWindow::Piece::Mark& mark : piece.mTrack)
                    {
                        mark.mT += mark.mT > 0 ? kTurnFrames : 0;
                    }
                    if (!piece.mTrack.empty() && piece.mTrack.front().mT == 0)
                    {
                        ZWindow::Piece::Mark held = piece.mTrack.front();
                        held.mT = kTurnFrames;
                        piece.mTrack.insert(piece.mTrack.begin() + 1, held);
                    }
                }
            }
            bool hit = false;
            bool unmadeHit = false;
            std::string said;
            const auto mayHit = [&](const Plan& tested)
            {
                for (std::size_t k = 0; k < shooters.size(); k++)
                {
                    const SligAt& s = *shooters[k];
                    bool reaches = false;
                    for (const ZWindow::Piece& piece : tested.mPieces)
                    {
                        reaches = reaches || Reaches(s, piece.mScreenLo, piece.mScreenHi);
                    }
                    if (!reaches)
                    {
                        continue;
                    }
                    // A burst pending from his last sight in the open (rule 16): its bullets are at that frame + delay + 6 + 2 per shot, and a leg open then is hit
                    {
                        const s32 key = s.mId != 0 ? static_cast<s32>(s.mId) : 0x40000000 + static_cast<s32>(shooterIndex[k]);
                        const std::map<s32, s32>::const_iterator seenOpen = mLastOpen.find(key);
                        const s32 pendDelay = s.mZShootDelay > 0 ? s.mZShootDelay : 8;
                        const s32 pendShots = s.mZShootDelay > 0 ? std::max(1, s.mZShots) : 5;
                        if (seenOpen != mLastOpen.end() && frame < seenOpen->second + pendDelay + 6 + 2 * pendShots + 6 && !tested.mPieces.empty())
                        {
                            hit = true;
                            if (said.empty())
                            {
                                said = " [" + std::to_string(s.mX) + ": a burst of its last sight pending]";
                            }
                            continue;
                        }
                    }
                    // One not made yet (its screen is not loaded) is made as he enters that screen, from its state in the map: where it stands, facing as the map has it,
                    // standing first. It can only look at the pieces on its own screen. Nothing he waits for changes it, so it is never held for: a leg it can shoot is
                    // refused at once (unmadeHit, below) and another gait, stop or way is looked for.
                    if (!s.mSeen)
                    {
                        std::vector<ZWindow::Piece> own;
                        for (const ZWindow::Piece& piece : tested.mPieces)
                        {
                            if (s.mX >= piece.mScreenLo && s.mX <= piece.mScreenHi)
                            {
                                own.push_back(piece);
                            }
                        }
                        const s32 unmadeDelay = s.mZShootDelay > 0 ? s.mZShootDelay : 8;
                        const s32 unmadeShots = s.mZShootDelay > 0 ? std::max(1, s.mZShots) : 5;
                        // It is made standing: facing as the map has it, out its first pause (Slig::Init's timer, Brain_Inactive) and then the least stand of the end it is at
                        // (WaitOrWalk), then the turn, the look and its delay. Never a turn in the first frame.
                        ZWindow::Slig born = ZWindow::From(s, false, 0);
                        born.mLeastStand = s.mFirstPause + (s.mFacingLeft ? s.mPauseLeft : s.mPauseRight);
                        // One that listens (AO's Brain_Unknown) turns to nothing and looks at once: it stands where it is, facing as it does (an end of its beat out of reach)
                        if (s.mListens)
                        {
                            born.mLeastStand = 0;
                            born.mLeftEnd = s.mX - ZWindow::kForever;
                            born.mRightEnd = s.mX + ZWindow::kForever;
                            born.mPhase = ZWindow::Phase::eWalk;
                        }
                        if (!own.empty() && ZWindow::MayHit(born, own, p, unmadeDelay, unmadeShots))
                        {
                            unmadeHit = true;
                            if (said.empty())
                            {
                                said = " [" + std::to_string(s.mX) + (s.mFacingLeft ? "L" : "R") + " not made, delay " + std::to_string(unmadeDelay) + ": may look at him as its screen comes in]";
                            }
                        }
                        continue;
                    }
                    ZWindow::Slig z = ZWindow::From(s, false, StoodFor(s, static_cast<s32>(shooterIndex[k]), frame));
                    z.mLeastStand = LeastStand(s, static_cast<s32>(shooterIndex[k]));
                    // One in the map and not in the world is not where it was: nothing of it is certain
                    if (!s.mSeen)
                    {
                        z.mPhase = ZWindow::Phase::eOther;
                    }
                    // (its own delay and shots; one not read is taken at the least known, 8, and the 5 of the data)
                    const s32 delay = s.mZShootDelay > 0 ? s.mZShootDelay : 8;
                    const s32 shots = s.mZShootDelay > 0 ? std::max(1, s.mZShots) : 5;
                    bool seen = false;
                if (leading)
                {
                    // (no first sight in any piece: the Slig's least time to look at it, from what is seen of it, is past the piece's end)
                    for (const ZWindow::Piece& piece : tested.mPieces)
                    {
                        if (Reaches(s, piece.mScreenLo, piece.mScreenHi))
                        {
                            ZWindow::Leg leg;
                            leg.mXa = piece.mXa;
                            leg.mXb = piece.mXb;
                            leg.mScreenLo = piece.mScreenLo;
                            leg.mScreenHi = piece.mScreenHi;
                            seen = seen || !ZWindow::Fits({z}, leg, p, piece.mT1);
                        }
                    }
                }
                if (leading ? seen : ZWindow::MayHit(z, tested.mPieces, p, delay, shots))
                    {
                        hit = true;
                        if (said.empty())
                        {
                            said = " [" + std::to_string(s.mX) + (s.mFacingLeft ? "L" : "R") + " m" + std::to_string(s.mMotion) + " beat " + std::to_string(s.mBeatMin) + ".." + std::to_string(s.mBeatMax) + (s.mSeen ? "" : " not made") + " delay " + std::to_string(delay) + ": may fire at him in the open]";
                        }
                    }
                }
            };
            mayHit(plan);
            if (hit)
            {
                sawReal = true;
            }
            else if (unmadeHit)
            {
                sawUnmade = true;
                hit = true;
            }
            if (c == 0)
            {
                what = "leg " + std::to_string(here.mX) + "->" + std::to_string(stopAt.mX) + " (" + std::to_string(plan.mFrames) + " frames " + (gait == Gait::eRun ? "run" : "walk") + ", " + std::to_string(plan.mPieces.size()) + " pieces";
                for (const ZWindow::Piece& piece : plan.mPieces)
                {
                    what += " " + std::to_string(piece.mXa) + ".." + std::to_string(piece.mXb) + "@" + std::to_string(piece.mT0) + ".." + std::to_string(piece.mT1);
                }
                what += ")";
            }
            // (a run over a mine's track goes at the frames his box clears the mine's, the mine code is not asked: one owner. A walk is the mine code's, as before)
            const bool mineRun = mineOn && gait == Gait::eRun;
            if (!hit && mineRun)
            {
                if (!bombs || !bombs->AllKnown() || !RunClearOfMines(*bombs, here.mHalf, abe.mX, abe.mY, stopAt.mX, nav.Edges()[route[0]].mLeft != abe.mFacingLeft ? kTurnFrames : 0))
                {
                    hit = true;
                    sawReal = true;
                    if (said.empty())
                    {
                        said = " [a flying mine is on the leg now]";
                    }
                }
            }
            if (c == 0 && who.empty())
            {
                who = said;
            }
            if (!hit)
            {
                const s32 stopNode = nav.Edges()[route[last]].mTo;
                mStop = stopNode;
                mLegStart = frame;
                mLegFromX = abe.mX;
                mLegFrames = plan.mFrames;
                mDirect = plan.mDirect;
                // Where the pilot is told to go: the stop's cell, except a walk over the gap between two screens. His x jumps there, and a
                // target behind him is reached at once and the walk slides 25 on (measured: 8457 walked to rest at 8482, out of its cover).
                // So the target is counted in the px he walks (the gap as one cell): the pilot lets go a slide short of it, and the slide
                // carries him over the edge to rest just past it
                mAim = AimOf(here.mX, stopAt.mX, gait, plan.mDirect, mGaps);
                mGait = gait;
                mMineLeg = mineRun;
                mCarry = beyond;
                ans.mKind = Kind::eGo;
                ans.mStop = stopNode;
                ans.mDirect = plan.mDirect;
                ans.mAim = mAim;
                ans.mFrames = plan.mFrames;
                ans.mGait = gait;
                ans.mMine = mineRun;
                ans.mSay = "ZCrossing: go, leg " + std::to_string(here.mX) + "->" + std::to_string(stopAt.mX) + " (" + std::to_string(plan.mFrames) + " frames, " + (gait == Gait::eRun ? "run" : "walk") + ", " + std::to_string(plan.mPieces.size()) + " pieces): no burst can find him, held " + std::to_string(mHoldSince < 0 ? 0 : frame - mHoldSince);
                mHoldSince = -1;
                mHeldWay.clear();
                return ans;
            }
        }
    }
    // Every leg refused only by a Slig not made yet: nothing he waits for changes that, so no hold: failed at once, typed, for another gait, stop or way
    if (sawUnmade && !sawReal)
    {
        ans.mKind = Kind::eFail;
        ans.mSay = "ZCrossing: no way over for the " + what + ": a Slig not made yet may look at him as its screen comes in:" + who;
        mHoldSince = -1;
        mHeldWay.clear();
        return ans;
    }
    // At a stop but not at rest on it (he came in walking from a screen they do not watch, past the cover's cell) with a hold to come: to rest on
    // its cell first. A hold or a wait for a window begun from here lets him slide on out of the cover (a walk's stop is most of a cell), and from the open the way
    // out is gone at once, with no window. The Rupture Farms return's path 18, walking back from 1389 to 265 for the burst: held at 615 by Slig 427L,
    // slid to 590, "out of the open at 590 to the stop 290", shot at 415, every try.
    if (atStop && !abe.Settled() && mStop < 0 && std::abs(abe.mX - here.mX) <= kCell)
    {
        mHeldWay.clear();
        mHoldSince = -1;
        mStop = cur;
        mLegStart = frame;
        mLegFromX = abe.mX;
        mLegFrames = 30;
        mDirect = true;
        mAim = here.mX;
        mGait = Gait::eWalk;
        Answer rest;
        rest.mKind = Kind::eGo;
        rest.mStop = cur;
        rest.mDirect = true;
        rest.mAim = here.mX;
        rest.mGait = Gait::eWalk;
        rest.mSay = "ZCrossing: to rest on the stop " + std::to_string(here.mX) + "," + std::to_string(here.mY) + " first";
        return rest;
    }
    if (mHeldWay.empty())
    {
        // None passes: the way is held for (the stops on it are tried each frame, the way is not changed under them)
        mHeldWay.assign(path.begin(), path.begin() + static_cast<std::ptrdiff_t>(reach));
        mHeldBeyond = beyond;
        mHeldFrom = cur;
        mHeldSligs = sligKeys;
        mHeldNodes = nav.Nodes().size();
    }
    if (mHoldSince < 0)
    {
        mHoldSince = frame;
        mDeadline = frame + std::max(1200, kLaps * lap);
    }
    // No window within one round of their beats (a Slig's beat out and back with its pauses): none comes. Not a failure where the older tactic has an answer (SligCycle's watching from
    // cover and going at the moment none looks, as before ZCrossing was): the leg is handed to it, for as long as he stays at this cell. Scrabania's path 6, the leg 3662 -> 3562 into the
    // well past the Slig of 3455..3639 (delay 30): held 4837 frames, failed, "no way on", and back and forth between paths 4 and 6 for 33,000 frames.
    if (!sawUnmade && frame > mHoldSince + std::max(300, lap + 60))
    {
        Answer handed = none;
        handed.mSay = "ZCrossing: no window for the " + what + " in " + std::to_string(frame - mHoldSince) + " frames (one round of their beats): the older tactic has it:" + who;
        mHandedCur = cur;
        // (after 3000 frames at the same cell it is asked again for one round and handed over again)
        mHandedUntil = frame + 3000;
        mHoldSince = -1;
        mHeldWay.clear();
        return handed;
    }
    if (frame > mDeadline)
    {
        ans.mKind = Kind::eFail;
        ans.mSay = "ZCrossing: no window for the " + what + " in " + std::to_string(frame - mHoldSince) + " frames:" + who;
        mHoldSince = -1;
        mHeldWay.clear();
        return ans;
    }
    ans.mKind = Kind::eHold;
    const std::string say = "ZCrossing: hold for the " + what + ":";
    if (say != mSaid)
    {
        mSaid = say;
        ans.mSay = say + who;
    }
    return ans;
}

} // namespace BotAe
