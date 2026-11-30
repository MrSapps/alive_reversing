#include <QElapsedTimer>
#include "CameraLayersItem.hpp"
#include "SpriteLoader.hpp"
#include "MotionPreview.hpp"
#include "AutomationSceneCommands.hpp"
#include "../../relive_lib/data_conversion/EnumSerialization.hpp"
#include "AutomationCommands.hpp" // for Automation::CommandError

#include "EditorMainWindow.hpp"
#include "EditorTab.hpp"
#include "PendingEdit.hpp"
#include "EditorGraphicsScene.hpp"
#include "ResizeableArrowItem.hpp"
#include "ResizeableRectItem.hpp"
#include "CameraGraphicsItem.hpp"
#include "CollisionObject.hpp"
#include "EditorCamera.hpp"
#include "CameraManager.hpp"
#include "LevelDocument.hpp"
#include "GameConfigDocument.hpp"
#include "GameConfigPanel.hpp"
#include "ColoursEditor.hpp"
#include "LevelList.hpp"
#include "LinkOverlay.hpp"
#include "ImageStore.hpp"
#include <QFile>
#include "SwitchesPanel.hpp"
#include "LinkTargets.hpp"
#include "LeadsHere.hpp"
#include "ReflectedFields.hpp"
#include <QUndoStack>
#include <QCoreApplication>
#include <QGraphicsView>
#include <QScrollBar>
#include "Model.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"

#include <QGraphicsItem>
#include <QGraphicsView>
#include <QGraphicsLineItem>
#include <QPixmap>
#include <map>

namespace Automation
{
    namespace
    {
        EditorTab* RequireCurrentTab(EditorMainWindow* mainWindow)
        {
            EditorTab* tab = mainWindow->CurrentTab();
            if (!tab)
            {
                throw CommandError("no tab is open");
            }
            return tab;
        }

        // dynamic_cast rather than qgraphicsitem_cast: CameraGraphicsItem doesn't define its
        // own QGraphicsItem::Type (it just inherits QGraphicsRectItem's), so qgraphicsitem_cast
        // can't distinguish it from a plain QGraphicsRectItem. Using the same (RTTI-based)
        // mechanism for all three item types here keeps this consistent rather than mixing
        // qgraphicsitem_cast and dynamic_cast case by case.
        nlohmann::json DescribeSceneItem(QGraphicsItem* item)
        {
            nlohmann::json j = nlohmann::json::object();
            j["selected"] = item->isSelected();

            if (auto* line = dynamic_cast<ResizeableArrowItem*>(item))
            {
                CollisionObject* obj = line->GetCollisionItem();
                j["kind"] = "collision_line";
                j["id"] = obj->mId;
                j["x1"] = obj->X1();
                j["y1"] = obj->Y1();
                j["x2"] = obj->X2();
                j["y2"] = obj->Y2();
                j["lineType"] = static_cast<int>(obj->mLine.mLineType);
                j["next"] = obj->Next();
                j["previous"] = obj->Previous();
            }
            else if (auto* rect = dynamic_cast<ResizeableRectItem*>(item))
            {
                // CurrentRect() is the item's geometry, which it takes from the model (the TLV stores the
                // object's size in its bottom right fields, so MapObjectBase::Width()/Height() would be
                // wrong here).
                const QRectF r = rect->CurrentRect();
                MapObjectBase* obj = rect->GetMapObject();
                j["kind"] = "map_object";
                j["xpos"] = r.x();
                j["ypos"] = r.y();
                j["width"] = r.width();
                j["height"] = r.height();
                j["tlvType"] = static_cast<int>(obj->mBaseTlv->mTlvType);
                j["tlvName"] = nlohmann::json(obj->mBaseTlv->mTlvType);
                // The sprite drawn on the rectangle: "off", "none" (no sprite for the type), "shown" or "error" (could not be loaded).
                j["sprite"] = rect->SpriteStateName();
                const QRectF spriteRect = rect->SpriteSceneRect();
                j["spriteAnimation"] = rect->SpriteAnimation().toStdString();
                j["spriteFlipped"] = rect->SpriteFlipped();
                j["spriteX"] = spriteRect.x();
                j["spriteY"] = spriteRect.y();
                j["spriteWidth"] = spriteRect.width();
                j["spriteHeight"] = spriteRect.height();
                const QRectF visible = rect->VisibleSpriteSceneRect();
                j["visibleX"] = visible.x();
                j["visibleY"] = visible.y();
                j["visibleWidth"] = visible.width();
                j["visibleHeight"] = visible.height();
                const QRectF pick = rect->PickSceneRect();
                j["pickX"] = pick.x();
                j["pickY"] = pick.y();
                j["pickWidth"] = pick.width();
                j["pickHeight"] = pick.height();
                j["iconPath"] = rect->IconPath().toStdString();
                j["outlinedByPicture"] = rect->OutlinedByPicture();
                j["anchorShown"] = rect->AnchorShown();
                const QRectF anchor = rect->AnchorSceneRect();
                j["anchorX"] = anchor.center().x();
                j["anchorY"] = anchor.center().y();
                j["spriteFar"] = rect->SpriteFarForAutomation();
                j["spriteDimmed"] = rect->SpriteDimmed();
                j["tooltip"] = rect->toolTip().toStdString();
                j["hasIcon"] = rect->HasIcon();
                j["iconShown"] = rect->IconShown();
                j["placementProblem"] = rect->PlacementProblemText().toStdString();
                j["guid"] = obj->mBaseTlv->mId.ToString();
                // Where the game will put the object from its rectangle as it is (Placement::StandingOf), absent for a type with no placement rule
                const std::optional<Placement::Standing> standing = rect->GetModelForAutomation().StandingOf(*obj);
                if (standing)
                {
                    j["standing"] = {{"found", standing->mFound}, {"x", standing->mX}, {"y", standing->mY}, {"yFixed", standing->mYFixed}};
                }
            }
            else if (auto* camera = dynamic_cast<CameraGraphicsItem*>(item))
            {
                j["kind"] = "camera";
                j["gridX"] = camera->GetCamera()->mX;
                j["gridY"] = camera->GetCamera()->mY;
                j["camName"] = camera->GetCamera()->mName;
                // CameraGraphicsItem's rect() is constructed directly in scene coordinates (its
                // own pos() stays at the origin - see CameraGraphicsItem::CameraGraphicsItem),
                // so this is this camera's actual on-screen scene rect, same idea as
                // ResizeableRectItem's width/height above.
                j["sceneX"] = camera->rect().x();
                j["sceneY"] = camera->rect().y();
                j["width"] = camera->rect().width();
                j["height"] = camera->rect().height();
                j["hasMainImage"] = !camera->GetCamera()->mCameraImageandLayers.mCameraImage.IsNull();
                j["hasForegroundLayer"] = !camera->GetCamera()->mCameraImageandLayers.mForegroundLayer.IsNull();
                j["hasBackgroundLayer"] = !camera->GetCamera()->mCameraImageandLayers.mBackgroundLayer.IsNull();
            }
            else if (auto* plainLine = dynamic_cast<QGraphicsLineItem*>(item))
            {
                // The click-to-place "add collision" tool's ghost preview line (a plain
                // QGraphicsLineItem, not a ResizeableArrowItem - it's non-interactive and never
                // becomes a real CollisionObject unless/until the second click commits it).
                // Checked after ResizeableArrowItem above (which is itself a QGraphicsLineItem)
                // so a real collision line is never misreported as a ghost.
                j["kind"] = "collision_ghost_line";
                j["x1"] = plainLine->line().x1();
                j["y1"] = plainLine->line().y1();
                j["x2"] = plainLine->line().x2();
                j["y2"] = plainLine->line().y2();
            }
            else
            {
                // Not one of the editor's own item types (or a decoration/child item, e.g. an
                // arrowhead sub-path) - report just enough to know something is there.
                j["kind"] = "unknown";
                j["qGraphicsItemType"] = item->type();
                const QRectF b = item->sceneBoundingRect();
                j["sceneBoundingRect"] = {{"x", b.x()}, {"y", b.y()}, {"w", b.width()}, {"h", b.height()}};
            }

            return j;
        }

