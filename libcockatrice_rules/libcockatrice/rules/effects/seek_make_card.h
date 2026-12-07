#ifndef COCKATRICE_RULES_EFFECTS_SEEK_MAKE_CARD_H
#define COCKATRICE_RULES_EFFECTS_SEEK_MAKE_CARD_H

#include <QString>
#include <QStringList>

namespace rules
{

class EffectRegistry;

/// Seek and MakeCard: the support side. The resolve sides are game/effects/seek_handler.cpp and make_card_handler.cpp.
void registerSeekChecks(EffectRegistry &registry);
void registerMakeCardChecks(EffectRegistry &registry);

/// The zones (ZoneNames values) a MakeCard `Zone$` value may name in the automated shape, by Forge name; empty
/// otherwise.
QString makeCardZone(const QString &forgeZone);

} // namespace rules

#endif
