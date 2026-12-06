/** @file scenario_runner.cpp
 *  @brief Plays data-driven scenario files (tests/scenarios/*.json) in-process against the real game code and the real
 *  Forge scripts. See tests/scenarios/README.md for the file format.
 *
 *  Usage: scenario_runner [--dir <scenarios>] [--cards <cardsfolder>] [--transcripts <dir>] [--gtest_filter=...]
 *  Without a cards folder (FORGE_CARDSFOLDER or --cards) every scenario is skipped; with VERIFY_STRICT=1 in the
 *  environment a missing cards folder is a failure instead, so verify.sh can never report a skip as a pass.
 *  @ingroup Tests
 */

#include "game/game_config.h"
#include "game/server_card.h"
#include "game/server_cardzone.h"
#include "game/server_game.h"
#include "game/server_counter.h"
#include "game/server_player.h"
#include "libcockatrice/server/dev/servatrice_in_memory_database_interface.h"
#include "server.h"
#include "server_abstractuserinterface.h"
#include "server_response_containers.h"
#include "server_room.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <iostream>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QSet>
#include <QString>
#include <QStringList>
#include <gtest/gtest.h>
#include <libcockatrice/deck_list/deck_list.h>
#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/protocol/pb/command_activate_ability.pb.h>
#include <libcockatrice/protocol/pb/command_confirm_combat.pb.h>
#include <libcockatrice/protocol/pb/command_deck_select.pb.h>
#include <libcockatrice/protocol/pb/command_declare_attacker.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/command_prompt_response.pb.h>
#include <libcockatrice/protocol/pb/command_resolve_card.pb.h>
#include <libcockatrice/protocol/pb/command_tap_for_mana.pb.h>
#include <libcockatrice/protocol/pb/command_set_card_attr.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/protocol/pb/event_prompt_request.pb.h>
#include <libcockatrice/protocol/pb/game_commands.pb.h>
#include <libcockatrice/protocol/pb/response.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_user.pb.h>
#include <libcockatrice/rng/rng_abstract.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/utility/game_role_info.h>
#include <libcockatrice/utility/zone_names.h>
#include <memory>

RNG_Abstract *rng = nullptr; // referenced by the server_remote library


namespace
{

QString g_dir = QFileInfo(__FILE__).absolutePath(); // the source directory; --dir overrides
QString g_cards;
QString g_transcripts;

class LowestRng : public RNG_Abstract
{
public:
    unsigned int rand(int min, int) override
    {
        return static_cast<unsigned int>(min);
    }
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

/// "Name#2" -> "Name"
QString baseName(const QString &ref)
{
    const int hash = ref.indexOf('#');
    return hash < 0 ? ref : ref.left(hash);
}

/// Forge's script path for a card name: "Lieutenant Hikaru Sulu" -> "l/lieutenant_hikaru_sulu.txt".
QString forgeFile(const QString &name)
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

QString readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

const char *zoneOf(const QString &name)
{
    static const QMap<QString, const char *> zones = {
        {"hand", ZoneNames::HAND},   {"battlefield", ZoneNames::TABLE}, {"table", ZoneNames::TABLE},
        {"stack", ZoneNames::STACK}, {"graveyard", ZoneNames::GRAVE},   {"exile", ZoneNames::EXILE},
        {"library", ZoneNames::DECK}};
    return zones.value(name, nullptr);
}

int phaseOf(const QString &name)
{
    static const QMap<QString, int> phases = {{"untap", 0},       {"upkeep", 1},          {"draw", 2},
                                              {"main1", 3},       {"begin_combat", 4},    {"declare_attackers", 5},
                                              {"declare_blockers", 6}, {"combat_damage", 7}, {"end_combat", 8},
                                              {"main2", 9},       {"end", 10}};
    return phases.value(name, -1);
}

/// One scenario run: a game with real scripts, a command driver and the assertions.
class ScenarioRun
{
public:
    explicit ScenarioRun(const QJsonObject &_scenario) : scenario(_scenario)
    {
    }

