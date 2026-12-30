#!/usr/bin/env python3
"""Audit cards.json FIELDS against an authoritative Scryfall snapshot (workstream 2).

Extends the cost-only reality-diff (audit_card_costs.py) to every Scryfall-checkable field:
mana_cost, power/toughness, type line (types/subtypes/supertypes), keywords, AND the
verbatim oracle_text -- catching P/T fabrication, wrong types/keywords, and the
oracle-text drift/fabrication class (Irencrag Feat's invented "Add six {R}").

Design: the authoritative Scryfall data is a COMMITTED snapshot
(src/cards/data/scryfall_reference.json), fetched deliberately with --update where the
network is available. The default (offline) mode diffs cards.json against that snapshot --
fast, deterministic, network-free, CI-friendly. This beats live-fetching on every gate run
(slow and flaky). The engine never reads oracle_text (CardDatabase strips it), so this is
the ONLY thing reconciling the hand-authored text/fields against reality.

Usage:
    python scripts/audit_card_fields.py                 # offline diff vs the snapshot
    python scripts/audit_card_fields.py --update        # (network) refresh the snapshot
    python scripts/audit_card_fields.py --json           # machine-readable

Exit 1 if any HARD-field mismatch OR the snapshot is missing/incomplete (fails CLOSED --
an unfetched card is a pending item, never a silent pass). oracle_text divergence is
ADVISORY (prose normalisation is fuzzy) but always reported. Gate it via verify_deck.py.
"""
import argparse
import difflib
import json
import re
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CARDS = ROOT / "src/cards/data/cards.json"
REFERENCE = ROOT / "src/cards/data/scryfall_reference.json"
DIVERGENCES = ROOT / "src/cards/data/scryfall_divergences.json"

SUPERTYPES = {"Legendary", "Basic", "Snow", "World", "Ongoing", "Host", "Elite"}
ORACLE_SIMILARITY_MIN = 0.80   # below this, the oracle text is flagged (advisory)

