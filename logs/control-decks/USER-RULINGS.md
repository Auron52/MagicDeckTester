# USER rulings for the control-deck integration (verbatim; integrators must apply these)

- 2026-12-24, Wizards / Archmage of Echoes legend rule (Azami, Naban token copies): "Yeah, I think it's fine to just keep the card when you have a legend. I don't think there is any benefit to keeping the token in the deck."
  -> Wizards provider: on a legend-rule choice between the card and its Archmage token copy, keep the card (one-option prune, USER-agreed). No viewer prompt for that case.
  Clarification (same day): "Technically that should probably be a provider prune rather than a forced decision, though, since it is possible some other deck could have a reason to keep the token."
  -> The ENGINE keeps offering both (card / token) on a legend-rule choice. Only the Wizards deck's DecisionProvider restricts it to keeping the card. Other decks are unaffected.
