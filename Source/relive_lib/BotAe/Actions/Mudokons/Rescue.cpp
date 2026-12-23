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

namespace BotAe {

s32 RescueTask::RoundGap(Bot& bot, s32 x1, s32 x2, s32 y)
{
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    std::vector<std::vector<FlierFlight::FoePose>> rounds;
    for (const FlierAt& f : world.mFliers)
    {
        std::vector<FlierFlight::FoePose> poses;
        const s32 speed = static_cast<s32>(std::lround(std::sqrt(static_cast<double>(f.mVelX) * f.mVelX + static_cast<double>(f.mVelY) * f.mVelY) / 256.0));
        if (f.mBrain != FlierBrain::eRound || !FlierFlight::FoeRound(nav.Input().mLines, f.mX, f.mY, f.mVelX, f.mVelY, f.mFacingLeft, std::max(6, speed), 900, poses))
        {
            return -2;
        }
        rounds.push_back(poses);
    }
    if (rounds.empty())
    {
        return 0;
    }
    const auto camOf = [&nav](s32 x, s32 y2)
    {
        return nav.CameraOf(x, y2);
    };
    // (walking at about 2.8 a frame: 2.5 for the ones that lag)
    return FlierFlight::CrossingDelay(nav.Input().mLines, rounds, x1, x2, y, 250, 10, 300, camOf);
}

bool RescueTask::WaitForFliers(Bot& bot, s32 x1, s32 x2, s32 y, const char* what)
{
    if (!bot.IsAe() || !bot.SavesMudokons() || mFlierWaits >= 400 || bot.GetWorld().mFliers.empty())
    {
        return false;
    }
    const s32 gap = RoundGap(bot, x1, x2, y);
    // (the round is a clock only while no flying Slig has seen him: one that has is not on its round, and the presence of any over the way
    // is waited for as before; a gap of the round only adds to that)
    bool wait = FlierOverLead(bot.GetWorld().mFliers, x1, x2, y) || gap > 0;
    if (gap == -1 && !mGapSaid)
    {
        mGapSaid = true;
        bot.Log(std::string("the flying Slig's round has no gap long enough for ") + what + " from " + std::to_string(x1) + " to " + std::to_string(x2) + ": gone as it is");
    }
    if (wait && mFlierWaits == 0)
    {
        bot.Log(std::string("a flying Slig sees ") + what + " from " + std::to_string(x1) + " to " + std::to_string(x2) + (gap > 0 ? " now: waiting " + std::to_string(gap) + " frames for a gap in its round" : std::string(" now: waiting until it is gone")));
    }
    if (wait)
    {
        mFlierWaits += 10;
    }
    return wait;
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

} // namespace BotAe