# --- Systematic (non-per-card) divergences: stripped in-code, NOT allowlisted ---
# Scryfall reports these in `keywords`, but the engine intentionally does NOT tag
# them in cards.json's `keywords` field -- they are either ability words (italic,
# no inherent rules meaning) or keyword abilities modeled STRUCTURALLY via params /
# oracle logic (confirmed: these cards work in their adopted decks). Stripping them
# from the Scryfall side avoids false HARD mismatches while STILL catching a
# genuinely-missing combat/evasion keyword (flying, trample, deathtouch, lifelink,
# first strike, double strike, vigilance, reach, menace, hexproof, indestructible...).
MODELED_ELSEWHERE_KEYWORDS = {
    # Ability words -- never real keywords (CR 207.2c: italic, zero rules meaning; the
    # ability they label is what has to be modelled, and the tag would say nothing):
    "landfall", "ferocious", "spectacle", "rot fly", "constellation", "addendum", "domain",
    "kinship",  # Leaf-Crowned Elder's upkeep trigger is modeled structurally.
    "delve",    # Treasure Cruise / Dig Through Time: modelled by CardParams::delve (searched count, PayDelve).
    "revolt", "raid", "delirium", "threshold", "hellbent", "morbid",
    "converge",  # Bring to Light (Last Stand, 2026-12-24): an ability word; the colours spent are modelled by
                 # tutor_max_mv_is_converge (the searched colour-spend mask, StackEntry::converge).
    "10,000 needles",  # Jumbo Cactuar's ability word; the attack trigger is modeled separately.
    # Enrage (Apex Altisaur): ability word, same class as morbid/revolt above. Its ABILITY
    # ("whenever this creature is dealt damage, it fights...") is separately recorded as
    # provably inert in the card's oracle bracket note -- nothing in this sim deals damage
    # to our creatures, and the passive opponent never controls a creature to fight. This
    # strip is about the TAG being categorically wrong, NOT a sign-off on that ability.
    "enrage", "imprint", "council's dilemma",
    # Chroma (Primalcrux): an ability word (CR 207.2c); the CDA it labels is modelled by
    # CardParams::pt_equals_devotion_color.
    "chroma",
    # Keyword ACTIONS -- what an ability DOES, never an innate property of a permanent
    # (CR 701). `scry` and `surveil` are the same class and already sit in the bucket
    # below for historical reasons.
    #   fight  (CR 701.12) -- Apex Altisaur; both its fights are no-ops here, see above.
    #   double            -- World War Hulk chapter III "double its power and toughness",
    #                        which IS modelled, via the saga_ch3_double_pt_target param.
    # NB "double" is a DIFFERENT string from "double strike" (Scryfall spells that one out,
    # cf. Lyra Dawnbringer's "First strike"), so this cannot mask a missing evasion keyword.
    #   exert  (CR 701.38) -- Basri, Tomorrow's Champion, whose activated ability costs
    #                        "{W}, {T}, Exert Basri". Exert is a keyword ACTION performed as part
    #                        of a cost, so it is categorically not an innate property of the
    #                        permanent -- the same class as fight/scry above, and it belongs here
    #                        on principle rather than as a special case. It IS modelled, and
    #                        precisely: CardParams::tap_token_exerts -> Permanent::skip_next_untap,
    #                        honoured by GameEngine's untap step, priced by ManaPayment's greedy
    #                        decline (MTG_GREEDY_EXERT_TOKEN, default off) and compared rather than
    #                        pruned by Dominance. It also CANNOT become a Keyword enumerator even if
    #                        we wanted the tag: Card::m_keyword_mask is uint32_t and the enum is
    #                        already at 35 values, so a 36th would alias Deathtouch (see battle cry
    #                        and soulbond below, and docs/design/keyword-mask-overflow.md). Grants
    #                        no evasion and changes no combat legality, so stripping it cannot mask
    #                        a missing combat keyword.
    #                        Glorybringer's exert ("you may exert this creature as it attacks")
    #                        is the other card that carries it, and there it is NOT modelled: a
    #                        USER-approved deferral (2026-08-26, docs/design/analysis-Dragons.md),
    #                        recorded in the card's oracle bracket note, because never exerting is
    #                        the optimal line. Its old allowlist entry went stale once exert was
    #                        stripped here, so the bracket note is now the record.
    "fight", "double", "exert",
    # Keyword abilities this engine models via params / oracle logic, not a tag:
    # Scryfall also tags Forestcycling as landcycling and typecycling. The
    # cycling_search_subtype path models the whole ability, including its tutor.
    "cycling", "forestcycling", "landcycling", "typecycling", "evolve", "scry", "surveil", "cascade", "retrace", "replicate",
    # Mosswort Bridge: hideaway is modelled by CardParams::hideaway_count (PerformHideaway) + the HideawayPlay activation.
    "hideaway",
    # Walk's buyback cost, Mastery's first-draw miracle cost, and Part's awaken
    # alternative cost/counters are cast and resolution mechanics, not innate
    # battlefield keyword tags. Their CardParams paths are reviewed in the
    # Extra Turns analysis ledger.
    # Convoke is paid through the cast-cost and creature-tap paths, including
    # Sprout Swarm's optional buyback; it is not a permanent ability mask.
    "buyback", "convoke", "miracle", "awaken",
    "dredge", "mill",  # draw replacement and keyword action, modeled by the draw hook
    "flashback",  # flashback_cost is a graveyard cast cost; flashed spells exile on leaving the stack.
    "extort",  # Crypt Ghast: the `extort` param -> a cast trigger per instance (FireOnCastTriggers), not a keyword tag.
    "entwine",  # Tooth and Nail's {2} mode cost is modeled by tooth_and_nail.
    "affinity", "treasure",
    # Food: token-type keyword (like treasure) -- Oko's Food-making is modeled structurally
    # via his loyalty effects, not a keyword tag.
    "food",
    # Echo (echo_cost param, upkeep pay-or-sac decision) and Channel (channel_cost/
    # channel_damage, a from-hand discard-activated ability) are modeled STRUCTURALLY
    # via params, not as a keyword tag -- neither is a combat/evasion keyword, so
    # stripping them is safe (mirrors cycling/cascade). Goblins: Mogg War Marshal &
    # Stingscourger (echo), Twinshot Sniper (channel).
    "echo", "channel",
    # Demonstrate (Creative Technique): modeled structurally via the demonstrate param
    # (a cast-trigger stack entry), not a keyword tag -- mirrors cascade.
    "demonstrate",
    # Fading (Saproling Burst): modeled structurally via fading_counters -> Permanent::fade_counters
    # plus PerformUpkeepFading, not a keyword tag -- the engine's Keyword enum only carries keywords
    # it actually reads (the same reason devour is absent). Not a combat/evasion keyword, so
    # stripping it cannot mask a missing one.
    "fading",
    # Vanishing (Keldon Marauders): the same shape as fading -- modeled structurally via
    # vanishing_counters -> Permanent::time_counters plus PerformUpkeepVanishing, not a keyword tag.
    # Not a combat/evasion keyword, so stripping it cannot mask a missing one.
    "vanishing",
    # Ascend (Ocelot Pride): modeled structurally via the `ascend` param ->
    # Player::has_city_blessing, a per-player designation checked by RefreshCityBlessing,
    # not a keyword tag -- and not a combat/evasion keyword, so stripping it is safe.
    "ascend",
    # Battle cry (CR 702.92, Accorder Paladin / Hero of Bladehold): modeled structurally via
    # the `battle_cry_power` param -> ApplyBattleCry at declare-attackers, not a keyword tag.
    # Unlike every other entry here this one is NOT a free choice of idiom -- Card::m_keyword_mask
    # is uint32_t and the Keyword enum already holds 35 values, so a 36th enumerator would alias
    # Deathtouch (docs/design/keyword-mask-overflow.md). Not a combat/evasion keyword in the sense
    # this check protects (it grants no evasion and changes no combat legality, only power), so
    # stripping the tag cannot mask a missing one.
    "battle cry",
    # Annihilator N (CR 702.86, Emrakul, the Aeons Torn 6 / Ulamog, the Infinite Gyre 4): modeled
    # structurally via the `annihilator` param -> ApplyAnnihilator at declare attackers (both worlds),
    # not a keyword tag: the ability carries a NUMBER, which a tag cannot hold, and the Keyword enum only
    # carries keywords some code path reads. (The mask itself is uint64 with room since 2026-09-26 -- the
    # "32-bit, full" notes above are stale; that is not the reason here.) Annihilator grants no evasion and
    # changes no combat legality, so stripping the tag cannot mask a missing combat keyword.
    "annihilator",
    # Soulbond (CR 702.46b, Silverblade Paladin): modeled structurally via the `soulbond` param ->
    # two pairing triggers in the enter cascade + Permanent::paired_with, not a keyword tag. Same
    # hard constraint as battle cry above -- the Keyword enum is already over its 32-bit mask, so a
    # new enumerator would alias an existing keyword. Soulbond grants no evasion and changes no
    # combat legality by itself (its PAYLOAD is a separate param), so stripping the tag cannot mask
    # a missing combat keyword.
    "soulbond",
    # Partner (CR 702.124, Ardenn, Intrepid Archaeologist): a COMMANDER-format deck-construction
    # ability with no rules meaning in a 60-card game, so the engine has no Keyword enumerator for
    # it (KeywordFromString THROWS on an unmapped tag, and the enum is over its 32-bit mask anyway).
    # Not a combat/evasion keyword, so stripping it cannot mask a missing one.
    "partner",
    # Kicker (CR 702.33, Saproling Migration): modeled structurally via the `kicker_cost` param --
    # the kicked mode is a DB-synthesized "<name> (Kicked)" face whose cost is the base cost PLUS
    # the kicker (CR 601.2b), enumerated as a cast variant beside the unkicked one so the search
    # picks between them. Not a keyword tag; not a combat/evasion keyword, so stripping it cannot
    # mask a missing one.
    "kicker",
    # Morph / Megamorph (CR 702.37; Blistering Firecat, Hystrodon, Den Protector): modeled
    # structurally via the `morph_cost` / `megamorph_cost` params -- a face-down cast variant for
    # {3} (the DB-synthesized "<name> (Face-down)" vanilla 2/2) beside the hard cast, and a
    # turn-face-up special action. Not a combat/evasion keyword, so stripping it cannot mask one.
    "morph", "megamorph",
    # Storied (Kili the Resourceful): modeled structurally via the `storied_permanents` param ->
    # Player::has_enduring_story, a per-player one-way designation raised by RefreshStoriedLatch,
    # the same shape as ascend above. Not a keyword tag; grants no evasion and changes no combat
    # legality, so stripping it cannot mask a missing combat keyword.
    "storied",
    # Boast (CR 702.142, Usher of the Fallen): an ACTIVATED ability with two activation restrictions,
    # modeled structurally -- pay_token_cost (PermAbilityMode::PayToken) + activate_only_if_attacked_this_turn
    # + activate_once_each_turn, checked by PermAbilitySourceLive in both worlds. KeywordFromString THROWS on an
    # unmapped tag, and boast grants no evasion and changes no combat legality, so stripping it cannot mask a
    # missing combat keyword.
    "boast",
    # Emerge (CR 702.119, Decimator of the Provinces): modeled structurally via the `emerge_cost`
    # param -- an alternative-cost cast variant per sacrifice victim (bill = emerge cost reduced by
    # the victim's MV, generic only) beside the hard cast, the same shape as kicker / morph. Not a
    # keyword tag; grants no evasion and changes no combat legality, so stripping it cannot mask a
    # missing combat keyword.
    "emerge",
    # Rebound (CR 702.88, Consuming Vapors): modeled structurally via the `rebound` param -- a spell cast from
    # hand is exiled as it resolves (Player::suspended_cards, arriving at the next upkeep) and cast from there
    # for free by CastOffSuspend's rebound branch. KeywordFromString THROWS on an unmapped tag; rebound grants no
    # evasion and changes no combat legality, so stripping it cannot mask a missing combat keyword.
    "rebound",
}
# Supertypes the engine does NOT model because they are inert in goldfishing: the World rule
# never fires (one permanent). Legendary (legend rule), Snow (snow mana) and -- since 2026-10-15 --
# BASIC ARE modeled, so they stay HARD-checked and are deliberately absent here. Basic used to be
# listed with the note "Basic-ness is derived from the card name", but no such code ever existed,
# and it now has readers (IsBasicLandCard: Phylath's "for each basic land you control", every
# "search for a basic land card"): a basic land entry missing "supertypes": ["Basic"] -- Mountain and
# Island both were -- would be invisible to all of them.
IGNORED_SUPERTYPES = {"World"}


