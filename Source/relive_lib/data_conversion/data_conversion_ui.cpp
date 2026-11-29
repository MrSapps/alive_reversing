#include "data_conversion_ui.hpp"
#include "Primitives.hpp"
#include "data_conversion.hpp"
#include <functional>
#include <chrono>
#include <algorithm>
#include <cstdio>
#include "Sys.hpp"
#include "../../AliveLibAE/Resources.hpp"
#include "../../AliveLibAE/Map.hpp"
#include "../../AliveLibAE/PsxRender.hpp"
#include "GameObjects/BaseAnimatedWithPhysicsGameObject.hpp"
#include "AnimationConverter.hpp"
#include "SpritePageWriter.hpp"
#include "Renderer/IRenderer.hpp"

DataConversionUI::DataConversionUI(GameType gameType, ResourceManager& resMan, BaseMap& map, bool encodeWebm, u32 spritePageSizeOverride)
    : BaseGameObject(FALSE, 0, resMan, map)
    , mGameType(gameType)
    // -sprite_page_size says it where the GPU would
    , mSpritePageSize(spritePageSizeOverride ? spritePageSizeOverride : DataConversion::DataVersions::SpritePageSizeFor(IRenderer::GetRenderer() ? IRenderer::GetRenderer()->MaxTextureSize() : 0))
    , mEncodeWebm(encodeWebm)
    , mDataConversion(std::make_unique<DataConversion>())
{
    if (!resMan.ModPath().empty())
    {
        mModLayers = resMan.SearchPaths();
    }

    mPoly.SetXYWH(0, 0, 640, 240);
    mPoly.SetRGB0(255, 0, 0);
    mPoly.SetRGB1(0, 255, 255);
    mPoly.SetRGB2(0, 0, 255);
    mPoly.SetRGB3(255, 0, 255);

    // mProgressBar itself is constructed via its default member initializer (see the header) -
    // nothing to set up here.

    mFontContext.LoadFontType(FontType::Debug, mResMan);

    PalResource palRes;
    // 2048 (was 512): VRender now draws the status message plus up to 12 activity-list lines
    // every frame (mFntPolyArray is a single shared, fixed-size array all of that frame's
    // DrawString calls write into via an accumulating offset - see VRender) - 512 was already
    // tight for just the status line at longer path/animation names, let alone 12 more lines.
    mFont.Load(2048,  palRes, &mFontContext);
    

    /*
    BaseAnimatedWithPhysicsGameObject::MakeArray();
    gBaseGameObjects = relive_new DynamicArrayT<BaseGameObject>(90);
    BaseAnimatedWithPhysicsGameObject::MakeArray(); // Makes drawables
    AnimationBase::CreateAnimationArray();
    CamResource nullCamRes;
    gScreenManager = relive_new ScreenManager(nullCamRes, &mMap.mCameraOffset);

    mLcdScreenParams.mTopLeftX = 100;
    mLcdScreenParams.mBottomRightX = 300;
    mLcdScreenParams.mBottomRightY = 40;
    mLcdScreenParams.mMessageId1 = 3;
    mLcdScreenParams.mMessageId2 = 4;
    Guid g;
    mLcd = std::make_unique<LCDScreen>(&mLcdScreenParams, g);

    mLcdStatusBoardParams.mTopLeftX = 50;
    mLcdStatusBoardParams.mTopLeftY = 110;
    mLcdStatusBoardParams.mNumberOfMuds = 123;
    mLcdStatusBoard = std::make_unique<LCDStatusBoard>(&mLcdStatusBoardParams, g);
    */
}

DataConversionUI::~DataConversionUI()
{
    TRACE_ENTRYEXIT;
    if (mThread && mThread->joinable())
    {
        mThread->join();
    }
}

void DataConversionUI::RequestCancel()
{
    mDataConversion->RequestCancel();
}

bool DataConversionUI::AsyncTasksInProgress() const
{
    return mDataConversion->AsyncTasksInProgress();
}

void DataConversionUI::ThreadFunc()
{
    TRACE_ENTRYEXIT;

    mDataConversion->ConvertAll(mGameType, mSpritePageSize, mModLayers, mEncodeWebm);

    mDone = true;
}