        nlohmann::json HandleGetSceneItems(EditorMainWindow* mainWindow, const nlohmann::json&)
        {
            EditorTab* tab = RequireCurrentTab(mainWindow);

            nlohmann::json items = nlohmann::json::array();
            for (QGraphicsItem* item : tab->GetScene().items())
            {
                if (dynamic_cast<CameraLayersItem*>(item))
                {
                    continue; // the layers over the sprites are not an object of the path
                }
                items.push_back(DescribeSceneItem(item));
            }

            nlohmann::json result = nlohmann::json::object();
            result["items"] = items;
            return result;
        }

        // Model::ToJson() of the active tab, exactly as it would be saved. Lets a test compare the
        // whole model before an edit, after undo and after redo.
        nlohmann::json HandleGetModelJson(EditorMainWindow* mainWindow, const nlohmann::json&)
        {
            EditorTab* tab = RequireCurrentTab(mainWindow);
            nlohmann::json result = nlohmann::json::object();
            result["json"] = tab->GetModel().ToJson();
            return result;
        }

        // Scrolls the active tab so a scene point is in the middle of the view (after "zoom_in" zoom steps,
        // negative for out), so a screenshot shows a chosen part of the path.
        nlohmann::json HandleCenterView(EditorMainWindow* mainWindow, const nlohmann::json& request)
        {
            EditorTab* tab = RequireCurrentTab(mainWindow);
            if (!request.contains("x") || !request.contains("y"))
            {
                throw CommandError("'x' and 'y' are required");
            }
            int zoom = request.value("zoom_in", 0);
            for (; zoom > 0; zoom--)
            {
                tab->ZoomIn();
            }
            for (; zoom < 0; zoom++)
            {
                tab->ZoomOut();
            }
            // Optional "width" and "height": the main window is resized first (a screenshot of a bigger view)
            if (request.contains("width") && request.contains("height"))
            {
                mainWindow->resize(request.at("width").get<int>(), request.at("height").get<int>());
                QCoreApplication::processEvents();
            }
            // Optional "scale": the view's exact scale (scene units to pixels), instead of zoom steps
            if (request.contains("scale"))
            {
                QGraphicsView* scaled = tab->GetScene().views().at(0);
                const qreal wanted = request.at("scale").get<qreal>();
                scaled->resetTransform();
                scaled->scale(wanted, wanted);
                tab->GetScene().ViewScaleChanged();
            }
            tab->CenterViewOn(QPointF(request.at("x").get<qreal>(), request.at("y").get<qreal>()));
            // The view's scale (scene units to pixels) and size, so the caller can zoom until what it wants fits
            nlohmann::json result = nlohmann::json::object();
            QGraphicsView* view = tab->GetScene().views().at(0);
            result["scale"] = view->transform().m11();
            result["viewWidth"] = view->viewport()->width();
            result["viewHeight"] = view->viewport()->height();
            return result;
        }

        nlohmann::json HandleSceneToView(EditorMainWindow* mainWindow, const nlohmann::json& request)
        {
            EditorTab* tab = RequireCurrentTab(mainWindow);
            if (!request.contains("x") || !request.contains("y"))
            {
                throw CommandError("'x' and 'y' are required");
            }

            QGraphicsView* view = tab->GetScene().views().at(0);
            const QPoint viewPos = view->mapFromScene(QPointF(request.at("x").get<qreal>(), request.at("y").get<qreal>()));

            nlohmann::json result = nlohmann::json::object();
            result["x"] = viewPos.x();
            result["y"] = viewPos.y();
            return result;
        }

        std::string RequirePath(const nlohmann::json& request)
        {
            if (!request.contains("path") || !request.at("path").is_string())
            {
                throw CommandError("'path' is required");
            }
            return request.at("path").get<std::string>();
        }

        // Bypasses the real QFileDialog-based Save As flow (EditorTab::SaveAs()) so tests can
        // save to a known (e.g. temp) location without driving a file dialog.
        nlohmann::json HandleSavePathAs(EditorMainWindow* mainWindow, const nlohmann::json& request)
        {
            EditorTab* tab = RequireCurrentTab(mainWindow);
            const std::string path = RequirePath(request);

            nlohmann::json result = nlohmann::json::object();
            result["saved"] = tab->SaveAsPath(QString::fromStdString(path));
            return result;
        }

        // Bypasses the real QFileDialog-based Open flow (EditorMainWindow::on_action_open_path_triggered())
        // so tests can open a known path directly.
        nlohmann::json HandleOpenPath(EditorMainWindow* mainWindow, const nlohmann::json& request)
        {
            const std::string path = RequirePath(request);

            nlohmann::json result = nlohmann::json::object();
            // "strict": the rule of the user's routes (the mod the file lies in is opened first; a file in no mod is offered a new mod). Else the file is opened as it is, in no mod (fixtures)
            const bool strict = request.value("strict", false);
            result["opened"] = strict ? mainWindow->OpenPath(QString::fromStdString(path)) : mainWindow->OpenPathWithoutMod(QString::fromStdString(path));
            return result;
        }

