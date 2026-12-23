#include "../GameViewHelpers.hpp"

namespace BotAe {

// AO: a Slig the map marks as made but with none of its kind about is dead, and gone.
void GameView::ReadAoSligsWhoseMarkSaysTheyAreGone(Reading& reading)
{
    World& world = reading.mWorld;
    const bool isAe = reading.mGameIsAe;

    // (AO: and one whose TLV is left marked made with no Slig of it about: dead, its destructor having marked the TLV of the
    // Slig next to it. The Rupture Farms return's path 16: the Sligs of 2402..2426 and 2426..2450 share the corner 2426,292;
    // #2001's death marked #2000's TLV, its own stayed "made", and it was taken to stand where the map starts it, facing the
    // way down off 2538,213: "Sligs that never turn: #2001", and its take-over planned again and again, "never his".)
    if (!isAe)
    {
        std::vector<Guid> about;
        for (s32 i = 0; i < gBaseAliveGameObjects->Size(); i++)
        {
            BaseAliveGameObject* pObj = gBaseAliveGameObjects->ItemAt(i);
            const AO::Slig* pAoSlig = pObj && pObj->Type() == ReliveTypes::eSlig ? static_cast<const AO::Slig*>(pObj) : nullptr;
            if (pAoSlig)
            {
                about.push_back(pAoSlig->field_174_tlv ? pAoSlig->field_174_tlv->mId : pAoSlig->field_134_tlvInfo);
            }
        }
        for (std::size_t k = 0; k < world.mEntities.size(); k++)
        {
            const relive::Path_TLV* pTlv = static_cast<const relive::Path_TLV*>(world.mTlvs[k]);
            Entity& e = world.mEntities[k];
            if (e.mKind == EntityKind::eSlig && !e.mLive && pTlv->mTlvType == ReliveTypes::eSlig &&
                AoSligTlvSpent(pTlv->mTlvFlags.Get(relive::eBit1_Created), pTlv->mTlvFlags.Get(relive::eBit2_Destroyed),
                               std::find(about.begin(), about.end(), pTlv->mId) != about.end()))
            {
                e.mGone = true;
            }
        }
    }
}

} // namespace BotAe
