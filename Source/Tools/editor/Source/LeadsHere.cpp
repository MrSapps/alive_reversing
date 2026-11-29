#include "LeadsHere.hpp"
#include "EditorTab.hpp"
#include "EditorCamera.hpp"
#include "LinkTargets.hpp"
#include "Model.hpp"
#include "ReflectedFields.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QListWidget>
#include <QVBoxLayout>
#include <set>

ArrivalQuery LeadsHereScanner::QueryFor(MapObjectBase& object, const Model& model)
{
    ArrivalQuery q;
    const ReflectedFields f = ReflectedFields::Of(object);
    q.mLevel = model.LevelName();
    q.mPath = model.GetPathId();
    q.mCamera = -1;
    for (const auto& camera : model.GetCameras())
    {
        for (const auto& o : camera->mMapObjects)
        {
            if (o.get() == &object)
            {
                q.mCamera = std::atoi(camera->mName.c_str());
            }
        }
    }
    const auto id = [&](const char* label)
    {
        const ReflectedInt* i = f.Int(label);
        return i ? i->Get() : 0;
    };
    if (f.mTlv == "door")
    {
        q.mKind = "door";
        q.mId = id("Door ID");
        q.mDescribe = "door " + std::to_string(q.mId);
    }
    else if (f.mTlv == "teleporter")
    {
        q.mKind = "teleporter";
        q.mId = id("Teleporter Switch ID");
        q.mDescribe = "teleporter " + std::to_string(q.mId);
    }
    else if (f.mTlv == "well_local" || f.mTlv == "well_express")
    {
        q.mKind = "well";
        q.mId = id("(AO) Other Well ID");
        q.mDescribe = "well " + std::to_string(q.mId);
    }
    else if (f.mTlv == "bird_portal_exit")
    {
        q.mKind = "bird_portal_exit";
        q.mDescribe = "portal exit";
    }
    if (q.mCamera < 0)
    {
        q.mKind.clear();
    }
    return q;
}