# ------------------------------------------------------------------ normalisation
def norm_cost(c):
    return (c or "").replace(" ", "").upper()


def norm_oracle(text, name):
    """Lower-case, collapse whitespace, and replace the card's own name (Scryfall uses the
    full name; cards.json may use 'this creature'/'~') so the diff is about SUBSTANCE."""
    t = (text or "").lower()
    if name:
        t = t.replace(name.lower(), "~")
    t = re.sub(r"\bthis (creature|permanent|card|land|spell|artifact|enchantment)\b", "~", t)
    t = re.sub(r"\s+", " ", t)
    return t.strip()


def parse_type_line(type_line):
    """'Legendary Creature — Human Monk' -> (supertypes, types, subtypes) as sorted lists.

    For modal double-faced cards Scryfall reports a combined 'Front // Back' type line;
    cards.json models the FRONT face (the DB synthesizes the back via mdfc_back_name), so
    compare only the front face (e.g. Branchloft Pathway 'Land // Land' -> 'Land')."""
    type_line = (type_line or "").split("//")[0].strip()
    left, _, right = type_line.partition("—")
    if "—" not in (type_line or "") and "-" in (type_line or "") and " - " in type_line:
        left, _, right = type_line.partition(" - ")
    lwords = left.split()
    supers = [w for w in lwords if w in SUPERTYPES]
    types = [w for w in lwords if w not in SUPERTYPES]
    subs = right.split()
    return sorted(supers), sorted(types), sorted(subs)