    ~ScenarioRun()
    {
        delete game;
        for (auto *ui : uis) {
            delete ui;
        }
        rng = nullptr;
    }

    /// Plays the scenario; returns an empty string on success, else the first failure. The transcript is in log.
    QString play()
    {
        rng = &testRng;
        trace("load");
        if (const QString err = loadScripts(); !err.isEmpty()) {
            return err;
        }
        trace("start");
        for (int i = 0; i < 2; ++i) {
            users[i].set_name(std::string(1, char('A' + i)));
            users[i].set_user_level(ServerInfo_User::IsRegistered);
            uis[i] = new QuietUserInterface(&server, users[i]);
        }
        if (const QString err = startGame(); !err.isEmpty()) {
            return err;
        }
        trace("setup");
        if (const QString err = setup(); !err.isEmpty()) {
            return err;
        }
        trace("steps");
        const QJsonArray steps = scenario["steps"].toArray();
        for (int i = 0; i < steps.size(); ++i) {
            const QString err = step(steps[i].toObject(), i + 1);
            if (!err.isEmpty()) {
                return QString("step %1 (%2): %3").arg(i + 1).arg(steps[i].toObject()["do"].toString(), err);
            }
        }
        return {};
    }

    QStringList log;

private:
    static void trace(const char *what)
    {
        if (qEnvironmentVariableIsSet("VERIFY_TRACE")) {
            std::cerr << "trace: " << what << std::endl;
        }
    }
    QJsonObject scenario;
    LowestRng testRng;
    ScriptedServer server;
    Server_Room room{0, 0, "", "", "", "", false, "", {}, &server};
    ServerInfo_User users[2];
    QuietUserInterface *uis[2] = {};
    Server_Game *game = nullptr;
    Server_Player *players[2] = {};
    ResponseContainer rc{0};
    QMap<QString, QPair<int, int>> refs; ///< "Name#2" -> (owner index, card id) as placed by setup, for the log only
    Event_PromptRequest lastPrompt;
    QString lastRefusal;
    Response::ResponseCode lastCode = Response::RespOk;

    // ----- loading -------------------------------------------------------------------------------------------------

    QString loadScripts()
    {
        QStringList names;
        QSet<QString> files;
        for (const QJsonValue &v : scenario["cards"].toArray()) {
            QString name;
            QString file;
            if (v.isObject()) {
                name = v.toObject()["name"].toString();
                file = v.toObject()["file"].toString();
            } else {
                name = v.toString();
            }
            if (file.isEmpty()) {
                file = forgeFile(name);
            }
            names << name;
            files.insert(file);
        }
        files.insert("f/forest.txt");
        for (const QString &file : files) {
            const QString text = readFile(g_cards + "/" + file);
            if (text.isEmpty()) {
                return "no Forge script " + file;
            }
            server.library.addScript(file, text);
        }
        for (const QJsonValue &v : scenario["tokens"].toArray()) {
            const QString text = readFile(g_cards + "/../tokenscripts/" + v.toString() + ".txt");
            if (text.isEmpty()) {
                return "no token script " + v.toString();
            }
            server.library.addTokenScript(v.toString(), text);
        }
        return {};
    }

    /// Every ref named in a player's setup is one card of that player's deck, on top of 40 Forests.
    std::string deckFor(const char *player) const
    {
        DeckList deck;
        const QJsonObject setup = scenario["setup"].toObject()[player].toObject();
        for (const QString &zone : setup.keys()) {
            for (const QJsonValue &v : setup[zone].toArray()) {
                deck.addCard(baseName(v.isObject() ? v.toObject()["name"].toString() : v.toString()), "main");
            }
        }
        for (int i = 0; i < 40; ++i) {
            deck.addCard("Forest", "main");
        }
        return deck.writeToString_Native().toStdString();
    }

