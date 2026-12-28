#include "stdafx.h"
#include "Collisions.hpp"
#include "CollisionRaycast.hpp"
#include "Math.hpp"
#include "FatalError.hpp"
#include <algorithm>
#include "FixedPoint.hpp"

Collisions* gCollisions = nullptr;

Collisions::~Collisions()
{
    relive_delete[] mCollisionArray;
}

Collisions::Collisions(std::vector<PathLine>& collisions)
{
    mCollisionCount = static_cast<s16>(collisions.size());
    mCurrentCollisionCount = static_cast<u16>(mCollisionCount);

    // Up to 40 dynamic collisions, slam doors, trap doors, lift platforms etc.
    mMaxCount = mCollisionCount + 40;

    // Allocate memory for collisions array
    mCollisionArray = relive_new PathLine[mMaxCount];
    if (!mCollisionArray)
    {
        ALIVE_FATAL("Collision buffer allocation failed");
    }

    for (s32 i = 0; i < mMaxCount; i++)
    {
        if (i < mCurrentCollisionCount)
        {
            mCollisionArray[i] = collisions[i];
        }
        else
        {
            // Zero init the "free" dynamic items
            mCollisionArray[i] = {};
        }
    }
}

PathLine* Collisions::Free_Dynamic_Collision_Line()
{
    bool freeItemFound = false;
    s32 idx = mCollisionCount;
    while (idx < mMaxCount)
    {
        PathLine* pIter = &mCollisionArray[idx];
        if (!pIter->mRect.x && !pIter->mRect.w && !pIter->mRect.y && !pIter->mRect.h)
        {
            freeItemFound = true;
            break;
        }
        idx++;
    }

    if (!freeItemFound)
    {
        idx--;
    }

    return &mCollisionArray[idx];
}

PathLine* Collisions::Add_Dynamic_Collision_Line(s16 x1, s16 y1, s16 x2, s16 y2, eLineTypes mode)
{
    PathLine* pAddedLine = Free_Dynamic_Collision_Line();
    pAddedLine->mRect.x = x1;
    pAddedLine->mRect.y = y1;
    pAddedLine->mRect.w = x2;
    pAddedLine->mRect.h = y2;
    pAddedLine->mLineType = mode;
    pAddedLine->mNext = -1;
    pAddedLine->mPrevious = -1;
    return pAddedLine;
}

bool Collisions::Raycast(FP X1_16_16, FP Y1_16_16, FP X2_16_16, FP Y2_16_16, PathLine** ppLine, FP* hitX, FP* hitY, const CollisionMask& modeMask)
{
    const s32 index = CollisionRaycast::Cast(mCollisionArray, mMaxCount, X1_16_16, Y1_16_16, X2_16_16, Y2_16_16, hitX, hitY, modeMask);
    *ppLine = index >= 0 ? &mCollisionArray[index] : nullptr;
    return index >= 0;
}

PathLine* Collisions::Get_Line_At_Idx(s16 idx)
{
    if (idx == -1)
    {
        return nullptr;
    }
    return &mCollisionArray[idx];
}

static const s32 kNearLineTollerance = 8;

PathLine* Collisions::PreviousLine(PathLine* pLine)
{
    if (pLine->mPrevious != -1)
    {
        return &mCollisionArray[pLine->mPrevious];
    }

    if (mMaxCount == 0)
    {
        return nullptr;
    }

    for (s32 i = 0; i < mMaxCount; i++)
    {
        if (abs(pLine->mRect.x - mCollisionArray[i].mRect.w) <= kNearLineTollerance && abs(pLine->mRect.y - mCollisionArray[i].mRect.h) <= kNearLineTollerance)
        {
            if ((1 << mCollisionArray[i].mLineType % 32) & (1 << pLine->mLineType % 32))
            {
                return &mCollisionArray[i];
            }
        }
    }
    return nullptr;
}

