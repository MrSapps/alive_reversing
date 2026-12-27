if(UNIX)
  SET(INSTAL_BINPATH "bin")
elseif(WIN32)
  SET(INSTAL_BINPATH ".")
endif()

add_executable(relive MACOSX_BUNDLE WIN32
    Exe.cpp
    resource.rc
    resource.h
    app.ico)

target_include_directories(relive PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include>
    PRIVATE ${CMAKE_BINARY_DIR})
target_compile_features(relive
    PRIVATE cxx_auto_type
    PRIVATE cxx_variadic_templates)
target_compile_definitions(relive PRIVATE "_CRT_SECURE_NO_WARNINGS")
target_link_libraries(relive relive_lib relive_ipc project_warnings SDL3::SDL3)
export(TARGETS relive FILE relive.cmake)

if (UNIX)
SET(INSTAL_BINPATH "${CMAKE_BINARY_DIR}/CommonAppDir")
install(TARGETS relive DESTINATION "${INSTAL_BINPATH}/Relive/usr/bin")
else()
install(TARGETS relive DESTINATION "${INSTAL_BINPATH}" BUNDLE DESTINATION . RUNTIME DESTINATION .)
endif()

if (MSVC)
    target_compile_options(relive PRIVATE /W4 /wd4996 /WX /MP)
endif()

if (MSVC AND CMAKE_GENERATOR MATCHES "Visual Studio")
    if (WIN32)
        add_custom_command(TARGET relive POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_FILE:SDL3::SDL3>"
                "$<TARGET_FILE_DIR:relive>")

        install(FILES
                "$<TARGET_FILE:SDL3::SDL3>"
                DESTINATION .
        )
    endif()
endif()


if (APPLE)
    # Fix link path to look in the bundle