std::vector<LeadsHereScanner::File> LeadsHereScanner::FilesIn(const QStringList& levelRoots, const QString& modLevelsRoot)
{
    std::vector<File> out;
    std::set<std::pair<std::string, int>> seen;
    QStringList roots = levelRoots;
    const QString cleanMod = QDir::cleanPath(modLevelsRoot);
    if (!modLevelsRoot.isEmpty())
    {
        roots.prepend(modLevelsRoot);
    }
    std::set<QString> doneRoots;
    for (const QString& rootIn : roots)
    {
        const QString root = QDir::cleanPath(rootIn);
        if (root.isEmpty() || !doneRoots.insert(root).second)
        {
            continue;
        }
        const QDir levels(root);
        for (const QString& level : levels.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
        {
            const QDir levelDir(levels.filePath(level));
            for (const QString& pathDir : levelDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
            {
                bool ok = false;
                const int pathId = pathDir.toInt(&ok);
                const QString file = levelDir.filePath(pathDir + "/path.json");
                if (ok && QFileInfo(file).isFile() && seen.insert({level.toStdString(), pathId}).second)
                {
                    out.push_back({file, level.toStdString(), pathId, root == cleanMod});
                }
            }
        }
    }
    return out;
}

LeadsHereScanner::LeadsHereScanner(ArrivalQuery query, std::vector<File> files, QObject* parent)
    : QObject(parent), mQuery(std::move(query)), mFiles(std::move(files))
{
    mTimer.setInterval(0);
    mTimer.setSingleShot(true);
    connect(&mTimer, &QTimer::timeout, this, &LeadsHereScanner::Step);
}

void LeadsHereScanner::Start()
{
    mNext = 0;
    mResults.clear();
    mTimer.start();
}

void LeadsHereScanner::Step()
{
    if (mNext >= mFiles.size())
    {
        return;
    }
    const File& file = mFiles[mNext++];
    QFile f(file.mPath);
    if (f.open(QIODevice::ReadOnly))
    {
        try
        {
            Model model;
            model.LoadJsonFromString(f.readAll().toStdString(), file.mLevel);
            for (const auto& camera : model.GetCameras())
            {
                for (const auto& object : camera->mMapObjects)
                {
                    const std::string tlv = ReflectedFields::Of(*object).mTlv;
                    if (!LinkTargets::HasExits(tlv))
                    {
                        continue;
                    }
                    for (const ExitTarget& t : LinkTargets::Of(*object))
                    {
                        const std::string level = t.mLevel.empty() ? file.mLevel : t.mLevel;
                        const int path = t.mPath < 0 ? file.mPathId : t.mPath;
                        if (t.mHasPoint || level != mQuery.mLevel || path != mQuery.mPath || t.mCamera != mQuery.mCamera || t.mArrivalTlv != mQuery.mKind)
                        {
                            continue;
                        }
                        if (!t.mArrivalIdLabel.empty() && t.mArrivalId != mQuery.mId)
                        {
                            continue;
                        }
                        LeadSource s;
                        s.mFile = file.mPath;
                        s.mLevel = file.mLevel;
                        s.mPath = file.mPathId;
                        s.mFromMod = file.mFromMod;
                        s.mTlv = tlv;
                        s.mX = object->XPos();
                        s.mY = object->YPos();
                        s.mLabel = t.mLabel;
                        s.mDescribe = tlv + " at (" + std::to_string(s.mX) + "," + std::to_string(s.mY) + ") in " + file.mLevel + " p" + std::to_string(file.mPathId) + "  " + LinkTargets::Describe(t, file.mLevel, file.mPathId);
                        mResults.push_back(std::move(s));
                    }
                }
            }
        }
        catch (...)
        {
        }
    }
    emit Progress();
    if (mNext < mFiles.size())
    {
        mTimer.start();
    }
}

LeadsHerePanel::LeadsHerePanel(EditorTab* tab)
    : QDockWidget(tr("What leads here"), tab), mTab(tab)
{
    setObjectName(QStringLiteral("leadsHereDock"));
    auto* contents = new QWidget(this);
    auto* layout = new QVBoxLayout(contents);
    layout->setContentsMargins(2, 2, 2, 2);
    mStatus = new QLabel(contents);
    mStatus->setObjectName(QStringLiteral("leadsHereStatus"));
    mStatus->setWordWrap(true);
    layout->addWidget(mStatus);
    mList = new QListWidget(contents);
    mList->setObjectName(QStringLiteral("leadsHereList"));
    layout->addWidget(mList);
    setWidget(contents);
    hide();
    connect(mList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item)
        {
            const int i = item->data(Qt::UserRole).toInt();
            if (mScanner && i >= 0 && i < static_cast<int>(mScanner->Results().size()))
            {
                emit FollowRequested(mScanner->Results()[static_cast<size_t>(i)]);
            }
        });
}

bool LeadsHerePanel::Find(MapObjectBase* object, const QStringList& levelRoots, const QString& modLevelsRoot)
{
    const ArrivalQuery q = LeadsHereScanner::QueryFor(*object, mTab->GetModel());
    if (q.mKind.empty())
    {
        mTab->ShowMessage(tr("Only a door, well, teleporter or bird portal exit can be arrived at"));
        return false;
    }
    mScanner = std::make_unique<LeadsHereScanner>(q, LeadsHereScanner::FilesIn(levelRoots, modLevelsRoot));
    connect(mScanner.get(), &LeadsHereScanner::Progress, this, &LeadsHerePanel::Refresh);
    mList->clear();
    show();
    Refresh();
    mScanner->Start();
    return true;
}

void LeadsHerePanel::Refresh()
{
    if (!mScanner)
    {
        return;
    }
    const ArrivalQuery& q = mScanner->Query();
    mStatus->setText(mScanner->IsDone() ? tr("%1 exit(s) lead to %2 in %3 p%4 camera %5 (%6 paths looked at)").arg(mScanner->Results().size()).arg(QString::fromStdString(q.mDescribe), QString::fromStdString(q.mLevel)).arg(q.mPath).arg(q.mCamera).arg(mScanner->Total())
                                         : tr("Looking for what leads to %1 (%2 of %3 paths)...").arg(QString::fromStdString(q.mDescribe)).arg(mScanner->Scanned()).arg(mScanner->Total()));
    while (mList->count() < static_cast<int>(mScanner->Results().size()))
    {
        const int i = mList->count();
        auto* item = new QListWidgetItem(QString::fromStdString(mScanner->Results()[static_cast<size_t>(i)].mDescribe), mList);
        item->setData(Qt::UserRole, i);
        item->setToolTip(tr("Double-click to go there"));
    }
}