# ------------------------------------------------------------------ snapshot (network)
def do_update(cards, throttle):
    import audit_card_costs as acc   # reuse the throttled, 429-retrying fetch
    ref = {}
    if REFERENCE.exists():
        ref = json.loads(REFERENCE.read_text())
    errors = []
    for i, c in enumerate(cards):
        name = c.get("name")
        if not name:
            continue
        if name.endswith(" Token"):   # runtime-token definition, no Scryfall card
            continue
        # Alternate printed name (see audit_card_costs.py): fetch the ORACLE card, key it by the
        # entry's own name so the offline diff finds it.
        sf = acc.fetch(c.get("scryfall_name") or name)
        if "_error" in sf:
            errors.append((name, sf["_error"]))
            continue
        # Multi-faced card (modal DFC, e.g. Turntimber Symbiosis // Turntimber, Serpentine Wood):
        # the top-level object has no mana_cost/oracle_text -- they live on the faces. The local
        # entry models the FRONT face (the back is synthesized from mdfc_back_* params), so
        # snapshot the front face's fields; type_line keeps the combined "A // B" form only when
        # the top level provides nothing face-specific.
        # Select the face whose NAME matches the local entry: a deck may model the BACK face
        # (Kaldring, the Rimestaff is the back of Jorn, God of Winter), and hardcoding
        # card_faces[0] would snapshot Jorn's cost/types/PT under Kaldring's name. Face 0 stays
        # the fallback for split/aftermath cards named by the full "A // B".
        faces = sf.get("card_faces") or [{}]
        face = next((f for f in faces if f.get("name") == name), faces[0])
        ref[name] = {
            "mana_cost": sf.get("mana_cost") or face.get("mana_cost", ""),
            "cmc": sf.get("cmc"),
            "power": sf.get("power") or face.get("power"),
            "toughness": sf.get("toughness") or face.get("toughness"),
            "type_line": face.get("type_line") or sf.get("type_line", ""),
            "keywords": sorted(sf.get("keywords", [])),
            "oracle_text": sf.get("oracle_text") or face.get("oracle_text", ""),
        }
        print(f"  [{i + 1}/{len(cards)}] {name}", file=sys.stderr)
        time.sleep(throttle)
    REFERENCE.write_text(json.dumps(ref, indent=2, sort_keys=True, ensure_ascii=False) + "\n")
    print(f"\nSnapshot written: {REFERENCE.relative_to(ROOT)}  ({len(ref)} cards)")
    if errors:
        print(f"NOT FETCHED ({len(errors)}):")
        for n, e in errors:
            print(f"  {n}: {e}")
        return 1
    return 0


