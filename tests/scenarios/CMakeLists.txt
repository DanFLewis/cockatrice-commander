# Data-driven scenarios (tests/scenarios/*.json) played in-process against the real game code and Forge scripts.
# Skips without FORGE_CARDSFOLDER; verify.sh sets VERIFY_STRICT=1 so a skip is a failure there.
cockatrice_add_test(
  NAME
  scenario_runner
  SOURCES
  scenario_runner.cpp
  LIBS
  libcockatrice_network_server_remote
  libcockatrice_rng
  libcockatrice_server_dev
  LABELS
  server
)