add_custom_command(TARGET relive POST_BUILD
                   COMMAND ${CMAKE_INSTALL_NAME_TOOL} -change /usr/local/opt/sdl2/lib/libSDL2-2.0.0.dylib @executable_path/../Frameworks/libSDL2.dylib $<TARGET_FILE:relive>
                   COMMENT "Fixing up libSDL2.dylib rpath")
   
    INSTALL(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../../build/Frameworks/libSDL2.dylib" DESTINATION "relive.app/Contents/Frameworks")
    INSTALL(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../../build/Frameworks/libMoltenVK.dylib" DESTINATION "relive.app/Contents/Frameworks")
endif()

# -help prints the usage and exits without starting the game (not on Windows, where it also
# shows a message box that would block the test)
if (NOT WIN32)
    add_test(NAME relive_help COMMAND relive -help)
    set_tests_properties(relive_help PROPERTIES PASS_REGULAR_EXPRESSION "Usage: relive.*-record=<file>")
endif()

# Drives the real game with an -automation script. Needs converted AE game data: set
# RELIVE_AE_DATA_DIR to it, otherwise the test passes without running anything.
set(RELIVE_AE_DATA_DIR "$ENV{RELIVE_AE_DATA_DIR}" CACHE PATH "AE game data directory for the automation tests")
add_test(NAME automation_restart_path_slam_door
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/restart_path_slam_door.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# A quicksave restored mid level is the world that was saved, and carries on the same way
add_test(NAME automation_restore
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/restore.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: a restore keeps Abe's invisibility effect, and makes him no second one
add_test(NAME automation_invisible_restore_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/invisible_restore_ae.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# Hiding objects and starting elsewhere while Abe is dying: no use after free
add_test(NAME automation_hide_and_restart
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/hide_and_restart.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# A world save of an older build (shorter records: members are added at the end of a record and read as their defaults) loads and restores as it was
add_test(NAME automation_old_save_ao_world
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/ao_old_world_save.txt
        -DSAVE=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/old_saves/ao_old_world_rupture_farms_18.json
        -DWORK_DIR=${CMAKE_BINARY_DIR}/old_save_ao_world
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_old_save.cmake)

# Faults of the save that were mended: each script says at its top what went wrong, and fails if it does again
foreach(scenario quicksave_before_the_ending_ao)
    add_test(NAME automation_${scenario}
        COMMAND ${CMAKE_COMMAND}
            -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
            -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/${scenario}.txt
            -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)
endforeach()

# A quicksave from before the looks of the sacks were themes (old_saves/, made by the old build) still loads (DATA_DRIVEN.md 15.8)
add_test(NAME automation_old_save_rock_sack
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/old_save_sack.txt
        -DSAVE=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/old_saves/rock_idle.json
        -DLVL=mines -DP=4 -DC=1 -DTYPE=eRockSack -DCOUNT=1
        -DWORK_DIR=${CMAKE_BINARY_DIR}/old_save_rock
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_old_save.cmake)

# A quicksave from before the looks of the sacks were themes (old_saves/, made by the old build) still loads (DATA_DRIVEN.md 15.8)
add_test(NAME automation_old_save_bone_sack
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/old_save_sack.txt
        -DSAVE=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/old_saves/bone_idle.json
        -DLVL=bonewerkz -DP=1 -DC=14 -DTYPE=eBoneBag -DCOUNT=1
        -DWORK_DIR=${CMAKE_BINARY_DIR}/old_save_bone
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_old_save.cmake)

# A quicksave from before the looks of the sacks were themes (old_saves/, made by the old build) still loads (DATA_DRIVEN.md 15.8)
add_test(NAME automation_old_save_meat_sack
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/old_save_sack.txt
        -DSAVE=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/old_saves/meat_idle.json
        -DLVL=mudomo_vault -DP=4 -DC=5 -DTYPE=eMeatSack -DCOUNT=2
        -DWORK_DIR=${CMAKE_BINARY_DIR}/old_save_meat
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_old_save.cmake)

# A mod's game_config.json is laid over the game's section by section (DATA_DRIVEN.md section 16)
add_test(NAME automation_config_merge_none_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR} -DGAME=ae
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/config_merge.txt
        -DMODE=none "-DCONFIG="
        -DWORK_DIR=${CMAKE_BINARY_DIR}/config_merge_none_ae
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_config_merge.cmake)
add_test(NAME automation_config_merge_complete_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR} -DGAME=ae
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/config_merge.txt
        -DMODE=complete "-DCONFIG="
        -DWORK_DIR=${CMAKE_BINARY_DIR}/config_merge_complete_ae
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_config_merge.cmake)
add_test(NAME automation_config_merge_partial_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR} -DGAME=ae
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/config_merge.txt
        -DMODE=partial "-DCONFIG={\"global_switches\": [\"merge_test_switch\"]}"
        -DWORK_DIR=${CMAKE_BINARY_DIR}/config_merge_partial_ae
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_config_merge.cmake)
add_test(NAME automation_config_merge_union_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR} -DGAME=ae
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/config_merge.txt
        -DMODE=union -DCONFIG=
        -DWORK_DIR=${CMAKE_BINARY_DIR}/config_merge_union_ae
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_config_merge.cmake)
add_test(NAME automation_config_merge_empty_rules_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR} -DGAME=ae
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/config_merge.txt
        -DMODE=empty_rules "-DCONFIG={\"rules\": []}"
        -DWORK_DIR=${CMAKE_BINARY_DIR}/config_merge_empty_rules_ae
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_config_merge.cmake)
add_test(NAME automation_config_merge_start_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR} -DGAME=ae
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/config_merge.txt
        -DMODE=start "-DCONFIG={\"start\": {\"level\": \"bonewerkz\", \"path\": 11, \"camera\": 10}}"
        -DWORK_DIR=${CMAKE_BINARY_DIR}/config_merge_start_ae
         -DSTART_LEVEL=bonewerkz
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_config_merge.cmake)
add_test(NAME automation_config_merge_none_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME=ao -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/config_merge.txt
        -DMODE=none "-DCONFIG="
        -DWORK_DIR=${CMAKE_BINARY_DIR}/config_merge_none_ao
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_config_merge.cmake)
add_test(NAME automation_config_merge_complete_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME=ao -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/config_merge.txt
        -DMODE=complete "-DCONFIG="
        -DWORK_DIR=${CMAKE_BINARY_DIR}/config_merge_complete_ao
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_config_merge.cmake)
add_test(NAME automation_config_merge_partial_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME=ao -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/config_merge.txt
        -DMODE=partial "-DCONFIG={\"global_switches\": [\"merge_test_switch\"]}"
        -DWORK_DIR=${CMAKE_BINARY_DIR}/config_merge_partial_ao
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_config_merge.cmake)
add_test(NAME automation_config_merge_union_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME=ao -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/config_merge.txt
        -DMODE=union -DCONFIG=
        -DWORK_DIR=${CMAKE_BINARY_DIR}/config_merge_union_ao
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_config_merge.cmake)
add_test(NAME automation_config_merge_empty_rules_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME=ao -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/config_merge.txt
        -DMODE=empty_rules "-DCONFIG={\"rules\": []}"
        -DWORK_DIR=${CMAKE_BINARY_DIR}/config_merge_empty_rules_ao
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_config_merge.cmake)
add_test(NAME automation_config_merge_start_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME=ao -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/config_merge.txt
        -DMODE=start "-DCONFIG={\"start\": {\"level\": \"rupture_farms\", \"path\": 15, \"camera\": 7}}"
        -DWORK_DIR=${CMAKE_BINARY_DIR}/config_merge_start_ao
         -DSTART_LEVEL=rupture_farms
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_config_merge.cmake)

