#include "CollisionConnect.hpp"
#include "Model.hpp"
#include "CollisionObject.hpp"
#include <algorithm>
#include <array>

static long long DistanceSquared(int x1, int y1, int x2, int y2)
{
    const long long dx = x1 - x2;
    const long long dy = y1 - y2;
    return dx * dx + dy * dy;
}

static int Midpoint(int a, int b)
{
    return (a + b) / 2;
}

// Which endpoint of each line is nearest the other line's - one of 4 possible pairings.
struct ConnectCandidate final
{
    bool aIsP1;
    bool bIsP1;
    long long distSq;
};

void CollisionConnect::Connect(Model& model, CollisionObject* pLineA, CollisionObject* pLineB)
{
    int ax1 = pLineA->X1();
    int ay1 = pLineA->Y1();
    int ax2 = pLineA->X2();
    int ay2 = pLineA->Y2();
    int bx1 = pLineB->X1();
    int by1 = pLineB->Y1();
    int bx2 = pLineB->X2();
    int by2 = pLineB->Y2();

    // Of the 4 possible endpoint pairings between the two lines, connect whichever pair is
    // physically closest together - not just endpoints that already happen to coincide exactly
    // (the old behavior; two independently-drawn lines essentially never do, so this almost
    // never actually connected anything in practice).
    const std::array<ConnectCandidate, 4> candidates = {
        ConnectCandidate{true, true, DistanceSquared(ax1, ay1, bx1, by1)},
        ConnectCandidate{true, false, DistanceSquared(ax1, ay1, bx2, by2)},
        ConnectCandidate{false, true, DistanceSquared(ax2, ay2, bx1, by1)},
        ConnectCandidate{false, false, DistanceSquared(ax2, ay2, bx2, by2)},
    };

    const ConnectCandidate& nearest = *std::min_element(candidates.begin(), candidates.end(),
                                                  [](const ConnectCandidate& lhs, const ConnectCandidate& rhs)
                                                  { return lhs.distSq < rhs.distSq; });

    const int aX = nearest.aIsP1 ? ax1 : ax2;
    const int aY = nearest.aIsP1 ? ay1 : ay2;
    const int bX = nearest.bIsP1 ? bx1 : bx2;
    const int bY = nearest.bIsP1 ? by1 : by2;

    // Move both nearest endpoints to their shared midpoint, so the two lines' ends physically
    // marry up exactly - rather than just linking mNext/mPrevious while leaving a visible gap
    // (or overlap) between them.
    const int meetX = Midpoint(aX, bX);
    const int meetY = Midpoint(aY, bY);

    if (nearest.aIsP1)
    {
        ax1 = meetX;
        ay1 = meetY;
    }
    else
    {
        ax2 = meetX;
        ay2 = meetY;
    }

    if (nearest.bIsP1)
    {
        bx1 = meetX;
        by1 = meetY;
    }
    else
    {
        bx2 = meetX;
        by2 = meetY;
    }

    // Next/Previous form a directed chain: a line's Next is whichever line continues on from
    // its P2 endpoint, and its Previous is whichever line precedes its P1 endpoint. Whichever
    // endpoint of each line is the one that just got connected determines which field it (and,
    // symmetrically, the other line) gets linked through.
    int aNext = pLineA->Next();
    int aPrevious = pLineA->Previous();
    int bNext = pLineB->Next();
    int bPrevious = pLineB->Previous();
    if (nearest.aIsP1)
    {
        aPrevious = pLineB->mId;
    }
    else
    {
        aNext = pLineB->mId;
    }

    if (nearest.bIsP1)
    {
        bPrevious = pLineA->mId;
    }
    else
    {
        bNext = pLineA->mId;
    }

    model.SetCollisionLine(pLineA, ax1, ay1, ax2, ay2);
    model.SetCollisionLinks(pLineA, aNext, aPrevious);
    model.SetCollisionLine(pLineB, bx1, by1, bx2, by2);
    model.SetCollisionLinks(pLineB, bNext, bPrevious);
}
