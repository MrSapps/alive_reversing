#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Sligs/TrapSlig.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../Actions/TaskHelpers.hpp"


namespace BotAe {

// AE: onto the screen of a bird portal with a flying Slig near: wait, and chant the portal open.
std::optional<TaskStep> GoToTask::WaitForAFlyingSligByTheBirdPortal(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // (AE, saving them, the Barracks' path 14, Secret 20: onto the screen of a bird portal of his own the way goes on to, from
    // another, only with no flying Slig near: one there throws at him as he goes, and the blast anywhere on the path scares
    // the portal's doves off as its screen comes up (BirdPortal: kEventShooting). The flying Slig of 1356,1373 over the
    // way down into the secret, s20/runs/pq_*; it hangs about 1295,1350 for good, s20/runs/n7s1.)
    if (bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBarracks && nav.Input().mPath == 14 && mSecretWait < 2400)
    {
        const NavNode& from = nav.Nodes()[first.mFrom];
        const NavNode& to = nav.Nodes()[first.mTo];
        bool onto = false;
        for (const s32 idx : path)
        {
            const NavEdge& e = nav.Edges()[static_cast<std::size_t>(idx)];
            if (e.mKind == EdgeKind::ePortal)
            {
                const NavNode& at = nav.Nodes()[e.mFrom];
                const s32 cam = nav.CameraOf(at.mX, at.mY - 5);
                onto = onto || (nav.CameraOf(to.mX, to.mY - 5) == cam && nav.CameraOf(from.mX, from.mY - 5) != cam);
            }
        }
        // (one that never leaves that screen, as that one: until it has its back to him, a way off. It throws at what is in
        // front of it.)
        bool near = false;
        for (const FlierAt& f : onto ? bot.GetWorld().mFliers : std::vector<FlierAt>{})
        {
            const bool facing = f.mFacingLeft ? f.mX > from.mX : f.mX < from.mX;
            near = near || (f.mHalf == from.mHalf && std::abs(f.mX - from.mX) <= 400 && std::abs(f.mY - from.mY) <= 300 && (facing || std::abs(f.mX - from.mX) < 120));
        }
        if (near)
        {
            if (mSecretWait == 0)
            {
                bot.Log("a flying Slig near the way down onto the screen of the bird portal: waited for it to have its back to him");
            }
            mSecretWait += 2;
            mSteps--;
            return TaskStep::Do(Prim::Wait(2));
        }
        // (and once on its screen, chanted open at once from where he is, before a blast scares its doves off: on the way
        // down to the cells it is chanted from, it was gone each time, s20/runs/n8s1. From the ledge of 1437,1660 the chant
        // opens it, s20/runs/ch_*.)
        const s32 here = nav.CameraOf(abe.mX, abe.mY - 5);
        for (const s32 idx : mSecretChants < 40 && (mSecretChants > 0 || (abe.Settled() && abe.mMove == Move::eIdle)) && !ClawScattersThrowables(bot.GetWorld(), nav, abe) ? path : std::vector<s32>{})
        {
            const NavEdge& e = nav.Edges()[static_cast<std::size_t>(idx)];
            if (e.mKind != EdgeKind::ePortal || e.mFeature < 0)
            {
                continue;
            }
            const NavFeature& portal = nav.Input().mFeatures[static_cast<std::size_t>(e.mFeature)];
            const s32 px = (portal.mX1 + portal.mX2) / 2;
            bool open = false;
            for (const RockAt& at : bot.GetWorld().mPortalsOpen)
            {
                open = open || (std::abs(at.mX - px) <= 40 && std::abs(at.mY - portal.mY2) <= 120);
            }
            if (!open && idx != path[0] && nav.CameraOf(px, portal.mY2 - 5) == here && std::abs(abe.mX - px) >= 75 + 25)
            {
                if (mSecretChants++ == 0)
                {
                    bot.Log("on the screen of the bird portal at " + std::to_string(px) + ": chanted open from here");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(20, Btn::eChant));
            }
            break;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
