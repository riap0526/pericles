# Zeus's own offline tests, dot-sourced by proxy\ddraw\run_tests.ps1 -Game zeus after the core's tests ($repo, $dir,
# $GamePath, $notRun and Run come from it; none of these is the game):
#   test_debug_log games/zeus/debug_log: the game's texts read safely (numbers, unreadable memory, control
#               characters, a text crossing into a page that cannot be read), the repeat limit (no DLL)
#   test_anim_clock games/zeus/anim_clock: the game's animation timer rule on the game-time clock (which timers
#               fire at 90%, 100% capped and 50%, the clock's wrap-around)
#   test_god_appear_rule games/zeus/god_appear_rule: which god plays the sound of appearing
#   test_ares_defends games/zeus/ares_defends: Ares goes to the enemies on foot and the Dragon with him, or not (the
#               setting off, hostile, other gods, no sanctuary, no enemies), the sound's flag, faults (no DLL)
#   test_ares_left_hidden games/zeus/ares_left_hidden: Ares let out when no army he went with is on its way, never
#               while one is, as in the original when switched off, faults (no DLL)
#   test_trade_goods_list games/zeus/trade_goods_list: the side panel's list of goods with any number of goods and
#               messages looks up no good past its last row and changes nothing behind it (no DLL)
#   test_ares_sanctuary_text games/zeus/ares_sanctuary_text: our sentence in the window of Ares's sanctuary only with the
#               setting on and only there, translations, no room, faults (no DLL)
#   test_god_attack_rule games/zeus/god_attack_rule: when a god's missile gets its attack sound (each attack and
#               round, the game's own frame 0, no missile in the round, other figures) (no DLL)
#   test_custom_adventures games/zeus/custom_adventures and adventure_files: custom adventures in folders of any
#               name, names with dots, the same name twice, lists of 0 to 1,001, missing and damaged files, the
#               editor and the names the game finds itself left alone, a fault: the game's own way (no DLL)
#   test_language_names games/zeus/language_names, core/lang/names: cities, leaders and adventures in the language in
#               use, what is stored and the editors left alone (no DLL)
#   test_language_sheets core/lang/check with games/zeus/language: the lists of the game's own texts for whoever makes a
#               language, from your own files (only read): every text listed, put back the same again, none lost (no DLL);
#               needs -GamePath, else listed as not run
#   test_player_names games/zeus/player_names, core/lang/player_names: a player's name out of the game's list in the
#               language in use, the player's name in memory never changed, the box of a new player (no DLL)
#   test_replay games/zeus/replay and mission_start: Replay map in every kind of game, the start found in both save
#               formats and among the older ones, a colony's home city, what is missing said, the start kept, faults
#               (no DLL)
#   test_home_city games/zeus/home_city: a won city that was not saved is written again before the next mission begins;
#               when that fails, a colony does not begin and the box says why, any other mission does; no box, other
#               bytes, a fault: as in the game (no DLL)
#   test_save_preview games/zeus/save_preview: a save's preview read from the file alone (a save made with the same
#               PKWARE DCL code read back; cut short, other versions, sizes and lengths refused) (no DLL)
#   test_restore the failure fallbacks of the game layer: real detours on a copy of the game's address range with
#               fake game functions that fault on purpose; one child process per scenario (no DLL)
#   test_side_panel games/zeus/side_panel: the sidebar's names as the game's tooltips (groups, Poseidon's names, the
#               report screen, text 0), the cost under the build buttons and its redraw, all hooks or none, a fault
#               switching it off (no DLL)
#   test_calc_direction games/zeus/reimpl/calc_direction: our three direction functions against the results the
#               disassembly gives (every combination of small and out-of-range values, fine coordinates against the
#               corners), every branch mark reached (no DLL)
#   test_building_day games/zeus/reimpl/building_day: our two daily building steps (the highest building and
#               storage numbers, the tax coverage countdown) on a copy of the game's address range: hand-written
#               cases, random arrays against a second model, only the declared bytes written, every branch mark
#               reached (no DLL)
#   test_building_queries games/zeus/reimpl/building_queries: our six building queries (the main building, the
#               loads in a storage building, four type predicates) on a copy of the game's address range:
#               hand-written cases, random arrays against a second model, no byte written, every branch mark reached
#               (no DLL)
#   test_desirability_route games/zeus/reimpl/desirability_rect and routing_path: the rectangle desirability spread
#               and the two route walks on a copy of the game's address range with fake original callees: hand-written
#               cases, random grids against a second model, the callees' calls and arguments, only the declared bytes
#               written, every branch mark reached (no DLL)
#   test_storage_goods games/zeus/reimpl/storage_goods: the storage buildings' goods (putting in, the query, the
#               three ledgers, taking out) on a copy of the game's address range with fake original callees:
#               hand-written cases, random records against a second model, the callees' calls and arguments, only the
#               declared bytes written, every branch mark reached (no DLL)
#   test_day_slot_helpers games/zeus/reimpl/day_slot_helpers: the 19 helpers of the daily jobs (road access of a
#               building of two parts, workshops, figures, storage choices, agora stalls, houses, daily resets) on a
#               copy of the game's address range with fake original callees: hand-written cases, random states
#               against a second model, only the declared bytes written, every branch mark reached (no DLL)
#   test_warning_checks games/zeus/reimpl/warning_checks: the five checks that post a city warning (food, unrest,
#               hygiene, popularity, encounters of figures) on a copy of the game's address range with fake
#               original callees: hand-written cases, the warnings posted and their arguments, only the declared
#               byte written, every branch mark reached (no DLL)
#   test_agora_vendor games/zeus/reimpl/agora_vendor: the agora vendor's six helpers (where it walks to fetch goods,
#               whether it carries anything, the loads from three kinds of building, the release of a carrier) on a
#               copy of the game's address range with fake original callees: hand-written cases, random states
#               against a second model, the callees' calls and arguments, only the declared bytes written, every
#               branch mark reached (no DLL)
#   test_trade_helpers games/zeus/reimpl/trade_helpers: the trade caravan's and ship's twelve helpers (whether a city
#               imports a good, whether a storage building takes or gives a good, buying and selling a load, paying
#               for an import, the trader's record, the check of the storage building a trader goes to) on a copy of
#               the game's address range with fake callees: hand-written cases, random states against a second
#               model, the callees' calls and arguments, only the declared bytes written, every branch mark reached
#               (no DLL)
#   test_figure_errands games/zeus/reimpl/figure_errands: nine helpers of single kinds of figure (the nearest burning
#               ruin and idle figure of kind 8, the wall sentry's patrol point, the priest's two searches, the
#               homeless' house and count, the ambient counters, the action of kind 10) on a copy of the game's
#               address range with fake callees: hand-written cases, random states against a second model, the
#               callees' calls and arguments, only the declared bytes written, every branch mark reached (no DLL)
#   test_figure_carriers games/zeus/reimpl/figure_carriers: sixteen helpers of single kinds of figure (the grower's
#               four, the herder's two, the cart, the storehouseman's facing, the caravan donkey's two, the vendor's
#               assistant's two, the figure that may be attacked and the missile's target, the horse's two) on a
#               copy of the game's address range with fake callees: hand-written cases, random states against a
#               second model, the callees' calls and arguments (this included), only the declared bytes written,
#               every branch mark reached (no DLL)
#   test_text_layout games/zeus/text_layout: where the windows' texts are for a language with fonts of its own, on your
#               own Zeus.exe's image: every changed number, back byte for byte, the goods and the gods of the side panel
#               drawn by the game's own code with fake functions below it (--exe; no DLL; writes test_text_layout.log)
#   test_event_shared_helpers games/zeus/reimpl/event_shared_helpers: the helpers the event loop and other parts
#               of the simulation share (soldiers, a figure's cycle, the map's edge, heights, image tables, a
#               footprint, a foreign city, the population, a chain of buildings, goods, terrain, categories, three
#               route floods) on a copy of the game's address range with fake callees: hand-written cases,
#               random states against a second model, only the declared bytes written, every branch mark
#               reached (no DLL)
#   test_figure_moves games/zeus/reimpl/figure_moves: eight helpers many kinds of figure share when they move (the
#               movement tick, the heights after entering a tile, the corpse's countdown, the company's members, the
#               current figure at its post, a class set, the cart's image group) on a copy of the game's address range
#               with a fake callee: hand-written cases, random states against a second model, the callee's calls and
#               arguments, only the declared bytes written, every branch mark reached and every jump table entry
#               tried (no DLL)
#   test_figure_targets games/zeus/reimpl/figure_targets: fourteen helpers many kinds of figure share when they look
#               for something to attack (the tower sentry, the missile target by priority, the nearest enemy, a
#               missile's flight and its steps, three tests of a figure, a figure near one, the next owned figure)
#               on a copy of the game's address range with fake callees: hand-written cases, random states against
#               a second model, the callees' calls and arguments, only the declared bytes written, every branch
#               mark reached and every entry of the kind table tried (no DLL)
#   test_figure_goods games/zeus/reimpl/figure_goods: four helpers for the goods figures bring to buildings and a
#               house's image group on a copy of the game's address range with fake callees: hand-written cases,
#               random states against a second model, the callees' calls and arguments, only the declared bytes
#               written, every branch mark reached and every entry of the tables tried (no DLL)
#   test_route_reach games/zeus/reimpl/route_reach: the nine checks whether a tile can be reached from another on
#               a copy of the game's address range: hand-written cases, random maps against a second model, maps
#               open everywhere (the queue goes round), only the declared bytes written, every branch mark
#               reached (no DLL)
#   test_route_flood games/zeus/reimpl/route_flood: the five fills of the distances that end at a target, a tile
#               of a list or nowhere, and the region labels, on a copy of the game's address range: hand-written
#               cases, random maps against a second model (eax too), maps open everywhere (the queues go round),
#               only the declared bytes written, every branch mark reached (no DLL)
#   test_tile_search games/zeus/reimpl/tile_search: the best tile among a kind's offsets, the best tile of an area,
#               the two road access wrappers (and the matched search for a tile off the walls) on a copy of the
#               game's address range with fake callees: hand-written cases, random maps against a second model
#               (eax, memory, the callees' calls), only the declared bytes written, every branch mark reached (no DLL)
#   test_population_houses games/zeus/reimpl/population_houses: people moving into houses, the yearly mood change
#               and average of the population, people leaving, a worker bonus, a mark, workers full, a building's
#               walker, a value's tier, on a copy of the game's address range with fake callees: hand-written cases,
#               random states against a second model (eax, memory, the callees' calls), only the declared bytes
#               written, every branch mark reached (no DLL)
#   test_goods_checks games/zeus/reimpl/goods_checks: a value in a list of five, the agora's restock and stock
#               flags, a building's stock below its limit and its goods added up, its production in percent, the
#               orchard flag of the day, a storage record's building that takes a good (and the matched layers of a
#               storage space), on a copy of the game's address range with fake callees: hand-written cases, every
#               entry of the jump tables, random states against a second model (eax, memory, the callees' calls),
#               only the declared bytes written, every branch mark reached (no DLL)
#   test_pointer_jobs games/zeus/reimpl/house_day_jobs, city_event_methods, legion_figure_jobs, terrain_context: the
#               buildings' daily and yearly jobs, the foreign cities', the queue's, the routes' and the events'
#               methods, the legions and figures, the terrain chooser (and the matched year block, neighbour flags and
#               message delays), on a copy of the game's address range: hand-written cases, random states against a
#               second model (eax, memory), only the declared bytes written, every branch mark reached (no DLL)
#   test_buffer_jobs games/zeus/reimpl/record_inits, bounded_writes: a queued record's and an event's initializers
#               (records their callers hand in), a foreign city's relation, the node pools' allocation, a text made
#               upper case (and the matched trail decay), on a copy of the game's address range: hand-written cases,
#               random states against a second model (eax, memory), only the declared bytes or the caller's record
#               written, every branch mark reached (no DLL)
#   test_table_lookups games/zeus/reimpl/table_lookups, record_inits: a trade's three flags, a slot record copied,
#               a building slot's tile, a target object's base (writers of their callers' variables only), on a
#               copy of the game's address range: hand-written cases, random states against a second model, only
#               the caller's variables written, every branch mark reached (no DLL)
#   test_army_counts games/zeus/reimpl/figure_army_counts: a figure chain's leader, three counts of figures by
#               kind, the companies' strength totals, the first target around a figure (writers of their callers'
#               variables only), on a copy of the game's address range: hand-written cases, random states against
#               a second model, only the caller's variables written, every branch mark reached (no DLL)
#   test_event_loop_helpers games/zeus/reimpl/event_loop_helpers: the helpers the event loop reaches (the flags of
#               the tiles around the current tile, a point in the map, a tile's desirability class, a storage
#               building's pool, figures' fields, the monthly finance and ratings, small tests) on a copy of the game's
#               address range with fake callees: hand-written cases, random states against a second model, only the
#               declared bytes written, every branch mark reached (no DLL)
#   test_year_month_jobs games/zeus/reimpl/year_month_counters and the matched month and year jobs: the counters, the ledgers moved to the last period, the population history, the wages, the rating total (no DLL)
#   test_season_and_city games/zeus/reimpl/season_and_city: the orchards, the four sanctuaries, the cost share, unrest, the year cycle, the city ratio, the two tier values (no DLL)
#   test_event_god_queries games/zeus/reimpl/event_god_queries: the queries of events, gods, building types and figures (no DLL)
#   test_war_and_moves games/zeus/reimpl/war_and_moves and undo_countdown: the war searches, the roaming sides, the free water tile, the undo countdown (no DLL)
#   test_event_queries games/zeus/reimpl/event_queries: the small queries of events, foreign cities, goals and
#               routes on a copy of the game's address range with fake callees: hand-written cases, random
#               states against a second model, the callees' calls and arguments (this included), nothing written,
#               every branch mark reached (no DLL)
#   test_adventure_queries games/zeus/reimpl/adventure_queries: the same for the queries of the adventure's
#               gods, monsters and heroes, the heroes' halls, the building menu, orchards and a few others
#               (no DLL)
#   test_model_queries games/zeus/reimpl/building/model_queries and event/god_sanctuary: the same for the
#               lookups of the buildings' models, the model objects' methods, the farm-like types and the god's
#               sanctuary type (no DLL)
#   test_income_and_tax games/zeus/reimpl/city/income_and_tax: the same for the month's tax, the trade's and the
#               city's income and its two ratios (no DLL)
#   test_house_totals games/zeus/reimpl/building/house_totals: the same for the houses' mood, room and culture
#               points and a building's counter, also with the building table moved (no DLL)
#   test_stock_totals games/zeus/reimpl/building/stock_totals: the same for the storage buildings' ledgers and
#               the city's food (no DLL)
#   test_circuit games/zeus/reimpl/building/circuit, harvest and two_part: the ring of buildings, the harvests' months
#               and marks, the tiles and the road of the building in several parts, on a copy of the game's address
#               range with fake callees: hand-written cases, random states against a second model (eax, memory, the
#               callees' calls), only the declared bytes written, every branch mark reached (no DLL)
#   test_coverage_refresh games/zeus/reimpl/map/road_regions, event/city_favor, figure/army_morale and
#               city/coverage_refresh: the same for the road regions, the foreign cities' favor, the armies' morale
#               and the shares of people with each service (no DLL)
#   test_event_timing the same for an event's defaults, the next request, the months of the way from the event's city and until the warning (no DLL)
#   test_event_messages the same for a city's attitude, the message an event fills in and the texts it takes (no DLL)
#   test_monument_goals the same for the goals' sanctuaries and the adventure's list of them (no DLL)
#   test_market_shortages the same for the goods a market's vendors are short of and a monument's flags of the goods it got (no DLL)
#   test_agora_targets the same for the two agoras' targets for a walker (no DLL)
#   test_resource_tiles the same for the nearest tile with a resource by the way to it (no DLL)
#   test_route_mask the same for who can walk on each tile of the map (no DLL)
#   test_goods_receivers the same for who takes a good in the city and how much room its storages have (no DLL)
#   test_market_supply the same for where an agora's buyers go for more goods (no DLL)
#   test_event_message_fill the same for what an event asks of the city in its message, a good nobody trades any more and a god's promised goods (no DLL)
#   test_industry_day the same for the day's count of the workplaces, the farms on fertile ground and the goods on their way to each building (no DLL)
#   test_soldiers_count the same for the companies of soldiers the houses can raise (no DLL)
#   test_random_draw the same for a turn of the random numbers (no DLL)
#   test_missiles_and_trains the same for missiles, carts and what is thrown at a building (no DLL)
#   test_priest_errands the same for a sanctuary's priests sent out and arriving (no DLL)
#   test_company_making the same for the companies made and taken away (no DLL)
#   test_herds the same for the herds and the day's round of the companies (no DLL)
#   test_cart_senders the same for the carts of the corrals and the chariot factories (no DLL)
#   test_school_walkers the same for the walkers the schools send out (no DLL)
#   test_vendor_takes the same for what an agora's vendor takes from the storages (no DLL)
#   test_vendor_carriers the same for the carriers behind an agora's vendor (no DLL)
#   test_houses_and_people the same for the homeless and the walkers the houses send out (no DLL)
#   test_immigrants the same for the immigrants sent to the houses and their carts (no DLL)
#   test_monument_parts the same for the walk over the monuments, a part's model, a sanctuary's entrance and its altar's road tile (no DLL)
#   test_enemy_routes the same for the ways of an enemy army, their grid and the search over it (no DLL)
#   test_map_walks the same for the terrain's desirability, a route flood and the nearest tile of a ring (no DLL)
#   test_army_recount the same for the recount of the companies and their spirit when a man is lost (no DLL)
#   test_attack_and_fight the same for the building a soldier attacks next, the monsters' numbers and the end of a fight (no DLL)
#   test_figure_routes the same for a figure's route, its steps and its place on the map, the companies' timers and two small ones (no DLL)
#   test_hero_targets the same for whom a hero, a soldier or a citizen in danger looks for (no DLL)
#   test_walker_orders the same for a walker's next errand and the priests' altar (no DLL)
#   test_labor_available the same for the people left to work (no DLL)
#   test_sg3  core/assets/sg3 on the player's own DATA\Zeus_Interface.sg3, if present (no DLL; nothing
#               written)
#   offline_compare --self-test  core/reimpl/offline: the offline comparison's own counter-examples on a fake exe of
#               its own (every kind of difference, fault, stuck call, import, declared-memory error and tool error it
#               says it finds; the calls a function makes, the imports it reaches, memory handed in or allocated, the
#               pass with every registration ours, the measurement of the original's code) (no DLL, no game's exe; it
#               starts itself again once)
#   offline_compare --hang-test  the same program's whole-run time limit: a child that never ends is ended and the
#               run is INVALID (about 2 s)
#   offline_compare --exe  games/zeus/reimpl/offline_compare: every registration of this build against the player's
#               own Zeus.exe's machine code, the quick run on the exe's own data (no DLL; the exe only read, its
#               SHA-256 checked); needs -GamePath, else listed as not run
Run 'test_debug_log' 'emulated' @()
Run 'test_anim_clock' 'emulated' @()
Run 'test_god_appear_rule' 'emulated' @()
Run 'test_ares_defends' 'emulated' @()
Run 'test_ares_left_hidden' 'emulated' @()
Run 'test_trade_goods_list' 'emulated' @()
Run 'test_ares_sanctuary_text' 'emulated' @()
Run 'test_god_attack_rule' 'emulated' @()
Run 'test_custom_adventures' 'emulated' @()
Run 'test_language_names' 'emulated' @()
Run 'test_player_names' 'emulated' @()
Run 'test_replay' 'emulated' @()
Run 'test_home_city' 'emulated' @()
Run 'test_save_preview' 'emulated' @()
# Its sidebar_stone scenario reads the player's own Zeus_Interface pack (run_tests.ps1 -GamePath).
$stonePack = if ($GamePath) { Join-Path $GamePath 'DATA\Zeus_Interface.sg3' } else { '' }
if ($stonePack -and (Test-Path $stonePack)) { $env:TEST_RESTORE_PACK = $stonePack }
else { $script:notRun += "test_restore's sidebar_stone scenario: no DATA\Zeus_Interface.sg3" }
Run 'test_restore' 'emulated' @()
$env:TEST_RESTORE_PACK = $null
Run 'test_side_panel' 'emulated' @()
Run 'test_calc_direction' 'emulated' @()
Run 'test_building_day' 'emulated' @()
Run 'test_building_queries' 'emulated' @()
Run 'test_desirability_route' 'emulated' @()
Run 'test_storage_goods' 'emulated' @()
Run 'test_figure_services' 'emulated' @()
Run 'test_day_slot_helpers' 'emulated' @()
Run 'test_warning_checks' 'emulated' @()
Run 'test_agora_vendor' 'emulated' @()
Run 'test_trade_helpers' 'emulated' @()
Run 'test_figure_errands' 'emulated' @()
Run 'test_figure_carriers' 'emulated' @()
Run 'test_figure_moves' 'emulated' @()
Run 'test_figure_targets' 'emulated' @()
Run 'test_figure_goods' 'emulated' @()
Run 'test_route_reach' 'emulated' @()
Run 'test_route_flood' 'emulated' @()
Run 'test_tile_search' 'emulated' @()
Run 'test_population_houses' 'emulated' @()
Run 'test_goods_checks' 'emulated' @()
Run 'test_pointer_jobs' 'emulated' @()
Run 'test_buffer_jobs' 'emulated' @()
Run 'test_table_lookups' 'emulated' @()
Run 'test_army_counts' 'emulated' @()
Run 'test_event_loop_helpers' 'emulated' @()
Run 'test_event_shared_helpers' 'emulated' @()
Run 'test_event_queries' 'emulated' @()
Run 'test_adventure_queries' 'emulated' @()
Run 'test_model_queries' 'emulated' @()
Run 'test_income_and_tax' 'emulated' @()
Run 'test_house_totals' 'emulated' @()
Run 'test_stock_totals' 'emulated' @()
Run 'test_circuit' 'emulated' @()
Run 'test_coverage_refresh' 'emulated' @()
Run 'test_event_timing' 'emulated' @()
Run 'test_event_messages' 'emulated' @()
Run 'test_monument_goals' 'emulated' @()
Run 'test_market_shortages' 'emulated' @()
Run 'test_agora_targets' 'emulated' @()
Run 'test_resource_tiles' 'emulated' @()
Run 'test_route_mask' 'emulated' @()
Run 'test_goods_receivers' 'emulated' @()
Run 'test_market_supply' 'emulated' @()
Run 'test_event_message_fill' 'emulated' @()
Run 'test_industry_day' 'emulated' @()
Run 'test_soldiers_count' 'emulated' @()
Run 'test_random_draw' 'emulated' @()
Run 'test_missiles_and_trains' 'emulated' @()
Run 'test_priest_errands' 'emulated' @()
Run 'test_company_making' 'emulated' @()
Run 'test_herds' 'emulated' @()
Run 'test_cart_senders' 'emulated' @()
Run 'test_school_walkers' 'emulated' @()
Run 'test_vendor_takes' 'emulated' @()
Run 'test_vendor_carriers' 'emulated' @()
Run 'test_houses_and_people' 'emulated' @()
Run 'test_immigrants' 'emulated' @()
Run 'test_monument_parts' 'emulated' @()
Run 'test_enemy_routes' 'emulated' @()
Run 'test_map_walks' 'emulated' @()
Run 'test_army_recount' 'emulated' @()
Run 'test_attack_and_fight' 'emulated' @()
Run 'test_figure_routes' 'emulated' @()
Run 'test_hero_targets' 'emulated' @()
Run 'test_walker_orders' 'emulated' @()
Run 'test_labor_available' 'emulated' @()
Run 'test_year_month_jobs' 'emulated' @()
Run 'test_season_and_city' 'emulated' @()
Run 'test_event_god_queries' 'emulated' @()
Run 'test_war_and_moves' 'emulated' @()
Run 'offline_compare' 'emulated' @('--self-test')
Run 'offline_compare' 'emulated' @('--hang-test')
# Our implementations against the player's own Zeus.exe 2.1.4.0 (run_tests.ps1 -GamePath): the quick run, which must
# say OFFLINE: SAME (the program checks the exe's SHA-256 and refuses another build).
$zeusExe = if ($GamePath) { Join-Path $GamePath 'Zeus.exe' } else { '' }
if (-not ($zeusExe -and (Test-Path $zeusExe))) { $script:notRun += "offline_compare (the quick run): no Zeus.exe" }
else {
    "  the game's exe: $zeusExe"
    Run 'offline_compare' 'emulated' @('--exe', (Resolve-Path $zeusExe).Path)
    # The hooks the larger tables put in front of the game's functions, each with itself: twice from the same state.
    Run 'offline_compare' 'emulated' @('--exe', (Resolve-Path $zeusExe).Path, '--larger', '--larger-hooks')
}
# Moving the limit tables: the mechanism always; the list on the player's own Zeus.exe 2.1.4.0 when -GamePath has it.
if ($zeusExe -and (Test-Path $zeusExe)) { Run 'test_relocation' 'emulated' @('--exe', (Resolve-Path $zeusExe).Path) }
else {
    Run 'test_relocation' 'emulated' @()
    $script:notRun += "test_relocation's list on Zeus.exe: no Zeus.exe"
}
# The lists of the game's own texts: nothing without your own Zeus_Text.eng.
if ($GamePath -and (Test-Path (Join-Path $GamePath 'Zeus_Text.eng'))) {
    Run 'test_language_sheets' 'emulated' @((Resolve-Path $GamePath).Path)
}
else { $script:notRun += "test_language_sheets: no Zeus_Text.eng" }
# The windows' layout for a language with fonts of its own: nothing without your own Zeus.exe.
if ($zeusExe -and (Test-Path $zeusExe)) { Run 'test_text_layout' 'emulated' @('--exe', (Resolve-Path $zeusExe).Path) }
else { $script:notRun += "test_text_layout: no Zeus.exe" }
# The framing's panel tiles from the player's own DATA\Zeus_Interface.sg3 (version 213; run_tests.ps1 -GamePath):
# they must decode exactly as the Python reader decodes them (hashes from the Python reader, GOG Zeus 2.1.4.0;
# nothing written).
$pack = if ($GamePath) { Join-Path $GamePath 'DATA\Zeus_Interface.sg3' } else { '' }
if (-not ($pack -and (Test-Path $pack))) { $script:notRun += "test_sg3: no DATA\Zeus_Interface.sg3" }
else {
    "  the game's pack: $pack"
    Run 'test_sg3' 'emulated' @((Resolve-Path $pack).Path, '340', '144', 'd0d8c6a1') # the dialog panel (group 0x83)
    Run 'test_sg3' 'emulated' @((Resolve-Path $pack).Path, '484', '49', 'a106b497')  # the inset panel (group 0x84)
}