        // "add_object": a map object made from the json a path file has for it (the template is a real object of the path, changed as the caller likes: its "scale", say), put at x, y with
        // the size width, height (default 24 x 24) and the id guid (or the model's if none), in the way the Add object dialog puts one: as one undo step, placed. Returns the object as the model has it.
        nlohmann::json HandleAddObject(EditorMainWindow* mainWindow, const nlohmann::json& request)
        {
            EditorTab* tab = RequireCurrentTab(mainWindow);
            const nlohmann::json& templateObject = request.at("object");
            const ReliveTypes type = nlohmann::json(templateObject.at("tlv_type")).get<ReliveTypes>();
            auto it = MapObjectBase::GetEditorFactoryRegistry().find(type);
            if (it == MapObjectBase::GetEditorFactoryRegistry().end())
            {
                throw CommandError("no such object type");
            }
            std::unique_ptr<MapObjectBase> object = it->second.mDeserializeFunc(templateObject);
            object->SetXPos(request.at("x").get<int>());
            object->SetYPos(request.at("y").get<int>());
            object->SetWidth(request.value("width", 24));
            object->SetHeight(request.value("height", 24));
            // (without a guid the model gives it one after all the path's others, as the Add object dialog's object gets)
            if (request.contains("guid"))
            {
                object->mBaseTlv->mId = Guid::FromString(request.at("guid").get<std::string>());
            }
            else
            {
                // (the template's id is another object's: a new object has none)
                object->mBaseTlv->mId = Guid();
            }

            PendingEdit pending = tab->BeginEdit("Add new object");
            SelectionHandle added;
            added.mObject = tab->GetModel().AddObject(std::move(object));
            tab->CommitEdit(pending, {added});

            nlohmann::json result = nlohmann::json::object();
            result["added"] = true;
            result["guid"] = added.mObject->mBaseTlv->mId.ToString();
            return result;
        }

        // "move_object": moves the object with that guid by dx, dy as a drag of it does (as one undo step, placed)
        nlohmann::json HandleMoveObject(EditorMainWindow* mainWindow, const nlohmann::json& request)
        {
            EditorTab* tab = RequireCurrentTab(mainWindow);
            const std::string guid = request.at("guid").get<std::string>();
            MapObjectBase* pFound = nullptr;
            for (const auto& camera : tab->GetModel().GetCameras())
            {
                for (const auto& object : camera->mMapObjects)
                {
                    if (object->mBaseTlv->mId.ToString() == guid)
                    {
                        pFound = object.get();
                    }
                }
            }
            if (!pFound)
            {
                throw CommandError("no object with that guid");
            }
            PendingEdit pending = tab->BeginEdit("Move map object");
            tab->GetModel().MoveItems({pFound}, {}, request.at("dx").get<int>(), request.at("dy").get<int>());
            SelectionHandle moved;
            moved.mObject = pFound;
            tab->CommitEdit(pending, {moved});

            nlohmann::json result = nlohmann::json::object();
            result["moved"] = true;
            return result;
        }

        // Bypasses CameraManager's QFileDialog-based image picking (see
        // CameraManager::SetCameraImageForAutomation) so tests can create/update a camera's
        // image (main, or an FG1 layer) at a known grid cell without driving a native file
        // picker.
        nlohmann::json HandleSetCameraImage(EditorMainWindow* mainWindow, const nlohmann::json& request)
        {
            EditorTab* tab = RequireCurrentTab(mainWindow);
            if (!request.contains("x") || !request.contains("y") || !request.contains("image_path"))
            {
                throw CommandError("'x', 'y' and 'image_path' are required");
            }

            const int x = request.at("x").get<int>();
            const int y = request.at("y").get<int>();
            const QString imagePath = QString::fromStdString(request.at("image_path").get<std::string>());

            static const std::map<std::string, TabImageIdx> kLayers = {
                {"main", TabImageIdx::Main},
                {"foreground", TabImageIdx::Foreground},
                {"background", TabImageIdx::Background},
                {"foreground_well", TabImageIdx::ForegroundWell},
                {"background_well", TabImageIdx::BackgroundWell},
            };
            const std::string layer = request.value("layer", std::string("main"));
            const auto it = kLayers.find(layer);
            if (it == kLayers.end())
            {
                throw CommandError("unknown 'layer': " + layer);
            }

            QPixmap img(imagePath);

            nlohmann::json result = nlohmann::json::object();
            result["ok"] = CameraManager::SetCameraImageForAutomation(tab, x, y, it->second, img);
            return result;
        }
    }

