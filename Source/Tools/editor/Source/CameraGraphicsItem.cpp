#include "CameraGraphicsItem.hpp"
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
    pen.setColor(QColor::fromRgb(120, 120, 120));
    setPen(pen);
    setZValue(1.0);
    IGraphicsItem::SetTransparency(this, transparency);
}

QRectF CameraGraphicsItem::LabelRect() const
{
    return QRectF(static_cast<int>(rect().x()) + 10, static_cast<int>(rect().y()) + 10, 80, 20);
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

        aPainter->drawPixmap(camImgRect, mCamera->mCameraImageandLayers.mCameraImage.Pixmap());
    }

    if (!mShowOutline)
    {
        return;
    }

    // Draw the rect outline of the camera
    QGraphicsRectItem::paint(aPainter, aOption, aWidget);

    // Draw the camera name
    if (mCamera && !mCamera->mName.empty())
    {
        aPainter->setBrush(QBrush(QColor::fromRgb(240, 240, 240)));
        aPainter->setPen(Qt::black);
        aPainter->setOpacity(0.8);

        const QRect textRect = LabelRect().toRect();
        aPainter->drawRect(textRect);
        aPainter->drawText(textRect, Qt::AlignCenter, QString::fromStdString(mCamera->mName));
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

static ImageRef LoadImage(const QString& fileName, const std::function<ImageRef(const QPixmap&)>& makeImage)
{
    QPixmap pixmap;
    pixmap.loadFromData(ReadAll(fileName));
    return makeImage(pixmap);
}

void CameraGraphicsItem::Load(QString basePath, const std::function<ImageRef(const QPixmap&)>& makeImage)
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
