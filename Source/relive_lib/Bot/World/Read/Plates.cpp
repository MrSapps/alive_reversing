#include "../GameViewHelpers.hpp"
#include "../../../../AliveLibAE/FootSwitch.hpp"

namespace Bot {

// The level's rectangle says where a plate goes; who stands on it the plate asks with its own box, that of its picture
void GameView::GiveThePlatesTheirOwnBoxes(NavInput& in, BinaryPath& path, ResourceManager& resMan)
{
    for (auto& camera : path.GetCameras())
    {
        for (auto& tlv : camera->mTlvs.mTlvs)
        {
            const auto isIt = [&tlv](const NavFeature& f) { return f.mKind == FeatureKind::ePlate && f.mGuid == tlv->mId; };
            const auto plate = std::find_if(in.mFeatures.begin(), in.mFeatures.end(), isIt);
            if (tlv->mTlvType == ReliveTypes::eFootSwitch && plate != in.mFeatures.end())
            {
                const PSX_RECT box = ::FootSwitch::PlateOf(static_cast<const relive::Path_FootSwitch&>(*tlv), resMan);
                plate->mX1 = box.x;
                plate->mY1 = box.y;
                plate->mX2 = box.w;
                plate->mY2 = box.h;
            }
        }
    }
}

} // namespace Bot
