#include "FixedPoint.hpp"
#include <limits>

// The game's fixed point multiply and divide (16.16), moved here from AliveLibAE/Math.cpp so that code the editor shares with the game (compiled into the editor glue) can use the FP operators.
// The bodies are unchanged.

u32 Math_FixedPoint_Multiply(s32 op1, s32 op2)
{
    u32 op1a;   // ecx
    u32 op2a;   // esi
    s32 result; // eax

    op1a = op1;
    if (op1 < 0)
        op1a = -op1;
    op2a = op2;
    if (op2 < 0)
        op2a = -op2;
    result = op2a * (op1a >> 16)
           + (u16) op1a * (op2a >> 16)
           + ((u16) op1a * (u32)(u16) op2a >> 16);
    if ((op1 < 0) != (op2 < 0))
        result = -result;
    return result;
}

u32 Math_FixedPoint_Divide(s32 op1, s32 op2)
{
    s32 op1a;   // ebx
    u32 op1b;   // edi
    u32 op2a;   // ecx
    u32 v5;     // esi
    s32 v6;     // edi
    s32 result; // eax

    op1a = op1;
    op1b = op1;
    if (op1 < 0 && op1 != std::numeric_limits<s32>::min())
    {
        op1b = static_cast<u32>(-op1);
    }
    op2a = op2;
    if (op2 < 0 && op2 != std::numeric_limits<s32>::min())
    {
        op2a = static_cast<u32>(-op2);
    }
    v5 = op1b % op2a;
    v6 = op1b / op2a << 16;
    if (op2a >= 0x1000000)
    {
        result = v5 % (op2a >> 8) / (op2a >> 16) + v6 + (v5 / (op2a >> 8) << 8);
        op1a = op1;
    }
    else
    {
        result = ((v5 << 8) % op2a << 8) / op2a + v6 + ((v5 << 8) / op2a << 8);
    }
    if ((op1a < 0) != (op2 < 0))
        result = -result;
    return result;
}
