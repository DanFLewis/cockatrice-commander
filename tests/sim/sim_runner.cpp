/** @file sim_runner.cpp
 *  @brief Hands-off 4-player Commander simulation. Every action goes through Server_Player::processGameCommand with the
 *  protobuf commands a client sends: setup is Command_DeckSelect + Command_ReadyStart, the bot discovers plays with
 *  Command_QueryCardSupport / Command_QueryValidTargets and pays only through Command_TapForMana + Command_PayCost.
 *  See docs/sim-runner.md and the design in cockatrice-plans/design-4p-simulator.md.
 *
 *  Usage (one game): sim_runner --decks a.cod b.cod c.cod d.cod [--cards <cardsfolder>] [--seed N] [--turns N]
 *                               [--transcripts <dir>]
 *  Usage (suite):    sim_runner [--transcripts <dir>] [--gtest_filter=...]   (Tier A always, Tier B with FORGE_CARDSFOLDER)
 *  Invariants checked: 1 hang / action budget, 2 card conservation + pointer integrity, 3 CardRulesState lifecycle
 *  hygiene, 4 reconnect snapshot parity and hidden-zone privacy.
 *  @ingroup Tests
 */

#include "game/game_config.h"
#include "game/server_card.h"
#include "game/server_cardzone.h"
#include "game/server_counter.h"
#include "game/server_game.h"
#include "game/server_player.h"
#include "libcockatrice/server/dev/servatrice_in_memory_database_interface.h"
#include "server.h"
#include "server_abstractuserinterface.h"
#include "server_response_containers.h"
#include "server_room.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTextStream>
#include <gtest/gtest.h>
#include <iostream>
#include <libcockatrice/deck_list/deck_list.h>
#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/protocol/pb/command_concede.pb.h>
#include <libcockatrice/protocol/pb/command_confirm_combat.pb.h>
#include <libcockatrice/protocol/pb/command_create_arrow.pb.h>
#include <libcockatrice/protocol/pb/command_deal_combat_damage.pb.h>
#include <libcockatrice/protocol/pb/command_deck_select.pb.h>
#include <libcockatrice/protocol/pb/command_declare_attacker.pb.h>
#include <libcockatrice/protocol/pb/command_draw_cards.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/command_next_turn.pb.h>
#include <libcockatrice/protocol/pb/command_pay_cost.pb.h>
#include <libcockatrice/protocol/pb/command_prompt_response.pb.h>
#include <libcockatrice/protocol/pb/command_query_card_support.pb.h>
#include <libcockatrice/protocol/pb/command_query_valid_targets.pb.h>
#include <libcockatrice/protocol/pb/command_ready_start.pb.h>
#include <libcockatrice/protocol/pb/command_resolve_card.pb.h>
#include <libcockatrice/protocol/pb/command_set_active_phase.pb.h>
#include <libcockatrice/protocol/pb/command_set_card_attr.pb.h>
#include <libcockatrice/protocol/pb/command_shuffle.pb.h>
#include <libcockatrice/protocol/pb/command_tap_for_mana.pb.h>
#include <libcockatrice/protocol/pb/command_undo_mana.pb.h>
#include <libcockatrice/protocol/pb/event_game_state_changed.pb.h>
#include <libcockatrice/protocol/pb/game_commands.pb.h>
#include <libcockatrice/protocol/pb/response.pb.h>
#include <libcockatrice/protocol/pb/response_card_support.pb.h>
#include <libcockatrice/protocol/pb/response_pay_cost.pb.h>
#include <libcockatrice/protocol/pb/response_valid_targets.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_mana_pool.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_user.pb.h>
#include <libcockatrice/rng/rng_abstract.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/utility/game_role_info.h>
#include <libcockatrice/utility/zone_names.h>
#include <memory>
#include <vector>

RNG_Abstract *rng = nullptr; // referenced by the server_remote library

/// Befriended by Server_Game: the reconnect snapshot is private, and Invariant 4 must read the real thing.
struct SimGameAccess
{
    static Event_GameStateChanged snapshot(Server_Game *game, Server_AbstractParticipant *viewer, bool omniscient)
    {
        return game->createGameStateChangedEvent(viewer, omniscient, false);
    }
};

