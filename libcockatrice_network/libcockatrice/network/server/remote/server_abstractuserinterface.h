#ifndef SERVER_ABSTRACTUSERINTERFACE
#define SERVER_ABSTRACTUSERINTERFACE

#include "serverinfo_user_container.h"

#include <QMap>
#include <QMutex>
#include <QMutexLocker>
#include <QPair>
#include <libcockatrice/protocol/pb/response.pb.h>
#include <libcockatrice/protocol/pb/server_message.pb.h>

class SessionEvent;
class GameEventContainer;
class RoomEvent;
class ResponseContainer;
class Server;
class Server_Game;
namespace google
{
namespace protobuf
{
class Message;
} // namespace protobuf
} // namespace google

/**
 * Client feature a session must advertise at login to create or enter a commander-rules game.
 * The desktop client does not advertise it and is therefore refused for those games.
 */
inline constexpr char COMMANDER_RULES_CLIENT_FEATURE[] = "commander_rules_v1";

class Server_AbstractUserInterface : public ServerInfo_User_Container
{
private:
    mutable QMutex gameListMutex;
    QMap<int, QPair<int, int>> games; // gameId -> (roomId, playerId)
protected:
    Server *server;

public:
    explicit Server_AbstractUserInterface(Server *_server) : server(_server)
    {
    }
    Server_AbstractUserInterface(Server *_server, const ServerInfo_User_Container &other)
        : ServerInfo_User_Container(other), server(_server)
    {
    }
    ~Server_AbstractUserInterface() override
    {
    }

    /**
     * @brief Whether the session advertised the named client feature at login.
     *
     * Interfaces that are not a directly connected client (for example users relayed over ISL)
     * report true; the connection that owns the real session applies its own gate.
     */
    [[nodiscard]] virtual bool hasClientFeature(const QString & /* feature */) const
    {
        return true;
    }

    /**
     * @brief Refuses a commander-rules create or join: queues a server message with the reason.
     * @return The response code to return (RespClientUpdateRequired).
     */
    static Response::ResponseCode refuseCommanderRulesClient(ResponseContainer &rc);

    virtual int getLastCommandTime() const = 0;
    virtual bool addSaidMessageSize(int size) = 0;

    void playerRemovedFromGame(Server_Game *game);
    void playerAddedToGame(int gameId, int roomId, int playerId);
    void joinPersistentGames(ResponseContainer &rc);
    virtual void onLogin(ResponseContainer &rc);

    QMap<int, QPair<int, int>> getGames() const
    {
        QMutexLocker locker(&gameListMutex);
        return games;
    }

    /**
     * @brief Looks up the room and player id of one game without copying the game list.
     *
     * @return True if the game is known; otherwise false and the outputs are untouched.
     */
    bool getGameInfo(int gameId, int &roomId, int &playerId) const;

    virtual void sendProtocolItem(const Response &item) = 0;
    virtual void sendProtocolItem(const SessionEvent &item) = 0;
    virtual void sendProtocolItem(const GameEventContainer &item) = 0;
    virtual void sendProtocolItem(const RoomEvent &item) = 0;
    void sendProtocolItemByType(ServerMessage::MessageType type, const ::google::protobuf::Message &item);

    static SessionEvent *prepareSessionEvent(const ::google::protobuf::Message &sessionEvent);
    void sendResponseContainer(const ResponseContainer &responseContainer, Response::ResponseCode responseCode);
};

#endif
