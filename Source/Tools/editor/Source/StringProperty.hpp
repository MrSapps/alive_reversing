#pragma once

#include "PropertyTreeItemBase.hpp"

class StringProperty : public QObject, public PropertyTreeItemBase
{
    Q_OBJECT
public:
    StringProperty(PropertyTreeWidget* pTree, QTreeWidgetItem* pParent, QString propertyName, std::string* pProperty);

    virtual QWidget* GetEditorWidget(PropertyTreeWidget* pParent) override;

    virtual void Refresh() override;


private:
    std::string* mProperty = nullptr;
    QString mPrevValue;
    PropertyTreeWidget* mTree = nullptr;
};