    QString startGame()
    {
        GameConfig config{.creatorInfo = users[0],
                          .gameId = 1,
                          .description = QString(),
                          .password = QString(),
                          .maxPlayers = 2,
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
                          .automateCardEffects = scenario["automate"].toBool(true)};
        game = new Server_Game(config, &room);
        for (auto *ui : uis) {
            game->addPlayer(ui, rc, GameRoleInfo{}, false);
        }
        const auto all = game->getPlayers();
        for (int i = 0; i < 2; ++i) {
            players[i] = qobject_cast<Server_Player *>(all.value(i));
            if (!players[i]) {
                return "could not seat the players";
            }
            Command_DeckSelect cmd;
            cmd.set_deck(deckFor(i == 0 ? "A" : "B"));
            GameEventStorage ges;
            if (players[i]->cmdDeckSelect(cmd, rc, ges) != Response::RespOk) {
                return "deck select refused (a card in setup has no script?)";
            }
            players[i]->setReadyStart(true);
        }
        QMetaObject::invokeMethod(game, "doStartGameIfReady", Qt::DirectConnection, Q_ARG(bool, false));
        return game->getGameStarted() ? QString() : QString("the game did not start");
    }

    // ----- board access --------------------------------------------------------------------------------------------

    Server_Player *playerOf(const QString &who) const
    {
        return who == "B" ? players[1] : who == "A" ? players[0] : nullptr;
    }

    static Server_CardZone *zone(Server_Player *player, const char *name)
    {
        return player->getZones().value(name, nullptr);
    }

    /// Moves the first card called @p name from the library (or hand) into @p to at @p x, outside any command (setup
    /// may shortcut; steps may not).
    Server_Card *place(Server_Player *player, const QString &name, const char *to, int x = 0)
    {
        for (const char *from : {ZoneNames::DECK, ZoneNames::HAND}) {
            if (QString(from) == to) {
                continue;
            }
            const QList<Server_Card *> cards = zone(player, from)->getCards();
            for (int index = 0; index < cards.size(); ++index) {
                if (cards[index]->getName() != name) {
                    continue;
                }
                const QList<Server_Card *> before = zone(player, to)->getCards();
                CardToMove move;
                move.set_card_id(index); // hidden zones address a card by position
                GameEventStorage ges;
                player->moveCard(ges, zone(player, from), {&move}, zone(player, to), x, 0);
                for (Server_Card *card : zone(player, to)->getCards()) {
                    if (!before.contains(card)) {
                        return card;
                    }
                }
            }
        }
        return nullptr;
    }

    QString setup()
    {
        const QJsonObject setup = scenario["setup"].toObject();
        for (const QString &who : {QString("A"), QString("B")}) {
            Server_Player *player = playerOf(who);
            // Start from an empty hand: everything dealt goes back to the library.
            Server_CardZone *hand = zone(player, ZoneNames::HAND);
            QList<CardToMove> all(hand->getCards().size());
            QList<const CardToMove *> ptrs;
            for (int i = 0; i < all.size(); ++i) {
                all[i].set_card_id(i);
                ptrs.append(&all[i]);
            }
            GameEventStorage ges;
            if (!ptrs.isEmpty()) {
                player->moveCard(ges, hand, ptrs, zone(player, ZoneNames::DECK), 0, 0);
            }
            const QJsonObject mine = setup[who].toObject();
            for (const QString &key : {QString("hand"), QString("graveyard"), QString("exile"), QString("battlefield"),
                                       QString("stack")}) {
                for (const QJsonValue &v : mine[key].toArray()) {
                    const QString ref = v.isObject() ? v.toObject()["name"].toString() : v.toString();
                    Server_Card *card = place(player, baseName(ref), zoneOf(key));
                    if (!card) {
                        return "setup: no " + baseName(ref) + " in " + who + "'s library";
                    }
                    if (v.isObject() && v.toObject()["tapped"].toBool()) {
                        card->setTapped(true);
                    }
                    refs[who + ":" + ref] = {player == players[0] ? 0 : 1, card->getId()};
                }
            }
            // library_top[0] ends up on top: place the list from the back, each to position 0.
            const QJsonArray top = mine["library_top"].toArray();
            for (int i = top.size() - 1; i >= 0; --i) {
                Server_CardZone *deck = zone(player, ZoneNames::DECK);
                const QString name = baseName(top[i].toString());
                bool found = false;
                for (int j = 0; j < deck->getCards().size() && !found; ++j) {
                    if (deck->getCards()[j]->getName() == name) {
                        CardToMove move;
                        move.set_card_id(j);
                        GameEventStorage g2;
                        player->moveCard(g2, deck, {&move}, deck, 0, 0);
                        found = true;
                    }
                }
                if (!found) {
                    return "setup: no " + name + " for library_top";
                }
            }
        }
        if (setup["active"].toString() == "B") {
            game->setActivePlayer(players[1]->getPlayerId());
        }
        if (setup.contains("phase")) {
            const int phase = phaseOf(setup["phase"].toString());
            if (phase < 0) {
                return "setup: unknown phase " + setup["phase"].toString();
            }
            game->setActivePhase(phase);
        }
        return {};
    }

