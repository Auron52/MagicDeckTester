#include "GenericDuel.h"
// Generic duel overrides (see GenericDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* GenericDuel::DuelName() const { return "GenericDuel"; }