void DataConversionUI::VUpdate()
{
    if (!mThread)
    {
        mThread = std::make_unique<std::thread>(std::bind(&DataConversionUI::ThreadFunc, this));
    }

    if (mDone)
    {
        SetDead(true);
    }

    mPoly.SetRGB0(0, 0, 0);
    mPoly.SetRGB1(0, 0, 0);
    mPoly.SetRGB2(0, 0, 0);
    mPoly.SetRGB3(0, 0, 0);

    //mLcdStatusBoard->VUpdate();
    //mLcd->VUpdate();

    mLastSnapshot = mDataConversion->ProgressSnapshot();
    const s32 roundedPercent = static_cast<s32>(mLastSnapshot.mOverallPercent * 100.0f + 0.5f);

    mProgressBar.SetPercent(mLastSnapshot.mOverallPercent);

    // Pad to a fixed width so trailing text doesn't shift left/right as the "..." ellipsis
    // animates.
    std::string dotsPadded = mDots;
    dotsPadded.resize(3, ' ');

    const u32 nowTicks = SYS_GetTicks();
    mEtaEstimator.Update(nowTicks, mLastSnapshot.mTotalCompleted, mLastSnapshot.mTotalItems);

    mCurMessage = "Data conversion in progress" + dotsPadded + " "
        + std::to_string(mLastSnapshot.mTotalCompleted) + "/" + std::to_string(mLastSnapshot.mTotalItems)
        + " ETA " + mEtaEstimator.EtaString();
    mTimer++;

    // Cheap sanity-check log for headless/log-based debugging - only fires when the (whole
    // number, to avoid log spam) percentage actually changes, not every frame.
    if (roundedPercent != mLastLoggedPercent)
    {
        LOG_INFO("DataConversion progress: %d%% (%s)", roundedPercent, mCurMessage.c_str());
        mLastLoggedPercent = roundedPercent;
    }

    if (mTimer > 5)
    {
        mTimer = 0;

        mDots += ".";
        
        if (mDots.length() > 3)
        {
            mDots.clear();
        }
    }
}