namespace
{

constexpr int SEATS = 4;
constexpr int PHASE_BUDGET = 60;
constexpr int TURN_BUDGET = 250;
constexpr int MAIN1 = 3;
constexpr int DECLARE_ATTACKERS = 5;
constexpr int DECLARE_BLOCKERS = 6;
constexpr int COMBAT_DAMAGE = 7;
constexpr int MAIN2 = 9;
constexpr int END_STEP = 10;

QString g_sourceDir = QFileInfo(__FILE__).absolutePath();
QString g_cards;       // --cards / FORGE_CARDSFOLDER
QString g_transcripts; // --transcripts

/// Deterministic generator (splitmix64) so a failing game replays bit for bit from its seed.
class SeededRng : public RNG_Abstract
{
public:
    explicit SeededRng(quint64 seed) : state(seed)
    {
    }
    unsigned int rand(int min, int max) override
    {
        if (max <= min) {
            return static_cast<unsigned int>(min);
        }
        return static_cast<unsigned int>(min + static_cast<qint64>(next() % quint64(qint64(max) - min + 1)));
    }
    quint64 next()
    {
        quint64 z = (state += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }

private:
    quint64 state;
};

class QuietUserInterface : public Server_AbstractUserInterface
{
public:
    QuietUserInterface(Server *_server, const ServerInfo_User &_userInfo) : Server_AbstractUserInterface(_server)
    {
        setUserInfo(_userInfo);
    }
    int getLastCommandTime() const override
    {
        return 0;
    }
    bool addSaidMessageSize(int) override
    {
        return true;
    }
    void sendProtocolItem(const Response &) override
    {
    }
    void sendProtocolItem(const SessionEvent &) override
    {
    }
    void sendProtocolItem(const GameEventContainer &) override
    {
    }
    void sendProtocolItem(const RoomEvent &) override
    {
    }
};

class ScriptedServer : public Server
{
public:
    rules::CardScriptLibrary library;
    ScriptedServer()
    {
        setDatabaseInterface(new Servatrice_InMemoryDatabaseInterface());
    }
    const rules::CardScriptLibrary *getCardScriptLibrary() const override
    {
        return &library;
    }
};

QString readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

/// Forge's script path for a card name: "Llanowar Elves" -> "l/llanowar_elves.txt".
QString scriptFile(const QString &name)
{
    QString out;
    for (const QChar c : name.toLower()) {
        if (c == ' ') {
            out += '_';
        } else if (c.isLetterOrNumber() || c == '_' || c == '-') {
            out += c;
        }
    }
    return out.left(1) + "/" + out + ".txt";
}

/// What the bot needs to know about a card to plan a play; read from its script text (the same text the server uses).
struct CardFacts
{
    int generic = 0;
    QList<QChar> colored; ///< W U B R G, one per symbol
    bool castable = true; ///< false for X, hybrid, Phyrexian and other costs the bot does not plan
    bool isLand = false;
    bool isCreature = false;
    bool hasTargets = false;
    QString produces; ///< "" none, "Any", or a string of colour letters the mana ability adds (one mana)
    int cmc() const
    {
        return generic + int(colored.size());
    }
};

CardFacts parseFacts(const QString &name, const QString &script)
{
    CardFacts f;
    for (const QString &line : script.split('\n')) {
        if (line.startsWith("ManaCost:")) {
            for (const QString &sym : line.mid(9).trimmed().split(' ', Qt::SkipEmptyParts)) {
                bool ok = false;
                const int n = sym.toInt(&ok);
                if (sym == "no") {
                    continue;
                } else if (sym == "cost") {
                    continue;
                } else if (ok) {
                    f.generic += n;
                } else if (sym.size() == 1 && QString("WUBRG").contains(sym[0])) {
                    f.colored << sym[0];
                } else {
                    f.castable = false;
                }
            }
        } else if (line.startsWith("Types:")) {
            f.isLand = line.contains("Land");
            f.isCreature = line.contains("Creature");
            if (f.isLand) {
                if (line.contains("Plains")) {
                    f.produces = "W";
                } else if (line.contains("Island")) {
                    f.produces = "U";
                } else if (line.contains("Swamp")) {
                    f.produces = "B";
                } else if (line.contains("Mountain")) {
                    f.produces = "R";
                } else if (line.contains("Forest")) {
                    f.produces = "G";
                }
            }
        } else if (line.startsWith("A:AB$ Mana") && line.contains("Cost$ T |")) {
            static const QRegularExpression produced("Produced\$ (\w+)");
            const auto m = produced.match(line);
            if (m.hasMatch() && f.produces.isEmpty()) {
                f.produces = m.captured(1);
            }
        } else if (line.startsWith("A:SP$") && line.contains("ValidTgts$")) {
            f.hasTargets = true;
        }
    }
    (void)name;
    return f;
}

struct DeckFile
{
    QString path;
    QString text;
    QMap<QString, int> counts; ///< main-deck card name -> copies
    int size() const
    {
        int n = 0;
        for (int c : counts) {
            n += c;
        }
        return n;
    }
};

/// The .cod loader: native Cockatrice XML. Returns an empty-text DeckFile with a message on failure.
bool loadDeck(const QString &path, DeckFile &out, QString &error)
{
    out.path = path;
    out.text = readFile(path);
    if (out.text.isEmpty()) {
        error = "cannot read deck " + path;
        return false;
    }
    DeckList probe;
    if (!probe.loadFromString_Native(out.text)) {
        error = "not a native .cod deck: " + path;
        return false;
    }
    static const QRegularExpression cardRe("<card number=\"(\\d+)\" name=\"([^\"]+)\"");
    auto it = cardRe.globalMatch(out.text);
    while (it.hasNext()) {
        const auto m = it.next();
        QString name = m.captured(2);
        name.replace("&amp;", "&").replace("&apos;", "'").replace("&quot;", "\"");
        out.counts[name] += m.captured(1).toInt();
    }
    if (out.counts.isEmpty()) {
        error = "empty deck " + path;
        return false;
    }
    return true;
}

struct Options
{
    QStringList decks;
    QString cards;
    quint64 seed = 1;
    int turns = 8;
    QString policy = "normal";
    QString transcripts;
};

struct Result
{
    QString error; ///< empty: the game completed
    QString invariant;
    QString bundleDir;
    int turnsPlayed = 0;
    int spellsCast = 0;
    int manaTaps = 0;
    int manaFailures = 0;
    int attacks = 0;
};

const char *kPhaseNames[] = {"untap",   "upkeep",         "draw",   "main1", "begin_combat", "declare_attackers",
                             "declare_blockers", "combat_damage", "end_combat", "main2", "end"};

/// One simulated game. Everything the bot does is a GameCommand sent through Server_Player::processGameCommand.
class Sim
{
public:
    explicit Sim(const Options &_opt) : opt(_opt), seededRng(_opt.seed)
    {
    }

    ~Sim()
    {
        delete game;
        for (auto *ui : uis) {
            delete ui;
        }
        rng = nullptr;
    }

    Result run()
    {
        rng = &seededRng;
        try {
            runGame();
        } catch (const std::exception &e) {
            fail("hang/crash", QString("exception: ") + e.what());
        }
        result.turnsPlayed = turnsDone;
        if (!result.error.isEmpty()) {
            writeBundle();
        }
        return result;
    }

private:
    struct Violation
    {
        QString what;
    };

    Options opt;
    SeededRng seededRng;
    Result result;
    ScriptedServer server;
    Server_Room room{0, 0, "", "", "", "", false, "", {}, &server};
    ServerInfo_User users[SEATS];
    QuietUserInterface *uis[SEATS] = {};
    Server_Game *game = nullptr;
    Server_Player *players[SEATS] = {};
    DeckFile decks[SEATS];
    int initialCards[SEATS] = {};
    QMap<QString, CardFacts> facts;
    QStringList commandLog;
    QStringList notes;
    int turnActions = 0;
    int phaseActions = 0;
    int turnsDone = 0;
    bool failed = false;
    Response::ResponseCode lastCode = Response::RespOk;
    ResponseContainer *lastRc = nullptr;

    // ----- failure plumbing ----------------------------------------------------------------------------------------

    bool fail(const QString &invariant, const QString &detail)
    {
        if (!failed) {
            failed = true;
            result.invariant = invariant;
            result.error = invariant + ": " + detail;
        }
        return false;
    }

    QString repro() const
    {
        QStringList parts = {"sim_runner", "--decks"};
        for (const DeckFile &d : decks) {
            parts << d.path;
        }
        parts << "--cards" << opt.cards << "--seed" << QString::number(opt.seed) << "--turns"
              << QString::number(opt.turns) << "--policy" << opt.policy;
        return parts.join(' ');
    }

    QString board() const
    {
        QStringList lines;
        for (int p = 0; p < SEATS; ++p) {
            if (!players[p]) {
                continue;
            }
            for (const char *z : {ZoneNames::TABLE, ZoneNames::HAND, ZoneNames::STACK, ZoneNames::GRAVE, ZoneNames::EXILE}) {
                Server_CardZone *zone = players[p]->getZones().value(z, nullptr);
                if (!zone) {
                    continue;
                }
                QStringList names;
                for (const Server_Card *card : zone->getCards()) {
                    names << QString("%1#%2%3").arg(card->getName()).arg(card->getId()).arg(card->getTapped() ? "(T)" : "");
                }
                if (!names.isEmpty()) {
                    lines << QString("  %1.%2: %3").arg(QChar('A' + p)).arg(z).arg(names.join(", "));
                }
            }
            lines << QString("  %1.life: %2%3").arg(QChar('A' + p)).arg(life(p)).arg(players[p]->getConceded() ? " (out)" : "");
        }
        return lines.join("\n");
    }

