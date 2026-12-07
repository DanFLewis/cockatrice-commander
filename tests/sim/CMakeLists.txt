# Suite 2: hands-off 4-player simulation (see sim_runner.cpp). Tier A (synthetic pod, clean-room scripts in
# fixtures/cardsfolder) always runs: 8 turns x 3 fixed seeds. Tier B (tests/sim/decks, real Forge scripts) runs only
# when FORGE_CARDSFOLDER is set and skips otherwise (VERIFY_STRICT=1 turns the skip into a failure).
cockatrice_add_test(
  NAME
  sim_runner
  SOURCES
  sim_runner.cpp
  LIBS
  libcockatrice_network_server_remote
  libcockatrice_rng
  libcockatrice_server_dev
  LABELS
  server
)
