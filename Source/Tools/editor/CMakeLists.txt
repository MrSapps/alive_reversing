cmake_minimum_required(VERSION 3.10)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Qt uses the dynamic CRT, so every target in this directory does too and must only link
# *_dynamic_crt libs - see the MSVC CRT comment in the top-level CMakeLists.txt.
set(CMAKE_MSVC_RUNTIME_LIBRARY ${RELIVE_DYNAMIC_CRT})

# Qt 5.15's QList uses stdext::checked_array_iterator, which current MSVC STLs deprecate (STL4043).
if (MSVC)
    add_compile_definitions(_SILENCE_STDEXT_ARR_ITERS_DEPRECATION_WARNING)
endif()

# QtCreator supports the following variables for Android, which are identical to qmake Android variables.
# Check https://doc.qt.io/qt/deployment-android.html for more information.
# They need to be set before the find_package( ...) calls below.

#if(ANDROID)
#    set(ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
#    if (ANDROID_ABI STREQUAL "armeabi-v7a")
#        set(ANDROID_EXTRA_LIBS
#            ${CMAKE_CURRENT_SOURCE_DIR}/path/to/libcrypto.so
#            ${CMAKE_CURRENT_SOURCE_DIR}/path/to/libssl.so)
#    endif()
#endif()

find_package(QT NAMES Qt5 COMPONENTS Widgets Network LinguistTools REQUIRED)
find_package(Qt${QT_VERSION_MAJOR} COMPONENTS Widgets Network LinguistTools REQUIRED)

set(TS_FILES
  Source/rsc/translations/qt-editor_en_GB.ts
  Source/rsc/translations/qt-editor_de_DE.ts)

include_directories(../../../3rdParty/libmodplug/src)
include_directories(../../../3rdParty/EasyLogging++/EasyLogging/src)
include_directories(../../../3rdParty/json/single_include)

include_directories(Source)

add_library(editor_glue_dynamic_crt
    # The relive_lib bits the editor uses, compiled against the dynamic CRT - relive_lib
    # itself uses the static CRT so it can't be linked directly.
    ../../relive_lib/Grid.cpp
    ../../relive_lib/CollisionRaycast.cpp
    ../../relive_lib/CompressionType_4Or5.cpp
    ../../relive_lib/CamDecompressor.cpp
    ../../relive_lib/AnimResources.cpp
    ../../relive_lib/MapWrapper.cpp
    ../../relive_lib/LevelRegistry.cpp
    ../../relive_lib/data_conversion/PNGFile.cpp
    ../../relive_lib/data_conversion/file_system.cpp
    ../../relive_lib/data_conversion/AutoFile.cpp
    ../../relive_lib/data_conversion/guid.cpp
    ../../relive_lib/data_conversion/relive_tlvs_serialization.cpp
    ../../relive_lib/data_conversion/CommonTypesSerialization.cpp
    ../../relive_lib/data_conversion/EditorMapObjects.cpp
    ../../relive_lib/ObjectInit/Placement.cpp
    ../../relive_lib/data_conversion/PathPlacement.cpp
    ../../relive_lib/ObjectInit/SligInit.cpp
    ../../relive_lib/ObjectInit/SlogInit.cpp
    ../../relive_lib/ObjectInit/FixedPositionInit.cpp
    ../../relive_lib/ObjectInit/TrackLineInit.cpp
    ../../relive_lib/ObjectInit/DoorInit.cpp
    ../../relive_lib/ObjectInit/MudokonInit.cpp
    ../../relive_lib/ObjectInit/ScrabInit.cpp
    ../../relive_lib/ObjectInit/ParamiteInit.cpp
    ../../relive_lib/ObjectInit/FleechInit.cpp
    ../../relive_lib/ObjectInit/GlukkonInit.cpp
    ../../relive_lib/ObjectInit/StatusLightInit.cpp
    ../../relive_lib/ObjectInit/LeverInit.cpp
    ../../relive_lib/ObjectInit/MineCarInit.cpp
    ../../relive_lib/ObjectInit/WellInit.cpp
    ../../relive_lib/ObjectInit/LiftInit.cpp
    ../../relive_lib/ObjectInit/PulleyInit.cpp
    ../../relive_lib/ObjectInit/WorkWheelInit.cpp
    ../../relive_lib/ObjectInit/SlamDoorInit.cpp
    ../../relive_lib/ObjectInit/SlurgInit.cpp
    ../../relive_lib/ObjectInit/UxbInit.cpp
    ../../relive_lib/ObjectInit/MineInit.cpp
    ../../relive_lib/ObjectInit/CrawlingSligInit.cpp
    ../../relive_lib/ObjectInit/GreeterInit.cpp
    ../../relive_lib/ObjectInit/DisplayPlacement.cpp
    ../../relive_lib/ObjectInit/RectUse.cpp
    ../../relive_lib/ObjectInit/BirdPortalInit.cpp
    ../../relive_lib/data_conversion/PathAreaBoards.cpp
    ../../relive_lib/LcdFontAtlas.cpp
    ../../relive_lib/LcdLayout.cpp
    ../../relive_lib/MeterLayout.cpp
    ../../relive_lib/LightLayout.cpp
    ../../relive_lib/DrillMotion.cpp
    ../../relive_lib/SpriteDrawOffset.cpp
    ../../relive_lib/PathInfoTypes.cpp
    ../../relive_lib/LevelColours.cpp
    ../../relive_lib/ShadowZoneColour.cpp
    ../../relive_lib/FixedPointMath.cpp
    ../../relive_lib/MathTrig.cpp
    ../../relive_lib/Themes.cpp
    ../../relive_lib/GameConfigMerge.cpp
    ../../relive_lib/LcdMessages.cpp
)
target_include_directories(editor_glue_dynamic_crt PRIVATE
    ../../relive_lib
)
target_link_libraries(editor_glue_dynamic_crt PUBLIC spng_dynamic_crt miniz_dynamic_crt SDL3::SDL3)

