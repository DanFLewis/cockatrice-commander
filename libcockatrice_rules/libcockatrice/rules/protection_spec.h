#ifndef COCKATRICE_RULES_PROTECTION_SPEC_H
#define COCKATRICE_RULES_PROTECTION_SPEC_H

#include "valid_selector.h"

#include <QString>
#include <QStringList>

namespace rules
{

/**
 * KW-PROTECTION: one `Protection` keyword line, read as "protection from <quality>".
 *
 * Shapes: `Protection from black` (a colour word), `Protection from everything`, `Protection from each color`,
 * and `Protection:<ValidCard>[:<description>]` (`Protection:Artifact:artifacts`, `Protection:Card.Red`,
 * `Protection:Spell`). A line that is none of these is not present. The quality is read with ValidSelector, so a
 * quality the selector can't evaluate answers Unknown and the server leaves that case to the players.
 */
struct ProtectionSpec
{
    bool present = false;
    bool everything = false;  ///< protection from everything
    bool eachColor = false;   ///< protection from each color: any coloured source
    ValidSelector selector;   ///< the quality, for colour and ValidCard forms
    QString quality;          ///< the quality as written

    static ProtectionSpec parse(const QString &keyword);

    /// Whether protection from the quality applies to a source with these facts. Unknown when the selector or the
    /// source's facts can't answer.
    [[nodiscard]] Match matches(const CardFacts &source) const;

    /// Every Protection line among @p keywords, parsed.
    static QList<ProtectionSpec> allIn(const QStringList &keywords);
    /// Whether any of @p keywords is a Protection line.
    static bool anyIn(const QStringList &keywords);
};

} // namespace rules

#endif