    std::optional<nlohmann::json> TryExecuteSceneCommand(EditorMainWindow* mainWindow, const std::string& cmd, const nlohmann::json& request)
    {
        if (cmd == "get_scene_items")
        {
            return HandleGetSceneItems(mainWindow, request);
        }
        if (cmd == "get_model_json")
        {
            return HandleGetModelJson(mainWindow, request);
        }
        if (cmd == "links")
        {
            // The links the overlay draws now, computed (not pixels): "mode" ("off", "selection", "all") sets what is shown first
            if (request.contains("mode"))
            {
                const std::string m = request.at("mode").get<std::string>();
                mainWindow->SetLinkMode(m == "off" ? 0 : (m == "all" ? 2 : 1));
            }
            EditorTab* tab = RequireCurrentTab(mainWindow);
            LinkOverlay* links = tab->Links();
            const auto endpoint = [](const SwitchEndpoint& e)
            {
                return nlohmann::json{{"tlv", e.mTlv}, {"x", e.mObject->XPos()}, {"y", e.mObject->YPos()}, {"field", e.mField}, {"id", e.mId.ToString()}};
            };
            nlohmann::json result = nlohmann::json::object();
            result["mode"] = mainWindow->LinkMode();
            nlohmann::json sw = nlohmann::json::array();
            for (const SwitchGraph::Link& l : links->VisibleSwitchLinks())
            {
                nlohmann::json j = {{"id", l.mWriter->mId.ToString()}, {"operation", l.mWriter->mOperation}, {"writer", endpoint(*l.mWriter)}, {"reader", endpoint(*l.mReader)}};
                sw.push_back(j);
            }
            result["switchLinks"] = sw;
            nlohmann::json exits = nlohmann::json::array();
            for (const LinkOverlay::VisibleExit& e : links->VisibleExits())
            {
                nlohmann::json j;
                j["tlv"] = ReflectedFields::Of(*e.mObject).mTlv;
                j["x"] = e.mObject->XPos();
                j["y"] = e.mObject->YPos();
                j["label"] = e.mTarget.mLabel;
                j["describe"] = LinkTargets::Describe(e.mTarget, tab->GetModel().LevelName(), tab->GetModel().GetPathId());
                j["result"] = static_cast<int>(e.mResolved.mResult);
                j["samePath"] = e.mResolved.mSamePath;
                j["file"] = e.mResolved.mFile;
                j["hasObject"] = e.mResolved.mHasObject;
                j["objectTlv"] = e.mResolved.mObjectTlv;
                j["objectX"] = e.mResolved.mObjectX;
                j["objectY"] = e.mResolved.mObjectY;
                j["message"] = e.mResolved.mMessage;
                j["badge"] = !e.mBadge.isEmpty();
                j["pending"] = e.mResolved.mResult == ResolvedTarget::Result::Pending;
                exits.push_back(j);
            }
            result["exits"] = exits;
            nlohmann::json markers = nlohmann::json::array();
            for (const LinkOverlay::Marker& m : links->Markers())
            {
                markers.push_back({{"tlv", ReflectedFields::Of(*m.mObject).mTlv}, {"x", m.mObject->XPos()}, {"y", m.mObject->YPos()}, {"text", m.mText}});
            }
            result["markers"] = markers;
            nlohmann::json tags = nlohmann::json::array();
            for (const LinkOverlay::GlobalTag& t : links->GlobalTags())
            {
                tags.push_back({{"tlv", ReflectedFields::Of(*t.mObject).mTlv}, {"x", t.mObject->XPos()}, {"y", t.mObject->YPos()}, {"text", t.mText}, {"name", t.mName}});
            }
            result["globalTags"] = tags;
            // The drawn lines at the view's zoom (or "scale"): where each goes, its label, and how long the layout took (a first build, so the time is the whole work)
            {
                QGraphicsView* view = tab->GetScene().views().at(0);
                const qreal scale = request.value("scale", view->transform().m11());
                if (request.value("measure", false))
                {
                    const LinkOverlay::Timing t = links->MeasureLayouts(1.0 / scale);
                    result["fullMicros"] = t.mFull;
                    result["zoomStepMicros"] = t.mZoomStep;
                    result["modelChangeStepMicros"] = t.mModelChangeStep;
                }
                links->BuildFullLayoutNow();
                const LinkOverlay::Layout& layout = links->LayoutFor(1.0 / scale, true, false);
                nlohmann::json drawn = nlohmann::json::array();
                for (const LinkOverlay::DrawnLink& l : layout.mLinks)
                {
                    nlohmann::json line = nlohmann::json::array();
                    for (const QPointF& p : l.mLine)
                    {
                        line.push_back({p.x(), p.y()});
                    }
                    nlohmann::json j = {{"switch", l.mIsSwitch}, {"line", line}, {"label", l.mLabel.toStdString()}, {"manualRoute", l.mManualRoute}, {"manualLabel", l.mManualLabel}, {"labelT", l.mLabelT}};
                    j["labelBox"] = l.mLabelBox.isEmpty() ? nlohmann::json() : nlohmann::json::array({l.mLabelBox.x(), l.mLabelBox.y(), l.mLabelBox.width(), l.mLabelBox.height()});
                    if (l.mIsSwitch)
                    {
                        j["writer"] = {{"x", l.mFrom->XPos()}, {"y", l.mFrom->YPos()}, {"tlv", ReflectedFields::Of(*l.mFrom).mTlv}};
                        j["reader"] = {{"x", l.mTo->XPos()}, {"y", l.mTo->YPos()}, {"tlv", ReflectedFields::Of(*l.mTo).mTlv}};
                    }
                    drawn.push_back(j);
                }
                result["drawn"] = drawn;
                nlohmann::json tagBoxes = nlohmann::json::array();
                for (const LinkOverlay::TagBox& t : layout.mTags)
                {
                    tagBoxes.push_back({t.mBox.x(), t.mBox.y(), t.mBox.width(), t.mBox.height()});
                }
                result["tagBoxes"] = tagBoxes;
                nlohmann::json objectBoxes = nlohmann::json::array();
                for (const QRectF& b : layout.mObjectBoxes)
                {
                    objectBoxes.push_back({b.x(), b.y(), b.width(), b.height()});
                }
                result["objectBoxes"] = objectBoxes;
                result["layoutMicros"] = links->LastLayoutMicros();
            }
            result["pending"] = links->PendingExits();
            result["buildMicros"] = links->LastBuildMicros();
            result["endpoints"] = static_cast<int>(links->Graph().Endpoints().size());
            return result;
        }
        if (cmd == "link_hover" || cmd == "link_press_swallowed")
        {
            // What the cursor over a scene point would do ("none", "handle", "line", "label"), and whether a press there is taken by the link overlay (a near miss is swallowed, so the selection stays)
            EditorTab* tab = RequireCurrentTab(mainWindow);
            LinkOverlay* links = tab->Links();
            QGraphicsView* view = tab->GetScene().views().at(0);
            links->BuildFullLayoutNow();
            links->LayoutFor(1.0 / view->transform().m11(), true, false);
            const QPointF at(request.at("x").get<double>(), request.at("y").get<double>());
            nlohmann::json result = nlohmann::json::object();
            if (cmd == "link_press_swallowed")
            {
                result["swallowed"] = links->OnPress(at);
                links->OnRelease(at);
                return result;
            }
            static const char* names[] = {"none", "handle", "line", "label"};
            result["kind"] = names[static_cast<int>(links->HoverAt(at))];
            return result;
        }
        if (cmd == "link_route_drag" || cmd == "link_label_drag" || cmd == "link_route_reset")
        {
            // The link (writer and reader are {x,y} of the objects, fields by label, empty: the only one) is dragged as the mouse would: a press on its line at "from" (scene), moves to "to", a release;
            // a reset is the context action. The layout of the view's zoom is what is picked from.
            EditorTab* tab = RequireCurrentTab(mainWindow);
            LinkOverlay* links = tab->Links();
            QGraphicsView* view = tab->GetScene().views().at(0);
            links->BuildFullLayoutNow();
            links->LayoutFor(1.0 / view->transform().m11(), true, false);
            nlohmann::json result = nlohmann::json::object();
            if (cmd == "link_route_reset")
            {
                LinkRouteStore::Entry key;
                if (!links->LinkAt(QPointF(request.at("x").get<double>(), request.at("y").get<double>()), key))
                {
                    result["ok"] = false;
                    return result;
                }
                links->ResetRoute(key);
                result["ok"] = true;
                return result;
            }
            const QPointF from(request.at("from_x").get<double>(), request.at("from_y").get<double>());
            const QPointF to(request.at("to_x").get<double>(), request.at("to_y").get<double>());
            const bool pressed = links->OnPress(from);
            result["pressed"] = pressed;
            if (pressed)
            {
                links->OnMove(to);
                links->OnRelease(to);
            }
            result["ok"] = pressed;
            return result;
        }
        if (cmd == "connect_switch" || cmd == "disconnect_switch")
        {
            // Finds the objects by TLV and top left, as the drag or the menu would (fields by label, empty: the only one): "writer"/"reader" are {tlv,x,y,field}
            EditorTab* tab = RequireCurrentTab(mainWindow);
            const auto find = [&](const nlohmann::json& j) -> MapObjectBase*
            {
                for (const auto& camera : tab->GetModel().GetCameras())
                {
                    for (const auto& o : camera->mMapObjects)
                    {
                        if (o->XPos() == j.at("x").get<int>() && o->YPos() == j.at("y").get<int>() && ReflectedFields::Of(*o).mTlv == j.at("tlv").get<std::string>())
                        {
                            return o.get();
                        }
                    }
                }
                return nullptr;
            };
            nlohmann::json r = nlohmann::json::object();
            if (cmd == "connect_switch")
            {
                MapObjectBase* w = find(request.at("writer"));
                MapObjectBase* rd = find(request.at("reader"));
                r["ok"] = w && rd && tab->ConnectSwitch(w, request.at("writer").value("field", std::string()), rd, request.at("reader").value("field", std::string()));
            }
            else
            {
                MapObjectBase* o = find(request.at("object"));
                r["ok"] = o && tab->DisconnectSwitch(o, request.at("object").value("field", std::string()));
            }
            return r;
        }
        if (cmd.rfind("game_", 0) == 0)
        {
            // The game node (the open mod's game_config.json): what the Game panel does, as commands
            GameConfigPanel* panel = mainWindow->GamePanel();
            if (cmd == "game_show")
            {
                mainWindow->ShowGame();
            }
            else if (cmd == "game_hide")
            {
                mainWindow->HideGame();
            }
            GameConfigDocument* doc = mainWindow->GameDocument();
            if (!doc || !panel)
            {
                throw CommandError("no mod is open, so there is no game config");
            }
            std::string error;
            const auto str = [&](const char* key) { return request.at(key).get<std::string>(); };
            nlohmann::json r = nlohmann::json::object();
            bool ok = true;
            if (cmd == "game_state")
            {
                r["json"] = doc->Json();
                r["dirty"] = !doc->IsClean();
                r["inherited"] = doc->IsInherited();
                r["file"] = doc->FileName().toStdString();
                r["undo_text"] = doc->Undo().undoText().toStdString();
                r["names"] = nlohmann::json::array();
                for (const auto& [id, name] : doc->CurrentNames())
                {
                    r["names"].push_back({id, name});
                }
                r["pending_path_renames"] = nlohmann::json::array();
                for (const auto& [from, to] : doc->PendingPathRenames())
                {
                    r["pending_path_renames"].push_back({from, to});
                }
            }
            else if (cmd == "game_add_switch")
            {
                ok = panel->AddSwitch(str("name"), &error);
            }
            else if (cmd == "game_rename_switch")
            {
                ok = panel->RenameSwitch(str("from"), str("to"), &error);
            }
            else if (cmd == "game_delete_switch")
            {
                ok = panel->DeleteSwitch(str("name"), &error);
            }
            else if (cmd == "game_usages")
            {
                r["usages"] = nlohmann::json::array();
                for (const QString& u : panel->UsagesOf(str("name")))
                {
                    r["usages"].push_back(u.toStdString());
                }
            }
            else if (cmd == "game_add_row")
            {
                ok = panel->AddRow(str("table"), &error);
            }
            else if (cmd == "game_delete_row")
            {
                ok = panel->DeleteRow(str("table"), request.at("row").get<int>(), &error);
            }
            else if (cmd == "game_set_cell")
            {
                ok = panel->SetCell(str("table"), request.at("row").get<int>(), request.at("column").get<int>(), QString::fromStdString(str("text")), &error);
            }
            else if (cmd == "game_set_flow")
            {
                ok = panel->SetFlow(str("key"), QString::fromStdString(str("text")), &error);
            }
            else if (cmd == "game_select_rule")
            {
                panel->SelectRule(request.at("row").get<int>());
            }
            else if (cmd == "game_select_ending")
            {
                panel->SelectEnding(request.at("row").get<int>());
            }
            else if (cmd == "game_table")
            {
                // The cells the document says and the cells the widget shows (they must be equal)
                const auto toJson = [](const std::vector<std::vector<QString>>& rows)
                {
                    nlohmann::json out = nlohmann::json::array();
                    for (const auto& row : rows)
                    {
                        nlohmann::json cells = nlohmann::json::array();
                        for (const QString& c : row)
                        {
                            cells.push_back(c.toStdString());
                        }
                        out.push_back(cells);
                    }
                    return out;
                };
                r["rows"] = toJson(panel->TableText(str("table")));
                r["shown"] = toJson(panel->ShownText(str("table")));
                r["hscroll"] = panel->TableNeedsHorizontalScroll(str("table"));
                // the cells that hold a level no level has (kept as typed, shown in red)
                r["unknownLevels"] = nlohmann::json::array();
                for (std::size_t row = 0; row < panel->ShownText(str("table")).size(); ++row)
                {
                    for (int col = 0; col < 12; ++col)
                    {
                        if (panel->CellHasUnknownLevel(str("table"), static_cast<int>(row), col))
                        {
                            r["unknownLevels"].push_back({static_cast<int>(row), col});
                        }
                    }
                }
            }
            else if (cmd == "game_flow")
            {
                r["document"] = nlohmann::json::array();
                for (const std::string& key : GameConfigPanel::FlowKeys())
                {
                    r["document"].push_back(panel->FlowText(key).toStdString());
                }
                r["startWarnings"] = nlohmann::json::array();
                for (const QString& w : panel->StartWarnings())
                {
                    r["startWarnings"].push_back(w.toStdString());
                }
                r["unknownLevels"] = nlohmann::json::array();
                for (const std::string& key : GameConfigPanel::FlowKeys())
                {
                    if (panel->FlowHasUnknownLevel(key))
                    {
                        r["unknownLevels"].push_back(key);
                    }
                }
                r["shown"] = nlohmann::json::array();
                for (const QString& text : panel->ShownFlow())
                {
                    r["shown"].push_back(text.toStdString());
                }
            }
            else if (cmd == "game_save")
            {
                ok = mainWindow->SaveGame();
                if (!ok)
                {
                    error = doc->ReadOnlyReason().empty() ? "could not write the file" : doc->ReadOnlyReason();
                }
            }
            else if (cmd == "game_undo")
            {
                doc->Undo().undo();
            }
            else if (cmd == "game_redo")
            {
                doc->Undo().redo();
            }
            else if (cmd != "game_show" && cmd != "game_hide")
            {
                throw CommandError("unknown game command: " + cmd);
            }
            r["ok"] = ok;
            if (!ok)
            {
                r["error"] = error;
            }
            return r;
        }
        if (cmd.rfind("colours_", 0) == 0)
        {
            // The colour tables of the level (the Level panel) or of the current path (an AE ender path's own): what the Tints and Palettes tables do, as commands
            const bool onPath = request.value("target", std::string("level")) == "path";
            ColoursEditor* editor = onPath ? RequireCurrentTab(mainWindow)->Colours() : mainWindow->LevelColoursEditor();
            std::string error;
            bool ok = true;
            const auto str = [&](const char* key) { return request.at(key).get<std::string>(); };
            nlohmann::json r = nlohmann::json::object();
            if (cmd == "colours_add_tint")
            {
                ok = editor->AddTint(request.value("class", std::string()), &error);
            }
            else if (cmd == "colours_set_tint")
            {
                ok = editor->SetTint(str("class"), request.at("r").get<int>(), request.at("g").get<int>(), request.at("b").get<int>(), &error);
            }
            else if (cmd == "colours_remove_tint")
            {
                ok = editor->RemoveTint(str("class"), &error);
            }
            else if (cmd == "colours_set_tint_class")
            {
                ok = editor->SetTintClass(str("from"), str("to"), &error);
            }
            else if (cmd == "colours_add_palette")
            {
                ok = editor->AddPalette(request.value("class", std::string()), &error);
            }
            else if (cmd == "colours_set_palette")
            {
                ok = editor->SetPalette(str("class"), str("file"), &error);
            }
            else if (cmd == "colours_remove_palette")
            {
                ok = editor->RemovePalette(str("class"), &error);
            }
            else if (cmd == "colours_set_palette_class")
            {
                ok = editor->SetPaletteClass(str("from"), str("to"), &error);
            }
            else if (cmd == "colours_override")
            {
                editor->SetOverrideChecked(request.at("on").get<bool>());
            }
            else if (cmd != "colours_state")
            {
                throw CommandError("unknown colours command: " + cmd);
            }
            // (the state is always answered: the tables as the model has them and as the widgets show them)
            const auto rows = [](const std::vector<std::vector<QString>>& cells)
            {
                nlohmann::json out = nlohmann::json::array();
                for (const auto& row : cells)
                {
                    nlohmann::json j = nlohmann::json::array();
                    for (const QString& c : row)
                    {
                        j.push_back(c.toStdString());
                    }
                    out.push_back(j);
                }
                return out;
            };
            r["tints"] = nlohmann::json::object();
            for (const auto& [cls, rgb] : editor->Tables().mTints)
            {
                r["tints"][cls] = {rgb[0], rgb[1], rgb[2]};
            }
            r["palettes"] = nlohmann::json::object();
            for (const auto& [cls, file] : editor->Tables().mPalettes)
            {
                r["palettes"][cls] = file;
            }
            r["shownTints"] = rows(editor->ShownTints());
            r["shownPalettes"] = rows(editor->ShownPalettes());
            r["editable"] = editor->Editable();
            r["note"] = editor->ShownNote().toStdString();
            r["visible"] = !editor->isHidden();
            r["overrideShown"] = editor->OverrideShown();
            r["overridden"] = editor->Overridden();
            r["ok"] = ok;
            if (!ok)
            {
                r["error"] = error;
            }
            return r;
        }
        if (cmd == "open_mod")
        {
            // Opens a mod's folder (File > Mod > Open): "dir"
            return nlohmann::json{{"opened", mainWindow->OpenModDirectory(QString::fromStdString(request.at("dir").get<std::string>()))}};
        }
        if (cmd == "mod_level")
        {
            // The mod's levels (the mod tree's New Level, Rename and Delete) and what the level drop-downs offer, as commands
            const std::string op = request.at("op").get<std::string>();
            QString error;
            bool ok = true;
            nlohmann::json r = nlohmann::json::object();
            if (op == "add")
            {
                ok = mainWindow->AddModLevel(QString::fromStdString(request.at("name").get<std::string>()), QString::fromStdString(request.value("copy_from", std::string())), &error);
            }
            else if (op == "rename")
            {
                ok = mainWindow->RenameModLevel(QString::fromStdString(request.at("from").get<std::string>()), QString::fromStdString(request.at("to").get<std::string>()), &error);
            }
            else if (op == "delete")
            {
                ok = mainWindow->DeleteModLevel(QString::fromStdString(request.at("name").get<std::string>()), &error);
            }
            else if (op == "usages")
            {
                r["usages"] = nlohmann::json::array();
                for (const QString& u : mainWindow->ModLevelUsages(QString::fromStdString(request.at("name").get<std::string>())))
                {
                    r["usages"].push_back(u.toStdString());
                }
            }
            else if (op == "names")
            {
                const GameType game = request.value("game", std::string("ae")) == "ao" ? GameType::eAo : GameType::eAe;
                r["names"] = nlohmann::json::array();
                for (const QString& n : mainWindow->Levels(game).Names())
                {
                    r["names"].push_back(n.toStdString());
                }
            }
            else
            {
                throw CommandError("unknown mod_level op: " + op);
            }
            r["ok"] = ok;
            if (!ok)
            {
                r["error"] = error.toStdString();
            }
            return r;
        }
        if (cmd == "resize_window")
        {
            // The main window's size, for screenshots (offscreen windows are small)
            mainWindow->resize(request.at("width").get<int>(), request.at("height").get<int>());
            return nlohmann::json::object();
        }
        if (cmd == "memory_report")
        {
            // What holds memory (view state): the decoded pictures of the one store (all tabs), the budget, the sprites, this process's resident size. "budget_mb" sets the decoded budget first.
            EditorTab* tab = RequireCurrentTab(mainWindow);
            ImageStore& store = tab->Images();
            if (request.contains("budget_mb"))
            {
                store.SetDecodedBudget(request.at("budget_mb").get<long long>() * 1024 * 1024);
            }
            nlohmann::json r = nlohmann::json::object();
            r["decodedBytes"] = store.MemoryBytes();
            r["decodedCount"] = store.DecodedCount();
            r["records"] = store.RecordCount();
            r["placeholders"] = store.PlaceholderCount();
            r["syncDecodes"] = store.SyncDecodeCount();
            r["spilled"] = store.SpilledCount();
            r["budgetBytes"] = store.DecodedBudget();
            r["historyOnlyBytes"] = store.HistoryOnlyBytes();
            qint64 sprites = 0;
            if (tab->GetSpriteContext())
            {
                sprites = tab->GetSpriteContext()->LoaderFor(tab->GetModel().Game()).MemoryBytes();
            }
            r["spriteBytes"] = sprites;
            qint64 rss = 0;
            QFile status("/proc/self/status");
            if (status.open(QIODevice::ReadOnly))
            {
                for (const QByteArray& line : status.readAll().split('\n'))
                {
                    if (line.startsWith("VmRSS:"))
                    {
                        rss = line.mid(6).trimmed().split(' ').first().toLongLong() * 1024;
                    }
                }
            }
            r["rssBytes"] = rss;
            return r;
        }
        if (cmd == "recent_lists")
        {
            // The recent mods and paths with whether each is still there (the menus are rebuilt first); "clear": "mods"|"paths" clears one
            if (request.contains("clear"))
            {
                mainWindow->ClearRecent(QString::fromStdString(request.at("clear").get<std::string>()));
            }
            mainWindow->RebuildRecentMenus();
            nlohmann::json r = nlohmann::json::object();
            for (const char* kind : {"mods", "paths"})
            {
                nlohmann::json list = nlohmann::json::array();
                for (const QString& p : mainWindow->RecentList(kind))
                {
                    const bool exists = std::string(kind) == "mods" ? QFileInfo(p + "/modinfo.json").isFile() : QFileInfo(p).isFile();
                    list.push_back({{"path", p.toStdString()}, {"exists", exists}});
                }
                r[kind] = list;
            }
            return r;
        }
        if (cmd == "find_leads_here")
        {
            // Starts the scan for the selected object (the results come in between events: poll "leads_here")
            EditorTab* tab = RequireCurrentTab(mainWindow);
            nlohmann::json r = nlohmann::json::object();
            r["started"] = false;
            for (const SelectionHandle& h : tab->GetSelection().Handles())
            {
                if (h.mObject)
                {
                    r["started"] = mainWindow->FindLeadsHere(tab, h.mObject);
                    break;
                }
            }
            return r;
        }
        if (cmd == "leads_here")
        {
            EditorTab* tab = RequireCurrentTab(mainWindow);
            nlohmann::json r = nlohmann::json::object();
            const LeadsHereScanner* s = tab->LeadsHere()->Scanner();
            r["scanning"] = s != nullptr && !s->IsDone();
            r["scanned"] = s ? s->Scanned() : 0;
            r["total"] = s ? s->Total() : 0;
            nlohmann::json results = nlohmann::json::array();
            if (s)
            {
                for (const LeadSource& l : s->Results())
                {
                    results.push_back({{"file", l.mFile.toStdString()}, {"level", l.mLevel}, {"path", l.mPath}, {"tlv", l.mTlv}, {"x", l.mX}, {"y", l.mY}, {"label", l.mLabel}, {"describe", l.mDescribe}});
                }
            }
            r["results"] = results;
            if (request.contains("follow") && s && request.at("follow").get<int>() < static_cast<int>(s->Results().size()))
            {
                r["followed"] = mainWindow->FollowLead(tab, s->Results()[static_cast<size_t>(request.at("follow").get<int>())]);
            }
            return r;
        }
        if (cmd == "switches_panel")
        {
            EditorTab* tab = RequireCurrentTab(mainWindow);
            if (request.contains("click"))
            {
                tab->Switches()->ActivateId(request.at("click").get<std::string>());
            }
            nlohmann::json rows = nlohmann::json::array();
            for (const SwitchesPanel::Row& r : tab->Switches()->Rows())
            {
                rows.push_back({{"id", r.mId}, {"writers", r.mWriters}, {"readers", r.mReaders}, {"writerCount", r.mWriterCount}, {"readerCount", r.mReaderCount}, {"note", r.mNote}});
            }
            return nlohmann::json{{"rows", rows}, {"freeId", tab->Switches()->LowestFreeId()}};
        }
        if (cmd == "show_path")
        {
            // Brings the path tab that was last current to the front (a settings tab being current has no scene to look at)
            EditorTab* tab = RequireCurrentTab(mainWindow);
            mainWindow->MakeTabCurrent(tab);
            return nlohmann::json::object();
        }
        if (cmd == "reset_picture_position")
        {
            // The context action "Reset picture position" of the object with this TLV name and top left
            EditorTab* tab = RequireCurrentTab(mainWindow);
            nlohmann::json result = nlohmann::json::object();
            result["reset"] = false;
            for (const auto& camera : tab->GetModel().GetCameras())
            {
                for (const auto& object : camera->mMapObjects)
                {
                    if (object->XPos() == request.at("x").get<int>() && object->YPos() == request.at("y").get<int>() && ReflectedFields::Of(*object).mTlv == request.at("tlv").get<std::string>())
                    {
                        tab->ResetPicturePosition(object.get());
                        result["reset"] = true;
                        return result;
                    }
                }
            }
            return result;
        }
        if (cmd == "select_object_at")
        {
            EditorTab* tab = RequireCurrentTab(mainWindow);
            nlohmann::json r = nlohmann::json::object();
            r["selected"] = tab->SelectObjectAt(request.at("tlv").get<std::string>(), request.at("x").get<int>(), request.at("y").get<int>());
            return r;
        }
        if (cmd == "animate_cost")
        {
            // Steps the animation "ticks" times, drawing the view each time, and says how long a tick takes (the pictures re-resolved and the view's repaint); the animation is off again after
            EditorTab* tab = RequireCurrentTab(mainWindow);
            SpriteContext* sprites = tab->GetSpriteContext();
            QGraphicsView* view = tab->GetScene().views().at(0);
            const int ticks = request.value("ticks", 20);
            // the same redraw without a tick, for the baseline (what a repaint of the view costs by itself)
            QElapsedTimer base;
            base.start();
            for (int i = 0; i < ticks; ++i)
            {
                tab->GetScene().update(view->mapToScene(view->viewport()->rect()).boundingRect());
                view->viewport()->repaint();
            }
            const qint64 baseline = base.nsecsElapsed() / 1000 / std::max(1, ticks);
            sprites->SetAnimating(true);
            view->viewport()->repaint();
            QElapsedTimer timer;
            timer.start();
            for (int i = 0; i < ticks; ++i)
            {
                sprites->AdvanceAnimation();
                tab->GetScene().update(view->mapToScene(view->viewport()->rect()).boundingRect());
                view->viewport()->repaint();
            }
            nlohmann::json r = nlohmann::json::object();
            r["microsPerTick"] = timer.nsecsElapsed() / 1000 / std::max(1, ticks);
            r["baselineMicros"] = baseline;
            sprites->SetAnimating(false);
            view->viewport()->repaint();
            return r;
        }
        if (cmd == "select_and_time_links")
        {
            // Selects an object, then builds the layout of the view's zoom as a repaint would (not a full build): the time a click takes to have its final routes, and whether any link is still straight
            EditorTab* tab = RequireCurrentTab(mainWindow);
            LinkOverlay* links = tab->Links();
            QGraphicsView* view = tab->GetScene().views().at(0);
            const qreal u = 1.0 / view->transform().m11();
            links->BuildFullLayoutNow();
            links->LayoutFor(u, true, false);
            nlohmann::json r = nlohmann::json::object();
            r["selected"] = tab->SelectObjectAt(request.at("tlv").get<std::string>(), request.at("x").get<int>(), request.at("y").get<int>());
            QElapsedTimer timer;
            timer.start();
            links->LayoutFor(u, true, false);
            r["micros"] = timer.nsecsElapsed() / 1000;
            r["layoutMicros"] = links->LastLayoutMicros();
            r["straightPending"] = !links->LayoutIsFinal();
            r["links"] = static_cast<int>(links->GetLayout().mLinks.size());
            return r;
        }
        if (cmd == "go_to_target")
        {
            // Follows exit "index" (default 0) of the selected object, as Edit > Go to target does
            EditorTab* tab = RequireCurrentTab(mainWindow);
            nlohmann::json r = nlohmann::json::object();
            r["went"] = false;
            for (const SelectionHandle& h : tab->GetSelection().Handles())
            {
                if (h.mObject && !LinkTargets::Of(*h.mObject).empty())
                {
                    r["went"] = mainWindow->GoToTargetOf(tab, h.mObject, request.value("index", 0));
                    break;
                }
            }
            return r;
        }
        if (cmd == "go_back" || cmd == "go_forward")
        {
            nlohmann::json r = nlohmann::json::object();
            r["went"] = cmd == "go_back" ? mainWindow->GoBack() : mainWindow->GoForward();
            return r;
        }
        if (cmd == "place")
        {
            const EditorMainWindow::Place p = mainWindow->CurrentPlace();
            return nlohmann::json{{"file", p.mFile.toStdString()}, {"hasObject", p.mHasObject}, {"tlv", p.mTlv}, {"x", p.mX}, {"y", p.mY}, {"position", mainWindow->HistoryPosition()}, {"size", mainWindow->HistorySize()}};
        }
        if (cmd == "show_level")
        {
            // What selecting a level's node in the mod tree does ("level": the level's folder in the open mod), or, with "of_tab": true, the level of the current tab's path
            if (request.value("of_tab", false))
            {
                mainWindow->ShowLevelOfCurrentTab();
            }
            else
            {
                mainWindow->ShowLevel(QString::fromStdString(request.at("level").get<std::string>()));
            }
            return nlohmann::json::object();
        }
        if (cmd == "level_state")
        {
            // The level shown in the Level panel: its file, values, dirty state, read only reason and undo stack (view state), and whether Undo and Save act on it
            const LevelDocument* doc = mainWindow->ShownLevel();
            nlohmann::json result = nlohmann::json::object();
            result["shown"] = doc != nullptr;
            result["current"] = mainWindow->LevelIsCurrent();
            if (doc)
            {
                result["file"] = doc->FileName().toStdString();
                result["level"] = doc->LevelName().toStdString();
                result["dirty"] = !doc->IsClean();
                result["readOnlyReason"] = doc->ReadOnlyReason();
                result["recoveryId"] = doc->RecoveryDocumentId().toStdString();
                const LevelProperties& p = doc->Properties();
                result["reverb"] = p.mReverb;
                result["backgroundMusic"] = p.mBackgroundMusic;
                result["mudsTotal"] = p.mMudsTotal;
                result["mudsGoodEnding"] = p.mMudsGoodEnding;
                result["mudsBadEnding"] = p.mMudsBadEnding;
                result["mudsInLevel"] = p.mMudsInLevel;
                result["undoText"] = const_cast<LevelDocument*>(doc)->Undo().undoText().toStdString();
                result["redoText"] = const_cast<LevelDocument*>(doc)->Undo().redoText().toStdString();
                result["undoCount"] = const_cast<LevelDocument*>(doc)->Undo().count();
            }
            return result;
        }
        if (cmd == "level_values")
        {
            // The level values a path of the current tab shows (its model's), whatever the Level panel shows
            const EditorTab* tab = RequireCurrentTab(mainWindow);
            const LevelProperties& p = tab->GetModel().Level();
            nlohmann::json result = nlohmann::json::object();
            result["known"] = p.mKnown;
            result["reverb"] = p.mReverb;
            result["backgroundMusic"] = p.mBackgroundMusic;
            result["mudsTotal"] = p.mMudsTotal;
            result["mudsGoodEnding"] = p.mMudsGoodEnding;
            result["mudsBadEnding"] = p.mMudsBadEnding;
            result["hint"] = tab->GetModel().LevelEditHint();
            return result;
        }
        if (cmd == "motion_preview")
        {
            // What the motion preview of the selected drill shows (view state)
            EditorTab* tab = RequireCurrentTab(mainWindow);
            const MotionPreviewPanel* panel = tab->GetMotionPreview();
            nlohmann::json result = nlohmann::json::object();
            result["previewing"] = panel->IsPreviewing();
            result["periodFrames"] = panel->CurrentResult().mPeriodFrames;
            result["strokeFrames"] = panel->CurrentResult().mStrokeFrames;
            result["summary"] = panel->Summary().toStdString();
            result["frame"] = panel->CurrentFrame();
            result["drawnX"] = panel->DrawnPosition().x();
            result["drawnY"] = panel->DrawnPosition().y();
            result["playing"] = panel->IsPlaying();
            return result;
        }
        if (cmd == "set_sprite_object")
        {
            // Only the object with this guid draws its sprite ("" for all): the drawing audit's picture of one object
            EditorTab* tab = RequireCurrentTab(mainWindow);
            tab->GetSpriteContext()->SetOnlyObject(QString::fromStdString(request.value("guid", std::string())));
            tab->SpritesChanged();
            return nlohmann::json::object();
        }
        if (cmd == "set_sprite_frame")
        {
            // The frame every sprite is drawn from (the drawing audit compares with the frame the game shows)
            EditorTab* tab = RequireCurrentTab(mainWindow);
            tab->GetSpriteContext()->SetForcedFrame(request.at("frame").get<int>());
            tab->SpritesChanged();
            return nlohmann::json::object();
        }
        if (cmd == "center_view")
        {
            return HandleCenterView(mainWindow, request);
        }
        if (cmd == "scene_to_view")
        {
            return HandleSceneToView(mainWindow, request);
        }
        if (cmd == "save_path_as")
        {
            return HandleSavePathAs(mainWindow, request);
        }
        if (cmd == "open_path")
        {
            return HandleOpenPath(mainWindow, request);
        }
        if (cmd == "add_object")
        {
            return HandleAddObject(mainWindow, request);
        }
        if (cmd == "move_object")
        {
            return HandleMoveObject(mainWindow, request);
        }
        if (cmd == "set_camera_image")
        {
            return HandleSetCameraImage(mainWindow, request);
        }
        return std::nullopt;
    }
}
