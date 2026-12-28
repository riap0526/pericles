// The offline comparison in the larger layout (offline_larger.h).
//
// The tables are moved as the game moves them with the larger counts (relocation.cpp, Mode::kEnlarged), into memory the
// comparison watches. Before each compared call the state is renumbered as the shift test renumbers a city
// (limit_shift.h, with the widest shifts the larger counts allow, as a game run takes them; done twice it gives back
// what was there) and each argument listed below is moved the same way, so that the original and ours work on records
// past the original's counts. A replaced function that computes a record's address from the table's old place ("old
// start + number * size") then lands in another table, which the comparison shows; one that takes the table's place
// now (games/zeus/limit_tables.h) does not.
#include "games/zeus/reimpl/offline_larger.h"

#include "core/hook/limit_table.h"
#include "core/hook/relocate.h"
#include "core/hook/site.h"
#include "games/zeus/limit_shift.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/offline/offline_larger_hooks.h"
#include "games/zeus/relocation.h"

#include <cstdint>
#include <cstring>
#include <iterator>

namespace zeus::reimpl::offline {
namespace {

using core::reimpl::offline::LargerArg;
using core::site::LimitTable;

// The shifts of this run: the widest the moved tables allow (limit_shift::Widest), read once they are moved.
limit_shift::Shift g_shift{};

// A registration on this list is compared in the larger layout; each row names one stack argument that is a record
// number of a larger table, with that table's own count. The shift is the table's (filled once the tables moved). A row
// of kNone (argument -1) is a function that takes no record number: it scans a table, or reads the number from the
// state, so the renumbered state alone takes it past the game's counts (the comparison counts the calls in which the
// original reached the memory past the game's records).
enum class Of { kBuilding, kFigure, kRoute, kNone };
struct Row {
    const char *name;
    int arg;
    Of of;
};
constexpr Row kRows[] = {
    // Buildings, the number as the first argument.
    {"building_is_common_agora", 0, Of::kBuilding},
    {"building_is_grand_agora", 0, Of::kBuilding},
    {"building_is_sanctuary", 0, Of::kBuilding},
    {"building_main", 0, Of::kBuilding},
    {"building_storage_amount", 0, Of::kBuilding},
    {"storage_refuses_goods", 0, Of::kBuilding},
    {"storage_add_goods", 0, Of::kBuilding},
    {"storage_remove_goods", 0, Of::kBuilding},
    {"agora_stalls_stock", 0, Of::kBuilding},
    {"agora_stalls_cost_sum", 0, Of::kBuilding},
    {"agora_good_setting", 0, Of::kBuilding},
    {"house_consume_goods", 0, Of::kBuilding},
    {"workshop_needs_material", 0, Of::kBuilding},
    {"workshop_start_next_batch", 0, Of::kBuilding},
    {"storage_pick_good_to_get", 0, Of::kBuilding},
    {"storage_pick_good_to_empty", 0, Of::kBuilding},
    {"house_check_tile", 0, Of::kBuilding}, // compared with the map's building numbers, renumbered with the state
    {"store_take_pool", 0, Of::kBuilding},
    {"store_return_pool", 0, Of::kBuilding},
    {"bld_goods_kind", 0, Of::kBuilding},
    {"bld_can_accept", 0, Of::kBuilding},
    {"house_gap_a", 0, Of::kBuilding},
    {"house_gap_b", 0, Of::kBuilding},
    {"bld_linked_fig", 0, Of::kBuilding}, // __thiscall, this not read
    {"bld_chain_sum", 0, Of::kBuilding},
    {"bld_chain_work", 0, Of::kBuilding},
    {"restock_flags", 0, Of::kBuilding},
    {"stock_flags", 0, Of::kBuilding},
    {"progress_pct", 0, Of::kBuilding}, // __thiscall, this not read
    {"orchard_flag", 0, Of::kBuilding}, // __thiscall, this a fixed object
    {"bld_db_step", 0, Of::kBuilding},
    {"bld50_span", 0, Of::kBuilding},
    {"bld50_road", 0, Of::kBuilding},
    {"bld50_road_flag", 0, Of::kBuilding},
    {"worker_bonus", 0, Of::kBuilding},
    {"bld_mark_16", 0, Of::kBuilding},
    {"workers_full", 0, Of::kBuilding},
    {"walker_valid", 0, Of::kBuilding},
    {"orchard_age_dec", 0, Of::kBuilding}, // __thiscall: its one argument is a building
    {"orchard_reset", 0, Of::kBuilding},
    {"bld_is_orchard", 0, Of::kBuilding},
    {"orchard_yield", 0, Of::kBuilding},
    {"orchard_tree", 0, Of::kBuilding},
    {"bld_is_field", 0, Of::kBuilding},
    {"bld_type_2c_85", 0, Of::kBuilding},
    {"bld_type_29_36", 0, Of::kBuilding},
    {"bld_type_set_4f", 0, Of::kBuilding},
    {"bld_house_lived", 0, Of::kBuilding},
    {"building_add_input_goods", 0, Of::kBuilding},
    {"house_image_group", 0, Of::kBuilding},
    {"building_goods_total", 0, Of::kBuilding},
    {"figure_market_distribute", 0, Of::kBuilding},
    {"trader_quota_reached", 0, Of::kBuilding},
    {"trader_buy_one_load", 0, Of::kBuilding},
    {"trader_sell_one_load", 0, Of::kBuilding},
    {"vendor_release_carrier", 0, Of::kBuilding},
    {"horse_tile_is_exit", 0, Of::kBuilding},
    {"workshop_progress_full", 0, Of::kBuilding},
    {"figure_count_of_building", 0, Of::kBuilding},
    {"building_check_figure", 0, Of::kBuilding},
    // Buildings as another argument.
    {"city_stock_add", 2, Of::kBuilding},
    {"city_stock_remove", 2, Of::kBuilding},
    {"storage_receiver", 3, Of::kBuilding}, // the building to leave out, compared with the storages' records
    {"track_tile", 1, Of::kBuilding},
    {"vendor_go_to_storage", 1, Of::kBuilding},
    {"vendor_loads_from_counters", 2, Of::kBuilding},
    {"vendor_loads_from_counters", 3, Of::kBuilding},
    {"vendor_loads_from_storage", 2, Of::kBuilding},
    {"vendor_loads_from_storage", 3, Of::kBuilding},
    {"vendor_loads_from_granary", 2, Of::kBuilding},
    {"vendor_loads_from_granary", 3, Of::kBuilding},
    {"grower_add_harvest", 1, Of::kBuilding},
    {"grower_unload", 0, Of::kBuilding},
    {"herder_deposit_goods", 1, Of::kBuilding},
    {"trader_can_sell_to", 1, Of::kBuilding},
    {"trader_can_buy_from", 1, Of::kBuilding},
    {"trader_can_sell_into", 1, Of::kBuilding},
    // Figures.
    {"fig_cycle_slot", 0, Of::kFigure},
    {"fig_record_flag", 0, Of::kFigure},
    {"fig_link_target", 0, Of::kFigure},
    {"fig_link_target", 1, Of::kFigure},
    {"fig_targetable", 0, Of::kFigure},
    {"fig_scratch_rec", 0, Of::kFigure},
    {"fig_assign_slot", 0, Of::kFigure},
    {"side_soldier_cnt", 0, Of::kFigure},
    {"fig_cycle_kind", 0, Of::kFigure},
    {"fig_at_bld_78", 0, Of::kFigure},
    {"fig_at_bld_78", 1, Of::kBuilding},
    {"figure_warning_encounter", 0, Of::kFigure},
    {"figure_warning_encounter", 1, Of::kFigure},
    {"bld_unlink_fig", 0, Of::kFigure}, // compared with the buildings' +0x2a
    {"bld_for_figure", 0, Of::kFigure},
    {"bld_for_figure", 1, Of::kBuilding},
    {"roam_adj_roads", 1, Of::kFigure},
    {"fig_nearest_of8", 0, Of::kFigure},
    {"fig_free_water", 0, Of::kFigure},
    {"fig_face_target", 0, Of::kFigure},
    {"fig_route_dir", 0, Of::kFigure},
    {"fig_target_near", 0, Of::kFigure},
    {"fig_near_kind35", 0, Of::kFigure},
    {"fig_unlink_target", 0, Of::kFigure},
    {"fig_route_ahead", 0, Of::kFigure},
    {"fig_kind_pct", 0, Of::kFigure},
    {"vendor_go_to_storage", 0, Of::kFigure},
    {"vendor_carries_anything", 0, Of::kFigure},
    {"grower_add_harvest", 0, Of::kFigure},
    {"grower_finish_work", 0, Of::kFigure},
    {"grower_return_home", 0, Of::kFigure},
    {"herder_reached_animal", 0, Of::kFigure},
    {"herder_deposit_goods", 0, Of::kFigure},
    {"cart_check_arrival", 0, Of::kFigure},
    {"storeman_facing", 0, Of::kFigure},
    {"donkey_caravan_of", 0, Of::kFigure},
    {"donkey_load_level", 0, Of::kFigure},
    {"assistant_image", 0, Of::kFigure},
    {"assistant_vendor_of", 0, Of::kFigure},
    {"missile_target_here", 0, Of::kFigure},
    {"horse_image_direction", 0, Of::kFigure},
    {"sentry_pick_patrol", 0, Of::kFigure},
    {"delivery_mark_building", 0, Of::kFigure},
    {"figure_advance_tick", 0, Of::kFigure},
    {"figure_tile_height_update", 0, Of::kFigure},
    {"figure_corpse_countdown", 0, Of::kFigure},
    {"formation_reset_action", 0, Of::kFigure},
    {"figure_in_active_formation", 0, Of::kFigure},
    {"tower_sentry_pick_target", 0, Of::kFigure},
    {"missile_target_by_priority", 0, Of::kFigure},
    {"cross_country_delta", 0, Of::kFigure},
    {"cross_country_advance_y", 0, Of::kFigure},
    {"cross_country_advance_x", 0, Of::kFigure},
    {"figure_busy_or_flag10", 0, Of::kFigure},
    {"figure_is_poseidon", 0, Of::kFigure},
    {"god_hostile_in_person", 0, Of::kFigure},
    {"find_kind3b_near", 0, Of::kFigure},
    {"next_owned_of_kind", 0, Of::kFigure},
    {"apollo_can_fight_monster", 0, Of::kFigure},
    {"figure_may_attack_mythic", 0, Of::kFigure},
    {"trader_can_sell_to", 0, Of::kFigure},
    {"trader_can_buy_from", 0, Of::kFigure},
    {"trader_can_sell_into", 0, Of::kFigure},
    {"trader_record_sold", 0, Of::kFigure},
    {"trader_record_bought", 0, Of::kFigure},
    {"caravan_recheck_storage", 0, Of::kFigure},
    {"ship_recheck_storage", 0, Of::kFigure},
    {"formation_first_living", 0, Of::kFigure},
    {"grower_unload", 1, Of::kFigure},
    {"soldier_nearest_enemy", 3, Of::kFigure},
    {"apollo_can_fight_monster", 1, Of::kFigure},
    {"figure_may_attack_mythic", 1, Of::kFigure},
    {"trader_quota_reached", 1, Of::kFigure},
    // Routes.
    {"map_routing_get_path", 1, Of::kRoute},
    {"map_routing_get_path_on_water", 0, Of::kRoute},
    // No record number among the arguments: the records reached through the state.
    {"house_decay_tax_coverage", -1, Of::kNone},
    {"building_update_highest_id", -1, Of::kNone},
    {"figure_count_type_57", -1, Of::kNone},
    {"fin_tax_estimate", -1, Of::kNone},
    {"tile_nbr_b83", -1, Of::kNone},
    {"hero_present", -1, Of::kNone},
    {"bld_find_3c3e", -1, Of::kNone},
    {"nbr_figure_here", -1, Of::kNone},
    {"bld_timer_tick", -1, Of::kNone},
    {"bld_desirability", -1, Of::kNone},
    {"house_svc_decay", -1, Of::kNone},
    {"house_water_reset", -1, Of::kNone},
    {"house_list_fill", -1, Of::kNone},
    {"year_reset_counters", -1, Of::kNone},
    {"granary_stocks", -1, Of::kNone},
    {"coverage_a", -1, Of::kNone},
    {"coverage_b", -1, Of::kNone},
    {"houses_take", -1, Of::kNone},
    {"houses_pop_sum", -1, Of::kNone},
    {"ring_best_tile", -1, Of::kNone},
    {"find_best_tile", -1, Of::kNone},
    {"undo_time", -1, Of::kNone},
    {"orchards_tick", -1, Of::kNone},
    {"orchards_season", -1, Of::kNone},
    {"unrest_level", -1, Of::kNone},
    {"hero_hall", -1, Of::kNone},
    {"goods_god_wait", -1, Of::kNone},
    {"fig_target_at", -1, Of::kNone},
    {"fig_near_reach", -1, Of::kNone},
    {"form_near_bld", -1, Of::kNone},
    {"legion_totals", -1, Of::kNone},
    {"legion_damage_dec", -1, Of::kNone}, // its first bytes hold a field the move changed
    {"house_tax_month", -1, Of::kNone},
    {"trade_income", -1, Of::kNone},
    {"city_income", -1, Of::kNone},
    {"houses_mood", -1, Of::kNone},
    {"houses_room", -1, Of::kNone},
    {"houses_culture", -1, Of::kNone},
    {"storages_totals", -1, Of::kNone},
    {"food_totals", -1, Of::kNone},
    {"circuit_walk", -1, Of::kNone},
    {"circuit_check", -1, Of::kNone},
    {"harvest_mark", -1, Of::kNone}, // its argument is a crop
    {"formation_dirs", -1, Of::kNone},    // (the same)
    {"figure_attackable_at", -1, Of::kNone},
    {"closest_burning_ruin", -1, Of::kNone},
    {"closest_idle_superintendent", -1, Of::kNone},
    {"priest_find_animal", -1, Of::kNone},
    {"priest_find_storage", -1, Of::kNone},
    {"closest_house_with_room", -1, Of::kNone},
    {"fire_figure_action", -1, Of::kNone},
    {"current_healthy_at_post", -1, Of::kNone},
    {"figure_service_cover_6c", -1, Of::kNone},
    {"figure_service_cover_6d", -1, Of::kNone},
    {"figure_service_cover_6f", -1, Of::kNone},
    {"figure_service_cover_71", -1, Of::kNone},
    {"figure_service_cover_77", -1, Of::kNone},
    {"figure_service_cover_78", -1, Of::kNone},
    {"figure_service_cover_4e", -1, Of::kNone},
    {"figure_service_reduce_risks", -1, Of::kNone},
    {"figure_service_reduce_f4", -1, Of::kNone},
    {"market_foods", 0, Of::kBuilding},
    {"market_goods", 0, Of::kBuilding},
    {"market_arms", 0, Of::kBuilding},
    {"market_arms_src", 0, Of::kBuilding},
    {"monument_goods", 0, Of::kBuilding},
    {"target_ctor_3f", 0, Of::kBuilding},
    {"target_ctor_40", 0, Of::kBuilding},
    {"adv_monument", 0, Of::kBuilding},
    {"chain_leader_of", 0, Of::kFigure},
    {"soldier_next_bld", 0, Of::kFigure},
    {"attack_building", 0, Of::kFigure},
    {"attack_building", 1, Of::kBuilding},
    {"monster_release", 0, Of::kFigure},
    {"monster_release", 1, Of::kFigure},
    {"res_find", -1, Of::kNone},
    {"res_find_in", -1, Of::kNone},
    {"res_exists", -1, Of::kNone},
    {"desir_terrain", -1, Of::kNone},
    {"reach_13d", -1, Of::kNone},
    {"nearest_ring", -1, Of::kNone},
    {"obj_monuments", -1, Of::kNone},
    {"companies_count", -1, Of::kNone},
    {"labor_recalc", -1, Of::kNone},
    {"morale_loss", -1, Of::kNone},
    {"monster_stats", 0, Of::kFigure},
    // The counts over the figures and the companies, the methods of a building's model object (they take the building
    // from the object), and two that make an object or a place from a building.
    {"fig_chain_leader", 0, Of::kFigure},
    {"fig_ring_target", 0, Of::kFigure}, // __thiscall, this not read
    {"fig_count_type", -1, Of::kNone},
    {"fig_count_three", -1, Of::kNone},
    {"military_totals", -1, Of::kNone},
    {"model_stage", -1, Of::kNone},
    {"model_top_part", -1, Of::kNone},
    {"model_workers", -1, Of::kNone},
    {"model_layer_a", -1, Of::kNone},
    {"model_layer_b", -1, Of::kNone},
    {"goto_target_ctor", 0, Of::kBuilding},
    {"bld_slot_tile", 2, Of::kBuilding}, // __thiscall, this not read
    // These reach the records only through what they call.
    {"harvest_months", -1, Of::kNone},
    {"pop_req_yearly", -1, Of::kNone},
    {"pop_mood_change", -1, Of::kNone},
    {"goods_below", 0, Of::kBuilding},
    {"goods_total_5", 0, Of::kBuilding},
    {"bld_class_3", 0, Of::kBuilding},
    // The figures' routes, errands and targets.
    {"route_remove", 0, Of::kFigure},
    {"route_next_dir", 0, Of::kFigure},
    {"cross_move", 0, Of::kFigure},
    {"place_at", 0, Of::kFigure},
    {"tile_heads", -1, Of::kNone},
    {"dest_near_tile", 0, Of::kFigure},
    {"unlink_target", 0, Of::kFigure},
    {"attack_near", 0, Of::kFigure},
    {"monster_near_fig", 0, Of::kFigure},
    {"monster_near_tile", -1, Of::kNone},
    {"hero_god", 0, Of::kFigure},
    {"hero_monster_not", 0, Of::kFigure},
    {"hero_monster_of", 0, Of::kFigure},
    {"hero_other", 0, Of::kFigure},
    {"hero_target_4", 0, Of::kFigure},
    {"priest_errand", 0, Of::kFigure},
    {"altar_reserve", 0, Of::kFigure},
    {"altar_wait", 0, Of::kFigure},
    {"altar_release", 0, Of::kFigure},
    {"altar_part", 0, Of::kBuilding},
    {"carrier_next", 0, Of::kFigure},
    {"carrier_first", 0, Of::kFigure},
    {"turn_back", 0, Of::kFigure},
    {"seek_fire", 0, Of::kFigure},
    {"seek_intruder", 0, Of::kFigure},
    {"vendor_home", 0, Of::kFigure},
    {"vendor_done", 0, Of::kFigure},
    {"vendor_done_b", 0, Of::kFigure},
    {"free_kind33", -1, Of::kNone},
    {"walker_accepts", 0, Of::kFigure},
    {"walker_accepts", 1, Of::kBuilding},
    {"hunter_owned", 0, Of::kFigure},
    {"hunter_ready", 0, Of::kFigure},
    {"go_home_action", 0, Of::kFigure},
    {"company_timers", -1, Of::kNone},
    {"god_soldiers", 0, Of::kFigure},
    {"nibble_add", 0, Of::kFigure},
    {"route_mask", -1, Of::kNone},
    {"enemy_grid", -1, Of::kNone},
    {"market_supply", 0, Of::kBuilding},
    {"agora_main", 0, Of::kBuilding},
    {"storage_send_find", 0, Of::kBuilding},
    {"goods_receiver", 3, Of::kBuilding},    // the building to leave out
    {"workshop_receiver", 2, Of::kBuilding}, // the building to leave out
    {"storage_can_send", 0, Of::kBuilding},
    {"farm_fertile", 0, Of::kBuilding}, // __thiscall, this not read
    {"building_fertile", 0, Of::kBuilding}, // __thiscall, this not read
    {"industry_day", -1, Of::kNone},
    {"incoming_goods", -1, Of::kNone}, // its first bytes hold a field the move changed
    {"monument_5_6d", 0, Of::kBuilding}, // __thiscall, this not read
    {"sanct_entrance", 0, Of::kBuilding},
    {"altar_road_tile", 0, Of::kBuilding},
    {"monuments_tick", -1, Of::kNone},
    {"soldiers_count", -1, Of::kNone},
    {"god_goods", -1, Of::kNone}, // the storages, reached from the table
    {"company_create", 0, Of::kBuilding},
    {"priest_spawn", 0, Of::kBuilding},
    {"priest_collect", 0, Of::kFigure},
    {"missile_launch", 0, Of::kFigure},
    {"cart_train", -1, Of::kNone},
    {"effect_at_building", 0, Of::kFigure}, {"effect_at_building", 1, Of::kBuilding},
    {"herd_spawn", -1, Of::kNone},
    {"formation_update", -1, Of::kNone},
    {"herd_animals", -1, Of::kNone},
    {"scholar_send", 0, Of::kBuilding},
    {"astronomer_send", 0, Of::kBuilding},
    {"trainees_send", 0, Of::kBuilding},
    {"inventor_send", 0, Of::kBuilding},
    {"workshop_trainee", 0, Of::kBuilding},
    {"curator_send", 0, Of::kBuilding},
    {"corral_cart", 0, Of::kBuilding},
    {"chariot_buyer", 0, Of::kBuilding},
    {"vendor_food_slot", 0, Of::kFigure}, {"vendor_food_slot", 1, Of::kBuilding}, {"vendor_food_slot", 2, Of::kBuilding},
    {"vendor_goods_slot", 0, Of::kFigure}, {"vendor_goods_slot", 1, Of::kBuilding}, {"vendor_goods_slot", 2, Of::kBuilding},
    {"vendor_arm_slot", 0, Of::kFigure}, {"vendor_arm_slot", 1, Of::kBuilding}, {"vendor_arm_slot", 2, Of::kBuilding},
    {"vendor_arms_take", 0, Of::kFigure}, {"vendor_arms_take", 1, Of::kBuilding}, {"vendor_arms_take", 2, Of::kBuilding},
    {"vendor_food_take", 0, Of::kFigure}, {"vendor_food_take", 1, Of::kBuilding}, {"vendor_food_take", 2, Of::kBuilding},
    {"vendor_goods_take", 0, Of::kFigure}, {"vendor_goods_take", 1, Of::kBuilding}, {"vendor_goods_take", 2, Of::kBuilding},
    {"vendor_arm_take", 0, Of::kFigure}, {"vendor_arm_take", 1, Of::kBuilding}, {"vendor_arm_take", 2, Of::kBuilding},
    {"vendor_arms_make", 2, Of::kFigure}, {"vendor_arms_make", 3, Of::kBuilding}, {"vendor_arms_make", 4, Of::kBuilding}, {"vendor_arms_make", 5, Of::kFigure},
    {"vendor_goods_make", 2, Of::kFigure}, {"vendor_goods_make", 3, Of::kBuilding}, {"vendor_goods_make", 4, Of::kBuilding}, {"vendor_goods_make", 5, Of::kFigure},
    {"vendor_arm_make", 2, Of::kFigure}, {"vendor_arm_make", 3, Of::kBuilding}, {"vendor_arm_make", 4, Of::kBuilding}, {"vendor_arm_make", 5, Of::kFigure},
    {"vendor_food_make", 2, Of::kFigure}, {"vendor_food_make", 3, Of::kBuilding}, {"vendor_food_make", 4, Of::kBuilding}, {"vendor_food_make", 5, Of::kFigure},
    {"immigrant_cart", -1, Of::kNone},
    {"immigrant_family", 0, Of::kBuilding},
    {"immigrants_send", -1, Of::kNone},
    {"homeless_create", -1, Of::kNone},
    {"houses_evict", -1, Of::kNone},
    {"house_walkers_random", -1, Of::kNone},
    {"company_remove", -1, Of::kNone}, // a company's number: that table has no more records
};
constexpr int kRowCount = static_cast<int>(std::size(kRows));

constexpr const LimitTable &TableOf(Of of)
{
    return of == Of::kBuilding ? kBuildingTable : of == Of::kFigure ? kFigureTable : kRouteTable;
}

// The rows as the comparison reads them: names, arguments and counts from the start (constant data); the shifts are
// filled once the tables moved.
struct Args {
    LargerArg row[kRowCount];
};
constexpr Args MakeArgs()
{
    Args a{};
    for (int i = 0; i < kRowCount; ++i) {
        a.row[i] = LargerArg{kRows[i].name, kRows[i].arg,
                             kRows[i].of == Of::kNone ? 0 : static_cast<std::int32_t>(TableOf(kRows[i].of).count), 0};
    }
    return a;
}
constinit Args g_args = MakeArgs();

// The tables whose counts must have grown once moved, and the records each must have room for: the renumbering moves
// records 1 .. count-1 to shift+1 .. shift+count-1.
struct Grown {
    const LimitTable *table;
    const int limit_shift::Shift::*shift; // nullptr: one more record (the building list)
};
const Grown kGrown[] = {
    {&kBuildingTable, &limit_shift::Shift::buildings}, {&kBuildingListTable, nullptr},
    {&kFigureTable, &limit_shift::Shift::figures},     {&kRouteTable, &limit_shift::Shift::routes},
    {&kRouteOwnerTable, &limit_shift::Shift::routes},
};

DWORD Bytes()
{
    return core::relocate::SpanBytes(relocation::Plan(), true);
}

// The records past the copied ones are zero, as the game's new memory is (the comparison filled all of it with a
// pattern first, so that a read of memory nobody wrote shows): the renumbering puts them at the low numbers, where the
// shift test's city has empty records.
void ZeroGrown()
{
    for (int i = 0; core::site::g_rangeRoom && i < core::site::g_movedCount; ++i) {
        const core::site::MovedRange &r = core::site::g_moved[i];
        const DWORD copied = r.to - r.from, room = core::site::g_rangeRoom[i];
        if (room > copied) {
            std::memset(reinterpret_cast<void *>(static_cast<std::uintptr_t>(r.from + r.shift + copied)), 0,
                        room - copied);
        }
    }
}

// gameCounts: a test of the checks below, the tables moved into the larger layout with the game's own counts.
bool Prepare(bool gameCounts, std::string *why)
{
    const core::relocate::Mode mode =
        gameCounts ? core::relocate::Mode::kEnlargedLayout : core::relocate::Mode::kEnlarged;
    if (!core::relocate::Run(relocation::Plan(), mode, true, true)) {
        *why = "the tables could not be moved into the larger layout";
        return false;
    }
    ZeroGrown();
    g_shift = limit_shift::Widest();
    for (const Grown &g : kGrown) {
        const DWORD need = g.table->count + (g.shift ? static_cast<DWORD>(g_shift.*g.shift) : 1u);
        // A shift below the game's count would leave some of its records where they were.
        if (g.shift && static_cast<DWORD>(g_shift.*g.shift) < g.table->count) {
            *why = "the table at " + std::to_string(g.table->address) + " has room for " +
                   std::to_string(g.table->Count()) + " records once moved: its records cannot be renumbered past its " +
                   "count of " + std::to_string(g.table->count);
            return false;
        }
        if (g.table->Count() < need) {
            *why = "the table at " + std::to_string(g.table->address) + " has room for " +
                   std::to_string(g.table->Count()) + " records once moved, not " + std::to_string(need);
            return false;
        }
    }
    for (int i = 0; i < kRowCount; ++i) {
        const Of of = kRows[i].of;
        g_args.row[i].shift = of == Of::kBuilding ? g_shift.buildings
                              : of == Of::kFigure ? g_shift.figures
                              : of == Of::kRoute  ? g_shift.routes
                                                  : 0;
    }
    return true;
}

unsigned char *(*g_at)(DWORD) = nullptr;

unsigned char *Table(const LimitTable &t)
{
    return g_at(t.Start());
}

unsigned char *Data(unsigned long address)
{
    return g_at(core::site::Map(static_cast<DWORD>(address)));
}

// The figure whose turn it is. The shift of a running game leaves it alone (it is made between two turns), but some
// functions take their figure from it: it goes with the figures' records.
constexpr DWORD kFigureCurrent = 0xef57ec;

// The buildings' model objects: the building each answers for now (+4). The game sets it before it asks one, so the
// shift of a running game leaves them alone too; the functions compared here read it.
constexpr DWORD kModelObjects = 0xfe4638, kModelObjectSize = 16, kModelObjectCount = 170, kModelObjectBuilding = 4;

void SwapAt(unsigned char *value, const LimitTable &table, int shift)
{
    std::int32_t v;
    std::memcpy(&v, value, sizeof v);
    v = limit_shift::Swap(v, static_cast<int>(table.count), shift);
    std::memcpy(value, &v, sizeof v);
}

void Renumber(unsigned char *(*at)(DWORD))
{
    g_at = at;
    limit_shift::Renumber(limit_shift::Memory{&Table, &Data}, g_shift);
    SwapAt(at(kFigureCurrent), kFigureTable, g_shift.figures);
    for (DWORD i = 0; i < kModelObjectCount; ++i) {
        SwapAt(at(kModelObjects + i * kModelObjectSize + kModelObjectBuilding), kBuildingTable, g_shift.buildings);
    }
    g_at = nullptr;
}

core::reimpl::offline::Larger MakeLarger()
{
    core::reimpl::offline::Larger l{&Bytes, &Prepare, &Renumber, g_args.row, kRowCount};
    l.hooks = LargerHooks(&l.hookCount);
    l.hooksHold = &LargerHooksHold;
    l.probes = HookProbes(&l.probeCount);
    return l;
}

} // namespace

const core::reimpl::offline::Larger kLarger = MakeLarger();

} // namespace zeus::reimpl::offline
