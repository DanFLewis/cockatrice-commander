#ifndef SERVER_PROMPT_H
#define SERVER_PROMPT_H

#include <QList>
#include <QString>
#include <QStringList>

/// One choice in a prompt. @c key identifies it independent of its position, so an answer
/// recorded earlier is checked against what the live board offers when the resolve is planned
/// again.
struct PromptOption
{
    QString key;
    QString label;
    int playerId = -1;
    QString zoneName; ///< PickCards: the zone the card is in, on playerId's side
    int cardId = -1;  ///< PickCards: the card
};

/// A question the resolver needs answered before it can continue (docs/forge-rules.md, step 4).
struct PromptSpec
{
    enum Kind
    {
        Confirm = 0,
        PickPlayer = 1,
        PickCards = 2,
        PickMode = 3,
        OrderCards = 6, ///< answer lists every option once, in the order wanted
    } kind = Confirm;
    int responderId = -1; ///< who answers; -1 is the caster
    bool valid = false; ///< set by PromptCursor when the resolver stopped to ask this
    QString text;
    int min = 1;
    int max = 1;
    int step = 0; ///< how many questions were answered before this one
    QList<PromptOption> options;
};

/**
 * Feeds stored answers to the resolver. Planning asks the same questions in the same order every
 * time; an answer is accepted only if it still matches the freshly computed options, so a stale
 * answer (card moved, player left) refuses the resolve instead of acting on the wrong thing.
 */
class PromptCursor
{
public:
    explicit PromptCursor(QList<QStringList> storedAnswers = {}) : answers(std::move(storedAnswers))
    {
    }

    /// Returns true with the chosen option keys when @p spec was already answered. Otherwise
    /// returns false: either @ref needed is set (ask the player) or @ref refusal is (stale).
    bool ask(PromptSpec spec, QStringList &keys)
    {
        if (next < answers.size()) {
            const QStringList &stored = answers[next];
            QStringList seen;
            bool ok = stored.size() >= spec.min && stored.size() <= spec.max;
            for (const QString &key : stored) {
                bool found = false;
                for (const PromptOption &o : spec.options) {
                    found = found || o.key == key;
                }
                ok = ok && found && !seen.contains(key);
                seen.append(key);
            }
            if (!ok) {
                refusal = QStringLiteral("an earlier answer no longer fits the board; resolve it by hand");
                return false;
            }
            keys = stored;
            ++next;
            return true;
        }
        spec.valid = true;
        spec.step = next;
        needed = spec;
        return false;
    }

    PromptSpec needed;
    QString refusal;

private:
    QList<QStringList> answers;
    int next = 0;
};

/// A resolve waiting for its caster's answer. Nothing has changed on the board yet: every answer
/// re-plans the whole resolve, so cancel, timeout and leaving the game need no cleanup.
struct PendingResolve
{
    int promptId = 0;
    int casterId = -1;
    int cardId = -1;
    QString cardName;
    QString faceName;
    int responderId = -1;
    QList<QStringList> answers;
    PromptSpec spec;
    int deadline = 0; ///< Server_Game::secondsElapsed at which it times out
};

#endif