# A refused pickup makes Abe say his angry word, once for each attempt (DATA_DRIVEN.md 15.9): the log has one line for each
add_test(NAME automation_throwable_refusal_speaks_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/throwable_refuse_other_type_ae.txt
        "-DEXPECT_PATTERN=\\[refused pickup\\]" -DEXPECT_COUNT=1
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)
add_test(NAME automation_throwable_refusal_speaks_once_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/throwable_refusal_speaks_once_ae.txt
        "-DEXPECT_PATTERN=\\[refused pickup\\]" -DEXPECT_COUNT=3
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)
add_test(NAME automation_throwable_refusal_speaks_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/throwable_refuse_other_type_ao.txt
        "-DEXPECT_PATTERN=\\[refused pickup\\]" -DEXPECT_COUNT=1
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

add_test(NAME automation_throwable_refusal_speaks_once_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/throwable_refusal_speaks_once_ao.txt
        "-DEXPECT_PATTERN=\\[refused pickup\\]" -DEXPECT_COUNT=2
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# -start=<level>,<path>,<camera>,<x>,<y> begins at that camera with Abe at x
add_test(NAME automation_start_option
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/start_option.txt
        -DWORK_DIR=${CMAKE_BINARY_DIR}/start_option
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_start_option.cmake)

# -start with a mod whose config start names another level: the -start wins (only one new game)
add_test(NAME automation_start_wins_over_config_start
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/start_option.txt
        -DWORK_DIR=${CMAKE_BINARY_DIR}/start_wins
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_start_wins.cmake)

# ...the same in AO, with a config start that has x and y (a place in the other level)
add_test(NAME automation_start_wins_over_config_start_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME=ao -DGAME_ARGS=-AO
        "-DSTART=rupture_farms,15,7" -DWANT_LEVEL=rupture_farms -DWANT_PATH=15 -DWANT_CAMERA=7
        "-DCONFIG_START={\"level\": \"monsaic_lines\", \"path\": 1, \"camera\": 2, \"x\": 400, \"y\": 200}"
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/start_wins_ao.txt
        -DWORK_DIR=${CMAKE_BINARY_DIR}/start_wins_ao
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_start_wins.cmake)
add_test(NAME automation_start_wins_over_config_start_xy
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        "-DCONFIG_START={\"level\": \"mines\", \"path\": 1, \"camera\": 3, \"x\": 500, \"y\": 300, \"scale\": \"half\", \"at\": \"continue_point\"}"
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/start_option.txt
        -DWORK_DIR=${CMAKE_BINARY_DIR}/start_wins_xy
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_start_wins.cmake)

# The same script run twice must hash the whole world the same on every frame
add_test(NAME automation_determinism
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/determinism.txt
        -DWORK_DIR=${CMAKE_BINARY_DIR}/determinism
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_determinism.cmake)

# The bot (Source/relive_lib/Bot) against the real levels: getting about by its nav graph...
add_test(NAME bot_goto_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/bot_goto_ae.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# ...in AO too, which needs its own data: set RELIVE_AO_DATA_DIR, otherwise the test passes without running
set(RELIVE_AO_DATA_DIR "$ENV{RELIVE_AO_DATA_DIR}" CACHE PATH "AO game data directory for the automation tests")
add_test(NAME bot_goto_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/bot_goto_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: a start (the automation's, which is also a mod's config start) takes the first checkpoint at the start, so dying respawns Abe there, not at x 0
add_test(NAME automation_ao_restart_after_start
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/ao_restart_after_start.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# Abe keeps the type of what he carries (DATA_DRIVEN.md, "The throwable Abe carries"): carried across a path of another type and thrown as it was, no pick up of another
# type, the pick up of his own, the pick up of what lies when he carries none, and a quicksave that keeps the type
foreach(scenario throwable_carry_across_paths_ae throwable_refuse_other_type_ae throwable_recollect_own_type_ae throwable_pick_up_when_empty_ae throwable_quickload_ae quickload_animation_order_ae quickload_spirit_under_way_ae quickload_slam_door_open_ae quickload_slow_drill_ae)
    add_test(NAME automation_${scenario}
        COMMAND ${CMAKE_COMMAND}
            -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
            -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/${scenario}.txt
            -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)
endforeach()
foreach(scenario throwable_across_paths_ao throwable_refuse_other_type_ao throwable_recollect_own_type_ao throwable_pick_up_when_empty_ao throwable_quickload_ao)
    add_test(NAME automation_${scenario}
        COMMAND ${CMAKE_COMMAND}
            -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
            -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/${scenario}.txt
            -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)
endforeach()

# Faults of the game that were mended: each script says at its top what went wrong, and fails if it does again
foreach(scenario quickload_nothing_saved_ao quickload_from_another_level_ao bird_portal_closed_before_it_opened_ao bullet_shooter_gone_ao quickload_meat_on_the_ground_ao quickload_in_bird_portal_jump_ao quickload_background_glukkon_ao quickload_bird_portal_into_another_level_ao)
    add_test(NAME automation_${scenario}
        COMMAND ${CMAKE_COMMAND}
            -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
            -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/${scenario}.txt
            -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)
endforeach()
foreach(scenario quickload_from_another_level_ae bullet_shooter_gone_ae quickload_laughing_gas_ae quicksave_other_path_tlv_flags_ae)
    add_test(NAME automation_${scenario}
        COMMAND ${CMAKE_COMMAND}
            -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
            -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/${scenario}.txt
            -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)
endforeach()

# ...and playing a path to its exit, dying on the way, going back and carrying on: the buttons it ends up with
# replay to the same world with no bot and no death
add_test(NAME bot_replay
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT_PLAY=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/bot_replay_play.txt
        -DSCRIPT_REPLAY=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/bot_replay_replay.txt
        -DWORK_DIR=${CMAKE_BINARY_DIR}/bot_replay
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_bot_replay.cmake)

# AO: dying restores the checkpoint's switches, not the last quicksave's
add_test(NAME automation_ao_death_keeps_checkpoint_switches
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/ao_death_keeps_checkpoint_switches.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: a rolling ball stopper whose ball was let go before the save is built open after a load: switches 119/120 stay on
add_test(NAME automation_ao_rolling_ball_gate_after_load
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/ao_rolling_ball_gate_after_load.txt
        -DSAVE=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/old_saves/ao_rolling_ball_opened.json
        -DLVL=paramonia_temple -DP=2 -DC=13 -DTYPE=none -DCOUNT=0
        -DWORK_DIR=${CMAKE_BINARY_DIR}/ao_rolling_ball_gate
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_old_save.cmake)

# AO: save_world / load_world put the whole world back from a file, the Sligs too (AO's save_game keeps only Abe, switches and flags)
add_test(NAME automation_ao_world_save_file
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/ao_world_save_file.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: asking the game (Bot/Ask/Oracle): a line tried from 25 start frames, each from a checkpoint; none of the restores is off, the chosen
# start played for real is the frames the try saw
add_test(NAME automation_ao_oracle_ask
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/ao_oracle_ask.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: a restore in the middle of a bird portal rescue (a Mudokon running into the open portal) is the world that was saved, every 5th frame of it
add_test(NAME automation_ao_restore_portal_rescue
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/ao_restore_portal_rescue.txt
        "-DEXPECT_PATTERN=\\[restore_check\\] [a-z_0-9 ]*: OK" -DEXPECT_COUNT=40
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: a death after a checkpoint taken riding Elum gives Abe the controls back
add_test(NAME automation_ao_death_after_riding_checkpoint
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/ao_death_after_riding_checkpoint.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# The menus' own way to save files: a save that can't be written is not called saved, the menu stays and says so
add_test(NAME automation_save_menu_cannot_write_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/save_menu_cannot_write_ae.txt
        -DSAVE_DIRS=MIP01C04.json -DEXPECT_MODAL=ePauseMenu
        -DWORK_DIR=${CMAKE_BINARY_DIR}/save_menu_cannot_write_ae
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_save_files.cmake)
add_test(NAME automation_save_menu_cannot_write_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/save_menu_cannot_write_ao.txt
        "-DSAVE_DIRS=RuptureFarms p15.json" -DEXPECT_MODAL=ePauseMenu
        -DWORK_DIR=${CMAKE_BINARY_DIR}/save_menu_cannot_write_ao
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_save_files.cmake)

# ...and to load them: any *.json in the game's folder is in the list, and one that is no save of this game and version is refused with a message
set(BAD_SAVES
    ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/bad_saves/a_empty.json>a_empty.json
    ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/bad_saves/b_cut_off.json>b_cut_off.json
    ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/bad_saves/c_no_version.json>c_no_version.json
    ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/bad_saves/d_exoddus.json>d_exoddus.json
    ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/bad_saves/e_oddysee.json>e_oddysee.json)
add_test(NAME automation_load_menus_refuse_bad_saves_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/load_menus_refuse_bad_saves_ae.txt
        "-DSAVES=${BAD_SAVES}" -DEXPECT_MODAL=ePauseMenu
        "-DEXPECT_PATTERN=Save file: it is" -DEXPECT_COUNT=10
        -DWORK_DIR=${CMAKE_BINARY_DIR}/load_menus_refuse_bad_saves_ae
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_save_files.cmake)
add_test(NAME automation_load_menu_refuses_bad_saves_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/load_menu_refuses_bad_saves_ao.txt
        "-DSAVES=${BAD_SAVES}" "-DEXPECT_CAMERA=menu 1 1"
        "-DEXPECT_PATTERN=Save file: it is" -DEXPECT_COUNT=5
        -DWORK_DIR=${CMAKE_BINARY_DIR}/load_menu_refuses_bad_saves_ao
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_save_files.cmake)

# The save the pause menu makes under the name it offers is the one the load menu loads
add_test(NAME automation_save_long_name_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/save_long_name_ao.txt
        "-DREMOVE=Scrabanian Temple 10.json" "-DEXPECT_FILES=Scrabanian Temple 10.json" "-DEXPECT_CAMERA=scrabania_temple 10 1"
        -DWORK_DIR=${CMAKE_BINARY_DIR}/save_long_name_ao
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_save_files.cmake)
add_test(NAME automation_save_and_load_menus_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/save_and_load_menus_ae.txt
        -DREMOVE=MIP01C04.json -DEXPECT_FILES=MIP01C04.json "-DEXPECT_CAMERA=mines 1 4"
        -DWORK_DIR=${CMAKE_BINARY_DIR}/save_and_load_menus_ae
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_save_files.cmake)

# AO: a quick load brings back the checkpoint that was there when the quick save was made
add_test(NAME automation_quickload_keeps_its_checkpoint_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_keeps_its_checkpoint_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: the pause menu asks before it writes over a save (Exoddus always did). No is answered: the file is the one that was put there, 0 bytes
add_test(NAME automation_save_menu_asks_before_overwriting_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/save_menu_asks_before_overwriting_ao.txt
        "-DSAVES=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/bad_saves/a_empty.json>RuptureFarms p15.json"
        "-DREMOVE=RuptureFarms p15.json" "-DEXPECT_EMPTY=RuptureFarms p15.json" -DEXPECT_MODAL=ePauseMenu
        -DWORK_DIR=${CMAKE_BINARY_DIR}/save_menu_asks_before_overwriting_ao
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_save_files.cmake)

# The quick save key in the frame a door asks for its screen: the save can be loaded
add_test(NAME automation_quicksave_key_in_a_door_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quicksave_key_in_a_door_ae.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# The quick save key in the frame a door asks for its screen: the save can be loaded
add_test(NAME automation_quicksave_key_in_a_door_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quicksave_key_in_a_door_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: a quick save made after the last lever still comes to the ending
add_test(NAME automation_quickload_before_the_ending_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_before_the_ending_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: a quick load while Abe takes over a Slig that came out of a spawner keeps the Slig
add_test(NAME automation_quickload_taking_over_a_spawned_slig_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_taking_over_a_spawned_slig_ae.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: a spawner's own Slig is still the right one after a quick load
add_test(NAME automation_quickload_second_slig_of_a_spawner_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_second_slig_of_a_spawner_ae.txt
        "-DEXPECT_PATTERN=\\[restore_check\\] [a-z_0-9 ]*: OK" -DEXPECT_COUNT=1
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# A world saved by another run of the game, where Abe's object had another id (OLD: his in a new game, as each game's file writes it)
add_test(NAME automation_world_of_another_run_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT_SAVE=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/world_on_a_plate_save_ae.txt
        -DSCRIPT_LOAD=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/world_on_a_plate_load_ae.txt
        -DOLD=FFFFFFFF-0000001C-0000001D-0000001E -DNEW=FFFFFFFF-0F00001C-0F00001D-0F00001E
        -DWORK_DIR=${CMAKE_BINARY_DIR}/world_of_another_run_ae
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_world_of_another_run.cmake)
add_test(NAME automation_world_of_another_run_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT_SAVE=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/world_on_a_plate_save_ao.txt
        -DSCRIPT_LOAD=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/world_on_a_plate_load_ao.txt
        -DOLD=ffffffff1c0000001d0000001e000000 -DNEW=ffffffff1c00000f1d00000f1e00000f
        -DWORK_DIR=${CMAKE_BINARY_DIR}/world_of_another_run_ao
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_world_of_another_run.cmake)

# AO: a quick save made at a hand stone is still at that stone after a load from another level
add_test(NAME automation_quickload_at_hand_stone_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_at_hand_stone_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: a load brings back what was destroyed after the save together with all that belongs to it: a claw and its motion detectors...
add_test(NAME automation_quickload_claw_and_its_detectors_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_claw_and_its_detectors_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# ...honey that was only seen after the save...
add_test(NAME automation_quickload_honey_on_another_screen_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_honey_on_another_screen_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# ...and a rolling ball that was let go after it
add_test(NAME automation_quickload_rolling_ball_not_let_go_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_rolling_ball_not_let_go_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: the wall of a ball's stopper that has let go is not there again after a load
add_test(NAME automation_quickload_wall_of_a_ball_stopper_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_wall_of_a_ball_stopper_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: a lever finds the lift it has sent to another floor after a quick load and after a load of a saved game
add_test(NAME automation_quickload_lift_called_down_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_lift_called_down_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: the killed Mudokons of each area are known after a quick load from another level
add_test(NAME automation_quickload_killed_in_the_area_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_killed_in_the_area_ae.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: who falls beside the map finds no well there
add_test(NAME automation_walk_off_the_left_end_of_the_map_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/walk_off_the_left_end_of_the_map_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: a quick load does nothing while nothing is quick saved
add_test(NAME automation_quickload_nothing_saved_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_nothing_saved_ae.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: the rocks an explosion set has made are there after a quick load
add_test(NAME automation_quickload_rocks_of_an_explosion_set_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_rocks_of_an_explosion_set_ae.txt
        "-DEXPECT_PATTERN=\\[restore_check\\] [a-z_0-9 ]*: OK" -DEXPECT_COUNT=3
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: a load from another path keeps the height Abe was saved at
add_test(NAME automation_quickload_keeps_abes_height_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_keeps_abes_height_ae.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: a creature that has come along from another path of the level is made again by a load
add_test(NAME automation_slig_from_another_path_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT_SAVE=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/slig_from_another_path_save_ae.txt
        -DSCRIPT_LOAD=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/slig_from_another_path_load_ae.txt
        "-DOLD=\"tlv_info\":{\"guid\":\"{0B06097C-" "-DNEW=\"tlv_info\":{\"guid\":\"{04060F10-"
        -DWORK_DIR=${CMAKE_BINARY_DIR}/slig_from_another_path_ae
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_world_of_another_run.cmake)

# AO: a bell's ripple is part of a quick save
add_test(NAME automation_quickload_bell_ripple_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_bell_ripple_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: a drill that is slowed is still slow after a quick load
add_test(NAME automation_quickload_slowed_drill_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_slowed_drill_ae.txt
        "-DEXPECT_PATTERN=\\[restore_check\\] [a-z_0-9 ]*: OK" -DEXPECT_COUNT=1
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: a slam door whose switch has changed and that has not moved yet still moves after a quick load
add_test(NAME automation_quickload_slam_door_before_it_moves_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_slam_door_before_it_moves_ae.txt
        "-DEXPECT_PATTERN=\\[restore_check\\] [a-z_0-9 ]*: OK" -DEXPECT_COUNT=2
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: ...and one that has shut in play has the walls it made then
add_test(NAME automation_quickload_slam_door_shut_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_slam_door_shut_ae.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: a quick save while a grenade is in the air whose thrower is gone
add_test(NAME automation_quicksave_grenade_thrower_gone_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quicksave_grenade_thrower_gone_ae.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: a naked Slig that puts on its trousers goes on with it after a quick load
add_test(NAME automation_quickload_slig_putting_on_trousers_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_slig_putting_on_trousers_ae.txt
        "-DEXPECT_PATTERN=\\[restore_check\\] [a-z_0-9 ]*: OK" -DEXPECT_COUNT=3
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: a bird portal that is told to close before it has opened does not crash, and Abe stops his chant
add_test(NAME automation_bird_portal_closed_before_it_opened_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/bird_portal_closed_before_it_opened_ae.txt
        "-DEXPECT_PATTERN=Bird portal told to close" -DEXPECT_COUNT=1
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: what Abe has to throw is there once after a death
add_test(NAME automation_respawn_with_throwables_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/respawn_with_throwables_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: a Mudokon that waits for his password knows it after a quick load
add_test(NAME automation_quickload_mudokon_waits_for_his_password_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_mudokon_waits_for_his_password_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: a film that is just beginning when a save is loaded does not play in the loaded world
add_test(NAME automation_quickload_film_that_just_begins_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_film_that_just_begins_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: a dead creature that a Scrab is still after is saved, and is dead again after the load
add_test(NAME automation_quickload_scrab_whose_prey_has_died_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_scrab_whose_prey_has_died_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: the orbs of a chant on their way to a Slig that dies: neither they nor a quick save read its freed memory
add_test(NAME automation_orb_whose_target_is_gone_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/orb_whose_target_is_gone_ae.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: a creature whose floor is not found after a load does not crash the game
add_test(NAME automation_mudokon_without_floor_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT_SAVE=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/mudokon_without_floor_save_ae.txt
        -DSCRIPT_LOAD=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/mudokon_without_floor_load_ae.txt
        "-DOLD=\"ypos\":{\"fp_value\":132382720}" "-DNEW=\"ypos\":{\"fp_value\":127991808}"
        -DWORK_DIR=${CMAKE_BINARY_DIR}/mudokon_without_floor_ae
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_world_of_another_run.cmake)

add_test(NAME automation_glukkon_without_floor_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT_SAVE=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/glukkon_without_floor_save_ae.txt
        -DSCRIPT_LOAD=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/glukkon_without_floor_load_ae.txt
        "-DOLD=\"ypos\":{\"fp_value\":23642112}" "-DNEW=\"ypos\":{\"fp_value\":19251200}"
        -DWORK_DIR=${CMAKE_BINARY_DIR}/glukkon_without_floor_ae
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_world_of_another_run.cmake)

# AE: a film that was about to begin is shown when the save is loaded in another run of the game
add_test(NAME automation_film_about_to_begin_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT_SAVE=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/film_about_to_begin_save_ae.txt
        -DSCRIPT_LOAD=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/film_about_to_begin_load_ae.txt
        -DWORK_DIR=${CMAKE_BINARY_DIR}/film_about_to_begin_ae
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_world_of_another_run.cmake)

# AE: the glow of a torch, the lock of a door that is just opening and the web of a Paramite are after a load as they were
add_test(NAME automation_quickload_torch_glow_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_torch_glow_ae.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

add_test(NAME automation_quickload_door_lock_opens_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_door_lock_opens_ae.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

add_test(NAME automation_quickload_paramite_web_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_paramite_web_ae.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: a Scrab that spins and is saved while it does is the same after a load
add_test(NAME automation_quickload_scrab_spins_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/quickload_scrab_spins_ae.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AO: a Slig he has taken over dies in the frame it leaves the screen (its way there is played, no script command hurts it)
add_test(NAME automation_slig_dies_as_it_leaves_the_screen_ao
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AO_DATA_DIR} -DGAME_ARGS=-AO
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/slig_dies_as_it_leaves_the_screen_ao.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)

# AE: the same, with a shock of the script's
add_test(NAME automation_slig_dies_as_it_leaves_the_screen_ae
    COMMAND ${CMAKE_COMMAND}
        -DRELIVE=$<TARGET_FILE:relive> -DDATA_DIR=${RELIVE_AE_DATA_DIR}
        -DSCRIPT=${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/slig_dies_as_it_leaves_the_screen_ae.txt
        -P ${CMAKE_SOURCE_DIR}/Source/relive_lib/tests/automation/run_automation.cmake)