    /// Failure bundle: transcripts/<run-id>/{repro.txt, violation.txt, commands.txt, last30.txt, board.txt}.
    void writeBundle()
    {
        const QString base = opt.transcripts.isEmpty() ? QDir::temp().filePath("sim-transcripts") : opt.transcripts;
        const QString dir = QString("%1/seed%2-%3").arg(base).arg(opt.seed).arg(QFileInfo(decks[0].path).completeBaseName());
        QDir().mkpath(dir);
        auto write = [&](const QString &name, const QString &text) {
            QFile f(dir + "/" + name);
            if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
                f.write(text.toUtf8());
            }
        };
        write("repro.txt", repro() + "\n");
        write("violation.txt", result.error + "\n\nboard at failure:\n" + board() + "\n");
        write("commands.txt", commandLog.join("\n") + "\n");
        write("last30.txt", commandLog.mid(qMax(0, int(commandLog.size()) - 30)).join("\n") + "\n");
        result.bundleDir = dir;
    }

    // ----- sending -------------------------------------------------------------------------------------------------

    int life(int p) const
    {
        Server_Counter *c = players[p]->getCounters().value(Server_Player::LIFE_COUNTER_ID, nullptr);
        return c ? c->getCount() : 0;
    }

    static QString seatName(int p)
    {
        return QString(QChar('A' + p));
    }

    int seatOf(const Server_Player *p) const
    {
        for (int i = 0; i < SEATS; ++i) {
            if (players[i] == p) {
                return i;
            }
        }
        return -1;
    }

    Server_CardZone *zone(int seat, const char *name) const
    {
        return players[seat]->getZones().value(name, nullptr); // null once the player has conceded
    }

    /// Sends one command as @p seat. The response container of the last call stays readable until the next send.
    Response::ResponseCode send(int seat, const GameCommand &command, const QString &note = QString())
    {
        ++turnActions;
        ++phaseActions;
        if (phaseActions > PHASE_BUDGET) {
            fail("1 hang", QString("more than %1 actions in one phase").arg(PHASE_BUDGET));
        }
        if (turnActions > TURN_BUDGET) {
            fail("1 hang", QString("more than %1 actions in one turn").arg(TURN_BUDGET));
        }
        delete lastRc;
        lastRc = new ResponseContainer(0);
        GameEventStorage ges;
        lastCode = players[seat]->processGameCommand(command, *lastRc, ges);
        ges.sendToGame(game);
        commandLog << QString("[t%1 %2 %3] %4 %5 -> code %6")
                          .arg(turnsDone)
                          .arg(seatName(game->getActivePlayer() >= 0 ? game->getActivePlayer() : 0))
                          .arg(game->getActivePhase() >= 0 && game->getActivePhase() <= 10 ? kPhaseNames[game->getActivePhase()] : "?")
                          .arg(seatName(seat), QString::fromStdString(command.ShortDebugString()) + (note.isEmpty() ? "" : "  # " + note))
                          .arg(int(lastCode));
        if (qEnvironmentVariableIsSet("SIM_TRACE")) {
            std::cerr << commandLog.last().toStdString() << std::endl;
        }
        checkInvariants(false);
        return lastCode;
    }

    void newPhase(int phase)
    {
        phaseActions = 0;
        GameCommand c;
        c.MutableExtension(Command_SetActivePhase::ext)->set_phase(phase);
        send(game->getActivePlayer(), c, "phase");
        checkInvariants(true); // reconnect parity once per phase
    }

    // ----- game setup ----------------------------------------------------------------------------------------------

    QString loadScripts()
    {
        QSet<QString> names;
        for (const DeckFile &d : decks) {
            for (const QString &n : d.counts.keys()) {
                names.insert(n);
            }
        }
        for (const QString &name : names) {
            const QString file = scriptFile(name);
            const QString text = readFile(opt.cards + "/" + file);
            if (text.isEmpty()) {
                return "no script " + file + " in " + opt.cards;
            }
            server.library.addScript(file, text);
            facts[name] = parseFacts(name, text);
        }
        return {};
    }

    bool startGame()
    {
        for (int i = 0; i < SEATS; ++i) {
            users[i].set_name(std::string(1, char('A' + i)));
            users[i].set_user_level(ServerInfo_User::IsRegistered);
            uis[i] = new QuietUserInterface(&server, users[i]);
        }
        GameConfig config{.creatorInfo = users[0],
                          .gameId = 1,
                          .description = QString(),
                          .password = QString(),
                          .maxPlayers = SEATS,
                          .gameTypes = QList<int>(),
                          .onlyBuddies = false,
                          .onlyRegistered = false,
                          .spectatorsAllowed = false,
                          .spectatorsNeedPassword = false,
                          .spectatorsCanTalk = false,
                          .spectatorsSeeEverything = false,
                          .startingLifeTotal = 40,
                          .shareDecklistsOnLoad = false,
                          .shufflePlayers = false,
                          .commanderRules = false,
                          .automateCardEffects = true};
        ResponseContainer rc{0};
        game = new Server_Game(config, &room);
        for (auto *ui : uis) {
            game->addPlayer(ui, rc, GameRoleInfo{}, false);
        }
        const auto all = game->getPlayers();
        for (int i = 0; i < SEATS; ++i) {
            players[i] = qobject_cast<Server_Player *>(all.value(i));
            if (!players[i]) {
                return fail("setup", "could not seat the players");
            }
        }
        for (int i = 0; i < SEATS; ++i) {
            GameCommand select;
            select.MutableExtension(Command_DeckSelect::ext)->set_deck(decks[i].text.toStdString());
            if (send(i, select, "deck select") != Response::RespOk) {
                return fail("setup", QString("Command_DeckSelect refused for seat %1 (code %2)").arg(seatName(i)).arg(int(lastCode)));
            }
        }
        for (int i = 0; i < SEATS; ++i) {
            GameCommand ready;
            ready.MutableExtension(Command_ReadyStart::ext)->set_ready(true);
            if (send(i, ready, "ready") != Response::RespOk) {
                return fail("setup", "Command_ReadyStart refused");
            }
        }
        // The server queues the start on the event loop; there is none here, so run what that slot would run.
        QMetaObject::invokeMethod(game, "doStartGameIfReady", Qt::DirectConnection, Q_ARG(bool, false));
        if (!game->getGameStarted()) {
            return fail("setup", "the game did not start");
        }
        for (int i = 0; i < SEATS; ++i) {
            int n = 0;
            for (Server_CardZone *z : players[i]->getZones()) {
                n += int(z->getCards().size());
            }
            initialCards[i] = n;
            if (n != decks[i].size()) {
                return fail("2 card conservation", QString("seat %1 has %2 cards at start, deck has %3").arg(seatName(i)).arg(n).arg(decks[i].size()));
            }
        }
        // Randomise libraries from the seed, then deal seven.
        for (int i = 0; i < SEATS; ++i) {
            GameCommand shuffle;
            shuffle.MutableExtension(Command_Shuffle::ext)->set_zone_name(ZoneNames::DECK);
            send(i, shuffle, "shuffle");
        }
        for (int i = 0; i < SEATS; ++i) {
            if (zone(i, ZoneNames::HAND)->getCards().isEmpty()) {
                GameCommand draw;
                draw.MutableExtension(Command_DrawCards::ext)->set_number(7);
                send(i, draw, "opening hand");
            }
        }
        if (game->getActivePlayer() < 0) {
            GameCommand next;
            next.MutableExtension(Command_NextTurn::ext);
            send(0, next, "first turn");
        }
        return !failed;
    }