void DataConversionUI::VRender(OrderingTable& ot)
{
    //mLcdStatusBoard->VRender(ot);
    //mLcd->VRender(ot);

    gFontDrawScreenSpace = true;

    // polyOffset must track the NEW absolute offset AliveFont::DrawString returns (polyOffset +
    // however many characters it actually rendered) - NOT be added on top of via +=, since the
    // return value already includes the incoming polyOffset. Using += here double-counted it
    // every call (new = old + (old + rendered) = 2*old + rendered), so polyOffset shot up
    // exponentially across just a handful of calls (confirmed live: 43 -> 104 -> 228 -> 478 ->
    // 976 -> 1983 -> 3984 in one frame) instead of the ~13-line status+list actually needing well
    // under a hundred. That's also what was silently corrupting mFntPolyArray past its end before
    // the bounds check below existed - every character in a frame's later DrawString calls was
    // written far outside the array. DebugFont::PSX_DrawDebugTextBuffers (PsxDisplay.cpp) has the
    // same += pattern - harmless there so far only because it's never given a large starting
    // polyOffset, but it's the same latent bug.
    s32 polyOffset = 0;
    polyOffset = mFont.DrawString(ot, mCurMessage.c_str(), 20, (240) - 15, relive::TBlendModes::eBlend_0, 0, 0, Layer::eLayer_0, 127, 127, 127, polyOffset, FP_FromInteger(1), 640, 0);

    // Activity list: in-progress items first (warmer color - these are the long-running ones,
    // cameras/fmvs, that can otherwise sit unchanged for a while), then most-recently-finished
    // items (paths/animations/etc fly past quickly early on, settling into "converting: X.webm"
    // entries once only fmvs are left) - drawn oldest-of-the-shown-window at the top, newest at
    // the bottom, so new completions append below rather than pushing everything down from the
    // top. Sized to fill the space between the status line and the progress bar (y=20..~195,
    // border top at 206) rather than an arbitrary small count.
    s16 listY = 20;
    constexpr s16 kLineHeight = 10;
    constexpr s16 kMaxListLines = 17;
    constexpr size_t kMaxLineChars = 70;
    s32 linesDrawn = 0;

    // Keeps each line's contribution to this frame's shared mFntPolyArray budget bounded and
    // predictable, on top of DrawString's own out-of-bounds guard - belt and suspenders.
    const auto truncate = [](const std::string& s) -> std::string
    {
        if (s.size() <= kMaxLineChars)
        {
            return s;
        }
        std::string truncated;
        truncated.reserve(kMaxLineChars);
        truncated.append(s, 0, kMaxLineChars - 3).append("...");
        return truncated;
    };

    for (const InProgressItem& inProgress : mLastSnapshot.mInProgressItems)
    {
        if (linesDrawn >= kMaxListLines)
        {
            break;
        }

        std::string label = inProgress.mName;
        if (inProgress.mTotal > 0)
        {
            // Sub-progress within this one item (currently just fmvs, by frame) - a single fmv
            // can itself take long enough that its name just sitting there looks stalled.
            const float itemPercent = (100.0f * static_cast<float>(inProgress.mCurrent)) / static_cast<float>(inProgress.mTotal);
            char itemProgressBuf[48];
            snprintf(itemProgressBuf, sizeof(itemProgressBuf), " (%u/%u %.1f%%)", inProgress.mCurrent, inProgress.mTotal, static_cast<double>(itemPercent));
            label += itemProgressBuf;
        }

        const std::string line = "> " + truncate(label);
        polyOffset = mFont.DrawString(ot, line.c_str(), 20, listY, relive::TBlendModes::eBlend_0, 0, 0, Layer::eLayer_0, 255, 200, 100, polyOffset, FP_FromInteger(1), 640, 0);
        listY += kLineHeight;
        linesDrawn++;
    }

    // mRecentItems is most-recent-first (see ConversionProgress::ReportItemFinished) - walk
    // backwards through the slice we're about to show so the oldest of that slice draws first
    // (top) and the newest draws last (bottom).
    const size_t recentBudget = (linesDrawn < kMaxListLines) ? static_cast<size_t>(kMaxListLines - linesDrawn) : 0;
    const size_t recentToShow = std::min(recentBudget, mLastSnapshot.mRecentItems.size());
    for (size_t i = 0; i < recentToShow; i++)
    {
        const std::string recent = truncate(mLastSnapshot.mRecentItems[recentToShow - 1 - i]);
        polyOffset = mFont.DrawString(ot, recent.c_str(), 20, listY, relive::TBlendModes::eBlend_0, 0, 0, Layer::eLayer_0, 150, 150, 150, polyOffset, FP_FromInteger(1), 640, 0);
        listY += kLineHeight;
        linesDrawn++;
    }

    // ProgressBar::Draw adds its own polys (fill/track/border) via ot.Add() too - since
    // OrderingTable::Add prepends and DrawOTag() draws head-first, whatever's Add()'ed first ends
    // up drawn last (on top). Calling this before ot.Add(&mPoly) below is what keeps the bar
    // visible on top of the background instead of getting painted over by it.
    polyOffset = mProgressBar.Draw(ot, mFont, polyOffset);

    ot.Add(Layer::eLayer_0, &mPoly);

    gFontDrawScreenSpace = false;
}

void DataConversionUI::RenderBackground(OrderingTable& ot)
{
    ot.Add(Layer::eLayer_0, &mPoly);
}

bool DataConversionUI::ConversionRequired()
{
    DataConversion dataConversion;
    DataConversion::DataVersions zeroVersions;
    zeroVersions.mWantedSpritePageSize = mSpritePageSize;
    const bool gameRequired = mGameType == GameType::eAe
        ? dataConversion.DataVersionAE(mSpritePageSize).value_or(zeroVersions).AnyConversionRequired()
        : dataConversion.DataVersionAO(mSpritePageSize).value_or(zeroVersions).AnyConversionRequired();

    // The mod's sprite pages are out of date, or the mod's sheets changed
    return gameRequired || (!mModLayers.empty() && SpritePageWriter::PagesStale(mModLayers, mSpritePageSize));
}