# ------------------------------------------------------------------ offline diff
def as_int_str(v):
    return None if v is None else str(v).strip()


def pt_component_mismatch(a, b):
    """True if two P/T components differ AND neither is a CDA placeholder ('*').
    Adeline's power is '*' (a characteristic-defining ability computed at runtime),
    so cards.json's numeric base is a modeling placeholder, not a real mismatch --
    but we still catch a genuinely-wrong toughness on such a card (component-wise)."""
    if a is None and b is None:
        return False
    if (a and "*" in a) or (b and "*" in b):
        return False
    return a != b


def diff_card(local, ref, allow):
    """Compare one card to its snapshot. Returns (hard, allowlisted, oracle_advisory):
       hard        = ["<field> <detail>", ...]   -- real, un-allowlisted mismatches
       allowlisted = [(field, detail, reason), ...] -- intentional per-card divergences
       oracle_advisory = str|None."""
    name = local.get("name")
    findings = []  # (field, detail)

    lc, rc = norm_cost(local.get("mana_cost")), norm_cost(ref.get("mana_cost"))
    if lc != rc:
        findings.append(("mana_cost", f"local={local.get('mana_cost')!r} scryfall={ref.get('mana_cost')!r}"))

    lp, rp = as_int_str(local.get("power")), as_int_str(ref.get("power"))
    lt, rt = as_int_str(local.get("toughness")), as_int_str(ref.get("toughness"))
    if pt_component_mismatch(lp, rp) or pt_component_mismatch(lt, rt):
        findings.append(("P/T", f"local={lp}/{lt} scryfall={rp}/{rt}"))

    r_supers, r_types, r_subs = parse_type_line(ref.get("type_line", ""))
    r_supers = [s for s in r_supers if s not in IGNORED_SUPERTYPES]        # Basic/World inert
    l_types = sorted(local.get("types", []))
    l_subs = sorted(local.get("subtypes", []))
    l_supers = sorted(s for s in local.get("supertypes", []) if s not in IGNORED_SUPERTYPES)
    # The engine leaves a land's printed subtypes empty and derives them at runtime
    # (SpellEffects.h: "the land's printed m_subtypes is empty"), so land subtype
    # diffs are systematic, not per-card. Creature/other subtypes stay checked.
    is_land = "Land" in l_types
    if l_types != r_types:
        findings.append(("types", f"local={l_types} scryfall={r_types}"))
    if not is_land and l_subs != r_subs:
        findings.append(("subtypes", f"local={l_subs} scryfall={r_subs}"))
    if l_supers != r_supers:
        findings.append(("supertypes", f"local={l_supers} scryfall={r_supers}"))

    # Stripped on BOTH sides (2026-10-15): a card may carry one of these tags verbatim from Scryfall
    # (the engine accepts "Landfall" as an inert ability-word tag) or omit it, and neither is a
    # mismatch. Before, only the Scryfall side was stripped, so a verbatim paste read as a HARD
    # finding. No existing entry lists any of these words, so every prior verdict is unchanged.
    l_kw = sorted(k for k in (kw.lower() for kw in local.get("keywords", []))
                  if k not in MODELED_ELSEWHERE_KEYWORDS)
    r_kw = sorted(k for k in (kw.lower() for kw in ref.get("keywords", []))
                  if k not in MODELED_ELSEWHERE_KEYWORDS)
    if l_kw != r_kw:
        findings.append(("keywords", f"local={l_kw} scryfall={r_kw}"))

    # Split findings by the per-card allowlist.
    card_allow = allow.get(name, {})
    hard, allowlisted = [], []
    for field, detail in findings:
        reason = card_allow.get(field)
        if reason:
            allowlisted.append((field, detail, reason))
        else:
            hard.append(f"{field} {detail}")

    advisory = None
    # The ORACLE text names the oracle card ("Greymond, Avacyn's Stalwart"); a printed-name entry
    # (scryfall_name) names itself -- normalise the reference by the oracle name too.
    ro_text = ref.get("oracle_text") or ""
    if local.get("scryfall_name"):
        ro_text = ro_text.replace(local["scryfall_name"], name or "")
    lo, ro = norm_oracle(local.get("oracle_text"), name), norm_oracle(ro_text, name)
    if lo != ro:
        sim = difflib.SequenceMatcher(None, lo, ro).ratio()
        if sim < ORACLE_SIMILARITY_MIN:
            advisory = f"oracle_text diverges (similarity {sim:.2f}); scryfall={ref.get('oracle_text')!r}"
    return hard, allowlisted, advisory


