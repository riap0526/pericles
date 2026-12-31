# Zeus: Master of Olympus + Poseidon -- the game's part of the build (included by the root CMakeLists.txt when
# ENGINE_GAME is zeus). Everything here is about this game only: its public name and version, its settings file,
# its game layer and the offline tests of that layer.

# The public name and version: shown in the log, the panel and the DLL's properties (version.rc.in). Test builds
# carry a suffix (e.g. "-dev") so their logs are not taken for a release; empty for a release.
set(GAME_PROJECT zeus_engine)
set(GAME_VERSION 0.3.0)
set(GAME_VERSION_SUFFIX "")
set(GAME_PRODUCT "Pericles")
set(GAME_DESCRIPTION "Pericles: modern display and quality-of-life layer for Zeus: Master of Olympus")

# The settings file this version ships (copied next to the DLL and embedded in it), and the namespace of the
# generated header that holds it (games/zeus/zeus.cpp: core::settings::SetTemplate).
set(GAME_INI_SOURCE src/games/zeus/zeus_engine.ini)
set(GAME_NAMESPACE zeus)

# The game layer, linked into ddraw.dll after the core.
set(GAME_SOURCES
    src/games/zeus/game.cpp
    src/games/zeus/relocation.cpp
    src/games/zeus/larger_tables.cpp
    src/games/zeus/save_svx.cpp
    src/games/zeus/limit_shift.cpp
    src/games/zeus/zeus.cpp
    src/games/zeus/debug_log.cpp
    src/games/zeus/timing.cpp
    src/games/zeus/uptime.cpp
    src/games/zeus/box_close.cpp
    src/games/zeus/replaced.cpp
    src/games/zeus/reimpl/calc_direction.cpp
    src/games/zeus/reimpl/building_day.cpp
    src/games/zeus/reimpl/building_queries.cpp
    src/games/zeus/reimpl/desirability_rect.cpp
    src/games/zeus/reimpl/routing_path.cpp
    src/games/zeus/reimpl/storage_goods.cpp
    src/games/zeus/reimpl/figure_services.cpp
    src/games/zeus/reimpl/day_slot_helpers.cpp
    src/games/zeus/reimpl/warning_checks.cpp
    src/games/zeus/reimpl/agora_vendor.cpp
    src/games/zeus/reimpl/trade_helpers.cpp
    src/games/zeus/reimpl/figure_errands.cpp
    src/games/zeus/reimpl/figure_carriers.cpp
    src/games/zeus/reimpl/figure_moves.cpp
    src/games/zeus/reimpl/figure_targets.cpp
    src/games/zeus/reimpl/figure_goods.cpp
    src/games/zeus/reimpl/route_reach.cpp
    src/games/zeus/reimpl/event_loop_helpers.cpp
    src/games/zeus/reimpl/event_shared_helpers.cpp
    src/games/zeus/reimpl/event_queries.cpp
    src/games/zeus/reimpl/adventure_queries.cpp
    src/games/zeus/reimpl/year_month_counters.cpp
    src/games/zeus/reimpl/season_and_city.cpp
    src/games/zeus/reimpl/event_god_queries.cpp
    src/games/zeus/reimpl/war_and_moves.cpp
    src/games/zeus/reimpl/undo_countdown.cpp
    src/games/zeus/reimpl/route_flood.cpp
    src/games/zeus/reimpl/tile_search.cpp
    src/games/zeus/reimpl/population_houses.cpp
    src/games/zeus/reimpl/goods_checks.cpp
    src/games/zeus/reimpl/house_day_jobs.cpp
    src/games/zeus/reimpl/city_event_methods.cpp
    src/games/zeus/reimpl/legion_figure_jobs.cpp
    src/games/zeus/reimpl/terrain_context.cpp
    src/games/zeus/reimpl/record_inits.cpp
    src/games/zeus/reimpl/bounded_writes.cpp
    src/games/zeus/reimpl/figure_army_counts.cpp
    src/games/zeus/reimpl/table_lookups.cpp
    src/games/zeus/reimpl/building/model_queries.cpp
    src/games/zeus/reimpl/event/god_sanctuary.cpp
    src/games/zeus/reimpl/building/circuit.cpp
    src/games/zeus/reimpl/building/harvest.cpp
    src/games/zeus/reimpl/building/house_totals.cpp
    src/games/zeus/reimpl/building/stock_totals.cpp
    src/games/zeus/reimpl/building/two_part.cpp
    src/games/zeus/reimpl/city/coverage_refresh.cpp
    src/games/zeus/reimpl/city/income_and_tax.cpp
    src/games/zeus/reimpl/event/city_favor.cpp
    src/games/zeus/reimpl/figure/army_morale.cpp
    src/games/zeus/reimpl/map/road_regions.cpp
    src/games/zeus/reimpl/building/market_shortages.cpp
    src/games/zeus/reimpl/building/monument_goods.cpp
    src/games/zeus/reimpl/city/labor_available.cpp
    src/games/zeus/reimpl/event/event_messages.cpp
    src/games/zeus/reimpl/event/event_timing.cpp
    src/games/zeus/reimpl/event/monument_goals.cpp
    src/games/zeus/reimpl/figure/agora_targets.cpp
    src/games/zeus/reimpl/figure/army_recount.cpp
    src/games/zeus/reimpl/figure/attack_target.cpp
    src/games/zeus/reimpl/figure/monster_fight.cpp
    src/games/zeus/reimpl/figure/figure_routes.cpp
    src/games/zeus/reimpl/figure/hero_targets.cpp
    src/games/zeus/reimpl/figure/priest_altar.cpp
    src/games/zeus/reimpl/figure/walker_orders.cpp
    src/games/zeus/reimpl/figure/company_orders.cpp
    src/games/zeus/reimpl/map/map_walks.cpp
    src/games/zeus/reimpl/map/resource_tiles.cpp
    src/games/zeus/reimpl/map/enemy_routes.cpp
    src/games/zeus/reimpl/map/route_mask.cpp
    src/games/zeus/reimpl/building/market_supply.cpp
    src/games/zeus/reimpl/building/goods_receivers.cpp
    src/games/zeus/reimpl/city/industry_day.cpp
    src/games/zeus/reimpl/building/monument_parts.cpp
    src/games/zeus/reimpl/city/soldiers_count.cpp
    src/games/zeus/reimpl/event/event_message_fill.cpp
    src/games/zeus/reimpl/city/random_draw.cpp
    src/games/zeus/reimpl/figure/figure_making.cpp
    src/games/zeus/reimpl/figure/company_making.cpp
    src/games/zeus/reimpl/figure/immigrants.cpp
    src/games/zeus/reimpl/city/houses_and_people.cpp
    src/games/zeus/reimpl/figure/vendor_carriers.cpp
    src/games/zeus/reimpl/figure/vendor_takes.cpp
    src/games/zeus/reimpl/figure/school_walkers.cpp
    src/games/zeus/reimpl/figure/cart_senders.cpp
    src/games/zeus/reimpl/figure/herds.cpp
    src/games/zeus/reimpl/figure/priest_errands.cpp
    src/games/zeus/reimpl/figure/missiles_and_trains.cpp
    src/games/zeus/anim_clock.cpp
    src/games/zeus/diag.cpp
    src/games/zeus/state_check.cpp
    src/games/zeus/trace.cpp
    src/games/zeus/resolution.cpp
    src/games/zeus/fullscreen.cpp
    src/games/zeus/world_map.cpp
    src/games/zeus/intro.cpp
    src/games/zeus/sound.cpp
    src/games/zeus/ares_defends.cpp
    src/games/zeus/ares_left_hidden.cpp
    src/games/zeus/trade_goods_list.cpp
    src/games/zeus/ares_sanctuary_text.cpp
    src/games/zeus/god_appear_rule.cpp
    src/games/zeus/god_appear_sound.cpp
    src/games/zeus/god_attack_rule.cpp
    src/games/zeus/god_attack_sound.cpp
    src/games/zeus/smoke.cpp
    src/games/zeus/notice.cpp
    src/games/zeus/scroll.cpp
    src/games/zeus/zoom.cpp
    src/games/zeus/city_picture.cpp
    src/games/zeus/adventure_files.cpp
    src/games/zeus/custom_adventures.cpp
    src/games/zeus/mission_start.cpp
    src/games/zeus/replay.cpp
    src/games/zeus/before_read.cpp
    src/games/zeus/home_city.cpp
    src/games/zeus/keys.cpp
    src/games/zeus/language.cpp
    src/games/zeus/language_texts.cpp
    src/games/zeus/language_change.cpp
    src/games/zeus/language_names.cpp
    src/games/zeus/player_names.cpp
    src/games/zeus/text_layout.cpp
    src/games/zeus/text_order.cpp
    src/games/zeus/scroll_arrows.cpp
    src/games/zeus/painter.cpp
    src/games/zeus/game_menu.cpp
    src/games/zeus/save_window.cpp
    src/games/zeus/save_preview.cpp
    src/games/zeus/save_preview_host.cpp
    src/games/zeus/options_window.cpp
    src/games/zeus/options_text.cpp
    src/games/zeus/options_entry.cpp
    src/games/zeus/options_original.cpp
    src/games/zeus/message_list.cpp
    src/games/zeus/autosave.cpp
    src/games/zeus/people_room.cpp
    src/games/zeus/preview_colors.cpp
    src/games/zeus/display_options.cpp
    src/games/zeus/side_panel.cpp
    src/games/zeus/side_panel_layout.cpp
    src/games/zeus/side_extras.cpp
    src/games/zeus/side_info.cpp
    src/games/zeus/sidebar_space.cpp
)

# The matched functions (src/games/zeus/reimpl/matched/): each body is the text the original's compiler turns into the
# original's bytes, compiled by clang too. Off by default: ddraw.dll then has none of them (a release has none); a
# test build turns it on (proxy/ddraw/build.ps1 -Matched). The offline tests and the offline comparison always have
# them. The object library itself is defined in game_add_tests below (after project()). The folder is not in the
# public repository: without it everything here builds as before (and the option cannot be turned on).
option(ZEUS_MATCHED "Build the matched functions (src/games/zeus/reimpl/matched/) into ddraw.dll" OFF)
set(ZEUS_HAVE_MATCHED OFF)
set(ZEUS_MATCHED_OBJECTS "")
if(EXISTS ${CMAKE_CURRENT_LIST_DIR}/reimpl/matched/matched.cpp)
    set(ZEUS_HAVE_MATCHED ON)
    set(ZEUS_MATCHED_OBJECTS $<TARGET_OBJECTS:zeus_matched>)
elseif(ZEUS_MATCHED)
    message(FATAL_ERROR "ZEUS_MATCHED is on, but src/games/zeus/reimpl/matched/ is not here")
endif()
if(ZEUS_MATCHED)
    list(APPEND GAME_SOURCES $<TARGET_OBJECTS:zeus_matched>)
    set_source_files_properties(src/games/zeus/replaced.cpp PROPERTIES COMPILE_DEFINITIONS ZEUS_MATCHED)
endif()

