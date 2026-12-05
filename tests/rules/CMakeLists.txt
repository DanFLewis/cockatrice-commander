cockatrice_add_test(NAME card_script_test SOURCES card_script_test.cpp LIBS libcockatrice_rules)
# Skips itself unless FORGE_CARDSFOLDER is set; see docs/forge-rules.md.
cockatrice_add_test(NAME forge_coverage_test SOURCES forge_coverage_test.cpp LIBS libcockatrice_rules)
cockatrice_add_test(NAME trigger_spec_test SOURCES trigger_spec_test.cpp LIBS libcockatrice_rules)
cockatrice_add_test(NAME cost_test SOURCES cost_test.cpp LIBS libcockatrice_rules)
cockatrice_add_test(NAME combat_restriction_test SOURCES combat_restriction_test.cpp LIBS libcockatrice_rules)
cockatrice_add_test(NAME cost_modifier_test SOURCES cost_modifier_test.cpp LIBS libcockatrice_rules)
cockatrice_add_test(NAME zone_move_spec_test SOURCES zone_move_spec_test.cpp LIBS libcockatrice_rules)