    void runGame()
    {
        for (int i = 0; i < SEATS; ++i) {
            QString err;
            if (i >= opt.decks.size() || !loadDeck(opt.decks[i], decks[i], err)) {
                fail("setup", err.isEmpty() ? "need four decks" : err);
                return;
            }
        }
        if (const QString err = loadScripts(); !err.isEmpty()) {
            fail("setup", err);
            return;
        }
        if (!startGame()) {
            return;
        }
        const int total = opt.turns * SEATS;
        for (int t = 0; t < total && !failed; ++t) {
            if (aliveCount() < 2 || !game->getGameStarted()) {
                break;
            }
            playTurn(t);
            ++turnsDone;
        }
        if (!failed) {
            checkInvariants(true);
        }
    }

    /// A seat that has not conceded (a conceded player's zones are gone, so it cannot view a snapshot).
    int viewerSeat() const
    {
        for (int i = 0; i < SEATS; ++i) {
            if (!players[i]->getConceded()) {
                return i;
            }
        }
        return 0;
    }

    int aliveCount() const
    {
        int n = 0;
        for (int i = 0; i < SEATS; ++i) {
            n += players[i] && !players[i]->getConceded() ? 1 : 0;
        }
        return n;
    }

    // ----- the bot -------------------------------------------------------------------------------------------------

    void playTurn(int turnIndex)
    {
        turnActions = 0;
        const int me = game->getActivePlayer();
        if (me < 0 || me >= SEATS || players[me]->getConceded()) {
            passTurn();
            return;
        }
        newPhase(0);
        // Untap by hand (the server does not untap for a client), then draw; the very first turn skips the draw.
        for (Server_Card *card : zone(me, ZoneNames::TABLE)->getCards()) {
            if (card->getTapped()) {
                GameCommand c;
                auto *cmd = c.MutableExtension(Command_SetCardAttr::ext);
                cmd->set_zone(ZoneNames::TABLE);
                cmd->set_card_id(card->getId());
                cmd->set_attribute(AttrTapped);
                cmd->set_attr_value("0");
                send(me, c, "untap " + card->getName());
            }
        }
        newPhase(2);
        if (turnIndex > 0) {
            GameCommand draw;
            draw.MutableExtension(Command_DrawCards::ext)->set_number(1);
            send(me, draw, "draw step");
        }
        answerPrompts();
        newPhase(MAIN1);
        mainPhase(me);
        if (failed) {
            return;
        }
        combat(me);
        if (failed || players[me]->getConceded()) {
            checkEliminations();
            passTurn();
            return;
        }
        newPhase(MAIN2);
        mainPhase(me);
        newPhase(END_STEP);
        discardToSeven(me);
        checkEliminations();
        passTurn();
    }

    void passTurn()
    {
        if (aliveCount() < 2 || !game->getGameStarted()) {
            return; // game over: nobody left to pass the turn to
        }
        const int from = game->getActivePlayer() >= 0 ? game->getActivePlayer() : 0;
        GameCommand next;
        next.MutableExtension(Command_NextTurn::ext);
        send(from, next, "pass turn");
        answerPrompts();
    }

    void checkEliminations()
    {
        for (int i = 0; i < SEATS; ++i) {
            if (!players[i]->getConceded() && life(i) <= 0) {
                GameCommand c;
                c.MutableExtension(Command_Concede::ext);
                send(i, c, "eliminated (life <= 0)");
            }
        }
    }

    void discardToSeven(int me)
    {
        Server_CardZone *hand = zone(me, ZoneNames::HAND);
        while (hand->getCards().size() > 7 && !failed) {
            GameCommand c;
            auto *cmd = c.MutableExtension(Command_MoveCard::ext);
            cmd->set_start_player_id(players[me]->getPlayerId());
            cmd->set_start_zone(ZoneNames::HAND);
            cmd->mutable_cards_to_move()->add_card()->set_card_id(hand->getCards().last()->getId());
            cmd->set_target_player_id(players[me]->getPlayerId());
            cmd->set_target_zone(ZoneNames::GRAVE);
            cmd->set_x(0);
            cmd->set_y(0);
            if (send(me, c, "discard to hand size") != Response::RespOk) {
                break;
            }
        }
    }

    /// Answers every open prompt with the first legal choice. Any seat can be the responder.
    QHash<int, int> modeRotation;