add_library(relive_ipc_dynamic_crt
    ../../relive_lib/Ipc/Ipc.cpp
    ../../relive_lib/Ipc/Win32Ipc.cpp
    ../../relive_lib/Ipc/UnixIpc.cpp
)
target_include_directories(relive_ipc_dynamic_crt PRIVATE
    ../../relive_lib
)

set(PROJECT_SOURCES
        Source/GridSnapSettings.hpp
        Source/IGridPointSnapper.hpp
        Source/ClipBoard.cpp
        Source/ClipBoard.hpp
        Source/SetSelectionCommand.cpp
        Source/RecoveryStore.cpp
        Source/RecoveryDialogs.cpp
        Source/RecoveryDialogs.hpp
        Source/RecoveryManager.hpp
        Source/RecoveryStore.hpp
        Source/EditCommand.cpp
        Source/EditCommand.hpp
        Source/PendingEdit.hpp
        Source/SelectionHandle.hpp
        Source/Selection.hpp
        Source/SetSelectionCommand.hpp
        Source/ProgressDialog.hpp
        Source/ProgressDialog.cpp
        Source/ProgressDialog.ui
        Source/TransparencyDialog.hpp
        Source/TransparencyDialog.cpp
        Source/TransparencyDialog.ui
        Source/AddObjectDialog.hpp
        Source/AddObjectDialog.cpp
        Source/AddObjectDialog.ui
        Source/ChangeMapSizeDialog.hpp
        Source/ChangeMapSizeDialog.cpp
        Source/ChangeMapSizeDialog.ui
        Source/CameraManager.cpp
        Source/CameraManager.hpp
        Source/CameraManager.ui
        Source/EditorMod.hpp
        Source/EditorMod.cpp
        Source/ModTreeItem.hpp
        Source/ModTreeItem.cpp
        Source/ModTreeWidget.hpp
        Source/ModTreeWidget.cpp
        Source/NewModDialog.hpp
        Source/NewModDialog.cpp
        Source/NewModDialog.ui
        Source/CollisionConnect.cpp
        Source/CollisionConnect.hpp
        Source/IGraphicsItem.hpp
        Source/main.cpp
        Source/AutomationProtocol.hpp
        Source/AutomationServer.hpp
        Source/AutomationServer.cpp
        Source/GameConfigPanel.cpp
        Source/GameConfigRows.cpp
        Source/ColoursEditor.cpp
        Source/LevelList.cpp
        Source/ModLevels.cpp
        Source/LevelNameProperty.cpp
        Source/SwitchIdProperty.cpp
        Source/Dialogs.cpp
        Source/AutomationCommands.hpp
        Source/AutomationCommands.cpp
        Source/AutomationSceneCommands.hpp
        Source/AutomationSceneCommands.cpp
        Source/AboutDialog.ui
        Source/EditorMainWindow.ui
        Source/EditorTab.ui
        Source/EditorMainWindow.cpp
        Source/EditorMainWindow.hpp
        Source/EditorTab.cpp
        Source/EditorTab.hpp
        Source/EditorGraphicsView.cpp
        Source/EditorGraphicsView.hpp
        Source/FireWidget.cpp
        Source/FireWidget.hpp
        Source/AboutDialog.cpp
        Source/AboutDialog.hpp
        Source/Model.cpp
        Source/Model.hpp
        Source/SpriteLoader.cpp
        Source/PlayFromHere.cpp
        Source/MotionPreview.cpp
        Source/ThemeProperty.cpp
        Source/PathProperties.cpp
    Source/LevelProperties.cpp
    Source/LevelDocument.cpp
    Source/GameConfigDocument.cpp
    Source/SwitchRoles.cpp
    Source/ReflectedFields.cpp
    Source/SwitchGraph.cpp
    Source/SwitchConnect.cpp
    Source/SwitchConnect.hpp
    Source/LinkTargets.cpp
    Source/LinkRoute.cpp
    Source/LinkRouteStore.cpp
    Source/LinkOverlay.cpp
    Source/EditorInfoLayer.cpp
    Source/EditorInfoLayer.hpp
    Source/LeadsHere.cpp
    Source/LeadsHere.hpp
    Source/SwitchesPanel.cpp
    Source/SwitchesPanel.hpp
    Source/LinkOverlay.hpp
        Source/DrillPreview.cpp
        Source/SpriteLoader.hpp
        Source/SpritePlacement.cpp
        Source/PulleyPairs.cpp
        Source/SpritePlacement.hpp
        Source/LcdPreview.cpp
        Source/LcdPreview.hpp
        Source/ModelEdit.hpp
        Source/ModelMutations.cpp
        Source/ModelDisplay.cpp
        Source/EditorCamera.hpp
        Source/CollisionObject.cpp
        Source/CollisionObject.hpp
        Source/ResizeableArrowItem.cpp
        Source/ResizeableArrowItem.hpp
        Source/ResizeableRectItem.cpp
        Source/ResizeableRectItem.hpp
        Source/ImageStore.cpp
        Source/ImageStore.hpp
        Source/CameraGraphicsItem.cpp
        Source/CameraLayersItem.cpp
        Source/CameraGraphicsItem.hpp
        Source/EditorGraphicsScene.cpp
        Source/EditorGraphicsScene.hpp
        Source/TransparencySettings.hpp
        Source/BigSpinBox.cpp
        Source/BigSpinBox.hpp
        Source/PropertyTreeItemBase.hpp
        Source/StringProperty.hpp
        Source/StringProperty.cpp
        Source/ReadOnlyStringProperty.hpp
        Source/ReadOnlyStringProperty.cpp
        Source/PropertyTreeWidget.cpp
        Source/PropertyTreeWidget.hpp
        Source/BasicTypeProperty.hpp
        Source/BasicTypeProperty.cpp
        Source/IntegerType.hpp
        Source/BoolProperty.hpp
        Source/BoolProperty.cpp
        Source/EnumProperty.cpp
        Source/EnumProperty.hpp
        Source/EnumPropertyBase.hpp
        Source/ReflectedEnumProperties.hpp
        Source/ColourPickerProperty.cpp
        Source/ColourPickerProperty.hpp
        ${TS_FILES}
)