def load_allowlist():
    """Per-card intentional divergences (card -> field -> reason). Missing file = {}."""
    if not DIVERGENCES.exists():
        return {}
    raw = json.loads(DIVERGENCES.read_text())
    return {k: v for k, v in raw.items() if not k.startswith("_")}  # drop _README


# "target creature you control" vs the bare "target creature". Adjacent words, so Gold Rush's
# "...+2/+2 for each Treasure you control" (a COUNT clause, not a target restriction) does not match.
OWN_TARGET_RE = re.compile(r"target creatures? you control", re.I)


def check_trick_target_scope(cards, ref):
    """Every solo_target_trick's `trick_own_target_only` must agree with its printed target clause.

    This is the ONLY thing tying that flag to reality. It is a param, not derived text, because the
    engine never reads oracle_text -- so nothing in the build would notice a card whose printed
    "target creature you control" was entered without the flag. That gap is not cosmetic: the
    no-own-target fallback in CollectActions then offers an opponent-target cast the real card
    cannot make, inventing a rider-only mode (a {G} cantrip + lifegain off an empty board) that
    OVERVALUES the card in every measurement it appears in. Oracle's Restoration shipped that way
    and cost a reference game a full turn before it was caught.

    Checked against the SNAPSHOT's text, not cards.json's, so hand-authored drift cannot hide it.
    -> [(name, detail)] hard mismatches.
    """
    out = []
    for c in cards:
        if not (c.get("parameters") or {}).get("solo_target_trick"):
            continue
        name = c.get("name")
        if name not in ref:
            continue                       # already reported as unfetched (fails closed)
        printed = OWN_TARGET_RE.search(ref[name].get("oracle_text") or "") is not None
        flagged = bool((c.get("parameters") or {}).get("trick_own_target_only"))
        if printed and not flagged:
            out.append((name, 'prints "target creature(s) you control" but '
                              'trick_own_target_only is not set -- the engine will offer an '
                              'ILLEGAL opponent-target cast for its rider'))
        elif flagged and not printed:
            out.append((name, 'trick_own_target_only is set but the printed text does not '
                              'restrict the target to creatures you control'))
    return out


