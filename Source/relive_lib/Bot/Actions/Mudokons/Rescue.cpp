#include <cmath>
#include "../TaskBase.hpp"
#include "Rescue.hpp"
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

namespace Bot {
bool RescueTask::WaitForFliers(Bot& bot, s32 x1, s32 x2, s32 y, const char* what)
{
    {
        return false;
    }
}

bool RescueTask::FlierOverLead(const std::vector<FlierAt>& fliers, s32 x1, s32 x2, s32 y)
{
    for (const FlierAt& f : fliers)
    {
        if (f.mX >= std::min(x1, x2) - 250 && f.mX <= std::max(x1, x2) + 250 && std::abs(f.mY - y) <= 300)
        {
            return true;
        }
    }
    return false;
}

} // namespace Bot
