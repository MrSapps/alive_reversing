#include "MotionPreview.hpp"
#include "EditorGraphicsScene.hpp"
#include "EditorTab.hpp"
#include "Model.hpp"
#include "Selection.hpp"
#include "SelectionHandle.hpp"
#include "SpriteLoader.hpp"
#include "SpritePlacement.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>
#include <cmath>

// ---------------- the scene item ----------------

QRectF MotionPreviewItem::boundingRect() const
{
    const double pad = 80;
    const double x0 = std::min(mResult.mX0, mResult.mX1);
    const double y0 = std::min(mResult.mY0, mResult.mY1);
    return QRectF(x0 - pad, y0 - pad - 40, std::abs(mResult.mX1 - mResult.mX0) + pad * 2, std::abs(mResult.mY1 - mResult.mY0) + pad * 2 + 40);
}

void MotionPreviewItem::SetResult(const DrillPreview::Result& result, int frame, const QImage& movingImage, const QImage& parkedImage, const QRectF& spriteRect, bool flip, bool half)
{
    prepareGeometryChange();
    mResult = result;
    mFrame = frame;
    mMoving = movingImage;
    mParked = parkedImage;
    mSpriteRect = spriteRect;
    mFlip = flip;
    mHalf = half;
    update();
}

void MotionPreviewItem::SetFrame(int frame)
{
    mFrame = frame;
    update();
}

void MotionPreviewItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*)
{
    if (mResult.mSamples.empty())
    {
        return;
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    // The travel
    QPen travel(QColor(255, 140, 0), 3);
    painter->setPen(travel);
    painter->drawLine(QPointF(mResult.mX0, mResult.mY0), QPointF(mResult.mX1, mResult.mY1));

    // Tick marks every half second (15 frames) from the first stroke, along one period (or the first 3 seconds), so the speed reads off the spacing
    if (mResult.mFirstStart >= 0)
    {
        const int span = mResult.mPeriodFrames > 0 ? mResult.mPeriodFrames : 90;
        painter->setPen(QPen(QColor(255, 255, 255), 2));
        for (int frame = mResult.mFirstStart; frame < mResult.mFirstStart + span && frame <= static_cast<int>(mResult.mSamples.size()); frame += 15)
        {
            const auto& sample = mResult.mSamples[frame - 1];
            const double perp = 6;
            const bool vertical = std::abs(mResult.mY1 - mResult.mY0) > std::abs(mResult.mX1 - mResult.mX0);
            if (vertical)
            {
                painter->drawLine(QPointF(sample.mX - perp, sample.mY), QPointF(sample.mX + perp, sample.mY));
            }
            else
            {
                painter->drawLine(QPointF(sample.mX, sample.mY - perp), QPointF(sample.mX, sample.mY + perp));
            }
        }
    }

    // The drill at the frame shown
    const int index = std::min<int>(std::max(mFrame, 1), static_cast<int>(mResult.mSamples.size())) - 1;
    const auto& now = mResult.mSamples[index];
    const auto& first = mResult.mSamples.front();
    const QImage& image = now.mMoving && !mMoving.isNull() ? mMoving : mParked;
    if (!image.isNull())
    {
        const QRectF rect = mSpriteRect.translated(now.mX - first.mX, now.mY - first.mY);
        painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter->setOpacity(0.8);
        if (mFlip)
        {
            painter->translate(rect.left() + rect.right(), 0);
            painter->scale(-1, 1);
        }
        painter->drawImage(rect, image);
    }
    else
    {
        painter->setBrush(QColor(255, 255, 255, 120));
        painter->drawEllipse(QPointF(now.mX, now.mY), 6, 6);
    }
    painter->restore();
}

// ---------------- the dock ----------------

MotionPreviewPanel::MotionPreviewPanel(EditorTab* tab)
    : QDockWidget(tr("Motion preview"), tab), mTab(tab)
{
    setObjectName("motionPreviewDock");
    auto* body = new QWidget(this);
    auto* layout = new QVBoxLayout(body);
    mSummary = new QLabel(body);
    mSummary->setObjectName("motionPreviewSummary");
    mSummary->setWordWrap(true);
    mSummary->setMinimumHeight(110);
    mSummary->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    layout->addWidget(mSummary);
    auto* row = new QHBoxLayout();
    mPlay = new QPushButton(tr("Play"), body);
    mPlay->setObjectName("motionPreviewPlay");
    mPlay->setCheckable(true);
    mSlider = new QSlider(Qt::Horizontal, body);
    mSlider->setObjectName("motionPreviewSlider");
    row->addWidget(mPlay);
    row->addWidget(mSlider, 1);
    layout->addLayout(row);
    mSwitch = new QCheckBox(tr("Switch on"), body);
    mSwitch->setObjectName("motionPreviewSwitch");
    mSwitch->setToolTip(tr("The drill's switch as the preview starts. A drill that toggles its own switch writes it as it parks."));
    layout->addWidget(mSwitch);
    mPause = new QComboBox(body);
    mPause->setObjectName("motionPreviewPause");
    mPause->addItem(tr("Shortest pause"));
    mPause->addItem(tr("Longest pause"));
    mPause->setToolTip(tr("The game picks each pause at random between the minimum and maximum of the drill; the preview takes one of them"));
    layout->addWidget(mPause);
    layout->addStretch(1);
    setWidget(body);
    hide();

    mTimer.setInterval(33);
    connect(&mTimer, &QTimer::timeout, this, [this]() { Advance(); });
    connect(mPlay, &QPushButton::toggled, this, [this](bool on)
    {
        mPlay->setText(on ? tr("Pause") : tr("Play"));
        if (on)
        {
            mTimer.start();
        }
        else
        {
            mTimer.stop();
        }
    });
    connect(mSlider, &QSlider::valueChanged, this, [this](int value) { ShowFrame(value); });
    connect(mSwitch, &QCheckBox::toggled, this, [this]() { Recompute(); });
    connect(mPause, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() { Recompute(); });
}

QPointF MotionPreviewPanel::DrawnPosition() const
{
    if (mResult.mSamples.empty())
    {
        return QPointF();
    }
    const int index = std::min<int>(std::max(mFrame, 1), static_cast<int>(mResult.mSamples.size())) - 1;
    return QPointF(mResult.mSamples[index].mX, mResult.mSamples[index].mY);
}

bool MotionPreviewPanel::IsPlaying() const
{
    return mPlay->isChecked();
}

QString MotionPreviewPanel::Summary() const
{
    return mSummary->text();
}

void MotionPreviewPanel::Refresh()
{
    const MapObjectBase* object = nullptr;
    const auto& handles = mTab->GetSelection().Handles();
    if (handles.size() == 1 && handles.front().mObject)
    {
        const MapObjectBase* candidate = handles.front().mObject;
        if (candidate && candidate->mBaseTlv->mTlvType == ReliveTypes::eDrill && mTab->GetModel().Game() == GameType::eAe)
        {
            object = candidate;
        }
    }
    if (object != mObject)
    {
        mObject = object;
        mFrame = 0;
        mPlay->setChecked(false);
        mSwitch->blockSignals(true);
        mSwitch->setChecked(false);
        mSwitch->blockSignals(false);
    }
    if (!mObject)
    {
        hide();
        if (mItem)
        {
            mItem->setVisible(false);
        }
        return;
    }
    show();
    Recompute();
}

QImage MotionPreviewPanel::SpriteImage(const char* anim, double& scale) const
{
    const SpriteFrame& frame = mTab->GetSpriteContext()->LoaderFor(mTab->GetModel().Game()).Get(QStringLiteral("drill"), QString::fromLatin1(anim));
    (void)scale;
    return frame.mOk ? frame.mImage : QImage();
}

void MotionPreviewPanel::Recompute()
{
    if (!mObject)
    {
        return;
    }
    const auto& tlv = static_cast<const relive::Path_Drill&>(*mObject->mBaseTlv);
    mSwitch->setEnabled(tlv.mDrillBehavior != relive::Path_Drill::DrillBehavior::eNotInteractable);
    mResult = DrillPreview::Compute(tlv, mSwitch->isChecked() && mSwitch->isEnabled(), mPause->currentIndex() == 0 ? DrillPreview::Pause::eMinimum : DrillPreview::Pause::eMaximum);

    QString text;
    if (mResult.mPeriodFrames > 0)
    {
        text = tr("Repeats every %1 frames (%2 s): a stroke out and back takes %3 frames (%4 s), then it pauses %5 frames.")
                   .arg(mResult.mPeriodFrames)
                   .arg(mResult.mPeriodFrames / 30.0, 0, 'f', 2)
                   .arg(mResult.mStrokeFrames)
                   .arg(mResult.mStrokeFrames / 30.0, 0, 'f', 2)
                   .arg(mResult.mPauseFrames);
        if (mResult.mPauseMin != mResult.mPauseMax)
        {
            text += tr(" The game picks each pause between %1 and %2 frames at random; this is the %3.").arg(mResult.mPauseMin).arg(mResult.mPauseMax).arg(mPause->currentIndex() == 0 ? tr("shortest") : tr("longest"));
        }
        if (mResult.mWritesSwitch)
        {
            text += tr(" It sets its own switch when it parks.");
        }
    }
    else if (mResult.mFirstStart > 0)
    {
        text = tr("Makes one stroke (%1 frames) and then waits for its switch.").arg(mResult.mStrokeFrames);
    }
    else
    {
        text = mResult.mUsesSwitch ? tr("Does not move: it waits for its switch (turn Switch on to preview it).") : tr("Does not move.");
    }
    mSummary->setText(text);

    const int frames = static_cast<int>(mResult.mSamples.size());
    // The scrubber covers two periods (or the first 3 seconds when it does not repeat)
    const int span = std::min(frames, mResult.mPeriodFrames > 0 ? mResult.mPeriodFrames * 2 + mResult.mFirstStart : 90);
    mSlider->blockSignals(true);
    mSlider->setRange(1, std::max(1, span));
    mFrame = std::min(std::max(mFrame, 1), std::max(1, span));
    mSlider->setValue(mFrame);
    mSlider->blockSignals(false);

    if (!mItem)
    {
        mItem = new MotionPreviewItem();
        mItem->setZValue(1000000.0);
        mTab->GetScene().addItem(mItem);
    }
    mItem->setVisible(true);
    // The pictures: the moving and the parked drill, at the object's scale and direction
    SpriteSpec spec;
    QImage moving, parked;
    QRectF rect;
    bool flip = false;
    const bool vertical = tlv.mDrillDirection == relive::Path_Drill::DrillDirection::eDown;
    double scale = 1.0;
    moving = SpriteImage(vertical ? "Drill_Vertical_On" : "Drill_Horizontal_On", scale);
    parked = SpriteImage(vertical ? "Drill_Vertical_Off" : "Drill_Horizontal_Off", scale);
    if (!mResult.mSamples.empty())
    {
        const SpriteFrame& frameInfo = mTab->GetSpriteContext()->LoaderFor(mTab->GetModel().Game()).Get(QStringLiteral("drill"), vertical ? QStringLiteral("Drill_Vertical_Off") : QStringLiteral("Drill_Horizontal_Off"));
        spec.mObjX = mResult.mSamples.front().mX;
        spec.mObjY = mResult.mSamples.front().mY;
        spec.mScale = tlv.mScale == relive::reliveScale::eHalf ? 0.5 : 1.0;
        spec.mFlipX = tlv.mDrillDirection == relive::Path_Drill::DrillDirection::eLeft;
        flip = spec.mFlipX;
        if (frameInfo.mOk)
        {
            rect = SpritePlacement::SceneRect(spec, frameInfo, mTab->GetModel().Game());
        }
    }
    mItem->SetResult(mResult, mFrame, moving, parked, rect, flip, tlv.mScale == relive::reliveScale::eHalf);
}

void MotionPreviewPanel::Advance()
{
    const int last = mSlider->maximum();
    ShowFrame(mFrame >= last ? 1 : mFrame + 1);
    mSlider->blockSignals(true);
    mSlider->setValue(mFrame);
    mSlider->blockSignals(false);
}

void MotionPreviewPanel::ShowFrame(int frame)
{
    mFrame = frame;
    if (mItem)
    {
        mItem->SetFrame(mFrame);
    }
}