    /// Cards called @p ref's base name on @p owner's side (all of them when @p owner is empty), battlefield first.
    QList<Server_Card *> cardsNamed(const QString &ref, const QString &owner, const QString &zoneName = {}) const
    {
        QList<Server_Card *> out;
        const QString name = baseName(ref);
        for (int p = 0; p < 2; ++p) {
            if (!owner.isEmpty() && playerOf(owner) != players[p]) {
                continue;
            }
            for (const char *z : {ZoneNames::TABLE, ZoneNames::STACK, ZoneNames::HAND, ZoneNames::GRAVE,
                                  ZoneNames::EXILE, ZoneNames::DECK}) {
                if (!zoneName.isEmpty() && zoneOf(zoneName) != z) {
                    continue;
                }
                for (Server_Card *card : players[p]->getZones().value(z)->getCards()) {
                    if (card->getName() == name) {
                        out.append(card);
                    }
                }
            }
        }
        return out;
    }

    /// The card a step names: "#k" picks the k-th copy.
    Server_Card *find(const QJsonObject &s, const QString &key, const QString &by, const QString &zoneName = {}) const
    {
        const QString ref = s[key].toString();
        const int hash = ref.indexOf('#');
        const int nth = hash < 0 ? 0 : ref.mid(hash + 1).toInt() - 1;
        // In a hidden zone only the owner's own hand shows names; the owner key narrows the search.
        const QList<Server_Card *> cards = cardsNamed(ref, s["owner"].toString(by), zoneName);
        return nth >= 0 && nth < cards.size() ? cards[nth] : nullptr;
    }

    /// The stack's offered triggers as "owner:source".
    QStringList offerList() const
    {
        QStringList out;
        for (int p = 0; p < 2; ++p) {
            for (Server_Card *card : players[p]->getZones().value(ZoneNames::STACK)->getCards()) {
                if (card->isOfferedTrigger()) {
                    out << QString(QChar('A' + p)) + ":" + card->getName();
                }
            }
        }
        out.sort();
        return out;
    }

    QString board() const
    {
        QStringList lines;
        for (int p = 0; p < 2; ++p) {
            for (const char *z : {ZoneNames::TABLE, ZoneNames::HAND, ZoneNames::STACK, ZoneNames::GRAVE,
                                  ZoneNames::EXILE}) {
                QStringList names;
                for (const Server_Card *card : players[p]->getZones().value(z)->getCards()) {
                    names << card->getName() + (card->getTapped() ? "(T)" : "") +
                                 (card->isOfferedTrigger() ? "(offer)" : "");
                }
                if (!names.isEmpty()) {
                    lines << QString("  %1.%2: %3").arg(QChar('A' + p)).arg(z).arg(names.join(", "));
                }
            }
            lines << QString("  %1.life: %2").arg(QChar('A' + p)).arg(life(p));
        }
        return lines.join("\n");
    }

    int life(int p) const
    {
        return players[p]->getCounters().value(Server_Player::LIFE_COUNTER_ID)->getCount();
    }

    // ----- steps ---------------------------------------------------------------------------------------------------