PathLine* Collisions::NextLine(PathLine* pLine)
{
    if (pLine->mNext != -1)
    {
        return &mCollisionArray[pLine->mNext];
    }

    if (mMaxCount == 0)
    {
        return 0;
    }

    for (s32 i = 0; i < mMaxCount; i++)
    {
        if (abs(pLine->mRect.w - mCollisionArray[i].mRect.x) <= kNearLineTollerance && abs(pLine->mRect.h - mCollisionArray[i].mRect.y) <= kNearLineTollerance)
        {
            if ((1 << mCollisionArray[i].mLineType % 32) & (1 << pLine->mLineType % 32))
            {
                return &mCollisionArray[i];
            }
        }
    }
    return nullptr;
}

PSX_RECT* Rect_Clear(PSX_RECT* pRect)
{
    if (!pRect)
    {
        return nullptr;
    }
    pRect->x = 0;
    pRect->w = 0;
    pRect->y = 0;
    pRect->h = 0;
    return pRect;
}

static s32 ClampMinus1To1(s32 value)
{
    if (value < 0)
    {
        return -1;
    }
    else if (value == 0)
    {
        return 0;
    }
    return 1;
}

static s32 ClampMinus1To1(FP value)
{
    if (value < FP_FromInteger(0))
    {
        return -1;
    }
    else if (value == FP_FromInteger(0))
    {
        return 0;
    }
    return 1;
}

