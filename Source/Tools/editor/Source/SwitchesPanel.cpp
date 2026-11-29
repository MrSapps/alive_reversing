#include "SwitchesPanel.hpp"
#include "EditorTab.hpp"
#include "LinkOverlay.hpp"
#include "ReflectedFields.hpp"
#include <QHeaderView>
#include <QLabel>
#include <QTreeWidget>
#include <QVBoxLayout>
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include <set>

SwitchesPanel::SwitchesPanel(EditorTab* tab, LinkOverlay* overlay)
    : QDockWidget(tr("Switches"), tab), mTab(tab), mOverlay(overlay)
{
    setObjectName(QStringLiteral("switchesDock"));
    auto* contents = new QWidget(this);
    auto* layout = new QVBoxLayout(contents);
    layout->setContentsMargins(2, 2, 2, 2);
    mFree = new QLabel(contents);
    mFree->setObjectName(QStringLiteral("switchesFreeId"));
    mFree->setToolTip(tr("The lowest switch id (2 to 255) that nothing in this path uses. Ids 0 and 1 are never switches: 0 is always off and 1 always on."));
    layout->addWidget(mFree);
    mTree = new QTreeWidget(contents);
    mTree->setObjectName(QStringLiteral("switchesTree"));
    mTree->setColumnCount(4);
    mTree->setHeaderLabels({tr("Id"), tr("Writers"), tr("Readers"), tr("Note")});
    mTree->setRootIsDecorated(false);
    mTree->setAlternatingRowColors(true);
    mTree->header()->setStretchLastSection(true);
    mTree->setUniformRowHeights(true);
    mTree->header()->setSectionResizeMode(QHeaderView::Interactive);
    mTree->setColumnWidth(0, 44);
    mTree->setColumnWidth(1, 240);
    mTree->setColumnWidth(2, 240);
    mTree->setTextElideMode(Qt::ElideRight);
    layout->addWidget(mTree);
    setWidget(contents);
    mTimer.setSingleShot(true);
    mTimer.setInterval(60);
    connect(&mTimer, &QTimer::timeout, this, &SwitchesPanel::Rebuild);
    connect(overlay, &LinkOverlay::GraphChanged, this, &SwitchesPanel::ScheduleRebuild);
    connect(mTree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item, int)
        {
            ActivateId(item->text(0).toStdString());
        });
    Rebuild();
}

std::string SwitchesPanel::NameOf(const MapObjectBase* object) const
{
    const ReflectedFields f = ReflectedFields::Of(*const_cast<MapObjectBase*>(object));
    std::string name = f.mTlv;
    bool up = true;
    for (char& c : name)
    {
        if (c == '_')
        {
            c = ' ';
            up = true;
        }
        else if (up)
        {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            up = false;
        }
    }
    return name + " (" + std::to_string(object->XPos()) + "," + std::to_string(object->YPos()) + ")";
}

void SwitchesPanel::ScheduleRebuild()
{
    mTimer.start();
}

void SwitchesPanel::Rebuild()
{
    mRows.clear();
    const SwitchGraph& g = mOverlay->Graph();
    std::set<std::pair<const MapObjectBase*, std::string>> problemKeys;
    std::map<std::string, std::string> notes;
    for (const SwitchGraph::Problem& p : g.Problems())
    {
        notes[p.mId.ToString()] = p.mText.find("nothing in this path reads") != std::string::npos ? "set but never read in this path" : "read but never set in this path";
    }
    for (const auto& [id, use] : g.Uses())
    {
        Row row;
        row.mId = id.ToString();
        row.mWriterCount = static_cast<int>(use.mWriters.size());
        row.mReaderCount = static_cast<int>(use.mReaders.size());
        std::set<const MapObjectBase*> done;
        for (const SwitchEndpoint* w : use.mWriters)
        {
            if (done.insert(w->mObject).second)
            {
                row.mWriters += (row.mWriters.empty() ? "" : ", ") + NameOf(w->mObject);
            }
        }
        done.clear();
        for (const SwitchEndpoint* r : use.mReaders)
        {
            if (done.insert(r->mObject).second)
            {
                row.mReaders += (row.mReaders.empty() ? "" : ", ") + NameOf(r->mObject);
            }
        }
        const auto it = notes.find(row.mId);
        row.mNote = it == notes.end() ? std::string() : it->second;
        if (row.mNote.empty() && use.mWriters.empty() && !id.IsName())
        {
            row.mNote = SwitchRoles::GameSetId(id.Number());
        }
        mRows.push_back(row);
    }
    mFreeId = g.LowestFreeId();
    mFree->setText(mFreeId < 0 ? tr("No free id: all of 2..255 are used") : tr("Lowest free id: %1").arg(mFreeId));
    mTree->clear();
    for (const Row& r : mRows)
    {
        auto* item = new QTreeWidgetItem(mTree);
        item->setText(0, QString::fromStdString(r.mId));
        item->setText(1, QString("%1: %2").arg(r.mWriterCount).arg(QString::fromStdString(r.mWriters)));
        item->setText(2, QString("%1: %2").arg(r.mReaderCount).arg(QString::fromStdString(r.mReaders)));
        item->setText(3, QString::fromStdString(r.mNote));
        if (!r.mNote.empty() && (r.mWriterCount == 0 ? r.mNote.find("read but") != std::string::npos : true))
        {
            item->setForeground(3, QColor(255, 200, 30));
        }
        // The full lists, one object a line
        const auto lines = [](const std::string& s) { return QString::fromStdString(s).replace(QStringLiteral(", "), QStringLiteral("\n")); };
        item->setToolTip(0, tr("Switch %1\nWriters:\n%2\nReaders:\n%3").arg(QString::fromStdString(r.mId), lines(r.mWriters), lines(r.mReaders)));
        item->setToolTip(1, lines(r.mWriters));
        item->setToolTip(2, lines(r.mReaders));
        item->setToolTip(3, QString::fromStdString(r.mNote));
    }

}

std::vector<SwitchesPanel::Row> SwitchesPanel::Rows() const
{
    return mRows;
}

bool SwitchesPanel::ActivateId(const std::string& id)
{
    const SwitchGraph& g = mOverlay->Graph();
    for (const auto& [sid, use] : g.Uses())
    {
        if (sid.ToString() == id)
        {
            std::vector<MapObjectBase*> objects;
            std::set<MapObjectBase*> seen;
            for (const auto* list : {&use.mWriters, &use.mReaders})
            {
                for (const SwitchEndpoint* ep : *list)
                {
                    if (seen.insert(ep->mObject).second)
                    {
                        objects.push_back(ep->mObject);
                    }
                }
            }
            mTab->SelectObjects(objects, true);
            return true;
        }
    }
    return false;
}
