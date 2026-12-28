// The mistakes in the English event messages of the game (Model\Zeus eventmsg.txt) and what they are to be: only the words that
// change, with the fingerprint and the length of the sentence they are in. The first ones name the wrong leader or spell a [tag]
// wrong: they speak to the player and have the name of the leader of the city the message is about (0x465f40; the player's is
// 0x465b40), or have lost the first bracket, so that the tag's name is shown. The others are words left out, misspelled, twice
// or of the wrong time, and tags that do not fit the sentence.
#pragma once

#include "core/lang/game_texts.h"

namespace zeus::language {

inline constexpr core::lang::game_texts::Wrong kWrong[] = {
    // What it says is wrong
    {"PHRASE_economic_change_initial_announcement_I", "9ae054c4", 240, "[leader_name], reports", "[player_name], reports"},
    {"PHRASE_economic_change_initial_announcement_D", "05401a17", 166, "[leader_name]", "[player_name]"},
    {"PHRASE_vassal_terrorized_last_reminder", "5827d030", 209, "[leader_name]. [monster", "[player_name]. [monster"},
    {"PHRASE_parentcity_terrorized_last_reminder", "4d13b623", 191, "[leader_name]", "[player_name]"},
    {"PHRASE_dionysus_disaster_ends_oracle_prediction", "3abd13f6", 174, "player_name]", "[player_name]"},
    {"PHRASE_athena_disaster_oracle_prediction", "7e010506", 259, "has declared war", "will declare war"},
    {"PHRASE_athena_disaster_oracle_prediction", "7e010506", 259, "attack has crippled", "attack will cripple"},
    {"PHRASE_ally_attacks_rival_lost_battle_history_S", "3b968660", 51, "defend", "help"},
    {"PHRASE_vassal_attacks_rival_lost_battle_history_P", "3b968660", 51, "defend", "help"},
    {"PHRASE_independent_echidna_invades_2year_reminder", "db2fbd92", 201, "body of a servant", "body of a serpent"},
    {"PHRASE_independent_chimera_invades_initial_announcement", "469a2b23", 148, "[reason_phrase] Chimera is", "Chimera is"},
    {"PHRASE_invasion_lastchance_initial_announcement", "ba289291", 227, "the [a_foreign_army]", "[a_foreign_army]"},
    {"PHRASE_financial_woes_oracle_prediction_R", "8b60a2b9", 291, "[amount] item now", "[amount] drachmas now"},
    {"PHRASE_artemis_unleashes_monster_city_attacked_alert", "0dba035f", 192,
     "lengths to [reason_phrase]", "lengths [reason_phrase]"},
    // Spelling and grammar
    {"PHRASE_athena_unleashes_monster_no_reason", "1515b32f", 28, "difficult.", "difficult"},
    {"PHRASE_CONDENSED_general_request_too_late_reason_D", "54d8c4e6", 36, "late]", "late"},
    {"PHRASE_CONDENSED_financial_woes_refuse_reason_R", "a10c4c8b", 41, "drachmas]", "drachmas"},
    {"PHRASE_vassal_attacks_rival_last_reminder_P", "54f6ec57", 194, "we still might", "still might"},
    {"PHRASE_general_request_overdue_R", "5809e50f", 298, "and you reputation", "and your reputation"},
    {"PHRASE_financial_woes_oracle_prediction_P", "f729f39c", 417, "financial straights", "financial straits"},
    {"PHRASE_financial_woes_early_reason_P", "36ec3be6", 111, "somehow new that", "somehow knew that"},
    {"PHRASE_ally_under_attack_early_reason_S", "ec10e528", 107, "fend of the", "fend off the"},
    {"PHRASE_ally_under_attack_comply_reason_S", "f30acd11", 108, "fend of the", "fend off the"},
    {"PHRASE_gift_accepted_reason", "37444681", 72, "gift of a [amount]", "gift of [amount]"},
    {"PHRASE_CONDENSED_price_change_initial_announcement_D", "c09f9fa9", 32, "[itemshort] fallen", "[itemshort] has fallen"},
    {"PHRASE_calydonianboar_in_city_initial_announcement", "98fc4b30", 106, "Boar in the city", "Boar is in the city"},
    {"PHRASE_zeus_disaster_ends_oracle_prediction", "51817d53", 222, "good new for", "good news for"},
    {"PHRASE_hades_disaster_initial_announcement", "46f5e8f5", 347, "burned to ground", "burned to the ground"},
    {"PHRASE_ares_disaster_initial_announcement", "ce82fcce", 306, "all my resource to", "all my resources to"},
    {"PHRASE_hephaestus_disaster_initial_announcement", "d7d6a9d7", 284, "it is forge", "it is his forge"},
    {"PHRASE_independent_cerberus_invades_oracle_prediction", "73bf2831", 122, "attack your city", "attack on your city"},
    {"PHRASE_independent_cyclops_invades_1year_reminder", "9fd6e77f", 195, "cities and town ", "cities and towns "},
    {"PHRASE_CONDENSED_independent_maenads_invades_disembarked_alert", "6b19cbfc", 49, "are attacking", "is attacking"},
    {"PHRASE_CONDENSED_independent_harpies_invades_disembarked_alert", "cbc61264", 48, "are attacking", "is attacking"},
    {"PHRASE_independent_harpies_invades_2year_reminder", "e320a278", 159, "everything in site", "everything in sight"},
    {"PHRASE_hermes_quest_initial_announcement", "75a7a872", 330, "endow the [hero_needed]", "endow [hero_needed]"},
    {"PHRASE_CONDENSED_hades_quest_fulfilled_reason", "94f70c7d", 38, "the Hades' Helmet", "Hades' Helmet"},
    {"PHRASE_vassal_destroyed_by_rival_initial_announcement", "4e18b903", 246, "understandably will no", "understandably no"},
    {"PHRASE_hera_quest_initial_announcement", "361ba2ea", 247, "able find", "able to find"},
    {"PHRASE_atlas_quest_fulfilled_initial_announcement", "41b4509a", 364, "shoved a side", "shoved aside"},
    {"PHRASE_hermes_quest2_initial_announcement", "32754dda", 281, "pull of this", "pull off this"},
    {"PHRASE_poseidon_sanctuary2_complete_initial_announcement", "ebf59408", 207, "Atlateans", "Atlanteans"},
    {"PHRASE_pyramid6_complete_title", "a0aee75c", 28, "Momument", "Monument"},
    {"PHRASE_independent_chimera_invades_6month_warning", "9b64a4d4", 180, "much left time to", "much time left to"},
    {"PHRASE_athena_help_initial_announcement", "2ac8e182", 126, "extol", "exhort"},
    {"PHRASE_CONDENSED_athena_help_initial_announcement", "4fe0e54d", 43, "extol", "exhort"},
    {"PHRASE_demeter_disaster_oracle_prediction", "cf72e821", 219, "prophecy", "prophesy"},
    {"PHRASE_demeter_disaster_ends_oracle_prediction", "cf608e34", 160, "prophecy", "prophesy"},
    {"PHRASE_artemis_disaster_oracle_prediction", "cd63411f", 294, "prophecy", "prophesy"},
    {"PHRASE_colony_loves_you_initial_announcement", "2fce519d", 262, "everyday", "every day"},
    {"PHRASE_zeus_disaster_ends_initial_announcement", "ad5edf86", 170, "from Zeus attack", "from Zeus' attack"},
    {"PHRASE_aphrodite_disaster_ends_initial_announcement", "259f7446", 223, "and i, ", "and I, "},
    {"PHRASE_independent_hector_invades_disembarked_alert", "7cbb8726", 83, "begun its attack", "begun his attack"},
    {"PHRASE_independent_maenads_invades_disembarked_alert", "de21f9ab", 87, "begun its attack", "begun her attack"},
    {"PHRASE_independent_maenads_invades_oracle_prediction", "4f5bc4b0", 229, "[player_name] Your", "[player_name]. Your"},
    {"PHRASE_dionysus_quest2_initial_announcement", "de119a76", 267, "the Atlanteans cruel", "the Atlanteans' cruel"},
    {"PHRASE_colony_under_attack_initial_announcement_P", "6f5a90a4", 358, "my wits end", "my wits' end"},
    {"PHRASE_general_request_warning_D", "fa98bb50", 100, "longer!.", "longer!"},
    {"PHRASE_independent_medusa_invades_6month_warning", "fa49023c", 177, "stone!.", "stone!"},
    {"PHRASE_vassal_under_attack_last_reminder_P", "0d6345f1", 350, "too late!'", "too late!"},
    {"PHRASE_aphrodite_invades_reason", "7d9471b6", 44, "Aphrodite ,", "Aphrodite,"},
    {"PHRASE_dionysus_invades_reason", "38e49080", 43, "Dionysus ,", "Dionysus,"},
    {"PHRASE_CONDENSED_hephaestus_sanctuary_complete_initial_announcement", "8c4ae3bd", 37, "Hephaestus' is", "Hephaestus is"},
    {"PHRASE_vassal_terrorized_too_late_reason", "199f2001", 71, "against [monster] ", "against [monster],"},
};

} // namespace zeus::language