#if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
#    qt_create_translation(QM_FILES "${CMAKE_CURRENT_SOURCE_DIR}/Source" ${TS_FILES} OPTIONS -no-obsolete -no-ui-lines -locations none)
#    qt_add_executable(relive-editor ${PROJECT_SOURCES} ${QM_FILES})
#else()
    # Only compile the .ts files to .qm in the build. qt5_create_translation also ran lupdate over
    # the whole source dir whenever a source changed, which slowed builds down and rewrote the
    # checked-in .ts files (dropping existing translations). Refresh them explicitly with:
    #   cmake --build build --target update_translations
    qt5_add_translation(QM_FILES ${TS_FILES})
    add_custom_target(update_translations
        COMMAND Qt5::lupdate "${CMAKE_CURRENT_SOURCE_DIR}/Source" -no-obsolete -no-ui-lines -locations none -ts ${TS_FILES}
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        VERBATIM)
    # The editor's ~6 MB of resources: qt5_add_big_resources embeds them into an object file
    # directly instead of generating (and compiling) a ~27 MB C++ array, which took ~20 s.
    qt5_add_big_resources(EDITOR_RESOURCES Source/resources.qrc)
    if(WIN32)
        set(APP_ICON_RESOURCE_WINDOWS "${CMAKE_CURRENT_SOURCE_DIR}/Source/rsc/icons/relive-editor.rc")
        add_executable(relive-editor ${PROJECT_SOURCES} ${QM_FILES} ${EDITOR_RESOURCES} ${APP_ICON_RESOURCE_WINDOWS})
    else()
        add_executable(relive-editor ${PROJECT_SOURCES} ${QM_FILES} ${EDITOR_RESOURCES})
    endif()
