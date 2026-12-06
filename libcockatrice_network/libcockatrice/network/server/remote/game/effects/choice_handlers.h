#ifndef SERVER_EFFECTS_CHOICE_HANDLERS_H
#define SERVER_EFFECTS_CHOICE_HANDLERS_H

#include <memory>

class EffectHandler;

namespace effecthandlers
{
/// CHOICE-APIS (effects/peek_reveal_handler.cpp): PeekAndReveal.
std::shared_ptr<const EffectHandler> makePeekRevealHandler();
} // namespace effecthandlers

#endif