def do_audit(cards, as_json):
    if not REFERENCE.exists():
        msg = (f"Scryfall snapshot missing: {REFERENCE.relative_to(ROOT)}. "
               f"Run `python scripts/audit_card_fields.py --update` where the network is available.")
        if as_json:
            print(json.dumps({"ok": False, "reason": "snapshot_missing"}))
        else:
            print("FAIL (fails closed): " + msg)
        return 1
    ref = json.loads(REFERENCE.read_text())
    allow = load_allowlist()
    mismatches, unfetched, advisories, allowed_all, checked = [], [], [], [], 0
    token_defs = []   # runtime-token definitions: no Scryfall paper card exists -> disclosed skip
    used_allow = set()  # (card, field) allowlist entries that actually fired
    for c in cards:
        name = c.get("name")
        if not name or not norm_cost(c.get("mana_cost")) and not c.get("types"):
            continue
        # Runtime-token definitions (e.g. "Treasure Token", created in play, never in a
        # decklist) have no Scryfall card under that name -- skip, but DISCLOSE (a silent
        # skip reads as "covered"). Mirrors audit_card_costs' token skip.
        if name.endswith(" Token"):
            token_defs.append(name)
            continue
        if name not in ref:
            unfetched.append(name)
            continue
        checked += 1
        hard, allowlisted, adv = diff_card(c, ref[name], allow)
        if hard:
            mismatches.append((name, hard))
        for field, detail, reason in allowlisted:
            allowed_all.append((name, field, detail, reason))
            used_allow.add((name, field))
        if adv:
            advisories.append((name, adv))

    # Stale allowlist entries: a card+field is allowlisted but no longer mismatches
    # (e.g. cards.json was fixed). Report so the ledger stays honest -- non-blocking.
    stale = [(n, f) for n, fields in allow.items() for f in fields if (n, f) not in used_allow]
    scope = check_trick_target_scope(cards, ref)

    if as_json:
        print(json.dumps({
            "ok": not mismatches and not unfetched and not scope,
            "checked": checked,
            "mismatches": [{"name": n, "issues": h} for n, h in mismatches],
            "trick_target_scope": [{"name": n, "detail": d} for n, d in scope],
            "unfetched": unfetched,
            "allowlisted": [{"name": n, "field": f, "detail": d, "reason": r}
                            for n, f, d, r in allowed_all],
            "stale_allowlist": [{"name": n, "field": f} for n, f in stale],
            "token_definitions_skipped": token_defs,
            "oracle_advisories": [{"name": n, "detail": a} for n, a in advisories],
        }, indent=2))
        return 1 if (mismatches or unfetched or scope) else 0

    print(f"Checked {checked} cards against the Scryfall snapshot.\n")
    if mismatches:
        print(f"HARD MISMATCHES ({len(mismatches)}):")
        for n, issues in mismatches:
            print(f"  {n}:")
            for i in issues:
                print(f"      {i}")
    else:
        print("All hard fields (cost, P/T, types, keywords) match the snapshot "
              "(after systematic + allowlisted divergences).")
    if scope:
        print(f"\nTRICK TARGET SCOPE ({len(scope)}) -- solo_target_trick target restriction "
              f"disagrees with the printed text:")
        for n, d in scope:
            print(f"  {n}: {d}")
    if allowed_all:
        print(f"\nALLOWLISTED DIVERGENCES ({len(allowed_all)}) -- intentional, "
              f"see {DIVERGENCES.relative_to(ROOT)}:")
        for n, f, d, r in allowed_all:
            print(f"  {n} [{f}]: {d}\n      reason: {r}")
    if stale:
        print(f"\nSTALE ALLOWLIST ({len(stale)}) -- entry no longer mismatches; "
              f"remove it from {DIVERGENCES.relative_to(ROOT)}:")
        for n, f in stale:
            print(f"  {n} [{f}]")
    if unfetched:
        print(f"\nUNFETCHED ({len(unfetched)}) -- not in the snapshot; run --update (fails closed):")
        for n in unfetched:
            print(f"  {n}")
    if token_defs:
        print(f"\nTOKEN DEFINITIONS SKIPPED ({len(token_defs)}) -- runtime tokens, no Scryfall "
              f"card by that name (fields reviewed by hand at authoring time):")
        for n in token_defs:
            print(f"  {n}")
    if advisories:
        print(f"\nORACLE-TEXT ADVISORIES ({len(advisories)}) -- verbatim divergence (fuzzy; verify):")
        for n, a in advisories:
            print(f"  {n}: {a}")
    return 1 if (mismatches or unfetched or scope) else 0


def main():
    ap = argparse.ArgumentParser(description="Audit cards.json fields vs an authoritative Scryfall snapshot.")
    ap.add_argument("--cards", default=str(CARDS))
    ap.add_argument("--update", action="store_true", help="(network) refresh the Scryfall snapshot")
    ap.add_argument("--throttle", type=float, default=0.25,
                    help="seconds between API calls (--update). Default 0.25s: Scryfall 429-throttles "
                         "a sustained 100ms burst partway through ~100 cards, so stay well under its limit.")
    ap.add_argument("--json", action="store_true")
    args = ap.parse_args()

    d = json.loads(Path(args.cards).read_text())
    cards = d if isinstance(d, list) else list(d.get("cards", d.values()))

    if args.update:
        return do_update(cards, args.throttle)
    return do_audit(cards, args.json)


if __name__ == "__main__":
    sys.exit(main())