#endif()

if (UNIX)
    SET(INSTAL_BINPATH "${CMAKE_BINARY_DIR}/CommonAppDir")
    install(TARGETS relive-editor DESTINATION "${INSTAL_BINPATH}/ReliveEditor/usr/bin")
endif()

if (MSVC)
    set(MY_PATH "PATH=%PATH%;${Qt5_DIR}/../../../bin")
    set_target_properties(relive-editor PROPERTIES VS_DEBUGGER_ENVIRONMENT "${MY_PATH}")
endif()

target_link_libraries(relive-editor PUBLIC SDL3::SDL3 vorbisfile_dynamic_crt Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Network editor_glue_dynamic_crt relive_ipc_dynamic_crt)

add_executable(relive-editor-automation-cli tools/AutomationCli.cpp Source/AutomationProtocol.hpp)
target_include_directories(relive-editor-automation-cli PRIVATE Source)
target_link_libraries(relive-editor-automation-cli PUBLIC Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Network)

add_executable(EditorAutomationTests
    tests/EditorAutomationTestHelpers.hpp
    tests/EditorAutomationTestHelpers.cpp
    tests/EditorAutomationBasicTests.cpp
    tests/EditorAutomationMultiSelectTests.cpp
    tests/EditorAutomationEditTests.cpp
    tests/EditorAutomationPropertyAndModTests.cpp
    tests/EditorAutomationTreeTests.cpp
    tests/EditorAutomationUndoRoundTripTests.cpp
    tests/EditorAutomationRecoveryTests.cpp
    tests/EditorAutomationSpriteTests.cpp
    tests/EditorAutomationPointTests.cpp
    tests/EditorAutomationLinkRouteTests.cpp
    tests/EditorAutomationPlacementTests.cpp
    tests/EditorAutomationLevelTests.cpp
    tests/EditorAutomationLinksTests.cpp
    tests/EditorAutomationRecentTests.cpp
    tests/EditorAutomationRandomTests.cpp
    tests/EditorAutomationMemoryTests.cpp
    tests/EditorAutomationGameTests.cpp
    tests/EditorAutomationColourTests.cpp
    tests/EditorAutomationModLevelTests.cpp
    Source/AutomationProtocol.hpp)
