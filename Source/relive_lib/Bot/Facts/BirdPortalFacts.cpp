#include "BirdPortalFacts.hpp"
#include "../../../AliveLibAO/BirdPortal.hpp"

namespace Bot {

std::string BirdPortalFacts::ScattersNow(const World& world, const NavGraph& nav, const NavFeature& portal)
{
    const s32 px = (portal.mX1 + portal.mX2) / 2;
    const s32 cam = nav.CameraOf(px, portal.mY2 - 5);
    const FP scale = portal.mHalf ? FP_FromDouble(0.5) : FP_FromInteger(1);
    const auto near = [&](ReliveTypes type, s32 x, s32 y, bool half)
    {
        return AO::BirdPortal::ScaresDoves(type, FP_FromInteger(std::abs(x - px)), FP_FromInteger(std::abs(y - portal.mY2)), half ? FP_FromDouble(0.5) : FP_FromInteger(1), scale);
    };
    for (const SligAt& slig : world.mSligs)
    {
        if (slig.mPossessed)
        {
            continue;
        }
        if (slig.mShooting && nav.CameraOf(slig.mX, slig.mY - 5) == cam)
        {
            return "a Slig shoots on its screen";
        }
        if (near(ReliveTypes::eSlig, slig.mX, slig.mY, slig.mHalf))
        {
            return "a Slig stands " + std::to_string(std::abs(slig.mX - px)) + " off it";
        }
    }
    for (const ScrabAt& scrab : world.mScrabs)
    {
        if (!scrab.mPossessed && near(ReliveTypes::eScrab, scrab.mX, scrab.mY, scrab.mHalf))
        {
            return "a Scrab stands " + std::to_string(std::abs(scrab.mX - px)) + " off it";
        }
    }
    for (const ParamiteAt& p : world.mParamites)
    {
        if (!p.mPossessed && !p.Hidden() && near(ReliveTypes::eParamite, p.mX, p.mY, p.mHalf))
        {
            return "a Paramite stands " + std::to_string(std::abs(p.mX - px)) + " off it";
        }
    }
    return "";
}

} // namespace Bot
