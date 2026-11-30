#include "CameraGraphicsItem.hpp"
#include <QFileInfo>
#include <algorithm>
#include <QPen>
#include <QPainter>
#include <QTextStream>
#include <QFile>
#include <QDebug>
#include "Model.hpp"
#include "IGraphicsItem.hpp"

CameraGraphicsItem::CameraGraphicsItem(EditorCamera* pCamera, int xpos, int ypos, int width, int height, int transparency)
    : QGraphicsRectItem(xpos, ypos, width, height), mCamera(pCamera)
{
    QPen pen;
    pen.setWidth(2);
    pen.setCosmetic(true);
    pen.setColor(QColor::fromRgb(120, 120, 120));
    setPen(pen);
    setZValue(1.0);
    IGraphicsItem::SetTransparency(this, transparency);
}

QRectF CameraGraphicsItem::LabelRect() const
{
    return QRectF(rect().x() + 10 * mUnit, rect().y() + 10 * mUnit, 80 * mUnit, 20 * mUnit);
}

void CameraGraphicsItem::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && mCamera && !mCamera->mName.empty() && mShowOutline && mLabelClicked && LabelRect().contains(event->pos()))
    {
        mLabelClicked(mCamera);
        event->accept();
        return;
    }
    event->ignore();
}

void CameraGraphicsItem::paint(QPainter* aPainter, const QStyleOptionGraphicsItem* aOption, QWidget* aWidget)
{
    // Zoomed in past 4x the pictures are scaled by the nearest pixel (crisp pixels, not a blur)
    aPainter->setRenderHint(QPainter::SmoothPixmapTransform, aPainter->worldTransform().m11() < 4.0);
    // Draw the camera image if we have one
    if (!mCamera->mCameraImageandLayers.mCameraImage.IsNull())
    {
        // Account for AOs whacky camera offset, should probably be part of the json schema
        int offX = 0;
        int offY = 0;
        if (rect().width() >= 1024)
        {
            offX = kAoPictureOffsetX;
            offY = kAoPictureOffsetY;
        }

        QRect camImgRect = QRect(static_cast<int>(rect().x()) + offX, static_cast<int>(rect().y()) + offY, 368, 240);

        // Decoded when it is first painted, in an idle step: until then a dark placeholder of the picture's size
        bool ready = false;
        const QPixmap picture = mCamera->mCameraImageandLayers.mCameraImage.TryPixmap(&ready);
        if (ready)
        {
            aPainter->drawPixmap(camImgRect, picture);
        }
        else
        {
            aPainter->fillRect(camImgRect, QColor(30, 30, 38));
        }
    }

    if (!mShowOutline)
    {
        return;
    }
    (void)aWidget;
    PaintInfo(aPainter, aOption);
}

void CameraGraphicsItem::PaintInfo(QPainter* aPainter, const QStyleOptionGraphicsItem* aOption)
{
    // Draw the rect outline of the camera
    QGraphicsRectItem::paint(aPainter, aOption, nullptr);

    // Draw the camera name: the same size on the screen at every zoom (an annotation, not part of the level), but never more than a third of the camera's width
    if (mCamera && !mCamera->mName.empty())
    {
        const qreal scale = std::max(0.0001, aPainter->worldTransform().m11());
        qreal unit = 1.0 / scale;
        unit = std::min(unit, rect().width() / 3.0 / 80.0);
        mUnit = unit;
        aPainter->save();
        aPainter->setBrush(QBrush(QColor::fromRgb(240, 240, 240)));
        aPainter->setPen(Qt::black);
        aPainter->setOpacity(0.85);
        const QRectF box = LabelRect();
        aPainter->drawRect(box);
        // the text at pixel size, scaled with the box
        aPainter->translate(box.topLeft());
        aPainter->scale(unit, unit);
        QFont f = aPainter->font();
        f.setPixelSize(14);
        aPainter->setFont(f);
        aPainter->drawText(QRectF(0, 0, 80, 20), Qt::AlignCenter, QString::fromStdString(mCamera->mName));
        aPainter->restore();
    }
}

static QByteArray ReadAll(QString fileName)
{
    QFile f(fileName);
    if (!f.open(QFile::OpenModeFlag::ReadOnly))
    {
        // TODO handle error
        return {};
    }
    return f.readAll();
}

// The picture of a file, not decoded: the store decodes it when it is painted (and drops it again when the pictures held are over the budget)
static ImageRef LoadImage(const QString& fileName, const std::function<ImageRef(const QString&)>& makeImage)
{
    return QFileInfo::exists(fileName) ? makeImage(fileName) : ImageRef();
}

void CameraGraphicsItem::Load(QString basePath, const std::function<ImageRef(const QString&)>& makeImage)
{
    if (mCamera->mName.empty())
    {
        return;
    }

    QString baseCameraName = basePath + "/" + mCamera->mName.c_str(); // e.g barracks/1/P01C04
    qDebug() << baseCameraName;

    mCamera->mCameraImageandLayers.mCameraImage = LoadImage(baseCameraName + ".png", makeImage);

    QString fileName = baseCameraName + ".json";
    QFile f(fileName);
    if (!f.open(QFile::ReadOnly | QFile::Text))
    {
        // TODO: should prob be a fatal error or added to a list of "problems" to be shown
        // when the path is loaded
        return;
    }

    QTextStream in(&f);
    const std::string jsonStr = in.readAll().toStdString();
    if (!jsonStr.empty())
    {
        nlohmann::json j = nlohmann::json::parse(jsonStr);
        // TODO
        //newRes.mFg1ResBlockCount = j["fg1_block_count"];

        for (auto& fg1File : j["layers"])
        {
            std::string s = fg1File;
            if (s.find("fg_well") != std::string::npos)
            {
                mCamera->mCameraImageandLayers.mForegroundWellLayer = LoadImage(baseCameraName + "fg_well.png", makeImage);
            }
            else if (s.find("bg_well") != std::string::npos)
            {
                mCamera->mCameraImageandLayers.mBackgroundWellLayer = LoadImage(baseCameraName + "bg_well.png", makeImage);
            }
            else if (s.find("fg") != std::string::npos)
            {
                mCamera->mCameraImageandLayers.mForegroundLayer = LoadImage(baseCameraName + "fg.png", makeImage);
            }
            else if (s.find("bg") != std::string::npos)
            {
                mCamera->mCameraImageandLayers.mBackgroundLayer = LoadImage(baseCameraName + "bg.png", makeImage);
            }
        }
    }
}
