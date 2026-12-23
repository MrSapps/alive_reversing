#include "SpawnDump.hpp"
#include "Animation.hpp"
#include "ObjectIds.hpp"
#include "StateHash.hpp"
#include "data_conversion/AnimConversionInfo.hpp"
#include "data_conversion/EnumSerialization.hpp"
#include "data_conversion/relive_tlvs.hpp"
#include "GameObjects/BaseAliveGameObject.hpp"
#include "nlohmann/json.hpp"
#include <algorithm>
#include <cstdio>

SpawnDump::SpawnDump(relive::Factory& factory)
    : mFactory(factory)
{
    mFactory.SetSpawnObserver(this);
}

SpawnDump::~SpawnDump()
{
    mFactory.SetSpawnObserver(nullptr);
}

void SpawnDump::SetContext(EReliveLevelIds level, s32 path, s32 camera)
{
    mLevel = nlohmann::json(level).get<std::string>();
    mPath = path;
    mCamera = camera;
}

void SpawnDump::BeforeTlvObject()
{
    mFirstNew = gBaseGameObjects->Size();
}

static f64 ToDouble(FP value)
{
    return FP_GetDouble(value);
}

void SpawnDump::AfterTlvObject(relive::Path_TLV* pTlv, const Guid& tlvInfo, relive::Factory::LoadMode loadMode)
{
    // The other modes only load resources
    if (loadMode != relive::Factory::LoadMode::ConstructObject_0)
    {
        return;
    }

    for (s32 i = mFirstNew; i < gBaseGameObjects->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (!pObj)
        {
            break;
        }

        Entry entry;
        entry.mLevel = mLevel;
        entry.mPath = mPath;
        entry.mCamera = mCamera;
        entry.mTlvId = tlvInfo.ToString();
        entry.mTlvType = nlohmann::json(pTlv->mTlvType).get<std::string>();
        entry.mTlvX = pTlv->mTopLeftX;
        entry.mTlvY = pTlv->mTopLeftY;
        entry.mTlvW = pTlv->mBottomRightX - pTlv->mTopLeftX;
        entry.mTlvH = pTlv->mBottomRightY - pTlv->mTopLeftY;
        entry.mObjectId = pObj->mBaseGameObjectId.ToString();
        entry.mClass = StateHash::ClassName(*pObj);
        entry.mObjectType = static_cast<s32>(pObj->Type());

        if (pObj->GetIsBaseAnimatedWithPhysicsObj())
        {
            auto* pAnimated = static_cast<BaseAnimatedWithPhysicsGameObject*>(pObj);
            entry.mHasPosition = true;
            entry.mX = ToDouble(pAnimated->mXPos);
            entry.mY = ToDouble(pAnimated->mYPos);
            entry.mScale = ToDouble(pAnimated->GetSpriteScale());
            Animation& anim = pAnimated->GetAnimation();
            entry.mFlipX = anim.GetFlipX();
            if (anim.mAnimRes.mId != AnimId::None)
            {
                entry.mAnim = anim.mAnimRes.mTheme.empty() ? std::string(AnimRecName(anim.mAnimRes.mId)) : anim.mAnimRes.mTheme + "/" + AnimRecName(anim.mAnimRes.mId);
            }
            if (pAnimated->GetIsBaseAliveGameObject())
            {
                entry.mOnLine = static_cast<BaseAliveGameObject*>(pAnimated)->BaseAliveGameObjectCollisionLine ? 1 : 0;
            }
        }
        mEntries.push_back(std::move(entry));
    }
}

void SpawnDump::Snapshot()
{
    for (std::size_t i = mSnapshotFrom; i < mEntries.size(); i++)
    {
        Entry& entry = mEntries[i];
        entry.mHasLater = true;
        for (s32 j = 0; j < gBaseGameObjects->Size(); j++)
        {
            BaseGameObject* pObj = gBaseGameObjects->ItemAt(j);
            if (!pObj)
            {
                break;
            }
            if (pObj->GetDead() || pObj->mBaseGameObjectId.ToString() != entry.mObjectId)
            {
                continue;
            }
            entry.mAlive = true;
            if (pObj->GetIsBaseAnimatedWithPhysicsObj())
            {
                auto* pAnimated = static_cast<BaseAnimatedWithPhysicsGameObject*>(pObj);
                entry.mLaterX = ToDouble(pAnimated->mXPos);
                entry.mLaterY = ToDouble(pAnimated->mYPos);
                if (pAnimated->GetIsBaseAliveGameObject())
                {
                    entry.mLaterOnLine = static_cast<BaseAliveGameObject*>(pAnimated)->BaseAliveGameObjectCollisionLine ? 1 : 0;
                }
            }
            break;
        }
    }
    mSnapshotFrom = mEntries.size();
}

std::string SpawnDump::Text() const
{
    std::vector<std::string> lines;
    lines.reserve(mEntries.size());
    for (const Entry& e : mEntries)
    {
        char buffer[1024];
        std::string position = "-\t-\t-\t-";
        if (e.mHasPosition)
        {
            std::snprintf(buffer, sizeof(buffer), "%.4f\t%.4f\t%.2f\t%s", e.mX, e.mY, e.mScale, e.mFlipX ? "left" : "right");
            position = buffer;
        }
        std::string later = "-\t-\t-\t-";
        if (e.mHasLater)
        {
            std::snprintf(buffer, sizeof(buffer), "%s\t%.4f\t%.4f\t%d", e.mAlive ? "alive" : "gone", e.mLaterX, e.mLaterY, e.mLaterOnLine);
            later = buffer;
        }
        std::snprintf(buffer, sizeof(buffer), "%s\t%d\t%d\t%s\t%s\t%d,%d,%d,%d\t%s\t%s\t%d\t", e.mLevel.c_str(), e.mPath, e.mCamera, e.mTlvId.c_str(), e.mTlvType.c_str(), e.mTlvX, e.mTlvY, e.mTlvW, e.mTlvH, e.mObjectId.c_str(), e.mClass.c_str(), e.mObjectType);
        lines.push_back(std::string(buffer) + position + "\t" + (e.mAnim.empty() ? "-" : e.mAnim) + "\t" + std::to_string(e.mOnLine) + "\t" + later);
    }
    std::sort(lines.begin(), lines.end());

    std::string text = "level\tpath\tcamera\ttlv_id\ttlv_type\ttlv_rect_xywh\tobject_id\tclass\ttype\tx\ty\tscale\tfacing\tanim\ton_line\tframe1\tframe1_x\tframe1_y\tframe1_on_line\n";
    for (const std::string& line : lines)
    {
        text += line;
        text += '\n';
    }
    return text;
}