    Response::ResponseCode send(Server_Player *player, const GameCommand &command)
    {
        GameEventStorage ges;
        lastCode = player->processGameCommand(command, rc, ges);
        ges.sendToGame(game);
        lastRefusal.clear();
        lastPrompt = {};
        for (const auto *item : ges.getGameEventList()) {
            const GameEvent &event = item->getGameEvent();
            if (event.HasExtension(Event_GameLogNotice::ext)) {
                const auto &notice = event.GetExtension(Event_GameLogNotice::ext);
                if (notice.notice_type() == Event_GameLogNotice::RESOLVE_REFUSED && lastRefusal.isEmpty()) {
                    lastRefusal = QString::fromStdString(notice.reason());
                }
            }
            if (event.HasExtension(Event_PromptRequest::ext) &&
                !item->getRecipients().testFlag(GameEventStorageItem::SendToOthers) && !lastPrompt.has_prompt()) {
                lastPrompt = event.GetExtension(Event_PromptRequest::ext);
            }
        }
        return lastCode;
    }

    QString step(const QJsonObject &s, int number)
    {
        const QString by = s["by"].toString("A");
        Server_Player *player = playerOf(by);
        if (!player) {
            return "unknown player " + by;
        }
        const QString verb = s["do"].toString();
        GameCommand command;
        if (verb == "set_attr") {
            Server_Card *card = find(s, "card", by, "battlefield");
            if (!card) {
                return "no card " + s["card"].toString() + " on the battlefield";
            }
            auto *cmd = command.MutableExtension(Command_SetCardAttr::ext);
            cmd->set_zone(ZoneNames::TABLE);
            cmd->set_card_id(card->getId());
            const QString attr = s["attr"].toString();
            cmd->set_attribute(attr == "tapped"        ? AttrTapped
                               : attr == "active_face" ? AttrActiveFace
                               : attr == "annotation"  ? AttrAnnotation
                                                       : AttrTapped);
            cmd->set_attr_value(s["value"].isBool() ? (s["value"].toBool() ? "1" : "0")
                                                    : s["value"].toString().toStdString());
        } else if (verb == "move") {
            const QString from = s["from"].toString();
            Server_Card *card = find(s, "card", by, from);
            if (!card || !zoneOf(from) || !zoneOf(s["to"].toString())) {
                return "no card " + s["card"].toString() + " in " + from;
            }
            auto *cmd = command.MutableExtension(Command_MoveCard::ext);
            cmd->set_start_player_id(player->getPlayerId());
            cmd->set_start_zone(zoneOf(from));
            CardToMove *item = cmd->mutable_cards_to_move()->add_card();
            item->set_card_id(card->getId());
            if (s.contains("face_down")) {
                item->set_face_down(s["face_down"].toBool());
            }
            if (s.contains("face")) {
                item->set_active_face(s["face"].toString().toStdString());
            }
            cmd->set_target_player_id(player->getPlayerId());
            cmd->set_target_zone(zoneOf(s["to"].toString()));
            cmd->set_x(s["x"].toInt(0));
            cmd->set_y(s["y"].toInt(0));
        } else if (verb == "declare_attacker") {
            Server_Card *card = find(s, "card", by, "battlefield");
            Server_Player *defender = playerOf(s["defender"].toObject()["player"].toString());
            if (!card || !defender) {
                return "no attacker or defender";
            }
            auto *cmd = command.MutableExtension(Command_DeclareAttacker::ext);
            cmd->set_card_id(card->getId());
            cmd->set_defender_player_id(defender->getPlayerId());
            cmd->set_defender_card_id(-1);
        } else if (verb == "confirm_combat") {
            auto *cmd = command.MutableExtension(Command_ConfirmCombat::ext);
            cmd->set_step(Command_ConfirmCombat::ATTACKERS);
            cmd->set_unconfirm(false);
        } else if (verb == "activate") {
            Server_Card *card = find(s, "card", by, "battlefield");
            if (!card) {
                return "no card " + s["card"].toString() + " on the battlefield";
            }
            auto *cmd = command.MutableExtension(Command_ActivateAbility::ext);
            cmd->set_card_id(card->getId());
            cmd->set_ability_index(s["index"].toInt(0));
        } else if (verb == "tap_for_mana") {
            Server_Card *card = find(s, "card", by, "battlefield");
            if (!card) {
                return "no card " + s["card"].toString() + " on the battlefield";
            }
            auto *cmd = command.MutableExtension(Command_TapForMana::ext);
            cmd->set_card_id(card->getId());
            cmd->set_ability_index(s["index"].toInt(0));
            for (const QJsonValue &v : s["choice"].toArray()) {
                cmd->add_choice(v.toString().toStdString());
            }
        } else if (verb == "resolve") {
            Server_Card *card = find(s, "card", by, "stack");
            if (!card) {
                return "no card " + s["card"].toString() + " on the stack";
            }
            command.MutableExtension(Command_ResolveCard::ext)->set_card_id(card->getId());
        } else if (verb == "resolve_offer") {
            Server_Card *offer = nullptr;
            for (Server_Card *card : cardsNamed(s["source"].toString(), s["owner"].toString(by), "stack")) {
                if (card->isOfferedTrigger()) {
                    offer = card;
                    break;
                }
            }
            if (!offer) {
                return "no offered trigger from " + s["source"].toString();
            }
            command.MutableExtension(Command_ResolveCard::ext)->set_card_id(offer->getId());
        } else if (verb == "answer_prompt") {
            if (!lastPrompt.has_prompt()) {
                return "no prompt is open";
            }
            auto *cmd = command.MutableExtension(Command_PromptResponse::ext);
            cmd->set_prompt_id(lastPrompt.prompt().prompt_id());
            cmd->set_cancel(s["cancel"].toBool(false));
            QSet<int> used;
            for (const QJsonValue &v : s["pick"].toArray()) {
                bool found = false;
                for (int i = 0; i < lastPrompt.prompt().options_size() && !found; ++i) {
                    const auto &option = lastPrompt.prompt().options(i);
                    const QString label = option.has_card() ? QString::fromStdString(option.card().name())
                                                            : QString::fromStdString(option.label());
                    if (!used.contains(i) && label == baseName(v.toString())) {
                        used.insert(i);
                        cmd->add_option(unsigned(i));
                        found = true;
                    }
                }
                if (!found) {
                    return "the prompt has no option " + v.toString();
                }
            }
            for (const QJsonValue &v : s["options"].toArray()) {
                cmd->add_option(unsigned(v.toInt()));
            }
        } else {
            return "unknown verb " + verb;
        }

        const Response::ResponseCode code = send(player, command);
        log << QString("step %1: %2 by %3 -> code %4%5%6")
                   .arg(number)
                   .arg(verb, by)
                   .arg(int(code))
                   .arg(lastRefusal.isEmpty() ? "" : " refused: " + lastRefusal)
                   .arg(lastPrompt.has_prompt() ? " prompt kind " + QString::number(lastPrompt.prompt().kind()) : "");
        log << board();
        const QStringList offers = offerList();
        if (!offers.isEmpty()) {
            log << "  offers: " + offers.join(", ");
        }
        return expect(s["expect"].toObject(), code);
    }