    void answerPrompts()
    {
        for (int guard = 0; guard < 20 && !failed; ++guard) {
            if (qEnvironmentVariableIsSet("SIM_TRACE")) std::cerr << "snap viewer " << viewerSeat() << std::endl;
            const Event_GameStateChanged snap = SimGameAccess::snapshot(game, players[viewerSeat()], true);
            if (qEnvironmentVariableIsSet("SIM_TRACE")) std::cerr << "snap ok" << std::endl;
            if (!snap.has_pending_prompt()) {
                return;
            }
            const ServerInfo_Prompt &prompt = snap.pending_prompt();
            const int responder = int(prompt.responder_player_id());
            int seat = -1;
            for (int i = 0; i < SEATS; ++i) {
                if (players[i]->getPlayerId() == responder) {
                    seat = i;
                }
            }
            if (seat < 0) {
                seat = 0;
            }
            // Try the first legal choice, then the other options one by one, then cancel.
            QList<GameCommand> attempts;
            const int optionCount = prompt.options_size();
            // A re-asked prompt for the same source rotates the starting option, so a mode with no legal target is not retried forever.
            const int rotate = modeRotation[int(prompt.source_card_id())]++;
            for (int k = 0; k < qMax(1, optionCount); ++k) {
                const int first = (k + rotate) % qMax(1, optionCount);
                GameCommand c;
                auto *cmd = c.MutableExtension(Command_PromptResponse::ext);
                cmd->set_prompt_id(prompt.prompt_id());
                switch (prompt.kind()) {
                    case ServerInfo_Prompt::DIVIDE:
                        for (int i = 0; i < optionCount; ++i) {
                            cmd->add_amount(i == first ? int(prompt.total()) : 0);
                        }
                        break;
                    case ServerInfo_Prompt::PICK_AMOUNTS: {
                        int left = int(prompt.min());
                        for (int i = 0; i < optionCount; ++i) {
                            const int give = i == first ? qMin(left, int(prompt.options(i).max())) : 0;
                            cmd->add_amount(give);
                            left -= give;
                        }
                        break;
                    }
                    case ServerInfo_Prompt::ORDER_CARDS:
                        for (int i = 0; i < optionCount; ++i) {
                            cmd->add_option(unsigned(i));
                        }
                        break;
                    default: {
                        const int want = qMax(int(prompt.min()), prompt.kind() == ServerInfo_Prompt::CONFIRM ? 1 : 0);
                        for (int i = 0; i < want && i < optionCount; ++i) {
                            cmd->add_option(unsigned((first + i) % optionCount));
                        }
                        break;
                    }
                }
                attempts << c;
            }
            GameCommand cancel;
            auto *cc = cancel.MutableExtension(Command_PromptResponse::ext);
            cc->set_prompt_id(prompt.prompt_id());
            cc->set_cancel(true);
            attempts << cancel;
            bool answered = false;
            for (const GameCommand &attempt : attempts) {
                if (send(seat, attempt, "prompt kind " + QString::number(int(prompt.kind()))) == Response::RespOk) {
                    answered = true;
                    break;
                }
                // A refused attempt can still close the prompt (no legal target for that mode): treat that as handled.
                const Event_GameStateChanged after = SimGameAccess::snapshot(game, players[viewerSeat()], true);
                if (!after.has_pending_prompt() || after.pending_prompt().prompt_id() != prompt.prompt_id()) {
                    answered = true;
                    break;
                }
            }
            if (!answered) {
                fail("1 hang", QString("prompt %1 (kind %2) cannot be answered by any legal choice").arg(prompt.prompt_id()).arg(int(prompt.kind())));
            }
        }
    }

    /// Mana sources the seat can tap right now, as (card id, ability index, letters it could add).
    struct Source
    {
        int id;
        QString produces; ///< "Any" or one letter
    };

    QList<Source> sourcesOf(int me) const
    {
        QList<Source> out;
        for (Server_Card *card : zone(me, ZoneNames::TABLE)->getCards()) {
            if (card->getTapped() || card->getFaceDown() || card->isOfferedTrigger()) {
                continue;
            }
            const CardFacts f = facts.value(card->getName());
            if (f.produces.isEmpty()) {
                continue;
            }
            if (f.isCreature && card->getSummoningSick()) {
                continue;
            }
            out.append({card->getId(), f.produces});
        }
        return out;
    }

    struct Plan
    {
        QList<Source> taps;
        QStringList letters; ///< what each tap adds, in order
    };

    /// Assigns sources to the cost: coloured symbols first (specific sources before "Any"), then generic.
    bool planMana(const CardFacts &f, QList<Source> sources, Plan &plan) const
    {
        for (const QChar sym : f.colored) {
            int pick = -1;
            for (int i = 0; i < sources.size() && pick < 0; ++i) {
                if (sources[i].produces == QString(sym)) {
                    pick = i;
                }
            }
            for (int i = 0; i < sources.size() && pick < 0; ++i) {
                if (sources[i].produces == "Any") {
                    pick = i;
                }
            }
            if (pick < 0) {
                return false;
            }
            plan.taps << sources[pick];
            plan.letters << QString(sym);
            sources.removeAt(pick);
        }
        if (sources.size() < f.generic) {
            return false;
        }
        for (int i = 0; i < f.generic; ++i) {
            plan.taps << sources[i];
            plan.letters << (sources[i].produces == "Any" ? QString("G") : sources[i].produces);
        }
        return true;
    }

    GameCommand moveCmd(int me, const char *from, const char *to, int cardId, const QString &face = {})
    {
        GameCommand c;
        auto *cmd = c.MutableExtension(Command_MoveCard::ext);
        cmd->set_start_player_id(players[me]->getPlayerId());
        cmd->set_start_zone(from);
        CardToMove *item = cmd->mutable_cards_to_move()->add_card();
        item->set_card_id(cardId);
        if (!face.isEmpty()) {
            item->set_active_face(face.toStdString());
        }
        cmd->set_target_player_id(players[me]->getPlayerId());
        cmd->set_target_zone(to);
        cmd->set_x(0);
        cmd->set_y(0);
        return c;
    }

    void mainPhase(int me)
    {
        // One land per turn, then cast what the mana allows, biggest first.
        bool landPlayed = false;
        for (int round = 0; round < 12 && !failed && !players[me]->getConceded(); ++round) {
            Server_Card *land = nullptr;
            Server_Card *spell = nullptr;
            for (Server_Card *card : zone(me, ZoneNames::HAND)->getCards()) {
                const CardFacts f = facts.value(card->getName());
                if (f.isLand) {
                    if (!land && !landPlayed) {
                        land = card;
                    }
                    continue;
                }
                if (!f.castable || !castableNow(me, card, f)) {
                    continue;
                }
                const bool sorcerySpeed = f.isCreature;
                (void)sorcerySpeed;
                if (!spell || f.cmc() > facts.value(spell->getName()).cmc()) {
                    spell = card;
                }
            }
            if (land) {
                landPlayed = true;
                if (send(me, moveCmd(me, ZoneNames::HAND, ZoneNames::TABLE, land->getId()), "play land " + land->getName()) !=
                    Response::RespOk) {
                    ++result.manaFailures;
                }
                continue;
            }
            if (!spell) {
                break;
            }
            if (!cast(me, spell)) {
                // Leave it in hand for good this turn: mark by moving on to the next-best card.
                skipped.insert(spell->getId());
            }
            answerPrompts();
        }
        skipped.clear();
    }

    QSet<int> skipped;

    bool castableNow(int me, Server_Card *card, const CardFacts &f)
    {
        if (skipped.contains(card->getId())) {
            return false;
        }
        Plan plan;
        return planMana(f, sourcesOf(me), plan);
    }

