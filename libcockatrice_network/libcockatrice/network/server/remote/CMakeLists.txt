set(HEADERS
    game/dump_zone_range.h
    game/effect_handler.h
    game/defined_resolver.h
    game/effect_support.h
    game/server_abstract_participant.h
    game/server_abstract_player.h
    game/server_arrow.h
    game/server_arrowtarget.h
    game/server_card.h
    game/server_card_effects.h
    game/server_effect_statics.h
    game/server_combat.h
    game/server_turn_hooks.h
    game/server_combat_restrictions.h
    game/server_cardzone.h
    game/server_counter.h
    game/game_config.h
    game/server_deck_validation_strategy.h
    game/server_game.h
    game/server_game_lifecycle_strategy.h
    game/server_match_result_strategy.h
    game/server_abilities.h
    game/server_mana.h
    game/server_keyword_statics.h
    game/server_match_game_factory.h
    game/server_player.h
    game/server_pt_statics.h
    game/server_enter_copy.h
    game/server_etb_counters.h
    game/server_saga.h
    game/server_trigger_offers.h
    game/server_rules_support.h
    game/server_sba.h
    game/server_rules_capabilities.h
    game/server_spectator.h
    server.h
    server_abstractuserinterface.h
    server_database_interface.h
    server_protocolhandler.h
    server_remoteuserinterface.h
    server_response_containers.h
    server_room.h
    serverinfo_user_container.h
)

add_library(
  libcockatrice_network_server_remote STATIC
  ${HEADERS}
  game/dump_zone_range.cpp
  game/effect_handler.cpp
  game/defined_resolver.cpp
  game/effect_support.cpp
  game/effects/animate_handler.cpp
  game/effects/copy_permanent_handler.cpp
  game/effects/copy_spell_handler.cpp
  game/effects/attach_handler.cpp
  game/effects/permanent_handler.cpp
  game/effects/counter_pick_handler.cpp
  game/effects/counter_defined_handler.cpp
  game/effects/choose_handler.cpp
  game/effects/effect_static_handler.cpp
  game/effects/delayed_trigger_handler.cpp
  game/effects/fight_handler.cpp
  game/effects/immediate_trigger_handler.cpp
  game/effects/play_handler.cpp
  game/effects/dig_until_handler.cpp
  game/effects/library_look_handler.cpp
  game/effects/library_search_handler.cpp
  game/effects/fixed_tokens_handler.cpp
  game/effects/prevent_damage_handler.cpp
  game/effects/regenerate_handler.cpp
  game/effects/mana_handler.cpp
  game/effects/gain_control_handler.cpp
  game/effects/set_state_handler.cpp
  game/effects/target_only_handler.cpp
  game/effects/tap_untap_handler.cpp
  game/effects/tap_untap_all_handler.cpp
  game/effects/proliferate_handler.cpp
  game/effects/explore_handler.cpp
  game/server_abilities.cpp
  game/effects/zone_handler.cpp
  game/effects/zone_all_handler.cpp
  game/server_abstract_participant.cpp
  game/server_abstract_player.cpp
  game/server_arrow.cpp
  game/server_arrowtarget.cpp
  game/server_card.cpp
  game/server_card_effects.cpp
  game/server_effect_statics.cpp
  game/server_combat.cpp
  game/server_combat_restrictions.cpp
  game/server_cardzone.cpp
  game/server_counter.cpp
  game/server_game.cpp
  game/server_mana.cpp
  game/server_keyword_statics.cpp
  game/server_player.cpp
  game/server_pt_statics.cpp
  game/server_rules_support.cpp
  game/server_sba.cpp
  game/server_rules_capabilities.cpp
  game/server_spectator.cpp
  game/server_enter_copy.cpp
  game/server_etb_counters.cpp
  game/server_saga.cpp
  game/server_trigger_offers.cpp
  server.cpp
  server_abstractuserinterface.cpp
  server_database_interface.cpp
  server_protocolhandler.cpp
  server_remoteuserinterface.cpp
  server_response_containers.cpp
  server_room.cpp
  serverinfo_user_container.cpp
)

add_dependencies(libcockatrice_network_server_remote libcockatrice_protocol)

target_include_directories(libcockatrice_network_server_remote PUBLIC .)

# Make cockatrice_server depend on cockatrice_protocol
target_link_libraries(
  libcockatrice_network_server_remote PUBLIC libcockatrice_protocol libcockatrice_utility libcockatrice_rng libcockatrice_rules
                                             libcockatrice_deck_list ${COCKATRICE_QT_MODULES}
)

target_precompile_headers(libcockatrice_network_server_remote PRIVATE "${CMAKE_SOURCE_DIR}/cmake/pch/qtcore_pch.h")
