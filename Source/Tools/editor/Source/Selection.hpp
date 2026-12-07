#pragma once

#include <algorithm>
#include <tuple>
#include <vector>
#include "SelectionHandle.hpp"

class ISelectionObserver
{
public:
    virtual ~ISelectionObserver() = default;
    // The set of selected entities changed.
    virtual void OnSelectionChanged() = 0;
    // The selection is going (its tab is closing): let go of it.
    virtual void OnSelectionDestroyed() {}
};

// What is selected in one tab, as handles. This is the single place the selection lives: the scene
// draws it (and feeds mouse selections into it), the property tree and the mod tree follow it.
// Handles of entities that are gone never stay in it: the scene removes an entity's item (which
// deselects it) when the model removes the entity.
class Selection final
{
public:
    Selection() = default;
    Selection(const Selection&) = delete;
    Selection& operator=(const Selection&) = delete;

    ~Selection()
    {
        const std::vector<ISelectionObserver*> observers = mObservers;
        mObservers.clear();
        for (ISelectionObserver* pObserver : observers)
        {
            pObserver->OnSelectionDestroyed();
        }
    }

    const std::vector<SelectionHandle>& Handles() const
    {
        return mHandles;
    }

    // Makes this the selection; tells the observers only if the set of entities changed (the order
    // does not matter).
    void Set(const std::vector<SelectionHandle>& handles)
    {
        if (SameSet(handles, mHandles))
        {
            return;
        }
        mHandles = handles;
        const std::vector<ISelectionObserver*> observers = mObservers;
        for (ISelectionObserver* pObserver : observers)
        {
            pObserver->OnSelectionChanged();
        }
    }

    void AddObserver(ISelectionObserver* pObserver)
    {
        mObservers.push_back(pObserver);
    }

    void RemoveObserver(ISelectionObserver* pObserver)
    {
        mObservers.erase(std::remove(mObservers.begin(), mObservers.end(), pObserver), mObservers.end());
    }

private:
    static bool SameSet(std::vector<SelectionHandle> a, std::vector<SelectionHandle> b)
    {
        const auto less = [](const SelectionHandle& l, const SelectionHandle& r)
        {
            return std::make_tuple(l.mObject, l.mLine, l.mCamera) < std::make_tuple(r.mObject, r.mLine, r.mCamera);
        };
        std::sort(a.begin(), a.end(), less);
        std::sort(b.begin(), b.end(), less);
        return a == b;
    }

    std::vector<SelectionHandle> mHandles;
    std::vector<ISelectionObserver*> mObservers;
};