    bool cast(int me, Server_Card *card)
    {
        const QString name = card->getName();
        const CardFacts f = facts.value(name);
        const int cardId = card->getId();

        // Discovery: what does the server think of this card?
        GameCommand support;
        support.MutableExtension(Command_QueryCardSupport::ext)->set_card_name(name.toStdString());
        send(me, support, "query support " + name);
        if (auto *re = dynamic_cast<Response_CardSupport *>(lastRc->getResponseExtension())) {
            if (re->status() == Response_CardSupport::NO_SCRIPT) {
                return false;
            }
        }

        Plan plan;
        if (!planMana(f, sourcesOf(me), plan)) {
            return false;
        }
        if (send(me, moveCmd(me, ZoneNames::HAND, ZoneNames::STACK, cardId), "cast " + name) != Response::RespOk) {
            return false;
        }
        // Targets, if the spell has them.
        if (f.hasTargets) {
            GameCommand query;
            auto *q = query.MutableExtension(Command_QueryValidTargets::ext);
            q->set_card_id(cardId);
            q->set_zone(ZoneNames::STACK);
            send(me, query, "query targets " + name);
            const auto *re = dynamic_cast<Response_ValidTargets *>(lastRc->getResponseExtension());
            int targetPlayer = -1;
            int targetCard = -1;
            QString targetZone;
            if (re && re->status() == Response_ValidTargets::OK) {
                // First legal opponent player, else the first legal card, else the first legal player.
                for (int pid : re->legal_player_ids()) {
                    if (pid != players[me]->getPlayerId() && targetPlayer < 0) {
                        const int seat = seatByPlayerId(pid);
                        if (seat >= 0 && !players[seat]->getConceded()) {
                            targetPlayer = pid;
                        }
                    }
                }
                if (targetPlayer < 0 && re->legal_cards_size() > 0) {
                    targetPlayer = re->legal_cards(0).player_id();
                    targetCard = re->legal_cards(0).card_id();
                    targetZone = QString::fromStdString(re->legal_cards(0).zone());
                }
            }
            if (targetPlayer < 0) {
                send(me, moveCmd(me, ZoneNames::STACK, ZoneNames::HAND, cardId), "no legal target, take back " + name);
                return false;
            }
            GameCommand arrow;
            auto *a = arrow.MutableExtension(Command_CreateArrow::ext);
            a->set_start_player_id(players[me]->getPlayerId());
            a->set_start_zone(ZoneNames::STACK);
            a->set_start_card_id(cardId);
            a->set_target_player_id(targetPlayer);
            if (targetCard >= 0) {
                a->set_target_zone(targetZone.toStdString());
                a->set_target_card_id(targetCard);
            }
            a->mutable_arrow_color()->set_r(255);
            send(me, arrow, "arrow for " + name);
        }

        // Strict mana: tap each source with Command_TapForMana, then pay with Command_PayCost.
        ServerInfo_ManaPool payment;
        int tapped = 0;
        bool tapsOk = true;
        for (int i = 0; i < plan.taps.size(); ++i) {
            GameCommand tap;
            auto *t = tap.MutableExtension(Command_TapForMana::ext);
            t->set_card_id(plan.taps[i].id);
            t->set_ability_index(0);
            if (plan.taps[i].produces == "Any") {
                t->add_choice(plan.letters[i].toStdString());
            }
            ++result.manaTaps;
            if (send(me, tap, "tap for " + plan.letters[i]) != Response::RespOk) {
                tapsOk = false;
                ++result.manaFailures;
                notes << QString("MANA_REFUSED: %1 tap by %2").arg(int(lastCode)).arg(seatName(me));
                break;
            }
            ++tapped;
            const QString l = plan.letters[i];
            if (l == "W") payment.set_w(payment.w() + 1);
            else if (l == "U") payment.set_u(payment.u() + 1);
            else if (l == "B") payment.set_b(payment.b() + 1);
            else if (l == "R") payment.set_r(payment.r() + 1);
            else if (l == "G") payment.set_g(payment.g() + 1);
            else payment.set_c(payment.c() + 1);
        }
        bool paid = false;
        if (tapsOk) {
            GameCommand pay;
            auto *p = pay.MutableExtension(Command_PayCost::ext);
            p->set_card_id(cardId);
            *p->mutable_payment() = payment;
            paid = send(me, pay, "pay " + name) == Response::RespOk;
            if (paid) {
                const auto *re = dynamic_cast<Response_PayCost *>(lastRc->getResponseExtension());
                paid = re && re->paid();
                if (!paid) {
                    ++result.manaFailures;
                    notes << QString("PAY_NOT_PAID: %1 status %2").arg(name).arg(re ? int(re->status()) : -1);
                }
            }
        }
        if (!paid) {
            for (int i = 0; i < tapped; ++i) {
                GameCommand undo;
                undo.MutableExtension(Command_UndoMana::ext);
                send(me, undo, "undo mana");
            }
            send(me, moveCmd(me, ZoneNames::STACK, ZoneNames::HAND, cardId), "take back " + name);
            return false;
        }
        ++result.spellsCast;
        resolveStack();
        return true;
    }

    int seatByPlayerId(int pid) const
    {
        for (int i = 0; i < SEATS; ++i) {
            if (players[i]->getPlayerId() == pid) {
                return i;
            }
        }
        return -1;
    }

    /// Resolves the stack top-down: offered triggers and spells, each by the player whose card it is.
    void resolveStack()
    {
        for (int guard = 0; guard < 24 && !failed; ++guard) {
            answerPrompts();
            Server_Card *top = nullptr;
            int topSeat = -1;
            const Event_GameStateChanged snap = SimGameAccess::snapshot(game, players[viewerSeat()], true);
            if (snap.stack_order_size() > 0) {
                const StackEntry &e = snap.stack_order(snap.stack_order_size() - 1);
                topSeat = seatByPlayerId(e.player_id());
                if (topSeat >= 0 && zone(topSeat, ZoneNames::STACK)) {
                    top = zone(topSeat, ZoneNames::STACK)->getCard(e.card_id());
                }
            }
            if (!top) {
                // Fall back to any card left on any stack.
                for (int i = 0; i < SEATS && !top; ++i) {
                    if (!zone(i, ZoneNames::STACK)) {
                        continue;
                    }
                    const auto cards = zone(i, ZoneNames::STACK)->getCards();
                    if (!cards.isEmpty()) {
                        top = cards.last();
                        topSeat = i;
                    }
                }
            }
            if (!top) {
                return;
            }
            GameCommand resolve;
            resolve.MutableExtension(Command_ResolveCard::ext)->set_card_id(top->getId());
            const QString name = top->getName();
            if (send(topSeat, resolve, "resolve " + name) != Response::RespOk) {
                notes << QString("RESOLVE_REFUSED: %1 code %2").arg(name).arg(int(lastCode));
                return;
            }
        }
    }

