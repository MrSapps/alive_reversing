#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
#include "../../Use/Use.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Leading.hpp"

namespace BotAe {

// AE: its doves waiting for the chant fly off with him within 75 of them: led to its floor no nearer than that, and
// chanted for from there.
std::optional<TaskStep> RescueTask::ChantFromOutOfReachOfItsDoves(Rescuing& r, Leading& leading)
{
    Bot& bot = r.mBot;
    const World& world = *r.mWorld;
    const Entity*& portal = r.mPortal;
    const s32& node = leading.mNode;

    // (AE, saving Mudokons: its doves waiting for the chant, which fly off with him within 75 of them: led to its floor
    // no nearer than that, and chanted for from there. Necrum's path 2, Secret 11: "move to the right of the drill and
    // chant from there to open the portal and get your friends out". Not in a secret past a Scrab, Bot::InScrabSecret:
    // in the Mudanchee vault's path 2, Secret 15, led to 212,1140 the Mudokon was then on a floor he couldn't chant
    // it through from.)
    if (bot.IsAe() && bot.SavesMudokons() && !bot.InScrabSecret())
    {
        const NavNode& use = bot.Nav().Nodes()[node];
        const s32 scale = use.mHalf ? 2 : 1;
        s32 dovesX = 0;
        bool doves = false;
        for (const RockAt& at : world.mPortalsIdle)
        {
            if (at.mHalf == use.mHalf && std::abs(at.mX - portal->CentreX()) <= 40 && std::abs(at.mY - use.mY) * scale < 30)
            {
                doves = true;
                dovesX = at.mX;
            }
        }
        if (mPortalLogs++ < 3)
        {
            std::string seen;
            for (const RockAt& at : world.mPortalsIdle)
            {
                seen += " " + std::to_string(at.mX) + "," + std::to_string(at.mY) + (at.mHalf ? "h" : "f");
            }
            bot.Log("(portal at " + std::to_string(portal->CentreX()) + "," + std::to_string(portal->mY2) + (portal->mHalf ? "h" : "f") + ", used from " + std::to_string(use.mX) + "," + std::to_string(use.mY) + ", doves waiting:" + seen + ")");
        }
        if (doves && std::abs(use.mX - dovesX) * scale < 75)
        {
            const NavGraph* g = &bot.Nav();
            const s32 line = use.mLine;
            const s32 cam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
            bot.Log("leading Mudokon#" + std::to_string(mMud) + " to its portal's floor, out of reach of its doves at " + std::to_string(dovesX));
            // (or level with it on the floor next to it, as Bonewerkz' path 3, whose Shrykull portal of 1986,380 has the
            // lift of 1931..1962 on its left and the floor of 1890..1927 past that, the only cells out of reach on
            // that side)
            const s32 useY = use.mY;
            const auto out = [g, cam, dovesX, scale](const NavNode& at)
            {
                const s32 off = std::abs(at.mX - dovesX) * scale;
                return g->CameraOf(at.mX, at.mY - 5) == cam && !at.mHazard && at.mSweep < 0 && off >= 75 && off <= 200;
            };
            bool onLine = false;
            for (const NavNode& at : g->Nodes())
            {
                onLine = onLine || (at.mLine == line && out(at));
            }
            mGo = std::make_unique<GoToTask>("lead to the portal's floor", [g, line, useY, out, onLine](s32 n)
                                             {
                                                 const NavNode& at = g->Nodes()[n];
                                                 return (at.mLine == line || (!onLine && std::abs(at.mY - useY) <= 5 && at.mTrapDoor < 0)) && out(at);
                                             });
            mGo->SetLeading(true);
            return Next(bot, "");
        }
    }
    return std::nullopt;
}

} // namespace BotAe