target_include_directories(EditorAutomationTests PRIVATE Source)
target_link_libraries(EditorAutomationTests PUBLIC googletest_dynamic_crt Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Network Qt${QT_VERSION_MAJOR}::Gui)
target_compile_definitions(EditorAutomationTests PRIVATE RELIVE_EDITOR_PATH="$<TARGET_FILE:relive-editor>" RELIVE_EDITOR_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
# The test files are split up so they build in parallel; the PCH stops each one re-parsing
# gtest, Qt and json.
target_precompile_headers(EditorAutomationTests PRIVATE
    <gtest/gtest.h>
    <nlohmann/json.hpp>
    <QCoreApplication>
    <QImage>
    <QLocalSocket>
    <QProcess>
    <QString>)
add_test(NAME EditorAutomationTests COMMAND EditorAutomationTests)

# Plain unit tests for pure placement math (GridPlacement.hpp) - no Qt/GUI dependency at all,
# unlike EditorAutomationTests above which drives the real editor process end-to-end.
add_executable(GridPlacementTests tests/GridPlacementTests.cpp Source/GridPlacement.hpp)
target_include_directories(GridPlacementTests PRIVATE Source)
target_link_libraries(GridPlacementTests PUBLIC googletest_dynamic_crt)
add_test(NAME GridPlacementTests COMMAND GridPlacementTests)

# Model tests: the editor's Model (and what it needs) without any widgets, scene or editor
# process. EditorCamera holds QPixmaps, so the tests link Qt5::Gui and create a QGuiApplication
# (run them with QT_QPA_PLATFORM=offscreen). Only *_dynamic_crt libs, like every editor target.
add_executable(EditorModelTests
    tests/EditorModelTests.cpp
    tests/SwitchTests.cpp
    tests/ReflectionCoverageTests.cpp
    tests/SpriteTests.cpp
    tests/DisplayDumpTests.cpp
    Source/SpriteLoader.cpp
    Source/PlayFromHere.cpp
    Source/PathProperties.cpp
    Source/LevelProperties.cpp
    Source/LevelDocument.cpp
    Source/ModLevels.cpp
    Source/LevelList.cpp
    Source/GameConfigDocument.cpp
    Source/GameConfigRows.cpp
    Source/SwitchRoles.cpp
    Source/ReflectedFields.cpp
    Source/SwitchGraph.cpp
    Source/SwitchConnect.cpp
    Source/LinkTargets.cpp
    Source/LinkRoute.cpp
    Source/LinkRouteStore.cpp
    tests/LinkRouteTests.cpp
    Source/DrillPreview.cpp
    Source/SpriteLoader.hpp
    Source/SpritePlacement.cpp
    Source/PulleyPairs.cpp
    Source/EditorMod.cpp
    Source/SpritePlacement.hpp
    Source/LcdPreview.cpp
    Source/LcdPreview.hpp
    Source/Model.cpp
    Source/Model.hpp
    Source/ModelEdit.hpp
    Source/ModelMutations.cpp
    Source/ModelDisplay.cpp
    Source/CollisionObject.cpp
    Source/CollisionObject.hpp
    Source/RecoveryStore.cpp
    Source/RecoveryStore.hpp
    Source/EditCommand.cpp
    Source/EditCommand.hpp
    Source/ImageStore.cpp
    Source/ImageStore.hpp
    Source/EditorCamera.hpp)
target_include_directories(EditorModelTests PRIVATE Source)
# RELIVE_EDITOR_FUZZ_PATHS: ":" separated real path files for the random test (e.g. big paths of both games); the fixtures are always used
set(RELIVE_EDITOR_FUZZ_PATHS "" CACHE STRING "Real path.json files, separated by colons, for ModelRandomReal")
target_compile_definitions(EditorModelTests PRIVATE RELIVE_EDITOR_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" RELIVE_EDITOR_FUZZ_PATHS="${RELIVE_EDITOR_FUZZ_PATHS}")
# QUndoCommand/QUndoStack are in Qt Widgets (no widget is created: the tests only use a QGuiApplication).
target_link_libraries(EditorModelTests PUBLIC googletest_dynamic_crt editor_glue_dynamic_crt Qt${QT_VERSION_MAJOR}::Gui Qt${QT_VERSION_MAJOR}::Widgets)
add_test(NAME EditorModelTests COMMAND EditorModelTests)

# An original level opened and saved without an edit gives the same json (apart from fields the game does not read), over every path of the converted data. Needs
# RELIVE_AE_DATA_DIR / RELIVE_AO_DATA_DIR (the game's data directories, see Source/relive/CMakeLists.txt): passes without running anything if they are not set.
foreach (game AE AO)
    if (RELIVE_${game}_DATA_DIR)
        add_test(NAME EditorRoundTrip${game} COMMAND EditorModelTests --gtest_filter=ModelPlacement.ConvertedGameDataRoundTripsAndPlacementIsStable)
        set_tests_properties(EditorRoundTrip${game} PROPERTIES ENVIRONMENT "RELIVE_EDITOR_ROUNDTRIP_DIR=${RELIVE_${game}_DATA_DIR};QT_QPA_PLATFORM=offscreen;ASAN_OPTIONS=detect_leaks=0")
    endif()
endforeach()

# The display rules and the sprite anchors against every row of the spawn dump (tests/DisplayDumpTests.cpp). Needs the untouched converted data and the dump's tsv files:
#   -DRELIVE_EDITOR_ORIGINAL_DATA=<dir with ae/relive_data and ao/relive_data> -DRELIVE_EDITOR_SPAWN_DUMP=<dir with ae_*.tsv and ao_*.tsv>
if (RELIVE_EDITOR_ORIGINAL_DATA AND RELIVE_EDITOR_SPAWN_DUMP)
    add_test(NAME EditorDisplayPlacementDump COMMAND EditorModelTests --gtest_filter=DisplayPlacementDump.*)
    set_tests_properties(EditorDisplayPlacementDump PROPERTIES ENVIRONMENT "RELIVE_EDITOR_ORIGINAL_DATA=${RELIVE_EDITOR_ORIGINAL_DATA};RELIVE_EDITOR_SPAWN_DUMP=${RELIVE_EDITOR_SPAWN_DUMP};QT_QPA_PLATFORM=offscreen;ASAN_OPTIONS=detect_leaks=0")
endif()