    void combat(int me)
    {
        QList<int> opponents;
        for (int i = 1; i < SEATS; ++i) {
            const int s = (me + i) % SEATS;
            if (!players[s]->getConceded()) {
                opponents << s;
            }
        }
        if (opponents.isEmpty()) {
            return;
        }
        newPhase(DECLARE_ATTACKERS);
        int next = 0;
        QSet<int> attacked;
        for (Server_Card *card : zone(me, ZoneNames::TABLE)->getCards()) {
            const CardFacts f = facts.value(card->getName());
            if (!f.isCreature || card->getTapped() || card->getSummoningSick()) {
                continue;
            }
            const int defender = opponents[next++ % opponents.size()];
            GameCommand c;
            auto *cmd = c.MutableExtension(Command_DeclareAttacker::ext);
            cmd->set_card_id(card->getId());
            cmd->set_defender_player_id(players[defender]->getPlayerId());
            cmd->set_defender_card_id(-1);
            if (send(me, c, QString("attack %1 -> %2").arg(card->getName(), seatName(defender))) == Response::RespOk) {
                attacked.insert(defender);
                ++result.attacks;
            }
        }
        if (attacked.isEmpty()) {
            return;
        }
        GameCommand confirm;
        auto *cc = confirm.MutableExtension(Command_ConfirmCombat::ext);
        cc->set_step(Command_ConfirmCombat::ATTACKERS);
        cc->set_unconfirm(false);
        send(me, confirm, "confirm attackers");
        newPhase(DECLARE_BLOCKERS);
        for (int defender : attacked) {
            GameCommand blocks; // first legal choice: no blocks
            auto *bc = blocks.MutableExtension(Command_ConfirmCombat::ext);
            bc->set_step(Command_ConfirmCombat::BLOCKERS);
            bc->set_unconfirm(false);
            send(defender, blocks, "no blocks");
        }
        newPhase(COMBAT_DAMAGE);
        GameCommand damage;
        damage.MutableExtension(Command_DealCombatDamage::ext);
        send(me, damage, "combat damage");
        answerPrompts();
        resolveStack();
    }

    // ----- invariants ----------------------------------------------------------------------------------------------

    void checkInvariants(bool parity)
    {
        if (failed || !game || !game->getGameStarted()) {
            return;
        }
        static const bool trace = qEnvironmentVariableIsSet("SIM_TRACE");
        if (trace) std::cerr << "inv2" << std::endl;
        checkConservation();
        if (trace) std::cerr << "inv3" << std::endl;
        checkLifecycle();
        if (parity) {
            if (trace) std::cerr << "inv4" << std::endl;
            checkParity();
        }
    }

    static bool ephemeral(const Server_Card *card)
    {
        return card->getDestroyOnZoneChange() || card->isOfferedTrigger();
    }

    /// Invariant 2: every non-token card of an owner is in exactly one of that owner's zones, and the pointers agree.
    void checkConservation()
    {
        for (int i = 0; i < SEATS && !failed; ++i) {
            if (players[i]->getConceded()) {
                continue;
            }
            int count = 0;
            for (Server_CardZone *z : players[i]->getZones()) {
                for (Server_Card *card : z->getCards()) {
                    if (card->getZone() != z) {
                        fail("2 card conservation", QString("%1#%2 thinks it is in another zone than %3 of %4").arg(card->getName()).arg(card->getId()).arg(z->getName(), seatName(i)));
                        return;
                    }
                    if (z->getPlayer() != players[i]) {
                        fail("2 card conservation", QString("zone %1 of %2 belongs to another player").arg(z->getName(), seatName(i)));
                        return;
                    }
                    if (!ephemeral(card)) {
                        ++count;
                    }
                    if (Server_Card *parent = card->getParentCard()) {
                        if (!parent->getAttachedCards().contains(card) || !parent->getZone() ||
                            parent->getZone()->getName() != ZoneNames::TABLE) {
                            fail("2 pointer integrity", QString("%1#%2 has a dangling parent %3").arg(card->getName()).arg(card->getId(), 0).arg(parent->getName()));
                            return;
                        }
                    }
                    for (Server_Card *att : card->getAttachedCards()) {
                        if (att->getParentCard() != card) {
                            fail("2 pointer integrity", QString("%1 lists attached %2 that points elsewhere").arg(card->getName(), att->getName()));
                            return;
                        }
                    }
                }
            }
            if (count != initialCards[i]) {
                fail("2 card conservation", QString("seat %1 has %2 non-token cards, started with %3\n%4").arg(seatName(i)).arg(count).arg(initialCards[i]).arg(board()));
                return;
            }
        }
    }

    /// Invariant 3: nothing off the battlefield keeps battlefield-only state.
    void checkLifecycle()
    {
        for (int i = 0; i < SEATS && !failed; ++i) {
            if (players[i]->getConceded()) {
                continue;
            }
            for (Server_CardZone *z : players[i]->getZones()) {
                if (z->getName() == ZoneNames::TABLE) {
                    continue;
                }
                for (Server_Card *card : z->getCards()) {
                    if (ephemeral(card)) {
                        continue;
                    }
                    QStringList dirty;
                    if (card->getTapped()) dirty << "tapped";
                    if (card->getAttacking()) dirty << "attacking";
                    if (card->getSummoningSick()) dirty << "summoning sick";
                    if (card->getDamage() > 0) dirty << "damage";
                    for (int count : card->getCounters()) {
                        if (count > 0) {
                            dirty << "counters";
                            break;
                        }
                    }
                    if (!card->getChosenCards().isEmpty()) dirty << "chosen cards";
                    if (!card->getImprintedCards().isEmpty()) dirty << "imprinted cards";
                    if (!card->getCopyOf().isEmpty()) dirty << "copyOf";
                    if (!dirty.isEmpty()) {
                        fail("3 lifecycle hygiene", QString("%1#%2 in %3's %4 keeps: %5").arg(card->getName()).arg(card->getId()).arg(seatName(i), z->getName(), dirty.join(", ")));
                        return;
                    }
                }
            }
        }
    }

