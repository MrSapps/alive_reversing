#pragma once

#include <QPointF>
#include <optional>
#include <string>
#include <vector>

// The manual routes of link lines and their labels, kept in the path json's editor block ("editor" > "link_routes", PathProperties::mEditorData; the game never reads it).
//
// Each entry is keyed by the two ends of the link (the TLV ids of the writer and the reader and the labels of their switch fields) and holds where the two objects were when the route
// was made. The route only applies while both objects are still there at those places: an object that was moved, deleted or recreated (a new id) makes the entry stale, it is not
// applied, and it is dropped the next time the routes are written. So an entry can never be applied to a link it was not made for.
namespace LinkRouteStore
{
    struct Entry final
    {
        std::string mFromId;
        std::string mFromField;
        std::string mToId;
        std::string mToField;
        // Where the two objects (their top left) were when the route was made
        QPointF mFromAt;
        QPointF mToAt;
        // The bend points the user dragged out, in scene units (empty: the route is automatic and only the label was moved)
        std::vector<QPointF> mPoints;
        // Where the label sits along the line, 0 to 1 (none: automatic)
        std::optional<double> mLabel;

        bool SameLink(const Entry& other) const
        {
            return mFromId == other.mFromId && mFromField == other.mFromField && mToId == other.mToId && mToField == other.mToField;
        }
    };

    // The entries of an editor block's text ("" or a block without the key: none). Malformed entries are skipped.
    std::vector<Entry> Read(const std::string& editorData);
    // The editor block's text with these entries (an empty list takes the key away; the block's other keys are kept; "" if nothing is left)
    std::string Write(const std::string& editorData, const std::vector<Entry>& entries);
}
