#pragma once

#include "../GameObjects/BaseGameObject.hpp"
#include "../Primitives.hpp"
#include "../../relive_lib/Font.hpp"
#include "../../AliveLibAE/LCDScreen.hpp"
#include "../../AliveLibAE/LCDStatusBoard.hpp"
#include "GameType.hpp"
#include "data_conversion.hpp"
#include "ProgressBar.hpp"
#include "EtaEstimator.hpp"
#include <thread>
#include <atomic>

class DataConversionUI final : public BaseGameObject
{
public:
    explicit DataConversionUI(GameType gameType, ResourceManager& resMan, BaseMap& map, bool encodeWebm, u32 spritePageSizeOverride = 0);
    ~DataConversionUI();

    void VUpdate() override;

    void VRender(OrderingTable& ot) override;

    bool ConversionRequired();

    // Only the black background: the last frame of the conversion, so what comes next (the game
    // loading, with its loading icon) isn't drawn over the finished progress screen
    void RenderBackground(OrderingTable& ot);

    // Lets Engine::Run() (the only thing that owns a DataConversionUI, and so the only thing
    // that can reach one to begin with - deliberately not exposed any more broadly than that,
    // e.g. via a global) request cancellation of any FMV conversion job still running in the
    // background if the user quits while dcu.GetDead() hasn't fired yet, and wait for that to
    // actually happen before exiting for real. See ThreadPool::RequestCancel and
    // FmvConv::Convert's periodic IsCancelRequested() check.
    void RequestCancel();
    [[nodiscard]] bool AsyncTasksInProgress() const;

private:
    void ThreadFunc();

    GameType mGameType = GameType::eAe;
    // The data directories of the active mod and the games', empty if there is no mod
    std::vector<std::string> mModLayers;
    // The size of the sprite pages the GPU takes
    u32 mSpritePageSize = 0;
    bool mEncodeWebm = false;
    Poly_G4 mPoly;
    // y=208 leaves the bar's border enough clearance from the activity list text drawn just
    // above it. height=12 (taller than the 8px-tall percentage text drawn inside it) gives that
    // text its own margin above/below within the track, so the border ring can stay a thin,
    // uniform 2px without sitting right against the text.
    ProgressBar mProgressBar{20, 208, 600, 12};
    std::unique_ptr<std::thread> mThread;
    std::atomic<bool> mDone{false};
    std::unique_ptr<DataConversion> mDataConversion;

    FontContext mFontContext;
    AliveFont mFont;

    u32 mTimer = 0;
    std::string mCurMessage;
    std::string mDots;
    ConversionProgress::Snapshot mLastSnapshot;
    s32 mLastLoggedPercent = -1;

    EtaEstimator mEtaEstimator;
    /*
    relive::Path_LCDScreen mLcdScreenParams = {};
    std::unique_ptr<LCDScreen> mLcd;

    relive::Path_LCDStatusBoard mLcdStatusBoardParams = {};
    std::unique_ptr<LCDStatusBoard> mLcdStatusBoard;
    */
};