# The offline tests of this game layer (run by src/games/zeus/tests.ps1 through proxy/ddraw/run_tests.ps1).
macro(game_add_tests)
    # The matched functions as one object library: the same objects go into ddraw.dll (with ZEUS_MATCHED), the offline
    # tests and the offline comparison. Compiled with ddraw's own options plus five that keep clang from reading the
    # text differently from the original's compiler (signed and pointer overflow wraps, no type-based aliasing, null checks
    # kept, loops without side effects may run forever), for these files only.
    if(ZEUS_HAVE_MATCHED)
        add_library(zeus_matched OBJECT src/games/zeus/reimpl/matched/matched.cpp)
        target_include_directories(zeus_matched PRIVATE src)
        target_compile_options(zeus_matched PRIVATE -Wall -Wextra -g -fno-exceptions
            -fwrapv -fwrapv-pointer -fno-strict-aliasing -fno-delete-null-pointer-checks -fno-finite-loops)
    endif()
    # games/zeus/reimpl/calc_direction: our three direction functions against the results the disassembly gives,
    # every branch mark reached (no game, no DLL).
    add_executable(test_calc_direction src/games/zeus/reimpl/test_calc_direction.cpp
        src/games/zeus/reimpl/calc_direction.cpp src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_calc_direction PRIVATE src)
    target_link_options(test_calc_direction PRIVATE -static)
    target_link_libraries(test_calc_direction PRIVATE minhook)
    # games/zeus/reimpl/building_day: our two daily building steps on a copy of the game's address range, against
    # the results the disassembly gives and a second model; only the declared bytes change; every branch mark
    # reached (no game, no DLL).
    add_executable(test_building_day src/games/zeus/reimpl/test_building_day.cpp
        src/games/zeus/reimpl/building_day.cpp src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_building_day PRIVATE src)
    target_link_options(test_building_day PRIVATE -static)
    target_link_libraries(test_building_day PRIVATE minhook)
    # games/zeus/reimpl/building_queries: our six building queries on a copy of the game's address range, against
    # the results the disassembly gives and a second model; no byte written; every branch mark reached (no game, no
    # DLL).
    add_executable(test_building_queries src/games/zeus/reimpl/test_building_queries.cpp
        src/games/zeus/reimpl/building_queries.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_building_queries PRIVATE src)
    target_link_options(test_building_queries PRIVATE -static)
    target_link_libraries(test_building_queries PRIVATE minhook)
    # games/zeus/reimpl/desirability_rect and routing_path: the rectangle desirability spread and the two route walks
    # on a copy of the game's address range with fake original callees (the ring and the general direction), against
    # the results the disassembly gives and a second model: the callees' calls, arguments and order; only the declared
    # bytes change; every branch mark reached (no game, no DLL).
    add_executable(test_desirability_route src/games/zeus/reimpl/test_desirability_route.cpp
        src/games/zeus/reimpl/desirability_rect.cpp src/games/zeus/reimpl/routing_path.cpp
        src/games/zeus/reimpl/calc_direction.cpp src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_desirability_route PRIVATE src)
    target_link_options(test_desirability_route PRIVATE -static)
    target_link_libraries(test_desirability_route PRIVATE minhook)
    # games/zeus/reimpl/storage_goods: the storage buildings' goods (putting in, the query, the three ledgers, taking
    # out) on a copy of the game's address range with fake original callees, against the results the disassembly
    # gives and a second model: the callees' calls, arguments and order; only the declared bytes change; every branch
    # mark reached (no game, no DLL).
    add_executable(test_storage_goods src/games/zeus/reimpl/test_storage_goods.cpp
        src/games/zeus/reimpl/storage_goods.cpp src/games/zeus/reimpl/building_queries.cpp
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_storage_goods PRIVATE src)
    target_link_options(test_storage_goods PRIVATE -static)
    target_link_libraries(test_storage_goods PRIVATE minhook)
    # games/zeus/reimpl/figure_services: what a walking figure gives the buildings around it (the coverage functions,
    # the two that lower values, the market's handout, the food total, the tile mark) on a copy of the game's address
    # range with fake original callees, against the results the disassembly gives and a second model: the callees'
    # calls, arguments and order; only the declared bytes change; every branch mark reached (no game, no DLL).
    add_executable(test_figure_services src/games/zeus/reimpl/test_figure_services.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_figure_services PRIVATE src)
    target_link_options(test_figure_services PRIVATE -static)
    target_link_libraries(test_figure_services PRIVATE minhook)
    # games/zeus/reimpl/day_slot_helpers: the 19 helpers of the daily jobs on a copy of the game's address range with
    # fake original callees, against the results the disassembly gives and a second model: the callees' calls,
    # arguments and order; only the declared bytes change; every branch mark reached (no game, no DLL).
    add_executable(test_day_slot_helpers src/games/zeus/reimpl/test_day_slot_helpers.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_day_slot_helpers PRIVATE src)
    target_link_options(test_day_slot_helpers PRIVATE -static)
    target_link_libraries(test_day_slot_helpers PRIVATE minhook)
    # games/zeus/reimpl/warning_checks: the five checks that post a city warning on a copy of the game's address range
    # with fake original callees, against the results the disassembly gives: the warnings posted and their arguments,
    # the reason check asked, only the declared byte changes; every branch mark reached (no game, no DLL).
    add_executable(test_warning_checks src/games/zeus/reimpl/test_warning_checks.cpp
        src/games/zeus/reimpl/warning_checks.cpp src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_warning_checks PRIVATE src)
    target_link_options(test_warning_checks PRIVATE -static)
    target_link_libraries(test_warning_checks PRIVATE minhook)
    # games/zeus/reimpl/agora_vendor: the agora vendor's six helpers on a copy of the game's address range with fake
    # callees, against the results the disassembly gives and a second model: the callees' calls, arguments and order;
    # only the declared bytes change; every branch mark reached (no game, no DLL).
    add_executable(test_agora_vendor src/games/zeus/reimpl/test_agora_vendor.cpp
        src/games/zeus/reimpl/agora_vendor.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_agora_vendor PRIVATE src)
    target_link_options(test_agora_vendor PRIVATE -static)
    target_link_libraries(test_agora_vendor PRIVATE minhook)
    # games/zeus/reimpl/trade_helpers: the trade caravan's and ship's twelve helpers on a copy of the game's address
    # range with fake callees, against the results the disassembly gives and a second model: the callees' calls,
    # arguments and order; only the declared bytes change; every branch mark reached (no game, no DLL).
    add_executable(test_trade_helpers src/games/zeus/reimpl/test_trade_helpers.cpp
        src/games/zeus/reimpl/trade_helpers.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_trade_helpers PRIVATE src)
    target_link_options(test_trade_helpers PRIVATE -static)
    target_link_libraries(test_trade_helpers PRIVATE minhook)
    # games/zeus/reimpl/figure_errands: nine helpers of single kinds of figure (fire, sentry, priest, homeless,
    # ambient, kind 10) on a copy of the game's address range with fake callees, against the results the disassembly
    # gives and a second model: the callees' calls and arguments; only the declared bytes change; every branch mark
    # reached (no game, no DLL).
    add_executable(test_figure_errands src/games/zeus/reimpl/test_figure_errands.cpp
        src/games/zeus/reimpl/figure_errands.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_figure_errands PRIVATE src)
    target_link_options(test_figure_errands PRIVATE -static)
    target_link_libraries(test_figure_errands PRIVATE minhook)
    # games/zeus/reimpl/figure_carriers: sixteen helpers of single kinds of figure (grower, herders, cart,
    # storehouseman, caravan donkey, vendor's assistant, the figure that may be attacked, horse) on a copy of the
    # game's address range with fake callees, against the results the disassembly gives and a second model: the
    # callees' calls and arguments (this included); only the declared bytes change; every branch mark reached (no
    # game, no DLL).
    add_executable(test_figure_carriers src/games/zeus/reimpl/test_figure_carriers.cpp
        src/games/zeus/reimpl/figure_carriers.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_figure_carriers PRIVATE src)
    target_link_options(test_figure_carriers PRIVATE -static)
    target_link_libraries(test_figure_carriers PRIVATE minhook)
    # games/zeus/reimpl/figure_moves: eight helpers many kinds of figure share when they move (the movement tick,
    # the heights after entering a tile, the corpse, the company's members, the current figure at its post, a class
    # set, the cart's image group) on a copy of the game's address range with a fake callee, against the results the
    # disassembly gives and a second model: the callee's calls and arguments; only the declared bytes change; every
    # branch mark reached and every entry of the jump tables tried (no game, no DLL).
    add_executable(test_figure_moves src/games/zeus/reimpl/test_figure_moves.cpp
        src/games/zeus/reimpl/figure_moves.cpp src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_figure_moves PRIVATE src)
    target_link_options(test_figure_moves PRIVATE -static)
    target_link_libraries(test_figure_moves PRIVATE minhook)
    # games/zeus/reimpl/figure_targets: fourteen helpers many kinds of figure share when they look for something to
    # attack (the tower sentry, the missile target by priority, the soldier's nearest enemy, whether a missile can fly
    # and the cross-country steps, three tests of a figure, a figure of kind 0x3b near one, the next owned figure) on a
    # copy of the game's address range with fake callees, against the results the disassembly gives and a second model:
    # the callees' calls and arguments; only the declared bytes change; every branch mark reached and every entry of
    # the kind table tried (no game, no DLL).
    add_executable(test_figure_targets src/games/zeus/reimpl/test_figure_targets.cpp
        src/games/zeus/reimpl/figure_targets.cpp src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_figure_targets PRIVATE src)
    target_link_options(test_figure_targets PRIVATE -static)
    target_link_libraries(test_figure_targets PRIVATE minhook)
    # games/zeus/reimpl/figure_goods: four helpers for the goods figures bring to buildings and a house's image group
    # on a copy of the game's address range with fake callees, against the results the disassembly gives and a second
    # model: the callees' calls and arguments; only the declared bytes change; every branch mark reached and every
    # entry of the type, good and kind tables tried (no game, no DLL).
    add_executable(test_figure_goods src/games/zeus/reimpl/test_figure_goods.cpp
        src/games/zeus/reimpl/figure_goods.cpp src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_figure_goods PRIVATE src)
    target_link_options(test_figure_goods PRIVATE -static)
    target_link_libraries(test_figure_goods PRIVATE minhook)
    # games/zeus/reimpl/route_reach: the nine checks whether a tile can be reached from another on a copy of the
    # game's address range, against the results the disassembly gives and a second model: the answer and the memory
    # left behind (distances, queue, numbers); only the declared bytes change; every branch mark reached (no game,
    # no DLL).
    add_executable(test_route_reach src/games/zeus/reimpl/test_route_reach.cpp
        src/games/zeus/reimpl/route_reach.cpp
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_route_reach PRIVATE src)
    target_link_options(test_route_reach PRIVATE -static)
    target_link_libraries(test_route_reach PRIVATE minhook)
    # games/zeus/reimpl/route_flood: the five fills of the distances that end at a target, a tile of a list or nowhere,
    # and the region labels, on a copy of the game's address range, against the results the disassembly gives and a
    # second model: the answer, eax and the memory left behind; only the declared bytes change; every branch mark
    # reached (no game, no DLL).
    add_executable(test_route_flood src/games/zeus/reimpl/test_route_flood.cpp
        src/games/zeus/reimpl/route_flood.cpp
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_route_flood PRIVATE src)
    target_link_options(test_route_flood PRIVATE -static)
    target_link_libraries(test_route_flood PRIVATE minhook)
    # games/zeus/reimpl/tile_search: the best tile among a kind's offsets, the best tile of an area, the two road
    # access wrappers (and, with the matched functions, the area's first tile off the walls) on a copy of the game's
    # address range with fake callees, against the results the disassembly gives and a second model: the answer, the
    # memory left behind, the callees' calls and arguments; only the declared bytes change; every branch mark reached
    # (no game, no DLL).
    add_executable(test_tile_search src/games/zeus/reimpl/test_tile_search.cpp
        src/games/zeus/reimpl/tile_search.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_tile_search PRIVATE src)
    target_link_options(test_tile_search PRIVATE -static)
    target_link_libraries(test_tile_search PRIVATE minhook)
    # games/zeus/reimpl/population_houses: people moving into houses, the yearly mood change and average of the
    # population, people leaving, and five small tests of a building or a value, on a copy of the game's address range
    # with fake callees, against the results the disassembly gives and a second model: the answer (all of eax), the
    # memory left behind, the callees' calls and arguments; only the declared bytes change; every branch mark reached
    # (no game, no DLL).
    add_executable(test_population_houses src/games/zeus/reimpl/test_population_houses.cpp
        src/games/zeus/reimpl/population_houses.cpp src/games/zeus/reimpl/event_shared_helpers.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/storage_goods.cpp src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp src/games/zeus/reimpl/building_day.cpp
        src/games/zeus/reimpl/figure_errands.cpp src/games/zeus/reimpl/figure_targets.cpp
        src/games/zeus/reimpl/figure_carriers.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_population_houses PRIVATE src)
    target_link_options(test_population_houses PRIVATE -static)
    target_link_libraries(test_population_houses PRIVATE minhook)
    # games/zeus/reimpl/goods_checks: a value in a list of five, the agora's restock and stock flags, a building's
    # stock below its limit and its goods added up, its production in percent, the orchard flag of the day, a storage
    # record's building that takes a good, on a copy of the game's address range with fake callees, against the
    # results the disassembly gives and a second model: the answer (all of eax), the memory left behind, the callees'
    # calls and arguments; only the declared bytes change; every branch mark reached and every entry of the jump
    # tables tried (no game, no DLL).
    add_executable(test_goods_checks src/games/zeus/reimpl/test_goods_checks.cpp
        src/games/zeus/reimpl/goods_checks.cpp src/games/zeus/reimpl/event_shared_helpers.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/storage_goods.cpp src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp src/games/zeus/reimpl/building_day.cpp
        src/games/zeus/reimpl/figure_errands.cpp src/games/zeus/reimpl/figure_targets.cpp
        src/games/zeus/reimpl/figure_carriers.cpp src/games/zeus/reimpl/agora_vendor.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_goods_checks PRIVATE src)
    target_link_options(test_goods_checks PRIVATE -static)
    target_link_libraries(test_goods_checks PRIVATE minhook)
    # games/zeus/reimpl/house_day_jobs, city_event_methods, legion_figure_jobs, terrain_context: the daily and yearly
    # jobs of the buildings, the foreign cities', the queue's, the routes' and the events' methods, the legions and
    # figures, the terrain chooser, on a copy of the game's address range, against the results the disassembly gives
    # and a second model; only the declared bytes change; every branch mark reached (no game, no DLL).
    add_executable(test_pointer_jobs src/games/zeus/reimpl/test_pointer_jobs.cpp
        src/games/zeus/reimpl/house_day_jobs.cpp src/games/zeus/reimpl/city_event_methods.cpp
        src/games/zeus/reimpl/legion_figure_jobs.cpp src/games/zeus/reimpl/terrain_context.cpp
        src/games/zeus/reimpl/calc_direction.cpp src/games/zeus/reimpl/building_day.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/desirability_rect.cpp
        src/games/zeus/reimpl/routing_path.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/warning_checks.cpp src/games/zeus/reimpl/agora_vendor.cpp
        src/games/zeus/reimpl/trade_helpers.cpp src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_carriers.cpp src/games/zeus/reimpl/figure_moves.cpp
        src/games/zeus/reimpl/figure_targets.cpp src/games/zeus/reimpl/figure_goods.cpp
        src/games/zeus/reimpl/route_reach.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/event_queries.cpp
        src/games/zeus/reimpl/adventure_queries.cpp src/games/zeus/reimpl/year_month_counters.cpp
        src/games/zeus/reimpl/season_and_city.cpp src/games/zeus/reimpl/event_god_queries.cpp
        src/games/zeus/reimpl/war_and_moves.cpp src/games/zeus/reimpl/undo_countdown.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_pointer_jobs PRIVATE src)
    target_link_options(test_pointer_jobs PRIVATE -static)
    target_link_libraries(test_pointer_jobs PRIVATE minhook)
    # games/zeus/reimpl/record_inits, bounded_writes: the initializers of records their callers hand in and three
    # writers bounded to fixed memory (and the matched trail decay), on a copy of the game's address range, against the
    # results the disassembly gives and a second model; only the declared bytes or the caller's record change; every
    # branch mark reached (no game, no DLL).
    add_executable(test_buffer_jobs src/games/zeus/reimpl/test_buffer_jobs.cpp
        src/games/zeus/reimpl/record_inits.cpp src/games/zeus/reimpl/bounded_writes.cpp
        src/games/zeus/reimpl/calc_direction.cpp src/games/zeus/reimpl/building_day.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/desirability_rect.cpp
        src/games/zeus/reimpl/routing_path.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/warning_checks.cpp src/games/zeus/reimpl/agora_vendor.cpp
        src/games/zeus/reimpl/trade_helpers.cpp src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_carriers.cpp src/games/zeus/reimpl/figure_moves.cpp
        src/games/zeus/reimpl/figure_targets.cpp src/games/zeus/reimpl/figure_goods.cpp
        src/games/zeus/reimpl/route_reach.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/event_queries.cpp
        src/games/zeus/reimpl/adventure_queries.cpp src/games/zeus/reimpl/year_month_counters.cpp
        src/games/zeus/reimpl/season_and_city.cpp src/games/zeus/reimpl/event_god_queries.cpp
        src/games/zeus/reimpl/war_and_moves.cpp src/games/zeus/reimpl/undo_countdown.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_buffer_jobs PRIVATE src)
    target_link_options(test_buffer_jobs PRIVATE -static)
    target_link_libraries(test_buffer_jobs PRIVATE minhook)
    # games/zeus/reimpl/table_lookups and the target object's initializer (record_inits): writers of their callers'
    # variables only, on a copy of the game's address range, against the results the disassembly gives and a second
    # model; only the caller's variables change; every branch mark reached (no game, no DLL).
    add_executable(test_table_lookups src/games/zeus/reimpl/test_table_lookups.cpp
        src/games/zeus/reimpl/table_lookups.cpp src/games/zeus/reimpl/record_inits.cpp
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_table_lookups PRIVATE src)
    target_link_options(test_table_lookups PRIVATE -static)
    target_link_libraries(test_table_lookups PRIVATE minhook)
    # games/zeus/reimpl/figure_army_counts: counts over the figures and the companies into their callers' variables,
    # on a copy of the game's address range, against the results the disassembly gives and a second model; only the
    # caller's variables change; every branch mark reached (no game, no DLL).
    add_executable(test_army_counts src/games/zeus/reimpl/test_army_counts.cpp
        src/games/zeus/reimpl/figure_army_counts.cpp
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_army_counts PRIVATE src)
    target_link_options(test_army_counts PRIVATE -static)
    target_link_libraries(test_army_counts PRIVATE minhook)
    # games/zeus/reimpl/event_loop_helpers: the helpers the event loop reaches on a copy of the game's address range
    # with fake callees, against the results the disassembly gives and a second model: the callees' calls, arguments
    # and order; only the declared bytes change; every branch mark reached (no game, no DLL).
    add_executable(test_event_loop_helpers src/games/zeus/reimpl/test_event_loop_helpers.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/storage_goods.cpp src/games/zeus/reimpl/building_queries.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_event_loop_helpers PRIVATE src)
    target_link_options(test_event_loop_helpers PRIVATE -static)
    target_link_libraries(test_event_loop_helpers PRIVATE minhook)
    # games/zeus/reimpl/event_shared_helpers: the helpers the event loop and the other parts of the simulation share, on
    # a copy of the game's address range with fake callees, against the results the disassembly gives and a second
    # model: the callees' calls, arguments and order; only the declared bytes change; every branch mark reached (no
    # game, no DLL). With the matched functions built, three of them against the same reading.
    add_executable(test_event_shared_helpers src/games/zeus/reimpl/test_event_shared_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/building_day.cpp src/games/zeus/reimpl/figure_errands.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_event_shared_helpers PRIVATE src)
    target_link_options(test_event_shared_helpers PRIVATE -static)
    target_link_libraries(test_event_shared_helpers PRIVATE minhook)
    # games/zeus/reimpl/event_queries and adventure_queries: the small queries of events, foreign cities, goals and
    # routes, and of the adventure's gods, monsters and heroes, orchards and a few others, on a copy of the game's
    # address range with fake callees, against the results the disassembly gives and a second model: the callees'
    # calls and arguments (this included); nothing written; every branch mark reached (no game, no DLL).
    add_executable(test_event_queries src/games/zeus/reimpl/test_event_queries.cpp
        src/games/zeus/reimpl/event_queries.cpp
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_event_queries PRIVATE src)
    target_link_options(test_event_queries PRIVATE -static)
    target_link_libraries(test_event_queries PRIVATE minhook)
    # games/zeus/reimpl/year_month_counters and the matched month and year jobs: the counters, the ledgers moved to the last period, the population history, the wages, the rating total, on a copy of the game's address range with fake original callees, against
    # the results the disassembly gives and a second model; only the declared bytes change; every branch mark reached
    # (no game, no DLL).
    add_executable(test_year_month_jobs src/games/zeus/reimpl/test_year_month_jobs.cpp
        src/games/zeus/reimpl/calc_direction.cpp src/games/zeus/reimpl/building_day.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/desirability_rect.cpp
        src/games/zeus/reimpl/routing_path.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/warning_checks.cpp src/games/zeus/reimpl/agora_vendor.cpp
        src/games/zeus/reimpl/trade_helpers.cpp src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_carriers.cpp src/games/zeus/reimpl/figure_moves.cpp
        src/games/zeus/reimpl/figure_targets.cpp src/games/zeus/reimpl/figure_goods.cpp
        src/games/zeus/reimpl/route_reach.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/event_queries.cpp
        src/games/zeus/reimpl/adventure_queries.cpp src/games/zeus/reimpl/year_month_counters.cpp
        src/games/zeus/reimpl/season_and_city.cpp src/games/zeus/reimpl/event_god_queries.cpp
        src/games/zeus/reimpl/war_and_moves.cpp src/games/zeus/reimpl/undo_countdown.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_year_month_jobs PRIVATE src)
    target_link_options(test_year_month_jobs PRIVATE -static)
    target_link_libraries(test_year_month_jobs PRIVATE minhook)
    # games/zeus/reimpl/season_and_city: the orchards, the four sanctuaries, the cost share, unrest, the year cycle, the city ratio, the two tier values, on a copy of the game's address range with fake original callees, against
    # the results the disassembly gives and a second model; only the declared bytes change; every branch mark reached
    # (no game, no DLL).
    add_executable(test_season_and_city src/games/zeus/reimpl/test_season_and_city.cpp
        src/games/zeus/reimpl/calc_direction.cpp src/games/zeus/reimpl/building_day.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/desirability_rect.cpp
        src/games/zeus/reimpl/routing_path.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/warning_checks.cpp src/games/zeus/reimpl/agora_vendor.cpp
        src/games/zeus/reimpl/trade_helpers.cpp src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_carriers.cpp src/games/zeus/reimpl/figure_moves.cpp
        src/games/zeus/reimpl/figure_targets.cpp src/games/zeus/reimpl/figure_goods.cpp
        src/games/zeus/reimpl/route_reach.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/event_queries.cpp
        src/games/zeus/reimpl/adventure_queries.cpp src/games/zeus/reimpl/year_month_counters.cpp
        src/games/zeus/reimpl/season_and_city.cpp src/games/zeus/reimpl/event_god_queries.cpp
        src/games/zeus/reimpl/war_and_moves.cpp src/games/zeus/reimpl/undo_countdown.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_season_and_city PRIVATE src)
    target_link_options(test_season_and_city PRIVATE -static)
    target_link_libraries(test_season_and_city PRIVATE minhook)
    # games/zeus/reimpl/event_god_queries: the queries of events, gods, building types and figures, on a copy of the game's address range with fake original callees, against
    # the results the disassembly gives and a second model; only the declared bytes change; every branch mark reached
    # (no game, no DLL).
    add_executable(test_event_god_queries src/games/zeus/reimpl/test_event_god_queries.cpp
        src/games/zeus/reimpl/calc_direction.cpp src/games/zeus/reimpl/building_day.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/desirability_rect.cpp
        src/games/zeus/reimpl/routing_path.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/warning_checks.cpp src/games/zeus/reimpl/agora_vendor.cpp
        src/games/zeus/reimpl/trade_helpers.cpp src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_carriers.cpp src/games/zeus/reimpl/figure_moves.cpp
        src/games/zeus/reimpl/figure_targets.cpp src/games/zeus/reimpl/figure_goods.cpp
        src/games/zeus/reimpl/route_reach.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/event_queries.cpp
        src/games/zeus/reimpl/adventure_queries.cpp src/games/zeus/reimpl/year_month_counters.cpp
        src/games/zeus/reimpl/season_and_city.cpp src/games/zeus/reimpl/event_god_queries.cpp
        src/games/zeus/reimpl/war_and_moves.cpp src/games/zeus/reimpl/undo_countdown.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_event_god_queries PRIVATE src)
    target_link_options(test_event_god_queries PRIVATE -static)
    target_link_libraries(test_event_god_queries PRIVATE minhook)
    # games/zeus/reimpl/war_and_moves and undo_countdown: the war searches, the roaming sides, the free water tile, the undo countdown, on a copy of the game's address range with fake original callees, against
    # the results the disassembly gives and a second model; only the declared bytes change; every branch mark reached
    # (no game, no DLL).
    add_executable(test_war_and_moves src/games/zeus/reimpl/test_war_and_moves.cpp
        src/games/zeus/reimpl/calc_direction.cpp src/games/zeus/reimpl/building_day.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/desirability_rect.cpp
        src/games/zeus/reimpl/routing_path.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/warning_checks.cpp src/games/zeus/reimpl/agora_vendor.cpp
        src/games/zeus/reimpl/trade_helpers.cpp src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_carriers.cpp src/games/zeus/reimpl/figure_moves.cpp
        src/games/zeus/reimpl/figure_targets.cpp src/games/zeus/reimpl/figure_goods.cpp
        src/games/zeus/reimpl/route_reach.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/event_queries.cpp
        src/games/zeus/reimpl/adventure_queries.cpp src/games/zeus/reimpl/year_month_counters.cpp
        src/games/zeus/reimpl/season_and_city.cpp src/games/zeus/reimpl/event_god_queries.cpp
        src/games/zeus/reimpl/war_and_moves.cpp src/games/zeus/reimpl/undo_countdown.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_war_and_moves PRIVATE src)
    target_link_options(test_war_and_moves PRIVATE -static)
    target_link_libraries(test_war_and_moves PRIVATE minhook)
    add_executable(test_adventure_queries src/games/zeus/reimpl/test_adventure_queries.cpp
        src/games/zeus/reimpl/adventure_queries.cpp
        src/games/zeus/reimpl/figure_targets.cpp src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/building_day.cpp src/games/zeus/reimpl/figure_errands.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_adventure_queries PRIVATE src)
    target_link_options(test_adventure_queries PRIVATE -static)
    target_link_libraries(test_adventure_queries PRIVATE minhook)
    # games/zeus/reimpl/building/model_queries and event/god_sanctuary: the models' lookups and methods, the farm-like
    # type test, the god's sanctuary type, on a copy of the game's address range with fake callees, against the results
    # the disassembly gives and a second model: the callees' calls and arguments (this included); nothing written;
    # every branch mark reached (no game, no DLL).
    add_executable(test_model_queries src/games/zeus/reimpl/test_model_queries.cpp
        src/games/zeus/reimpl/building/model_queries.cpp src/games/zeus/reimpl/event/god_sanctuary.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/building_day.cpp src/games/zeus/reimpl/figure_errands.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_model_queries PRIVATE src)
    target_link_options(test_model_queries PRIVATE -static)
    target_link_libraries(test_model_queries PRIVATE minhook)
    # games/zeus/reimpl/city/income_and_tax: the month's tax, the trade's and the city's income and its ratios, on a copy
    # of the game's address range with fake callees, against the results the disassembly gives and a second model: the
    # answer (all of eax), the memory left behind, the callees' calls and arguments; only the declared bytes change;
    # every branch mark reached (no game, no DLL).
    add_executable(test_income_and_tax src/games/zeus/reimpl/city/test_income_and_tax.cpp
        src/games/zeus/reimpl/city/income_and_tax.cpp src/games/zeus/reimpl/adventure_queries.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp src/games/zeus/reimpl/figure_army_counts.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/goods_checks.cpp
        src/games/zeus/reimpl/season_and_city.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp src/games/zeus/reimpl/building_day.cpp
        src/games/zeus/reimpl/figure_errands.cpp src/games/zeus/reimpl/figure_targets.cpp
        src/games/zeus/reimpl/figure_carriers.cpp src/games/zeus/reimpl/agora_vendor.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_income_and_tax PRIVATE src)
    target_link_options(test_income_and_tax PRIVATE -static)
    target_link_libraries(test_income_and_tax PRIVATE minhook)
    # games/zeus/reimpl/building/house_totals: the houses' mood, room and culture points and a building's counter, on a
    # copy of the game's address range with fake callees, against the results the disassembly gives and a second
    # model, also with the building table moved; every branch mark reached (no game, no DLL).
    add_executable(test_house_totals src/games/zeus/reimpl/building/test_house_totals.cpp
        src/games/zeus/reimpl/building/house_totals.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/building_day.cpp src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_targets.cpp src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/house_day_jobs.cpp src/games/zeus/reimpl/tile_search.cpp
        src/games/zeus/reimpl/population_houses.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_house_totals PRIVATE src)
    target_link_options(test_house_totals PRIVATE -static)
    target_link_libraries(test_house_totals PRIVATE minhook)
    # games/zeus/reimpl/building/stock_totals: the storage buildings' ledgers and the city's food, on a copy
    # of the game's address range with fake callees, against the results the disassembly gives and a second
    # model, also with the building table moved; every branch mark reached (no game, no DLL).
    add_executable(test_stock_totals src/games/zeus/reimpl/building/test_stock_totals.cpp
        src/games/zeus/reimpl/building/stock_totals.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/building_day.cpp src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_targets.cpp src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/house_day_jobs.cpp src/games/zeus/reimpl/tile_search.cpp
        src/games/zeus/reimpl/population_houses.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_stock_totals PRIVATE src)
    target_link_options(test_stock_totals PRIVATE -static)
    target_link_libraries(test_stock_totals PRIVATE minhook)
    # games/zeus/reimpl/building/circuit, harvest and two_part: the ring of buildings and whether it can be used, the
    # months of the harvests and the mark on the fields, the tiles and the road of the building in several parts, on a
    # copy of the game's address range with fake callees, against a second model: eax, memory, the callees' calls, only
    # the declared bytes written, every branch mark reached (no game, no DLL).
    add_executable(test_circuit src/games/zeus/reimpl/building/test_circuit.cpp
        src/games/zeus/reimpl/building/circuit.cpp src/games/zeus/reimpl/building/harvest.cpp
        src/games/zeus/reimpl/building/two_part.cpp src/games/zeus/reimpl/adventure_queries.cpp
        src/games/zeus/reimpl/agora_vendor.cpp src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/figure_errands.cpp src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/figure_targets.cpp src/games/zeus/reimpl/goods_checks.cpp
        src/games/zeus/reimpl/storage_goods.cpp src/games/zeus/reimpl/tile_search.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_circuit PRIVATE src)
    target_link_options(test_circuit PRIVATE -static)
    target_link_libraries(test_circuit PRIVATE minhook)
    # games/zeus/reimpl/map/road_regions, event/city_favor, figure/army_morale and city/coverage_refresh: the same for
    # the road regions and the ten largest, the foreign cities' favor, the armies' morale and the shares of people with
    # each service (no game, no DLL).
    add_executable(test_coverage_refresh src/games/zeus/reimpl/city/test_coverage_refresh.cpp
        src/games/zeus/reimpl/city/coverage_refresh.cpp src/games/zeus/reimpl/event/city_favor.cpp
        src/games/zeus/reimpl/figure/army_morale.cpp src/games/zeus/reimpl/map/road_regions.cpp
        src/games/zeus/reimpl/bounded_writes.cpp src/games/zeus/reimpl/city_event_methods.cpp
        src/games/zeus/reimpl/house_day_jobs.cpp src/games/zeus/reimpl/route_flood.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_coverage_refresh PRIVATE src)
    target_link_options(test_coverage_refresh PRIVATE -static)
    target_link_libraries(test_coverage_refresh PRIVATE minhook)
    # test_event_timing: an event's defaults, the next request, the months of the way from the event's city and until the warning, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_event_timing src/games/zeus/reimpl/event/test_event_timing.cpp
        src/games/zeus/reimpl/event/event_timing.cpp src/games/zeus/reimpl/event_queries.cpp
        src/games/zeus/reimpl/city_event_methods.cpp src/games/zeus/reimpl/record_inits.cpp
        src/games/zeus/reimpl/event_god_queries.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_event_timing PRIVATE src)
    target_link_options(test_event_timing PRIVATE -static)
    target_link_libraries(test_event_timing PRIVATE minhook)
    # test_event_messages: a city's attitude, the message an event fills in and the texts it takes, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_event_messages src/games/zeus/reimpl/event/test_event_messages.cpp
        src/games/zeus/reimpl/event/event_messages.cpp src/games/zeus/reimpl/bounded_writes.cpp
        src/games/zeus/reimpl/event_queries.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_event_messages PRIVATE src)
    target_link_options(test_event_messages PRIVATE -static)
    target_link_libraries(test_event_messages PRIVATE minhook)
    # test_monument_goals: the goals' sanctuaries and the adventure's list of them, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_monument_goals src/games/zeus/reimpl/event/test_monument_goals.cpp
        src/games/zeus/reimpl/event/monument_goals.cpp src/games/zeus/reimpl/building/model_queries.cpp
        ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_monument_goals PRIVATE src)
    target_link_options(test_monument_goals PRIVATE -static)
    target_link_libraries(test_monument_goals PRIVATE minhook)
    # test_market_shortages: the goods a market's vendors are short of and a monument's flags of the goods it got, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_market_shortages src/games/zeus/reimpl/building/test_market_shortages.cpp
        src/games/zeus/reimpl/building/market_shortages.cpp src/games/zeus/reimpl/building/monument_goods.cpp
        src/games/zeus/reimpl/building/model_queries.cpp src/games/zeus/reimpl/agora_vendor.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp src/games/zeus/reimpl/event_shared_helpers.cpp
        src/games/zeus/reimpl/figure_errands.cpp src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/goods_checks.cpp src/games/zeus/reimpl/storage_goods.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_market_shortages PRIVATE src)
    target_link_options(test_market_shortages PRIVATE -static)
    target_link_libraries(test_market_shortages PRIVATE minhook)
    # test_agora_targets: the two agoras' targets for a walker, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_agora_targets src/games/zeus/reimpl/figure/test_agora_targets.cpp
        src/games/zeus/reimpl/figure/agora_targets.cpp src/games/zeus/reimpl/record_inits.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_agora_targets PRIVATE src)
    target_link_options(test_agora_targets PRIVATE -static)
    target_link_libraries(test_agora_targets PRIVATE minhook)
    # test_resource_tiles: the nearest tile with a resource by the way to it, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_resource_tiles src/games/zeus/reimpl/map/test_resource_tiles.cpp
        src/games/zeus/reimpl/map/resource_tiles.cpp src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp src/games/zeus/reimpl/event_shared_helpers.cpp
        src/games/zeus/reimpl/figure_errands.cpp src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/route_flood.cpp src/games/zeus/reimpl/storage_goods.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_resource_tiles PRIVATE src)
    target_link_options(test_resource_tiles PRIVATE -static)
    target_link_libraries(test_resource_tiles PRIVATE minhook)
    # test_route_mask: who can walk on each tile of the map, on a copy of the game's address range with fake original
    # callees, also with the building table moved and with more records (no game, no DLL).
    add_executable(test_route_mask src/games/zeus/reimpl/map/test_route_mask.cpp
        src/games/zeus/reimpl/map/route_mask.cpp src/games/zeus/reimpl/map/enemy_routes.cpp
        src/games/zeus/reimpl/building/model_queries.cpp src/games/zeus/reimpl/adventure_queries.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/figure_errands.cpp src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/figure_targets.cpp src/games/zeus/reimpl/storage_goods.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_route_mask PRIVATE src)
    target_link_options(test_route_mask PRIVATE -static)
    target_link_libraries(test_route_mask PRIVATE minhook)
    # test_goods_receivers: who takes a good in the city and how much room its storages have, on a copy of the game's
    # address range with fake original callees (no game, no DLL).
    add_executable(test_goods_receivers src/games/zeus/reimpl/building/test_goods_receivers.cpp
        src/games/zeus/reimpl/building/goods_receivers.cpp src/games/zeus/reimpl/agora_vendor.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp src/games/zeus/reimpl/event_shared_helpers.cpp
        src/games/zeus/reimpl/figure_errands.cpp src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/goods_checks.cpp src/games/zeus/reimpl/storage_goods.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_goods_receivers PRIVATE src)
    target_link_options(test_goods_receivers PRIVATE -static)
    target_link_libraries(test_goods_receivers PRIVATE minhook)
    # test_market_supply: where an agora's buyers go for more goods, on a copy of the game's address range with fake
    # original callees, also with the building table and the candidates' tables moved and their rows longer (no game,
    # no DLL).
    add_executable(test_market_supply src/games/zeus/reimpl/building/test_market_supply.cpp
        src/games/zeus/reimpl/building/market_supply.cpp src/games/zeus/reimpl/building/market_shortages.cpp
        src/games/zeus/reimpl/agora_vendor.cpp src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/goods_checks.cpp
        src/games/zeus/reimpl/route_flood.cpp src/games/zeus/reimpl/storage_goods.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_market_supply PRIVATE src)
    target_link_options(test_market_supply PRIVATE -static)
    target_link_libraries(test_market_supply PRIVATE minhook)
    # test_event_message_fill: what an event asks of the city put into its message, a good nobody trades any more and
    # a god's promised goods, on a copy of the game's address range with fake original callees (no game, no DLL).
    add_executable(test_event_message_fill src/games/zeus/reimpl/event/test_event_message_fill.cpp
        src/games/zeus/reimpl/event/event_message_fill.cpp src/games/zeus/reimpl/building/goods_receivers.cpp
        src/games/zeus/reimpl/agora_vendor.cpp src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/goods_checks.cpp
        src/games/zeus/reimpl/storage_goods.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_event_message_fill PRIVATE src)
    target_link_options(test_event_message_fill PRIVATE -static)
    target_link_libraries(test_event_message_fill PRIVATE minhook)
    # test_industry_day: the day's count of the workplaces, the farms on fertile ground and the month's count of the goods
    # on their way to each building, on a copy of the game's address range with fake original callees (no game, no DLL).
    add_executable(test_industry_day src/games/zeus/reimpl/city/test_industry_day.cpp
        src/games/zeus/reimpl/city/industry_day.cpp src/games/zeus/reimpl/goods_checks.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/building_day.cpp src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_targets.cpp src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/agora_vendor.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_industry_day PRIVATE src)
    target_link_options(test_industry_day PRIVATE -static)
    target_link_libraries(test_industry_day PRIVATE minhook)
    # test_monument_parts: the walk over the monuments every tick, a part's model, a sanctuary's entrance and its altar's
    # road tile, on a copy of the game's address range with fake original callees (no game, no DLL).
    add_executable(test_monument_parts src/games/zeus/reimpl/building/test_monument_parts.cpp
        src/games/zeus/reimpl/building/monument_parts.cpp src/games/zeus/reimpl/building/model_queries.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/calc_direction.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp src/games/zeus/reimpl/event_shared_helpers.cpp
        src/games/zeus/reimpl/figure/figure_routes.cpp src/games/zeus/reimpl/figure/priest_altar.cpp
        src/games/zeus/reimpl/figure_carriers.cpp src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/figure_targets.cpp
        src/games/zeus/reimpl/legion_figure_jobs.cpp src/games/zeus/reimpl/storage_goods.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_monument_parts PRIVATE src)
    target_link_options(test_monument_parts PRIVATE -static)
    target_link_libraries(test_monument_parts PRIVATE minhook)
    # test_immigrants: the immigrants sent to the houses and their carts, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_immigrants src/games/zeus/reimpl/figure/test_immigrants.cpp
        src/games/zeus/reimpl/figure/immigrants.cpp
        src/games/zeus/reimpl/figure/figure_making.cpp
        src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp
        ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_immigrants PRIVATE src)
    target_link_options(test_immigrants PRIVATE -static)
    target_link_libraries(test_immigrants PRIVATE minhook)
    # test_houses_and_people: the homeless and the walkers the houses send out, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_houses_and_people src/games/zeus/reimpl/city/test_houses_and_people.cpp
        src/games/zeus/reimpl/city/houses_and_people.cpp
        src/games/zeus/reimpl/figure/figure_making.cpp
        src/games/zeus/reimpl/population_houses.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/building_day.cpp
        src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_targets.cpp
        src/games/zeus/reimpl/figure_carriers.cpp
        ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_houses_and_people PRIVATE src)
    target_link_options(test_houses_and_people PRIVATE -static)
    target_link_libraries(test_houses_and_people PRIVATE minhook)
    # test_vendor_carriers: the carriers behind an agora's vendor, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_vendor_carriers src/games/zeus/reimpl/figure/test_vendor_carriers.cpp
        src/games/zeus/reimpl/figure/vendor_carriers.cpp
        src/games/zeus/reimpl/figure/figure_making.cpp
        src/games/zeus/reimpl/agora_vendor.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp
        ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_vendor_carriers PRIVATE src)
    target_link_options(test_vendor_carriers PRIVATE -static)
    target_link_libraries(test_vendor_carriers PRIVATE minhook)
    # test_vendor_takes: what an agora's vendor takes from the storages, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_vendor_takes src/games/zeus/reimpl/figure/test_vendor_takes.cpp
        src/games/zeus/reimpl/figure/vendor_takes.cpp
        src/games/zeus/reimpl/figure/vendor_carriers.cpp
        src/games/zeus/reimpl/figure/figure_making.cpp
        src/games/zeus/reimpl/agora_vendor.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp
        ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_vendor_takes PRIVATE src)
    target_link_options(test_vendor_takes PRIVATE -static)
    target_link_libraries(test_vendor_takes PRIVATE minhook)
    # test_school_walkers: the walkers the schools send out, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_school_walkers src/games/zeus/reimpl/figure/test_school_walkers.cpp
        src/games/zeus/reimpl/figure/school_walkers.cpp
        src/games/zeus/reimpl/figure/figure_making.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp
        ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_school_walkers PRIVATE src)
    target_link_options(test_school_walkers PRIVATE -static)
    target_link_libraries(test_school_walkers PRIVATE minhook)
    # test_cart_senders: the carts of the corrals and the chariot factories, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_cart_senders src/games/zeus/reimpl/figure/test_cart_senders.cpp
        src/games/zeus/reimpl/figure/cart_senders.cpp
        src/games/zeus/reimpl/figure/figure_making.cpp
        src/games/zeus/reimpl/building/market_supply.cpp
        src/games/zeus/reimpl/building/market_shortages.cpp
        src/games/zeus/reimpl/agora_vendor.cpp
        src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp
        src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/goods_checks.cpp
        src/games/zeus/reimpl/route_flood.cpp
        src/games/zeus/reimpl/storage_goods.cpp
        ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_cart_senders PRIVATE src)
    target_link_options(test_cart_senders PRIVATE -static)
    target_link_libraries(test_cart_senders PRIVATE minhook)
    # test_herds: the herds and the day's round of the companies, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_herds src/games/zeus/reimpl/figure/test_herds.cpp
        src/games/zeus/reimpl/figure/herds.cpp
        src/games/zeus/reimpl/figure/figure_making.cpp
        src/games/zeus/reimpl/figure/army_recount.cpp
        src/games/zeus/reimpl/figure/army_morale.cpp
        src/games/zeus/reimpl/figure/company_orders.cpp
        src/games/zeus/reimpl/figure/figure_routes.cpp
        src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/calc_direction.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp
        src/games/zeus/reimpl/figure_army_counts.cpp
        src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/figure_targets.cpp
        src/games/zeus/reimpl/legion_figure_jobs.cpp
        src/games/zeus/reimpl/storage_goods.cpp
        ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_herds PRIVATE src)
    target_link_options(test_herds PRIVATE -static)
    target_link_libraries(test_herds PRIVATE minhook)
    # test_company_making: the companies made and taken away, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_company_making src/games/zeus/reimpl/figure/test_company_making.cpp
        src/games/zeus/reimpl/figure/company_making.cpp
        src/games/zeus/reimpl/figure/figure_making.cpp
        src/games/zeus/reimpl/city/soldiers_count.cpp
        src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/house_day_jobs.cpp
        src/games/zeus/reimpl/legion_figure_jobs.cpp
        src/games/zeus/reimpl/storage_goods.cpp
        ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_company_making PRIVATE src)
    target_link_options(test_company_making PRIVATE -static)
    target_link_libraries(test_company_making PRIVATE minhook)
    # test_priest_errands: a sanctuary's priests sent out and arriving, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_priest_errands src/games/zeus/reimpl/figure/test_priest_errands.cpp
        src/games/zeus/reimpl/figure/priest_errands.cpp
        src/games/zeus/reimpl/figure/figure_making.cpp
        src/games/zeus/reimpl/figure/figure_routes.cpp
        src/games/zeus/reimpl/figure/priest_altar.cpp
        src/games/zeus/reimpl/building/monument_parts.cpp
        src/games/zeus/reimpl/building/model_queries.cpp
        src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/calc_direction.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp
        src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/figure_targets.cpp
        src/games/zeus/reimpl/legion_figure_jobs.cpp
        src/games/zeus/reimpl/population_houses.cpp
        src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/building_day.cpp
        ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_priest_errands PRIVATE src)
    target_link_options(test_priest_errands PRIVATE -static)
    target_link_libraries(test_priest_errands PRIVATE minhook)
    # test_missiles_and_trains: missiles, carts and what is thrown at a building, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_missiles_and_trains src/games/zeus/reimpl/figure/test_missiles_and_trains.cpp
        src/games/zeus/reimpl/figure/missiles_and_trains.cpp
        src/games/zeus/reimpl/figure/figure_making.cpp
        src/games/zeus/reimpl/calc_direction.cpp
        src/games/zeus/reimpl/figure_targets.cpp
        src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/storage_goods.cpp
        src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp
        ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_missiles_and_trains PRIVATE src)
    target_link_options(test_missiles_and_trains PRIVATE -static)
    target_link_libraries(test_missiles_and_trains PRIVATE minhook)
    # test_random_draw: a turn of the random numbers, on a copy of the game's address range (no game, no DLL).
    add_executable(test_random_draw src/games/zeus/reimpl/city/test_random_draw.cpp
        src/games/zeus/reimpl/city/random_draw.cpp
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_random_draw PRIVATE src)
    target_link_options(test_random_draw PRIVATE -static)
    target_link_libraries(test_random_draw PRIVATE minhook)
    # test_soldiers_count: the companies of soldiers the houses can raise, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_soldiers_count src/games/zeus/reimpl/city/test_soldiers_count.cpp
        src/games/zeus/reimpl/city/soldiers_count.cpp src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/house_day_jobs.cpp
        src/games/zeus/reimpl/storage_goods.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_soldiers_count PRIVATE src)
    target_link_options(test_soldiers_count PRIVATE -static)
    target_link_libraries(test_soldiers_count PRIVATE minhook)
    # test_enemy_routes: the ways of an enemy army, the grid of them and the search over it, on a copy of the game's
    # address range with fake original callees (no game, no DLL).
    add_executable(test_enemy_routes src/games/zeus/reimpl/map/test_enemy_routes.cpp
        src/games/zeus/reimpl/map/enemy_routes.cpp src/games/zeus/reimpl/building/model_queries.cpp
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_enemy_routes PRIVATE src)
    target_link_options(test_enemy_routes PRIVATE -static)
    target_link_libraries(test_enemy_routes PRIVATE minhook)
    # test_map_walks: the terrain's desirability, a route flood and the nearest tile of a ring, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_map_walks src/games/zeus/reimpl/map/test_map_walks.cpp
        src/games/zeus/reimpl/map/map_walks.cpp src/games/zeus/reimpl/adventure_queries.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp src/games/zeus/reimpl/event_shared_helpers.cpp
        src/games/zeus/reimpl/figure_carriers.cpp src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/figure_targets.cpp
        src/games/zeus/reimpl/storage_goods.cpp src/games/zeus/reimpl/tile_search.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_map_walks PRIVATE src)
    target_link_options(test_map_walks PRIVATE -static)
    target_link_libraries(test_map_walks PRIVATE minhook)
    # test_army_recount: the recount of the companies and their spirit when a man is lost, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_army_recount src/games/zeus/reimpl/figure/test_army_recount.cpp
        src/games/zeus/reimpl/figure/army_recount.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/figure_errands.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/storage_goods.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_army_recount PRIVATE src)
    target_link_options(test_army_recount PRIVATE -static)
    target_link_libraries(test_army_recount PRIVATE minhook)
    # test_attack_and_fight: the building a soldier attacks next, the monsters' numbers and the end of a fight, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_attack_and_fight src/games/zeus/reimpl/figure/test_attack_and_fight.cpp
        src/games/zeus/reimpl/figure/attack_target.cpp src/games/zeus/reimpl/figure/monster_fight.cpp
        src/games/zeus/reimpl/figure_army_counts.cpp src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/figure_services.cpp src/games/zeus/reimpl/figure_targets.cpp
        src/games/zeus/reimpl/building_queries.cpp src/games/zeus/reimpl/storage_goods.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_attack_and_fight PRIVATE src)
    target_link_options(test_attack_and_fight PRIVATE -static)
    target_link_libraries(test_attack_and_fight PRIVATE minhook)
    # test_figure_routes: a figure's route, its steps and its place on the map, the companies' timers and two small ones, on a copy of the game's
    # address range with fake original callees (no game, no DLL).
    add_executable(test_figure_routes src/games/zeus/reimpl/figure/test_figure_routes.cpp
        src/games/zeus/reimpl/adventure_queries.cpp src/games/zeus/reimpl/agora_vendor.cpp
        src/games/zeus/reimpl/building/model_queries.cpp src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/calc_direction.cpp src/games/zeus/reimpl/event_god_queries.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp src/games/zeus/reimpl/event_queries.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/figure/company_orders.cpp
        src/games/zeus/reimpl/figure/figure_routes.cpp src/games/zeus/reimpl/figure/hero_targets.cpp
        src/games/zeus/reimpl/figure/priest_altar.cpp src/games/zeus/reimpl/figure/walker_orders.cpp
        src/games/zeus/reimpl/figure_errands.cpp src/games/zeus/reimpl/figure_targets.cpp
        src/games/zeus/reimpl/legion_figure_jobs.cpp src/games/zeus/reimpl/route_flood.cpp
        src/games/zeus/reimpl/war_and_moves.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/storage_goods.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_figure_routes PRIVATE src)
    target_link_options(test_figure_routes PRIVATE -static)
    target_link_libraries(test_figure_routes PRIVATE minhook)
    # test_hero_targets: whom a hero, a soldier or a citizen in danger looks for, on a copy of the game's
    # address range with fake original callees (no game, no DLL).
    add_executable(test_hero_targets src/games/zeus/reimpl/figure/test_hero_targets.cpp
        src/games/zeus/reimpl/adventure_queries.cpp src/games/zeus/reimpl/agora_vendor.cpp
        src/games/zeus/reimpl/building/model_queries.cpp src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/calc_direction.cpp src/games/zeus/reimpl/event_god_queries.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp src/games/zeus/reimpl/event_queries.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/figure/company_orders.cpp
        src/games/zeus/reimpl/figure/figure_routes.cpp src/games/zeus/reimpl/figure/hero_targets.cpp
        src/games/zeus/reimpl/figure/priest_altar.cpp src/games/zeus/reimpl/figure/walker_orders.cpp
        src/games/zeus/reimpl/figure_errands.cpp src/games/zeus/reimpl/figure_targets.cpp
        src/games/zeus/reimpl/legion_figure_jobs.cpp src/games/zeus/reimpl/route_flood.cpp
        src/games/zeus/reimpl/war_and_moves.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/storage_goods.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_hero_targets PRIVATE src)
    target_link_options(test_hero_targets PRIVATE -static)
    target_link_libraries(test_hero_targets PRIVATE minhook)
    # test_walker_orders: a walker's next errand and the priests' altar, on a copy of the game's
    # address range with fake original callees (no game, no DLL).
    add_executable(test_walker_orders src/games/zeus/reimpl/figure/test_walker_orders.cpp
        src/games/zeus/reimpl/adventure_queries.cpp src/games/zeus/reimpl/agora_vendor.cpp
        src/games/zeus/reimpl/building/model_queries.cpp src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/calc_direction.cpp src/games/zeus/reimpl/event_god_queries.cpp
        src/games/zeus/reimpl/event_loop_helpers.cpp src/games/zeus/reimpl/event_queries.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/figure/company_orders.cpp
        src/games/zeus/reimpl/figure/figure_routes.cpp src/games/zeus/reimpl/figure/hero_targets.cpp
        src/games/zeus/reimpl/figure/priest_altar.cpp src/games/zeus/reimpl/figure/walker_orders.cpp
        src/games/zeus/reimpl/figure_errands.cpp src/games/zeus/reimpl/figure_targets.cpp
        src/games/zeus/reimpl/legion_figure_jobs.cpp src/games/zeus/reimpl/route_flood.cpp
        src/games/zeus/reimpl/war_and_moves.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp
        src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/figure_services.cpp
        src/games/zeus/reimpl/storage_goods.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_walker_orders PRIVATE src)
    target_link_options(test_walker_orders PRIVATE -static)
    target_link_libraries(test_walker_orders PRIVATE minhook)
    # test_labor_available: the people left to work, on a copy of the game's address range with fake
    # original callees (no game, no DLL).
    add_executable(test_labor_available src/games/zeus/reimpl/city/test_labor_available.cpp
        src/games/zeus/reimpl/city/labor_available.cpp src/games/zeus/reimpl/figure/army_recount.cpp
        src/games/zeus/reimpl/day_slot_helpers.cpp src/games/zeus/reimpl/event_loop_helpers.cpp
        src/games/zeus/reimpl/event_shared_helpers.cpp src/games/zeus/reimpl/figure_carriers.cpp
        src/games/zeus/reimpl/storage_goods.cpp src/games/zeus/reimpl/building_queries.cpp
        src/games/zeus/reimpl/figure_errands.cpp src/games/zeus/reimpl/figure_services.cpp ${ZEUS_MATCHED_OBJECTS}
        src/core/reimpl/reimpl.cpp src/core/hook/hook.cpp
        src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/log.cpp src/core/platform/affinity.cpp
        src/core/platform/exe_identity.cpp src/core/game.cpp src/core/ui/notice_text.cpp)
    target_include_directories(test_labor_available PRIVATE src)
    target_link_options(test_labor_available PRIVATE -static)
    target_link_libraries(test_labor_available PRIVATE minhook)
    # games/zeus/reimpl/offline_compare and core/reimpl/offline: our implementations against Zeus.exe's own machine
    # code, call by call (no game, no DLL; it needs your own Zeus.exe 2.1.4.0, checked by its SHA-256, except for
    # --self-test). It links the very object files of games/zeus/reimpl/ that ddraw.dll is linked from, so what it
    # compares is the DLL's code, built with the DLL's options; ddraw.dll's own build is not changed by it. Linked high
    # and without address randomization: the exe's image goes at its own base, and everything free below this
    # program is reserved no-access.
    # How many bytes of arguments the Windows functions a game of that time imports take off the stack (an import the
    # exe's code reaches is stood in for: the stand-in must clean the stack as the real one would): read from the
    # toolchain's own import libraries when the tool is built, not written by hand.
    set(IMPORT_ARGS ${CMAKE_CURRENT_BINARY_DIR}/generated/offline/import_args.inc)
    add_custom_command(OUTPUT ${IMPORT_ARGS}
        COMMAND ${PYTHON_EXE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/build/import_args.py ${LLVM_BIN}/llvm-nm.exe
                ${LLVM_MINGW_ROOT}/i686-w64-mingw32/lib ${IMPORT_ARGS}
                kernel32 user32 gdi32 advapi32 shell32 ole32 ddraw dsound winmm comdlg32 version
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/build/import_args.py
        VERBATIM)
    add_executable(offline_compare src/games/zeus/reimpl/offline_compare.cpp src/games/zeus/reimpl/offline_inputs.cpp
        src/games/zeus/reimpl/offline_query_inputs.cpp src/games/zeus/reimpl/offline_periodic_inputs.cpp
        src/games/zeus/reimpl/offline_pointer_inputs.cpp src/games/zeus/reimpl/offline_buffer_inputs.cpp
        src/games/zeus/reimpl/offline_lookup_inputs.cpp src/games/zeus/reimpl/offline_army_inputs.cpp
        src/games/zeus/reimpl/offline_heap_objects.cpp
        src/games/zeus/reimpl/offline_model_inputs.cpp
        src/games/zeus/reimpl/offline/offline_site_inputs.cpp
        src/games/zeus/reimpl/offline/offline_agora_inputs.cpp
        src/games/zeus/reimpl/offline/offline_army_inputs.cpp
        src/games/zeus/reimpl/offline/offline_order_inputs.cpp
        src/games/zeus/reimpl/offline/offline_event_inputs.cpp
        src/games/zeus/reimpl/offline/offline_enemy_inputs.cpp
        src/games/zeus/reimpl/offline/offline_route_mask_inputs.cpp
        src/games/zeus/reimpl/offline/offline_market_inputs.cpp
        src/games/zeus/reimpl/offline/offline_receiver_inputs.cpp
        src/games/zeus/reimpl/offline/offline_industry_inputs.cpp
        src/games/zeus/reimpl/offline/offline_monument_inputs.cpp
        src/games/zeus/reimpl/offline/offline_random_inputs.cpp
        src/games/zeus/reimpl/offline/offline_company_inputs.cpp
        src/games/zeus/reimpl/offline/offline_priest_inputs.cpp
        src/games/zeus/reimpl/offline/offline_missile_inputs.cpp
        src/games/zeus/reimpl/offline/offline_herd_inputs.cpp
        src/games/zeus/reimpl/offline/offline_school_inputs.cpp
        src/games/zeus/reimpl/offline/offline_cart_sender_inputs.cpp
        src/games/zeus/reimpl/offline/offline_vendor_inputs.cpp
        src/games/zeus/reimpl/offline/offline_immigrant_inputs.cpp
        src/games/zeus/reimpl/offline/offline_message_inputs.cpp
        src/core/reimpl/offline/offline.cpp src/core/reimpl/offline/code_map.cpp ${IMPORT_ARGS}
        src/core/reimpl/offline/self_test.cpp src/core/reimpl/reimpl.cpp
        src/core/hook/hook.cpp src/core/diag/guard.cpp src/core/diag/trace.cpp src/core/diag/background.cpp
        src/core/log.cpp src/core/platform/affinity.cpp src/core/platform/exe_identity.cpp src/core/game.cpp
        src/core/ui/notice_text.cpp
        $<FILTER:$<TARGET_OBJECTS:ddraw>,INCLUDE,/ddraw\.dir/src/games/zeus/reimpl/.+\.cpp\.obj$>
        ${ZEUS_MATCHED_OBJECTS}
        # --larger: the move and the renumbering. After the DLL's objects: an inline function of core/hook/site.h they
        # do not inline is then theirs (the linker keeps the first copy), as without these.
        src/games/zeus/reimpl/offline/offline_city_inputs.cpp
        src/games/zeus/reimpl/offline/offline_larger_hooks.cpp
        src/games/zeus/reimpl/offline_larger.cpp src/games/zeus/relocation.cpp src/games/zeus/larger_tables.cpp
        src/games/zeus/people_room.cpp src/core/sim/people_room.cpp src/games/zeus/limit_shift.cpp
        src/core/hook/relocate.cpp)
    add_dependencies(offline_compare ddraw)
    if(ZEUS_HAVE_MATCHED)
        target_compile_definitions(offline_compare PRIVATE ZEUS_MATCHED)
        target_compile_definitions(test_building_queries PRIVATE ZEUS_MATCHED_TESTS)
        target_compile_definitions(test_day_slot_helpers PRIVATE ZEUS_MATCHED_TESTS)
        target_compile_definitions(test_event_shared_helpers PRIVATE ZEUS_MATCHED_TESTS)
        target_compile_definitions(test_figure_moves PRIVATE ZEUS_MATCHED_TESTS)
        target_compile_definitions(test_year_month_jobs PRIVATE ZEUS_MATCHED_TESTS)
        target_compile_definitions(test_season_and_city PRIVATE ZEUS_MATCHED_TESTS)
        target_compile_definitions(test_event_god_queries PRIVATE ZEUS_MATCHED_TESTS)
        target_compile_definitions(test_war_and_moves PRIVATE ZEUS_MATCHED_TESTS)
        target_compile_definitions(test_tile_search PRIVATE ZEUS_MATCHED_TESTS)
        target_compile_definitions(test_goods_checks PRIVATE ZEUS_MATCHED_TESTS)
        target_compile_definitions(test_pointer_jobs PRIVATE ZEUS_MATCHED_TESTS)
        target_compile_definitions(test_buffer_jobs PRIVATE ZEUS_MATCHED_TESTS)
    endif()
    target_include_directories(offline_compare PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated/offline
        third_party/minhook/src/hde)
    target_link_options(offline_compare PRIVATE -static -Wl,--image-base=0x60000000 -Wl,--disable-dynamicbase)
    target_link_libraries(offline_compare PRIVATE minhook shell32)
    # core/hook/relocate and games/zeus/relocation: moving the limit tables, on a made-up image and (--exe) on a copy
    # of your own Zeus.exe's image (no game, no DLL).
    add_executable(test_relocation src/games/zeus/test_relocation.cpp src/games/zeus/test_larger_tables.cpp
        src/games/zeus/test_save_svx.cpp
        src/games/zeus/test_random_building.cpp
        src/games/zeus/test_limit_shift.cpp src/games/zeus/limit_shift.cpp
        src/games/zeus/relocation.cpp src/games/zeus/larger_tables.cpp src/games/zeus/people_room.cpp
        src/core/sim/people_room.cpp
        src/games/zeus/save_svx.cpp src/core/save/svx.cpp src/core/save/svx_files.cpp src/core/save/replace.cpp src/core/options/save_files.cpp
        src/core/options/save_window.cpp src/core/options/window.cpp
        src/core/save/autosave.cpp src/core/settings/settings.cpp src/core/settings/ini_text.cpp src/core/config.cpp
        src/core/ui/hotkey.cpp src/core/platform/files.cpp
        src/core/ui/notice_text.cpp
        src/core/hook/relocate.cpp src/core/hook/hook.cpp src/core/diag/guard.cpp src/core/platform/exe_identity.cpp
        src/core/log.cpp src/core/game.cpp)
    target_include_directories(test_relocation PRIVATE src)
    target_link_options(test_relocation PRIVATE -static)
    target_link_libraries(test_relocation PRIVATE minhook julius_zip)
    # games/zeus/text_layout: the numbers of the windows' texts for a language with fonts of its own, on your own
    # Zeus.exe's image at its own address (this program lies elsewhere), where the game's own code draws the two lists
    # with fake functions below it (no game, no DLL).
    add_executable(test_text_layout src/games/zeus/test_text_layout.cpp src/games/zeus/text_layout.cpp
        src/games/zeus/text_order.cpp
        src/core/hook/layout_table.cpp src/core/hook/hook.cpp src/core/diag/guard.cpp src/core/platform/files.cpp
        src/core/platform/exe_identity.cpp src/games/zeus/relocation.cpp src/core/log.cpp src/core/game.cpp)
    target_include_directories(test_text_layout PRIVATE src)
    target_link_options(test_text_layout PRIVATE -static -Wl,--image-base=0x60000000 -Wl,--disable-dynamicbase)
    target_link_libraries(test_text_layout PRIVATE minhook)
    # games/zeus/debug_log: reading the game's texts safely, the repeat limit (no game, no DLL).
    add_executable(test_debug_log src/games/zeus/test_debug_log.cpp src/games/zeus/debug_log.cpp)
    target_include_directories(test_debug_log PRIVATE src)
    target_link_options(test_debug_log PRIVATE -static)
    # games/zeus/anim_clock: the figures' animation timer rule on the game-time clock (no game, no DLL).
    add_executable(test_anim_clock src/games/zeus/test_anim_clock.cpp src/games/zeus/anim_clock.cpp)
    target_include_directories(test_anim_clock PRIVATE src)
    target_link_options(test_anim_clock PRIVATE -static)
    # games/zeus/god_appear_rule: which god plays the sound of appearing (no game, no DLL).
    add_executable(test_god_appear_rule src/games/zeus/test_god_appear_rule.cpp src/games/zeus/god_appear_rule.cpp)
    target_include_directories(test_god_appear_rule PRIVATE src)
    target_link_options(test_god_appear_rule PRIVATE -static)
    # games/zeus/ares_defends, in the hook of god_appear_sound: the real detours on a copy of the game's address range with
    # fake game functions (no game, no DLL).
    add_executable(test_ares_defends src/games/zeus/test_ares_defends.cpp src/games/zeus/ares_defends.cpp
        src/games/zeus/god_appear_sound.cpp src/games/zeus/god_appear_rule.cpp src/core/diag/guard.cpp src/core/log.cpp
        src/core/settings/settings.cpp src/core/settings/ini_text.cpp src/core/hook/hook.cpp
        src/core/platform/files.cpp src/core/game.cpp src/core/ui/hotkey.cpp)
    target_include_directories(test_ares_defends PRIVATE src)
    target_compile_options(test_ares_defends PRIVATE -fno-exceptions)
    target_link_options(test_ares_defends PRIVATE -static)
    target_link_libraries(test_ares_defends PRIVATE minhook)
    # games/zeus/ares_left_hidden: the real detour on a copy of the game's address range with fake game functions (no
    # game, no DLL).
    add_executable(test_ares_left_hidden src/games/zeus/test_ares_left_hidden.cpp src/games/zeus/ares_left_hidden.cpp
        src/core/diag/guard.cpp src/core/log.cpp src/core/hook/hook.cpp src/core/platform/files.cpp src/core/game.cpp)
    target_include_directories(test_ares_left_hidden PRIVATE src)
    target_compile_options(test_ares_left_hidden PRIVATE -fno-exceptions)
    target_link_options(test_ares_left_hidden PRIVATE -static)
    target_link_libraries(test_ares_left_hidden PRIVATE minhook)
    # games/zeus/trade_goods_list: the real detour on a copy of the game's address range with a fake drawing (no game, no
    # DLL).
    add_executable(test_trade_goods_list src/games/zeus/test_trade_goods_list.cpp src/games/zeus/trade_goods_list.cpp
        src/core/diag/guard.cpp src/core/log.cpp src/core/hook/hook.cpp src/core/platform/files.cpp src/core/game.cpp)
    target_include_directories(test_trade_goods_list PRIVATE src)
    target_compile_options(test_trade_goods_list PRIVATE -fno-exceptions)
    target_link_options(test_trade_goods_list PRIVATE -static -Wl,--image-base=0x60000000 -Wl,--disable-dynamicbase)
    target_link_libraries(test_trade_goods_list PRIVATE minhook)
    # games/zeus/ares_sanctuary_text: the changed call on a copy of the game's address range (no game, no DLL).
    add_executable(test_ares_sanctuary_text src/games/zeus/test_ares_sanctuary_text.cpp
        src/games/zeus/ares_sanctuary_text.cpp src/core/diag/guard.cpp src/core/log.cpp
        src/core/hook/hook.cpp src/core/platform/files.cpp src/core/game.cpp)
    target_include_directories(test_ares_sanctuary_text PRIVATE src)
    target_compile_options(test_ares_sanctuary_text PRIVATE -fno-exceptions)
    target_link_options(test_ares_sanctuary_text PRIVATE -static)
    target_link_libraries(test_ares_sanctuary_text PRIVATE language_texts minhook)
    # games/zeus/god_attack_rule: when a god's missile gets its attack sound (no game, no DLL).
    add_executable(test_god_attack_rule src/games/zeus/test_god_attack_rule.cpp src/games/zeus/god_attack_rule.cpp)
    target_include_directories(test_god_attack_rule PRIVATE src)
    target_link_options(test_god_attack_rule PRIVATE -static)
    # games/zeus/custom_adventures and adventure_files: custom adventures in folders of any name, the whole list,
    # missing and damaged files; real folders and files, the real detours on a copy of the game's address range
    # with fake game functions (no game, no DLL).
    add_executable(test_custom_adventures src/games/zeus/test_custom_adventures.cpp
        src/games/zeus/custom_adventures.cpp src/games/zeus/adventure_files.cpp src/core/options/menu_text.cpp
        src/core/diag/guard.cpp
        src/core/log.cpp src/core/hook/hook.cpp)
    target_include_directories(test_custom_adventures PRIVATE src)
    target_compile_options(test_custom_adventures PRIVATE -fno-exceptions)
    target_link_options(test_custom_adventures PRIVATE -static)
    target_link_libraries(test_custom_adventures PRIVATE minhook)
    # games/zeus/language_names, core/lang/names: the names and texts of adventures in the language in use, what is stored
    # left alone (no game, no DLL).
    add_executable(test_language_names src/games/zeus/test_language_names.cpp
        src/games/zeus/language_names.cpp src/core/lang/names.cpp src/core/lang/pack.cpp src/core/lang/game_texts.cpp src/core/lang/eng_check.cpp src/core/lang/text_room.cpp
        src/core/settings/ini_text.cpp src/core/lang/glyphs.cpp src/core/lang/made_letters.cpp src/core/assets/sg3.cpp
        src/core/diag/guard.cpp src/core/log.cpp src/core/hook/hook.cpp)
    target_include_directories(test_language_names PRIVATE src)
    target_link_options(test_language_names PRIVATE -static)
    target_link_libraries(test_language_names PRIVATE minhook)
    # The game's own texts in the check of a language (core/lang/check.h), with this game's data (games/zeus/language) on your
    # own files: every one listed, put back the same again, none lost. (src/games/zeus/test_language_sheets.cpp).
    add_executable(test_language_sheets src/games/zeus/test_language_sheets.cpp
        src/core/lang/check.cpp src/games/zeus/language.cpp src/games/zeus/language_names.cpp src/core/lang/names.cpp
        src/core/lang/originals.cpp src/core/lang/hooks.cpp src/core/lang/setting.cpp src/core/lang/pack.cpp src/core/lang/game_texts.cpp
        src/core/game.cpp src/core/ui/hotkey.cpp
        src/core/lang/eng_check.cpp src/core/lang/text_room.cpp src/core/lang/glyphs.cpp src/core/lang/made_letters.cpp
        src/core/assets/sg3.cpp src/core/settings/settings.cpp src/core/settings/ini_text.cpp src/core/diag/guard.cpp src/core/log.cpp src/core/hook/hook.cpp)
    target_include_directories(test_language_sheets PRIVATE src)
    target_link_options(test_language_sheets PRIVATE -static)
    target_link_libraries(test_language_sheets PRIVATE minhook)
    # games/zeus/player_names, core/lang/player_names: a player's name out of the game's list in the language in use, what is
    # stored left alone, the box of a new player (no game, no DLL).
    add_executable(test_player_names src/games/zeus/test_player_names.cpp
        src/games/zeus/player_names.cpp src/core/lang/player_names.cpp src/core/lang/originals.cpp
        src/core/diag/guard.cpp src/core/log.cpp src/core/hook/hook.cpp)
    target_include_directories(test_player_names PRIVATE src)
    target_link_options(test_player_names PRIVATE -static)
    target_link_libraries(test_player_names PRIVATE minhook)
    # games/zeus/replay, mission_start and adventure_files' missions: every kind of game, the start looked for in both
    # save formats, a colony's home city, what is missing said, faults (no game, no DLL).
    add_executable(test_replay src/games/zeus/test_replay.cpp
        src/games/zeus/replay.cpp src/games/zeus/options_text.cpp src/core/options/option_text.cpp src/games/zeus/mission_start.cpp src/games/zeus/before_read.cpp
        src/games/zeus/adventure_files.cpp src/games/zeus/autosave.cpp src/games/zeus/save_svx.cpp
        src/core/options/replay.cpp src/core/options/menu_text.cpp src/core/options/save_files.cpp src/core/ui/notice_text.cpp
        src/core/save/mission_start.cpp src/core/save/svx.cpp src/core/save/svx_files.cpp src/core/save/replace.cpp src/core/save/autosave.cpp
        src/core/settings/settings.cpp src/core/settings/ini_text.cpp src/core/config.cpp src/core/ui/hotkey.cpp
        src/core/platform/files.cpp src/core/hook/hook.cpp src/core/diag/guard.cpp src/core/log.cpp src/core/game.cpp)
    target_include_directories(test_replay PRIVATE src)
    target_compile_options(test_replay PRIVATE -fno-exceptions)
    target_link_options(test_replay PRIVATE -static)
    target_link_libraries(test_replay PRIVATE minhook julius_zip)
    # games/zeus/home_city: a won city that was not saved, before the next mission begins (no game, no DLL).
    add_executable(test_home_city src/games/zeus/test_home_city.cpp src/games/zeus/home_city.cpp
        src/core/options/menu_text.cpp src/core/diag/guard.cpp src/core/log.cpp src/core/hook/hook.cpp
        src/core/platform/files.cpp src/core/game.cpp)
    target_include_directories(test_home_city PRIVATE src)
    target_compile_options(test_home_city PRIVATE -fno-exceptions)
    target_link_options(test_home_city PRIVATE -static)
    target_link_libraries(test_home_city PRIVATE language_texts minhook)
    # games/zeus/save_preview: a save's preview read from the file (a save made with the same PKWARE DCL code; cut
    # short, wrong versions and lengths refused) (no game, no DLL). --dump writes real saves' previews as text.
    add_executable(test_save_preview src/games/zeus/test_save_preview.cpp src/games/zeus/save_preview.cpp
        src/core/save/svx.cpp
        src/core/options/save_minimap.cpp src/core/options/save_minimap_sg3.cpp src/core/assets/sg3.cpp src/core/log.cpp)
    target_include_directories(test_save_preview PRIVATE src)
    target_link_libraries(test_save_preview PRIVATE julius_zip)
    target_link_options(test_save_preview PRIVATE -static)
    # games/zeus/side_panel: the sidebar's names as tooltips and the cost under the build buttons, the rules and the
    # real detours on a copy of the game's address range with fake game functions (no game, no DLL).
    add_executable(test_side_panel src/games/zeus/test_side_panel.cpp src/games/zeus/side_panel.cpp
        src/games/zeus/sidebar_space.cpp
        src/games/zeus/side_panel_layout.cpp src/core/ui/message_rows.cpp src/core/diag/guard.cpp src/core/log.cpp
        src/core/settings/settings.cpp src/core/settings/ini_text.cpp src/core/hook/hook.cpp
        src/core/platform/files.cpp src/core/game.cpp src/core/ui/hotkey.cpp src/core/assets/sg3.cpp
        src/core/display/city_layout.cpp src/core/ddraw/surface_memory.cpp)
    target_include_directories(test_side_panel PRIVATE src)
    target_compile_options(test_side_panel PRIVATE -fno-exceptions)
    target_link_options(test_side_panel PRIVATE -static)
    target_link_libraries(test_side_panel PRIVATE minhook)

    # The failure fallbacks of the game layer: the real detours of games/zeus on a copy of the game's address range
    # with fake game functions (each feature that changes the game's state adds a scenario). The
    # parts of the DLL they call that are not under test (output, panel, games/zeus/diag) are stubbed in the test.
    add_executable(test_restore src/games/zeus/test_restore.cpp
        src/games/zeus/timing.cpp src/games/zeus/uptime.cpp src/games/zeus/anim_clock.cpp src/games/zeus/state_check.cpp
        src/games/zeus/trace.cpp src/core/diag/trace.cpp src/core/diag/background.cpp src/core/platform/exe_identity.cpp
        src/games/zeus/resolution.cpp src/games/zeus/side_panel_layout.cpp src/core/ui/message_rows.cpp
        src/games/zeus/side_extras.cpp src/games/zeus/sidebar_space.cpp src/games/zeus/side_info.cpp src/core/ui/side_extras.cpp src/core/ui/side_rows.cpp
        src/games/zeus/world_map.cpp
        src/games/zeus/intro.cpp
        src/games/zeus/keys.cpp src/core/input/keys.cpp
        src/games/zeus/language.cpp src/games/zeus/language_change.cpp src/games/zeus/language_names.cpp src/core/lang/names.cpp src/core/lang/change.cpp src/core/lang/originals.cpp src/core/lang/hooks.cpp src/core/lang/setting.cpp src/core/options/language_row.cpp src/core/options/credits_page.cpp src/core/lang/pack.cpp src/core/lang/game_texts.cpp src/core/lang/eng_check.cpp src/core/lang/text_room.cpp src/core/lang/glyphs.cpp src/core/lang/made_letters.cpp
        src/games/zeus/game_menu.cpp src/games/zeus/save_window.cpp src/games/zeus/painter.cpp src/core/options/pause_menu.cpp
        src/games/zeus/save_preview_host.cpp src/games/zeus/save_preview.cpp
        src/core/options/replay.cpp src/games/zeus/before_read.cpp
        src/core/options/menu.cpp src/core/options/menu_text.cpp src/core/options/option_text.cpp
        src/core/options/game_options.cpp src/core/options/display_dialog.cpp
        src/core/options/updates.cpp src/core/platform/shell_open.cpp
        src/core/options/setting_rows.cpp src/core/options/hotkeys_page.cpp src/core/options/options_host.cpp src/core/options/window.cpp src/core/display/common_sizes.cpp
        ${SAVE_HOST_SOURCES}
        src/games/zeus/options_window.cpp src/games/zeus/options_text.cpp src/games/zeus/options_entry.cpp
        src/core/ui/dropdown_hit.cpp src/games/zeus/options_original.cpp src/games/zeus/display_options.cpp
        src/games/zeus/sound.cpp src/core/sound/sound.cpp src/core/sound/master_volume.cpp
        src/core/sound/ambient_rate.cpp src/core/sound/layer1.cpp
        src/games/zeus/fullscreen.cpp src/core/display/framed_screens.cpp src/core/display/framing.cpp
        src/core/display/scaled_rect.cpp src/core/assets/sg3.cpp src/core/display/city_layout.cpp
        src/core/display/map_screen.cpp src/core/ui/map_right_click.cpp
        src/core/ddraw/surface_memory.cpp src/core/display/moved_rect.cpp src/core/display/window_move.cpp
        src/core/ui/info_window.cpp
        src/games/zeus/smoke.cpp src/games/zeus/notice.cpp src/core/ui/notice.cpp src/core/ui/notice_text.cpp
        src/games/zeus/message_list.cpp src/core/sim/message_list.cpp src/games/zeus/people_room.cpp
        src/core/sim/people_room.cpp
        src/games/zeus/larger_tables.cpp src/games/zeus/limit_shift.cpp src/games/zeus/save_svx.cpp
        src/core/save/svx.cpp src/core/save/svx_files.cpp src/core/save/autosave.cpp
        src/games/zeus/preview_colors.cpp src/core/display/preview_colors.cpp
        src/games/zeus/scroll.cpp src/core/scroll/camera.cpp src/core/scroll/picture.cpp
        src/core/scroll/drag.cpp src/core/scroll/drag_system.cpp
        src/games/zeus/zoom.cpp src/core/scroll/zoom.cpp src/core/platform/parallel.cpp
        src/core/display/city_zoom.cpp
        src/games/zeus/city_picture.cpp src/core/capture/city_picture.cpp src/core/capture/big_picture.cpp
        src/core/capture/png_stream.cpp src/core/display/city_strips.cpp
        src/core/scroll/smooth_scroll.cpp
        src/core/settings/intro_movie.cpp src/core/display/logical_size.cpp
        src/core/display/resolution_switch.cpp src/core/sim/panel_pause.cpp
        src/core/diag/guard.cpp src/core/diag/report.cpp src/core/diag/perf.cpp src/core/diag/environment.cpp
        src/core/diag/rate_log.cpp src/core/sim/pace.cpp
        src/core/diag/stall.cpp src/core/platform/affinity.cpp src/core/log.cpp src/core/config.cpp
        src/core/settings/settings.cpp src/core/settings/ini_text.cpp src/core/hook/hook.cpp
        src/core/platform/files.cpp src/core/game.cpp src/core/ui/hotkey.cpp src/core/reimpl/reimpl.cpp)
    target_include_directories(test_restore PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
    target_compile_options(test_restore PRIVATE -fno-exceptions)
    target_link_options(test_restore PRIVATE -static)
    target_link_libraries(test_restore PRIVATE minhook augustus_core png_encode julius_zip winmm)
endmacro()