    // ----- assertions ----------------------------------------------------------------------------------------------

    QString expect(const QJsonObject &e, Response::ResponseCode code)
    {
        if (e.contains("refused")) {
            const QString want = e["refused"].toString();
            if (!lastRefusal.contains(want) || code == Response::RespOk) {
                return QString("expected a refusal containing '%1', got code %2 reason '%3'")
                    .arg(want)
                    .arg(int(code))
                    .arg(lastRefusal);
            }
        } else if (code != Response::RespOk) {
            return QString("command refused: code %1 %2").arg(int(code)).arg(lastRefusal);
        }
        const QJsonObject zonesExp = e["zones"].toObject();
        for (auto it = zonesExp.begin(); it != zonesExp.end(); ++it) {
            const QStringList parts = it.key().split('.');
            if (parts.size() != 2 || !playerOf(parts[0])) {
                return "bad zone key " + it.key();
            }
            QStringList want;
            for (const QJsonValue &v : it.value().toArray()) {
                want << baseName(v.toString());
            }
            QStringList have;
            bool top = parts[1] == "library_top";
            Server_CardZone *z = zone(playerOf(parts[0]), top ? ZoneNames::DECK : zoneOf(parts[1]));
            if (!z) {
                return "bad zone " + it.key();
            }
            for (const Server_Card *card : z->getCards()) {
                have << card->getName();
            }
            if (top) {
                have = have.mid(0, want.size());
            } else {
                have.sort();
                want.sort();
            }
            if (have != want) {
                return QString("zone %1 is [%2], expected [%3]").arg(it.key(), have.join(", "), want.join(", "));
            }
        }
        for (const QJsonValue &v : e["cards"].toArray()) {
            const QJsonObject c = v.toObject();
            Server_Card *card = find(c, "name", c["owner"].toString("A"), c["zone"].toString());
            if (!card) {
                return "no card " + c["name"].toString();
            }
            if (c.contains("tapped") && card->getTapped() != c["tapped"].toBool()) {
                return QString("%1 tapped is %2").arg(c["name"].toString()).arg(card->getTapped());
            }
            if (c.contains("face") && card->getActiveFace() != c["face"].toString()) {
                return QString("%1 face is '%2'").arg(c["name"].toString(), card->getActiveFace());
            }
            if (c.contains("zone_is") && card->getZone()->getName() != QString(zoneOf(c["zone_is"].toString()))) {
                return QString("%1 is in %2").arg(c["name"].toString(), card->getZone()->getName());
            }
            if (c.contains("counters")) {
                const QJsonObject counters = c["counters"].toObject();
                for (auto it = counters.begin(); it != counters.end(); ++it) {
                    if (card->getCounter(it.key().toInt()) != it.value().toInt()) {
                        return QString("%1 counter %2 is %3").arg(c["name"].toString(), it.key()).arg(card->getCounter(it.key().toInt()));
                    }
                }
            }
        }
        if (e.contains("offers")) {
            QStringList want;
            for (const QJsonValue &v : e["offers"].toArray()) {
                want << v.toObject()["owner"].toString("A") + ":" + v.toObject()["source"].toString();
            }
            want.sort();
            if (offerList() != want) {
                return QString("offers are [%1], expected [%2]").arg(offerList().join(", "), want.join(", "));
            }
        }
        if (e.contains("prompt")) {
            const QJsonObject p = e["prompt"].toObject();
            if (!lastPrompt.has_prompt()) {
                return "expected a prompt, none opened";
            }
            const auto &prompt = lastPrompt.prompt();
            static const QMap<QString, int> kinds = {{"CONFIRM", 0},   {"PICK_PLAYER", 1}, {"PICK_CARDS", 2},
                                                     {"PICK_MODE", 3}, {"PICK_TEXT", 4},   {"DIVIDE", 5},
                                                     {"ORDER_CARDS", 6}, {"UNLESS_PAY", 7}, {"PICK_AMOUNTS", 8}};
            if (p.contains("kind") && int(prompt.kind()) != kinds.value(p["kind"].toString(), -1)) {
                return QString("prompt kind is %1, expected %2").arg(int(prompt.kind())).arg(p["kind"].toString());
            }
            if (p.contains("min") && int(prompt.min()) != p["min"].toInt()) {
                return QString("prompt min is %1").arg(prompt.min());
            }
            if (p.contains("max") && int(prompt.max()) != p["max"].toInt()) {
                return QString("prompt max is %1").arg(prompt.max());
            }
        }
        const QJsonObject lifeExp = e["life"].toObject();
        for (auto it = lifeExp.begin(); it != lifeExp.end(); ++it) {
            const int p = it.key() == "B" ? 1 : 0;
            if (life(p) != it.value().toInt()) {
                return QString("%1's life is %2, expected %3").arg(it.key()).arg(life(p)).arg(it.value().toInt());
            }
        }
        return {};
    }
};

// ----- gtest wiring -----------------------------------------------------------------------------------------------

class ScenarioTest : public ::testing::Test
{
public:
    explicit ScenarioTest(QJsonObject _scenario, QString _file) : scenario(std::move(_scenario)), file(std::move(_file))
    {
    }