PathLine* PathLine::MoveOnLine(FP* pXPos, FP* pYPos, const FP distToMove)
{
    const FP xpos = *pXPos;
    const FP ypos = *pYPos;

    const FP xDiff = FP_FromInteger(mRect.w - mRect.x);
    const FP yDiff = FP_FromInteger(mRect.h - mRect.y);

    FP xPosRet = {};
    FP yPosRet = {};

    if (yDiff == FP_FromInteger(0))
    {
        if (xDiff >= FP_FromInteger(0))
        {
            xPosRet = distToMove + xpos;
            yPosRet = ypos;
        }
        else
        {
            xPosRet = xpos - distToMove;
            yPosRet = ypos;
        }
    }
    else if (xDiff == FP_FromInteger(0))
    {
        if (yDiff >= FP_FromInteger(0))
        {
            yPosRet = distToMove + ypos;

            if (yPosRet > FP_FromInteger(mRect.h))
            {
                PathLine* pNextLine = gCollisions->NextLine(this);
                if (!pNextLine)
                {
                    return nullptr;
                }
                *pXPos = FP_FromInteger(pNextLine->mRect.x);
                *pYPos = FP_FromInteger(pNextLine->mRect.y);
                return pNextLine->MoveOnLine(pXPos, pYPos, yPosRet - (FP_FromInteger(mRect.h)));
            }

            if (yPosRet < FP_FromInteger(mRect.y))
            {
                PathLine* pPreviousLine = gCollisions->PreviousLine(this);
                if (!pPreviousLine)
                {
                    return nullptr;
                }
                *pXPos = FP_FromInteger(pPreviousLine->mRect.w);
                *pYPos = FP_FromInteger(pPreviousLine->mRect.h);
                return pPreviousLine->MoveOnLine(pXPos, pYPos, yPosRet - (FP_FromInteger(mRect.y)));
            }
        }
        else
        {
            yPosRet = ypos - distToMove;
            if (yPosRet < FP_FromInteger(mRect.h))
            {
                PathLine* pNextLine = gCollisions->NextLine(this);
                if (!pNextLine)
                {
                    return nullptr;
                }
                *pXPos = FP_FromInteger(pNextLine->mRect.x);
                *pYPos = FP_FromInteger(pNextLine->mRect.y);
                return pNextLine->MoveOnLine(pXPos, pYPos, (FP_FromInteger(mRect.h)) - yPosRet);
            }

            if (yPosRet > FP_FromInteger(mRect.y))
            {
                PathLine* pPreviousLine = gCollisions->PreviousLine(this);
                if (!pPreviousLine)
                {
                    return nullptr;
                }
                *pXPos = FP_FromInteger(pPreviousLine->mRect.w);
                *pYPos = FP_FromInteger(pPreviousLine->mRect.h);
                return pPreviousLine->MoveOnLine(pXPos, pYPos, (FP_FromInteger(mRect.y)) - yPosRet);
            }
        }
        *pYPos = yPosRet;
        return this;
    }
    else
    {
        const FP yDiff_2 = FP_Abs(FP_FromInteger(mRect.h - mRect.y));
        const FP xDiff_2 = FP_Abs(xDiff);

        FP squareRoot = {};

        if (yDiff_2 + xDiff_2 <= FP_FromInteger(180))
        {
            squareRoot = Math_SquareRoot_FP_Wrapper(
                (yDiff * yDiff) + (xDiff * xDiff));
        }
        else
        {
            squareRoot = FP_FromInteger(Math_SquareRoot_Int(
                FP_GetExponent(xDiff) * FP_GetExponent(xDiff) + FP_GetExponent(yDiff) * FP_GetExponent(yDiff)));
        }

        // Round up to 1 to prevent divide by zero
        if ((squareRoot / FP_FromInteger(1)) == FP_FromInteger(0))
        {
            squareRoot = FP_FromInteger(1);
        }

        squareRoot = FP_FromInteger(1) / squareRoot;
        xPosRet = (distToMove * (xDiff * squareRoot)) + (*pXPos);
        yPosRet = (distToMove * (yDiff * squareRoot)) + (*pYPos);
    }

    const s32 xCalc1 = ClampMinus1To1(xPosRet - FP_FromInteger(mRect.w));
    const s32 xCalc2 = ClampMinus1To1(mRect.w - mRect.x);

    if (xCalc1 == xCalc2)
    {
        PathLine* pNextLine = gCollisions->NextLine(this);
        if (!pNextLine)
        {
            return nullptr;
        }

        const FP root1 = Math_SquareRoot_FP_Wrapper(
            (FP_FromInteger(mRect.h) - ypos) * (FP_FromInteger(mRect.h) - ypos) + (FP_FromInteger(mRect.w) - xpos) * (FP_FromInteger(mRect.w) - xpos));

        const FP root2 = Math_SquareRoot_FP_Wrapper(
            ((yPosRet - ypos) * (yPosRet - ypos)) + ((xPosRet - xpos) * (xPosRet - xpos)));

        *pXPos = FP_FromInteger(pNextLine->mRect.x);
        *pYPos = FP_FromInteger(pNextLine->mRect.y);
        return pNextLine->MoveOnLine(pXPos, pYPos, root2 - root1);
    }


    const s32 yCalc1 = ClampMinus1To1(xPosRet - FP_FromInteger(mRect.x));
    const s32 yCalc2 = ClampMinus1To1(mRect.x - mRect.w);

    if (yCalc1 == yCalc2)
    {
        PathLine* pPreviousLine = gCollisions->PreviousLine(this);
        if (!pPreviousLine)
        {
            return nullptr;
        }

        const FP root1 = Math_SquareRoot_FP_Wrapper(
            (yPosRet - ypos) * (yPosRet - ypos) + (xPosRet - xpos) * (xPosRet - xpos));

        const FP root2 = Math_SquareRoot_FP_Wrapper(
            (FP_FromInteger(mRect.y) - ypos) * (FP_FromInteger(mRect.y) - ypos)
            + (FP_FromInteger(mRect.x) - xpos) * (FP_FromInteger(mRect.x) - xpos));

        *pXPos = FP_FromInteger(pPreviousLine->mRect.w);
        *pYPos = FP_FromInteger(pPreviousLine->mRect.h);
        return pPreviousLine->MoveOnLine(pXPos, pYPos, root2 - root1);
    }

    *pXPos = xPosRet;
    *pYPos = yPosRet;

    return this;
}
