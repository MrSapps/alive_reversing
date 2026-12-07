#include "PulleyPairs.hpp"
#include "Model.hpp"
#include "../../relive_lib/FixedPoint.hpp"
#include "../../relive_lib/data_conversion/relive_tlvs.hpp"

PulleyPairs PulleyPairs::Build(const Model& model)
{
    PulleyPairs out;
    const s32 gridW = static_cast<s32>(model.CameraGridWidth());
    const s32 gridH = static_cast<s32>(model.CameraGridHeight());
    if (gridW <= 0 || gridH <= 0)
    {
        return out;
    }
    std::vector<const MapObjectBase*> pulleys;
    std::vector<const MapObjectBase*> lifts;
    for (const auto& camera : model.GetCameras())
    {
        for (const auto& object : camera->mMapObjects)
        {
            if (object->mBaseTlv->mTlvType == ReliveTypes::ePulley)
            {
                pulleys.push_back(object.get());
                out.mPulleys[object.get()];
            }
            else if (object->mBaseTlv->mTlvType == ReliveTypes::eLiftPoint)
            {
                lifts.push_back(object.get());
            }
        }
    }
    const Placement::Game game = model.Game() == GameType::eAo ? Placement::Game::eAo : Placement::Game::eAe;
    for (const MapObjectBase* lift : lifts)
    {
        DisplayPlacement::Spot spot = model.DisplaySpot(*lift);
        if (spot.mOutcome != DisplayPlacement::Outcome::eAt && spot.mOutcome != DisplayPlacement::Outcome::eNoHit)
        {
            // where the game puts the lift is not known (the display rule has no answer): the middle of its rectangle and its top, which is what the rule starts from
            spot.mXRaw = FP_FromInteger(lift->mBaseTlv->mTopLeftX + static_cast<int>(lift->mBaseTlv->mBottomRightX) / 2).fpValue;
            spot.mYRaw = FP_FromInteger(lift->mBaseTlv->mTopLeftY).fpValue;
        }
        const auto& tlv = static_cast<const relive::Path_LiftPoint&>(*lift->mBaseTlv);
        const bool half = tlv.mScale == relive::reliveScale::eHalf;
        const s32 liftColumn = static_cast<s32>(spot.X()) / gridW;
        const s32 liftRow = static_cast<s32>(spot.Y()) / gridH;
        // the pulleys of the lift's column of cameras
        std::vector<PulleyInit::Candidate> candidates;
        std::vector<const MapObjectBase*> owners;
        for (const MapObjectBase* pulley : pulleys)
        {
            const s32 px = pulley->mBaseTlv->mTopLeftX;
            const s32 py = pulley->mBaseTlv->mTopLeftY;
            if (px / gridW == liftColumn)
            {
                candidates.push_back({px, py, py / gridH});
                owners.push_back(pulley);
            }
        }
        LiftEnd end;
        end.mPulleysInColumn = !candidates.empty();
        // the platform's line: the lift TLV's own rectangle (right for a start point; a lift made by another TLV of its column has that TLV's, which is the same width in the data)
        end.mFound = PulleyInit::Find(game, spot.mXRaw, half, lift->mBaseTlv->mTopLeftX, lift->mBaseTlv->mTopLeftX + lift->mBaseTlv->mBottomRightX /* the editor keeps the size there */, liftRow, candidates);
        end.mHasPulley = end.mFound.mFound;
        if (end.mHasPulley)
        {
            end.mPulley = owners[static_cast<size_t>(end.mFound.mIndex)];
            out.mPulleys[end.mPulley].push_back(lift);
        }
        end.mRopes = PulleyInit::RopesAtRest(spot.mXRaw, half, static_cast<s32>(spot.Y()), end.mHasPulley, end.mHasPulley ? end.mFound.mWheelY : 0);
        out.mLifts[lift] = end;
    }
    return out;
}
