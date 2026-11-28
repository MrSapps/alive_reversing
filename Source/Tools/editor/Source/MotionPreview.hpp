#pragma once

#include "DrillPreview.hpp"
#include <QDockWidget>
#include <QGraphicsItem>
#include <QTimer>
#include <memory>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
class EditorTab;
class MapObjectBase;
class SpriteContext;

// The motion preview of the selected drill, as view state: nothing in the model changes and there is no undo entry. A dock with the numbers (period in frames and seconds), play / pause, a scrubber
// over the first cycles, the switch to preview with and the pause to take, and a scene item that draws the drill's travel, tick marks every half second, and the drill itself at the frame shown.
// It follows the selection and every change of the object (a property, a drag, undo).
class MotionPreviewItem final : public QGraphicsItem
{
public:
    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;
    void SetResult(const DrillPreview::Result& result, int frame, const QImage& movingImage, const QImage& parkedImage, const QRectF& spriteRect, bool flip, bool half);
    void SetFrame(int frame);

private:
    DrillPreview::Result mResult;
    int mFrame = 0;
    QImage mMoving;
    QImage mParked;
    // The sprite's rectangle for the drill at its first sample, to be moved by the sample's offset from it
    QRectF mSpriteRect;
    bool mFlip = false;
    bool mHalf = false;
};

class MotionPreviewPanel final : public QDockWidget
{
    Q_OBJECT

public:
    MotionPreviewPanel(EditorTab* tab);

    // The selection or the object changed: preview the drill (or hide when it is not a single drill)
    void Refresh();
    // For tests and automation: what the preview says now
    const DrillPreview::Result& CurrentResult() const
    {
        return mResult;
    }
    bool IsPreviewing() const
    {
        return mObject != nullptr;
    }
    QString Summary() const;
    int CurrentFrame() const
    {
        return mFrame;
    }
    // Where the drill is drawn at the frame shown (scene units), and whether play is on
    QPointF DrawnPosition() const;
    bool IsPlaying() const;

private:
    void Recompute();
    void Advance();
    void ShowFrame(int frame);
    QImage SpriteImage(const char* anim, double& scale) const;

    EditorTab* mTab = nullptr;
    const MapObjectBase* mObject = nullptr;
    DrillPreview::Result mResult;
    int mFrame = 0;
    QLabel* mSummary = nullptr;
    QPushButton* mPlay = nullptr;
    QSlider* mSlider = nullptr;
    QCheckBox* mSwitch = nullptr;
    QComboBox* mPause = nullptr;
    QTimer mTimer;
    MotionPreviewItem* mItem = nullptr;
};