    /// Invariant 4: the reconnect snapshot each seat would get matches the live state and hides what it must.
    void checkParity()
    {
        QSet<int> livePlayers;
        for (int i = 0; i < SEATS; ++i) {
            livePlayers.insert(players[i]->getPlayerId());
        }
        for (int viewer = 0; viewer < SEATS && !failed; ++viewer) {
            if (players[viewer]->getConceded()) {
                continue;
            }
            const Event_GameStateChanged snap = SimGameAccess::snapshot(game, players[viewer], false);
            for (const ServerInfo_Player &sp : snap.player_list()) {
                const int seat = seatByPlayerId(sp.properties().player_id());
                if (seat < 0) {
                    continue;
                }
                for (const ServerInfo_Zone &sz : sp.zone_list()) {
                    const bool hidden = QString::fromStdString(sz.name()) == ZoneNames::HAND ||
                                        QString::fromStdString(sz.name()) == ZoneNames::DECK;
                    if (hidden && seat != viewer) {
                        for (const ServerInfo_Card &c : sz.card_list()) {
                            if (!c.name().empty() || !c.active_face().empty()) {
                                fail("4 snapshot privacy", QString("seat %1's snapshot shows '%2' in %3's %4").arg(seatName(viewer), QString::fromStdString(c.name()), seatName(seat), QString::fromStdString(sz.name())));
                                return;
                            }
                        }
                    }
                    if (QString::fromStdString(sz.name()) != ZoneNames::TABLE || players[seat]->getConceded()) {
                        continue;
                    }
                    for (const ServerInfo_Card &c : sz.card_list()) {
                        Server_Card *live = zone(seat, ZoneNames::TABLE)->getCard(c.id());
                        if (!live) {
                            fail("4 snapshot parity", QString("snapshot has card id %1 on %2's table that does not exist").arg(c.id()).arg(seatName(seat)));
                            return;
                        }
                        ServerInfo_Card expect;
                        live->getInfo(&expect);
                        if (c.tapped() != expect.tapped() || c.damage() != expect.damage() ||
                            c.counter_list_size() != expect.counter_list_size() || c.active_face() != expect.active_face() ||
                            c.copy_of() != expect.copy_of() || c.summoning_sick() != expect.summoning_sick() ||
                            c.eot_buffs() != expect.eot_buffs() || c.ability_token() != expect.ability_token() ||
                            c.ability_source_id() != expect.ability_source_id() || c.tapped() != live->getTapped() ||
                            c.damage() != live->getDamage()) {
                            fail("4 snapshot parity", QString("%1#%2 on %3's table differs between the snapshot and the live card").arg(live->getName()).arg(live->getId()).arg(seatName(seat)));
                            return;
                        }
                    }
                }
            }
            if (snap.has_pending_prompt() && !livePlayers.contains(snap.pending_prompt().responder_player_id())) {
                fail("4 snapshot parity", "pending prompt names a responder that is not a player");
                return;
            }
            for (const auto &attack : snap.combat().attack()) {
                if (!livePlayers.contains(attack.attacker_player_id()) || !livePlayers.contains(attack.defender_player_id())) {
                    fail("4 snapshot parity", "combat references a player that does not exist");
                    return;
                }
                const int seat = seatByPlayerId(attack.attacker_player_id());
                if (seat >= 0 && !players[seat]->getConceded() && zone(seat, ZoneNames::TABLE) && !zone(seat, ZoneNames::TABLE)->getCard(attack.attacker_card_id())) {
                    fail("4 snapshot parity", "combat names an attacker that is not on the battlefield");
                    return;
                }
            }
            for (const StackEntry &e : snap.stack_order()) {
                const int seat = seatByPlayerId(e.player_id());
                if (seat < 0 || !zone(seat, ZoneNames::STACK) || !zone(seat, ZoneNames::STACK)->getCard(e.card_id())) {
                    fail("4 snapshot parity", "stack order names a card that is not on a stack");
                    return;
                }
            }
        }
    }
};

// ----- suites ---------------------------------------------------------------------------------------------------------

QStringList tierADecks()
{
    QStringList out;
    for (const char *k : {"a", "b", "c", "d"}) {
        out << QString("%1/fixtures/decks/sim_pod_%2.cod").arg(g_sourceDir, k);
    }
    return out;
}

QStringList tierBDecks()
{
    QStringList out;
    for (const char *k : {"triggers", "counters", "impulse", "combat"}) {
        out << QString("%1/decks/pod_%2.cod").arg(g_sourceDir, k);
    }
    return out;
}

Result runPod(const QStringList &decks, const QString &cards, quint64 seed)
{
    Options opt;
    opt.decks = decks;
    opt.cards = cards;
    opt.seed = seed;
    opt.transcripts = g_transcripts;
    Sim sim(opt);
    return sim.run();
}

class PodTest : public ::testing::TestWithParam<quint64>
{
};

TEST_P(PodTest, TierASyntheticPod)
{
    const Result r = runPod(tierADecks(), g_sourceDir + "/fixtures/cardsfolder", GetParam());
    EXPECT_TRUE(r.error.isEmpty()) << r.error.toStdString() << "\nbundle: " << r.bundleDir.toStdString();
    EXPECT_GE(r.turnsPlayed, 2 * SEATS) << "the pod stopped early"; // a pod may end sooner by elimination
    EXPECT_GT(r.spellsCast, 0) << "the bot never cast a spell";
    EXPECT_EQ(r.manaFailures, 0) << "mana source failures";
    std::cout << "[  SIM     ] seed " << GetParam() << ": turns " << r.turnsPlayed << ", spells " << r.spellsCast
              << ", taps " << r.manaTaps << ", attacks " << r.attacks << std::endl;
}

TEST_P(PodTest, TierBRealCardPod)
{
    if (g_cards.isEmpty()) {
        if (qEnvironmentVariable("VERIFY_STRICT") == "1") {
            FAIL() << "no cards folder (FORGE_CARDSFOLDER or --cards); a skip is not a pass under VERIFY_STRICT=1";
        }
        GTEST_SKIP() << "FORGE_CARDSFOLDER not set";
    }
    const Result r = runPod(tierBDecks(), g_cards, GetParam());
    EXPECT_TRUE(r.error.isEmpty()) << r.error.toStdString() << "\nbundle: " << r.bundleDir.toStdString();
}

INSTANTIATE_TEST_SUITE_P(Seeds, PodTest, ::testing::Values(quint64(1), quint64(2), quint64(3)));

} // namespace

int main(int argc, char **argv)
{
    g_cards = qEnvironmentVariable("FORGE_CARDSFOLDER");
    Options cli;
    bool single = false;
    std::vector<char *> rest;
    for (int i = 0; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        auto next = [&]() { return i + 1 < argc ? QString::fromLocal8Bit(argv[++i]) : QString(); };
        if (arg == "--decks") {
            single = true;
            for (int k = 0; k < 4 && i + 1 < argc; ++k) {
                cli.decks << next();
            }
        } else if (arg == "--cards") {
            cli.cards = next();
            g_cards = cli.cards;
        } else if (arg == "--seed") {
            cli.seed = next().toULongLong();
        } else if (arg == "--turns") {
            cli.turns = next().toInt();
        } else if (arg == "--policy") {
            cli.policy = next();
        } else if (arg == "--transcripts") {
            g_transcripts = next();
        } else {
            rest.push_back(argv[i]);
        }
    }
    if (single) {
        if (cli.policy != "normal") {
            std::cerr << "only --policy normal is built so far" << std::endl;
            return 2;
        }
        cli.transcripts = g_transcripts;
        if (cli.cards.isEmpty()) {
            cli.cards = g_sourceDir + "/fixtures/cardsfolder";
        }
        Sim sim(cli);
        const Result r = sim.run();
        if (!r.error.isEmpty()) {
            std::cerr << "FAILED: " << r.error.toStdString() << "\nbundle: " << r.bundleDir.toStdString() << std::endl;
            return 1;
        }
        std::cout << "ok: turns " << r.turnsPlayed << ", spells " << r.spellsCast << ", taps " << r.manaTaps
                  << ", attacks " << r.attacks << std::endl;
        return 0;
    }
    int restCount = int(rest.size());
    ::testing::InitGoogleTest(&restCount, rest.data());
    return RUN_ALL_TESTS();
}