    void TestBody() override
    {
        if (g_cards.isEmpty()) {
            if (qEnvironmentVariable("VERIFY_STRICT") == "1") {
                FAIL() << "no cards folder (FORGE_CARDSFOLDER or --cards); a skip is not a pass under verify.sh";
            }
            GTEST_SKIP() << "FORGE_CARDSFOLDER not set";
        }
        ScenarioRun run(scenario);
        const QString error = run.play();
        const QString xfail = scenario["xfail"].toString();
        if (!error.isEmpty() && !g_transcripts.isEmpty()) {
            QDir().mkpath(g_transcripts);
            QFile out(g_transcripts + "/" + QFileInfo(file).completeBaseName() + "-" +
                      scenario["name"].toString() + ".txt");
            if (out.open(QIODevice::WriteOnly | QIODevice::Text)) {
                out.write((error + "\n" + run.log.join("\n") + "\n").toUtf8());
            }
        }
        if (!xfail.isEmpty()) {
            if (error.isEmpty()) {
                FAIL() << "expected to fail (" << xfail.toStdString() << ") but passes: remove \"xfail\" from "
                       << file.toStdString();
            }
            std::cout << "[  XFAIL   ] " << scenario["name"].toString().toStdString() << ": " << error.toStdString()
                      << "\n             waiting on: " << xfail.toStdString() << std::endl;
            return;
        }
        if (!error.isEmpty()) {
            ADD_FAILURE() << scenario["name"].toString().toStdString() << ": " << error.toStdString() << "\n"
                          << run.log.join("\n").toStdString();
        }
    }

private:
    QJsonObject scenario;
    QString file;
};

QString testName(const QString &name)
{
    QString out;
    for (const QChar c : name) {
        out += c.isLetterOrNumber() ? c : QChar('_');
    }
    return out;
}

void registerScenarios()
{
    QStringList files;
    QDirIterator it(g_dir, {"*.json"}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        files << it.next();
    }
    files.sort();
    for (const QString &path : files) {
        const QJsonDocument doc = QJsonDocument::fromJson(readFile(path).toUtf8());
        QJsonArray list = doc.isArray() ? doc.array() : QJsonArray{doc.object()};
        const QString suite = QDir(g_dir).relativeFilePath(path).replace('/', '_').chopped(5);
        for (const QJsonValue &v : list) {
            const QJsonObject scenario = v.toObject();
            if (scenario["name"].toString().isEmpty()) {
                continue;
            }
            const QString file = path;
            ::testing::RegisterTest(testName(suite).toUtf8().constData(),
                                    testName(scenario["name"].toString()).toUtf8().constData(), nullptr, nullptr,
                                    __FILE__, __LINE__,
                                    [scenario, file]() -> ::testing::Test * { return new ScenarioTest(scenario, file); });
        }
    }
}

} // namespace

int main(int argc, char **argv)
{
    g_cards = qEnvironmentVariable("FORGE_CARDSFOLDER");
    std::vector<char *> rest;
    for (int i = 0; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        auto value = [&](const char *flag) -> QString {
            return arg == flag && i + 1 < argc ? QString::fromLocal8Bit(argv[++i]) : QString();
        };
        if (arg == "--dir") {
            g_dir = value("--dir");
        } else if (arg == "--cards") {
            g_cards = value("--cards");
        } else if (arg == "--transcripts") {
            g_transcripts = value("--transcripts");
        } else {
            rest.push_back(argv[i]);
        }
    }
    int restCount = int(rest.size());
    ::testing::InitGoogleTest(&restCount, rest.data());
    registerScenarios();
    return RUN_ALL_TESTS();
}
