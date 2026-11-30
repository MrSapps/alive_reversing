#include "LinkRouteStore.hpp"
#include "nlohmann/json.hpp"

static nlohmann::json PointJson(const QPointF& p)
{
    return nlohmann::json::array({p.x(), p.y()});
}

static bool ReadPoint(const nlohmann::json& j, QPointF& out)
{
    if (!j.is_array() || j.size() != 2 || !j[0].is_number() || !j[1].is_number())
    {
        return false;
    }
    out = QPointF(j[0].get<double>(), j[1].get<double>());
    return true;
}

std::vector<LinkRouteStore::Entry> LinkRouteStore::Read(const std::string& editorData)
{
    std::vector<Entry> out;
    if (editorData.empty())
    {
        return out;
    }
    const nlohmann::json block = nlohmann::json::parse(editorData, nullptr, false);
    if (block.is_discarded() || !block.is_object() || !block.contains("link_routes") || !block["link_routes"].is_array())
    {
        return out;
    }
    for (const nlohmann::json& j : block["link_routes"])
    {
        Entry e;
        if (!j.is_object() || !j.contains("from") || !j.contains("to") || !j["from"].is_object() || !j["to"].is_object())
        {
            continue;
        }
        const auto text = [](const nlohmann::json& o, const char* key, std::string& dest)
        {
            if (!o.contains(key) || !o[key].is_string())
            {
                return false;
            }
            dest = o[key].get<std::string>();
            return true;
        };
        if (!text(j["from"], "id", e.mFromId) || !text(j["from"], "field", e.mFromField) || !text(j["to"], "id", e.mToId) || !text(j["to"], "field", e.mToField))
        {
            continue;
        }
        if (!ReadPoint(j.value("from_at", nlohmann::json()), e.mFromAt) || !ReadPoint(j.value("to_at", nlohmann::json()), e.mToAt))
        {
            continue;
        }
        if (j.contains("points") && j["points"].is_array())
        {
            for (const nlohmann::json& p : j["points"])
            {
                QPointF point;
                if (ReadPoint(p, point))
                {
                    e.mPoints.push_back(point);
                }
            }
        }
        if (j.contains("label") && j["label"].is_number())
        {
            e.mLabel = std::min(1.0, std::max(0.0, j["label"].get<double>()));
        }
        out.push_back(std::move(e));
    }
    return out;
}

std::string LinkRouteStore::Write(const std::string& editorData, const std::vector<Entry>& entries)
{
    nlohmann::json block = nlohmann::json::object();
    if (!editorData.empty())
    {
        const nlohmann::json old = nlohmann::json::parse(editorData, nullptr, false);
        if (!old.is_discarded() && old.is_object())
        {
            block = old;
        }
    }
    block.erase("link_routes");
    if (!entries.empty())
    {
        nlohmann::json list = nlohmann::json::array();
        for (const Entry& e : entries)
        {
            nlohmann::json j = nlohmann::json::object();
            j["from"] = {{"id", e.mFromId}, {"field", e.mFromField}};
            j["to"] = {{"id", e.mToId}, {"field", e.mToField}};
            j["from_at"] = PointJson(e.mFromAt);
            j["to_at"] = PointJson(e.mToAt);
            if (!e.mPoints.empty())
            {
                nlohmann::json points = nlohmann::json::array();
                for (const QPointF& p : e.mPoints)
                {
                    points.push_back(PointJson(p));
                }
                j["points"] = points;
            }
            if (e.mLabel)
            {
                j["label"] = *e.mLabel;
            }
            list.push_back(j);
        }
        block["link_routes"] = list;
    }
    return block.empty() ? std::string() : block.dump();
}
