#!/usr/bin/env python3
"""
analyze_deck.py  —  Deterministic deck analysis tool

Handles the mechanical steps that don't require Claude:
  1. Parse the decklist (.txt plain text or .cod Cockatrice XML).
  2. Check card coverage: which cards are missing from the database,
     and which existing cards have known implementation gaps.
  3. (Optional) Rebuild the project.
  4. Run mtg-analyze and capture the JSON output.

The generate / review steps that require intelligence are handled by Claude
in the conversation, guided by .claude/skills/analyze-deck.md.

Usage:
    python scripts/analyze_deck.py <decklist> [options]

Options:
    --coverage-only    Report coverage and exit; do not build or analyze.
    --no-rebuild       Skip the cmake rebuild step.
    --games N          Number of simulation games (default: 500).
    --cards-json PATH  Path to card definitions (default: src/cards/data/cards.json).
"""

import argparse
import json
import os
import platform
import re
import subprocess
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

REPO_ROOT    = Path(__file__).parent.parent.resolve()
CARDS_JSON   = REPO_ROOT / "src" / "cards" / "data" / "cards.json"

# Memory caps: the ENGINE derives them from the machine's RAM since 2026-09-15 (src/core/
# MemBudget.h -- TT / line-cache / plan-cache bounds plus an RSS watchdog), so this driver no
# longer exports any. The 2026-09-06 lesson stands (a raw mtg-analyze path with NO caps OOM'd a
# 23 GB box at 23.3 GB anon); it is now closed inside the binary rather than per launcher. To
# give a machine a different budget set MTG_MEM_BUDGET_MB / MTG_RSS_CAP_GB in the environment;
# an explicit per-pool env var (an A/B arm, a probe) always wins over the derived default.
CUSTOM_DIR   = REPO_ROOT / "src" / "cards" / "custom"
BUILD_DIR    = REPO_ROOT / "build"
# Multi-config CMake generators (Visual Studio on Windows, Ninja Multi-Config in
# the Linux dev container) both place the binary under build/Release/; only the
# executable suffix differs by platform.
EXE_SUFFIX   = ".exe" if platform.system() == "Windows" else ""
# The BUILD targets stay Release: ./build.sh (below) and every multi-config generator put the
# binaries here, and build/PGO is produced by a separate route (scripts/build_pgo.sh, Linux only).
ANALYZER_REL = BUILD_DIR / "Release" / f"mtg-analyze{EXE_SUFFIX}"
MTG_REL      = BUILD_DIR / "Release" / f"mtg{EXE_SUFFIX}"   # goldfish binary (cost-diagnostic A/B)

# ...but what we RUN is PGO+LTO when it is fresh. USER 2026-10-08: "we should be using PGO+LTO for
# everything except maybe quick development cycles" / "it makes sense to have that on for all of
# those operations, since they are all generally long-running". A profile run IS one of those -- the
# card-score derivation is a many-core multi-minute-to-hours job on a deck like KittyEquipment -- and
# this driver was the one long runner still hardcoding build/Release while mullgen.sh, valueleaf.sh,
# deck_compare.py and the overnight tier all resolve through the harness.
#
# SAFE BY CONSTRUCTION, which is why it needs no A/B of its own: PGO/LTO change code layout,
# inlining and branch prediction only (no -ffast-math, no -march), so the analyzer computes the same
# profile -- measured byte-identical on the rollout and play digests. engine_bin() returns build/PGO
# only while its SRC_TREE stamp equals HEAD:src AND src/ is clean, so a development cycle silently
# gets Release with no build delay, and a stale PGO binary can never run against a different engine.
# MTG_PGO=0 pins Release; MTG_ANALYZE_BIN / MTG_BIN still override outright.
sys.path.insert(0, str(REPO_ROOT / "scripts"))
from engine_bin import engine_bin as _engine_bin, kind as _engine_kind   # noqa: E402


def AnalyzerBin():
    """mtg-analyze to RUN: build/PGO when fresh, else the Release build this script makes."""
    return Path(_engine_bin("mtg-analyze")) if ANALYZER_REL.exists() else ANALYZER_REL


def GoldfishBin():
    """mtg to RUN: build/PGO when fresh, else the Release build this script makes."""
    return Path(_engine_bin("mtg")) if MTG_REL.exists() else MTG_REL


def AvailableThreads() -> int:
    """Respect the current CPU affinity, as the engine's worker default does."""
    if hasattr(os, "sched_getaffinity"):
        return max(1, len(os.sched_getaffinity(0)))
    return max(1, os.cpu_count() or 1)


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def ParseArgs():
    p = argparse.ArgumentParser(description="Deterministic deck coverage check and analysis.")
    p.add_argument("decklist",       help="Path to .txt or .cod decklist")
    p.add_argument("--coverage-only", action="store_true",
                   help="Report coverage and exit without building or analyzing")
    p.add_argument("--no-rebuild",   action="store_true",
                   help="Skip cmake rebuild")
    p.add_argument("--cards-json",   default=None,
                   help="Override path to cards.json")
    p.add_argument("--no-cost-diagnostic", action="store_true",
                   help="Skip the same-turn cost-handling A/B diagnostic (reframe off vs on)")
    p.add_argument("--cost-diag-games", type=int, default=200,
                   help="Games per condition for the cost-diagnostic A/B (default 200)")
    p.add_argument("--analyzer-seed", type=int, default=None,
                   help="Base seed passed to mtg-analyze (omit = analyzer randomizes per "
                        "invocation). Pin it to make a profile run reproducible -- e.g. to "
                        "re-examine a degenerate scoring game (the FiveColour 3.4h atom's "
                        "seed was unrecoverable because the run was unseeded).")
    p.add_argument("--discard-analysis", action="store_true",
                   help="Run ONLY the discard-analysis stage: search-labelled evidence run, "
                        "candidate-rule derivation, paired outcome A/B, recommendation report. "
                        "Report only — adoption means writing a PROVIDER override, user-approved.")
    p.add_argument("--discard-evidence-games", type=int, default=400,
                   help="Evidence-run games (searched trial tables, d3; default 400)")
    p.add_argument("--discard-ab-games", type=int, default=4000,
                   help="Outcome-A/B games per arm at d0 (default 4000); play-config arm uses 1/5th")
    p.add_argument("--offline", action="store_true",
                   help="Never touch the network: a sideboard card whose colours/types are not "
                        "knowable locally (cards.json, scryfall_reference.json, the logs/ "
                        "scryfall cache) stays CONSERVATIVELY reachable by a restricted wish.")
    p.add_argument("--discard-ab-threads", type=int, default=0,
                   help="Threads for the evidence run and the outcome-A/B batches (0 = all cores). Lower this when "
                        "running several decks' analyses concurrently.")
    a = p.parse_args()
    # A goldfish-disabled deck (decks/<Name>/<Name>.modes.json) still runs on an explicit path, for development;
    # say so in one line, since its numbers are not goldfish scores anyone should adopt.
    try:
        from deck_registry import goldfish_disabled_reason
        why = goldfish_disabled_reason(a.decklist)
        if why:
            sys.stderr.write("WARNING: %s -- running anyway (explicit path, development only)\n" % why)
    except ImportError:
        pass
    return a

# ---------------------------------------------------------------------------
# Decklist parsing — plain text and Cockatrice .cod XML
# ---------------------------------------------------------------------------

_ALIASES: dict[str, str] | None = None

def CanonicalCardName(name: str) -> str:
    """An alternate printing's ORACLE name -> the cards.json entry name (an entry's `scryfall_name`;
    "Greymond, Avacyn's Stalwart" -> "Rick, Steadfast Leader"). Mirrors CardDatabase::CanonicalName,
    which DeckLoader applies, so a decklist may list such a card by either name. Any other name is
    returned unchanged."""
    global _ALIASES
    if _ALIASES is None:
        _ALIASES = {}
        if CARDS_JSON.exists():
            with open(CARDS_JSON, encoding="utf-8") as f:
                for c in json.load(f).get("cards", []):
                    if c.get("scryfall_name") and c.get("name"):
                        _ALIASES[c["scryfall_name"]] = c["name"]
    return _ALIASES.get(name, name)

def LoadDeckCounts(path: Path, board: str = "main") -> dict[str, int]:
    """Return {card_name: count} for one board, preserving insertion order.

    `board` is "main" or "side". The zone names mirror DeckLoader.cpp exactly (Cockatrice
    `<zone name="side">`; text `Sideboard` / `SB:` section headers), so the script and the
    engine never disagree about which card sits on which board.
    """
    if path.suffix.lower() == ".cod":
        return _LoadCockatriceDeckCounts(path, board)
    return _LoadTextDeckCounts(path, board)

def _LoadTextDeckCounts(path: Path, board: str = "main") -> dict[str, int]:
    counts: dict[str, int] = {}
    in_sideboard = False
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("//") or line.startswith("#"):
                continue
            low = line.lower()
            if low in ("sideboard", "sideboard:") or low.startswith("sb:"):
                in_sideboard = True
                if low.startswith("sb:"):
                    line = line[3:].strip()
                    if not line:
                        continue
                else:
                    continue
            match = re.match(r"^(\d+)x?\s+(.*)", line)
            if not match:
                continue
            if in_sideboard != (board == "side"):
                continue
            count = int(match.group(1))
            name  = match.group(2).strip()
            name  = CanonicalCardName(re.sub(r"\s+\([A-Z0-9]+\)\s+\d+$", "", name))
            if name:
                counts[name] = counts.get(name, 0) + count
    return counts

def _LoadCockatriceDeckCounts(path: Path, board: str = "main") -> dict[str, int]:
    tree = ET.parse(path)
    root = tree.getroot()
    wanted = ("side", "sideboard") if board == "side" else ("main",)
    counts: dict[str, int] = {}
    for zone in root.findall("zone"):
        if zone.get("name") not in wanted:
            continue
        for card in zone.findall("card"):
            name  = CanonicalCardName(card.get("name", "").strip())
            count = int(card.get("number", "1"))
            if name:
                counts[name] = counts.get(name, 0) + count
    return counts

def LoadDeckNames(path: Path) -> list[str]:
    """Return a deduplicated list of mainboard card names (order-preserving)."""
    return list(LoadDeckCounts(path).keys())

# ---------------------------------------------------------------------------
# Sideboard reachability
# ---------------------------------------------------------------------------

# Cards that fetch from OUTSIDE THE GAME, i.e. from the sideboard. Needed as a NAME list, not
# just a cards.json lookup, because the whole point is to work BEFORE the card is implemented --
# on a wish deck the wish itself is typically one of the missing cards, so a param-based test
# would answer "no sideboard access" precisely when the answer matters most.
# The wish's RESTRICTION, for the name-list detector (an unimplemented wish has no params to read).
# {} = unrestricted; 'multicolored' = two or more colours (CR 105.2c); 'types' = any overlap with the
# card's types. Applied only where the sideboard card's characteristics are KNOWABLE (see
# _SideCharacteristics); an unknowable card stays conservatively reachable.
WISH_RESTRICTIONS: dict[str, dict] = {
    "Living Wish": {"types": ["Creature", "Land"]},
    "Burning Wish": {"types": ["Sorcery"]},
    "Cunning Wish": {"types": ["Instant"]},
    "Death Wish": {},
    "Golden Wish": {"types": ["Artifact", "Enchantment"]},
    "Glittering Wish": {"multicolored": True},
    "Fae of Wishes // Awaken the Ancient": {}, "Fae of Wishes": {},
    "Wish": {}, "Mastermind's Acquisition": {}, "Spawnsire of Ulamog": {},
    "Ring of Ma'ruf": {}, "Ring of Ma'rûf": {},
    "Karn, the Great Creator": {"types": ["Artifact"]},
    "Garth One-Eye": {},
}
WISH_CARD_NAMES = frozenset(WISH_RESTRICTIONS)

_SCRYFALL_CACHE_DIR = Path(__file__).resolve().parent.parent / "logs" / "scryfall_cache"

def _ColorsFromCost(mana_cost: str) -> set:
    """WUBRG letters in a mana cost's pips; a hybrid pip ({G/W}) contributes both (CR 105.2c)."""
    out = set()
    for sym in re.findall(r'\{([^}]+)\}', mana_cost or ""):
        for part in sym.split("/"):
            if part in ("W", "U", "B", "R", "G"):
                out.add(part)
    return out

def _TypesFromTypeLine(type_line: str) -> set:
    front = (type_line or "").split("//")[0].split("\u2014")[0].split("—")[0]
    return {t for t in front.split() if t and t[0].isupper()}

def _ScryfallFetch(name: str, offline: bool):
    """Scryfall's card JSON for `name`, cached under logs/scryfall_cache/ (gitignored). None when
    offline or unreachable -- the caller then stays conservative. Retries slowly on HTTP 429."""
    import urllib.parse, urllib.request, urllib.error, time
    _SCRYFALL_CACHE_DIR.mkdir(parents=True, exist_ok=True)
    safe = re.sub(r'[^A-Za-z0-9_.-]+', '_', name)
    path = _SCRYFALL_CACHE_DIR / f"{safe}.json"
    if path.exists():
        try:
            return json.loads(path.read_text(encoding="utf-8"))
        except Exception:
            pass
    if offline:
        return None
    url = "https://api.scryfall.com/cards/named?exact=" + urllib.parse.quote(name)
    for attempt in range(6):
        try:
            req = urllib.request.Request(url, headers={"User-Agent": "MagicDeckTester/1.0",
                                                       "Accept": "application/json"})
            with urllib.request.urlopen(req, timeout=20) as r:
                data = json.loads(r.read().decode("utf-8"))
            path.write_text(json.dumps(data), encoding="utf-8")
            time.sleep(0.15)
            return data
        except urllib.error.HTTPError as e:
            if e.code == 429:
                time.sleep(2.0 * (attempt + 1))
                continue
            return None
        except Exception:
            return None
    return None

def _SideCharacteristics(name: str, all_entries: dict, reference: dict, offline: bool):
    """{'colors': set, 'types': set} for a sideboard card, or None if unknowable. cards.json first
    (explicit `colors`, else its cost's pips; `types`), then scryfall_reference.json, then the
    Scryfall API through the logs/ cache (skipped with --offline)."""
    e = all_entries.get(name)
    if e is not None:
        colors = set(e.get("colors") or []) or _ColorsFromCost(e.get("mana_cost", ""))
        return {"colors": colors, "types": set(e.get("types") or [])}
    r = reference.get(name)
    if r is not None:
        colors = set(r.get("colors") or []) or _ColorsFromCost(r.get("mana_cost", ""))
        return {"colors": colors, "types": _TypesFromTypeLine(r.get("type_line", ""))}
    sf = _ScryfallFetch(name, offline)
    if sf is not None:
        colors = set(sf.get("colors") or [])
        if not colors and sf.get("card_faces"):
            for face in sf["card_faces"]:
                colors |= set(face.get("colors") or []) or _ColorsFromCost(face.get("mana_cost", ""))
        return {"colors": colors, "types": _TypesFromTypeLine(sf.get("type_line", ""))}
    return None

def _WishAllows(restriction: dict, chars):
    """True / False, or None when the restriction is non-empty but the characteristics unknown."""
    if not restriction:
        return True
    if chars is None:
        return None
    if restriction.get("multicolored") and len(chars["colors"]) < 2:
        return False
    if restriction.get("types") and not (set(restriction["types"]) & chars["types"]):
        return False
    return True

def SideboardReachability(main_names: list[str], side_names: list[str],
                          cards_json: Path, offline: bool = False) -> dict:
    """Can anything in the mainboard fetch a sideboard card during a game?

    In this simulator there is no game 2 and no sideboarding, so a sideboard is reachable
    ONLY through a wish effect. That makes reachability a real gate rather than a formality:
    scanning every sideboard unconditionally would hard-fail `--coverage-only` on the five
    decks whose sideboards are vestigial import residue (Knights, Minotaur, Hinata, Goblins,
    Unpredictable Cyclone), while NOT scanning a wish deck's sideboard hides its win condition.

    Three detectors, most authoritative first. All three are name/board level -- a wish's type
    restriction ("creature or land card" for Living Wish) is deliberately NOT applied, because
    an unimplemented card has no known types, so filtering by type would skip exactly the cards
    that still need implementing.

    Reachability is a SET, not a flag (2026-09-17). It was collapsed to a bool, so any wish made
    the WHOLE sideboard scannable -- which is right for Living Wish ("a creature or land card")
    but wrong for a NAME-RESTRICTED wish. Legion Angel reveals only "a card you own named Legion
    Angel", so on the Angels deck it reaches its own 3 copies and provably cannot reach the two
    cards sitting beside them; reporting those as implementable gaps would invent work the rules
    make impossible. A wish carrying `wish_requires_name` therefore contributes only that one
    name. The other two detectors exist to fire on an UNIMPLEMENTED wish, where no params are
    knowable, so they stay conservative and contribute the whole sideboard.
    """
    entries = {}
    all_entries = {}
    if cards_json.exists():
        with open(cards_json, encoding="utf-8") as f:
            data = json.load(f)
        for card in data.get("cards", []):
            all_entries[card.get("name")] = card
            if card.get("name") in main_names:
                entries[card["name"]] = card
    reference = {}
    ref_path = cards_json.parent / "scryfall_reference.json"
    if ref_path.exists():
        try:
            with open(ref_path, encoding="utf-8") as f:
                reference = json.load(f)
        except Exception:
            reference = {}
    unverified: list[str] = []

    def _restricted(restriction: dict) -> list[str]:
        """The sideboard names a restricted wish can reach: allowed, or unknowable (conservative)."""
        out = []
        for n in side_names:
            verdict = _WishAllows(restriction, _SideCharacteristics(n, all_entries, reference, offline)
                                  if restriction else None)
            if verdict is None:
                if n not in unverified:
                    unverified.append(n)
                out.append(n)
            elif verdict:
                out.append(n)
        return out

    via: list[dict] = []
    reachable_names: list[str] = []          # order-preserving union over every detector

    def _contribute(names):
        for n in names:
            if n not in reachable_names:
                reachable_names.append(n)

    # A selected Kaheera is reachable through the companion special action when
    # every starting-deck creature has one of its required subtypes. A main-deck
    # Kaheera's reminder text is not a wish and must not make the whole board live.
    kaheera_types = {"Cat", "Elemental", "Nightmare", "Dinosaur", "Beast"}
    companion_eligible = all(
        n not in all_entries or (
            "Creature" not in all_entries[n].get("types", [])
            or bool(kaheera_types.intersection(all_entries[n].get("subtypes", []))))
        for n in main_names)
    if companion_eligible and "Kaheera, the Orphanguard" in side_names:
        side_entry = all_entries.get("Kaheera, the Orphanguard", {})
        if "Companion" in side_entry.get("keywords", []):
            hits = ["Kaheera, the Orphanguard"]
            via.append({"card": "Kaheera, the Orphanguard", "detected_by": "companion",
                        "names": hits})
            _contribute(hits)

    for name in main_names:
        entry = entries.get(name)
        params = (entry.get("parameters", {}) or {}) if entry else {}
        if entry and params.get("wish_from_sideboard"):
            want = params.get("wish_requires_name") or ""
            if want:
                # NAME-RESTRICTED wish (Legion Angel): it can only ever find copies of one card,
                # so that is the entire reachable set it contributes.
                hits = [n for n in side_names if n == want]
                via.append({"card": name,
                            "detected_by": f"wish_from_sideboard parameter (named '{want}')",
                            "names": hits})
                _contribute(hits)
            else:
                # RESTRICTION-AWARE (2026-10-05, Bruna's Glittering Wish: "a MULTICOLORED card").
                # The scan used to hand every unrestricted-NAME wish the whole sideboard, which
                # made coverage demand Elgaud Shieldmate and Worldfire -- mono-coloured cards the
                # wish can never fetch. The restriction is applied wherever a card's colours /
                # types are knowable and stays conservative (reachable) where they are not.
                restriction = {}
                if params.get("wish_requires_multicolored"):
                    restriction["multicolored"] = True
                if params.get("tutor_types"):
                    restriction["types"] = list(params["tutor_types"])
                hits = _restricted(restriction)
                via.append({"card": name,
                            "detected_by": "wish_from_sideboard parameter"
                                           + (f" (restricted: {restriction})" if restriction else ""),
                            "names": hits})
                _contribute(hits)
        elif (entry and "outside the game" in entry.get("oracle_text", "").lower()
              and "Companion" not in entry.get("keywords", [])):
            via.append({"card": name, "detected_by": "oracle text 'outside the game'",
                        "names": list(side_names)})
            _contribute(side_names)
        elif name in WISH_CARD_NAMES:
            restriction = WISH_RESTRICTIONS.get(name, {})
            hits = _restricted(restriction)
            via.append({"card": name,
                        "detected_by": "known wish card (not yet implemented)"
                                       + (f" (restricted: {restriction})" if restriction else ""),
                        "names": hits})
            _contribute(hits)

    unreachable = [n for n in side_names if n not in reachable_names]
    if not side_names:
        reason = "deck has no sideboard"
    elif via and unreachable:
        reason = (f"{len(reachable_names)} of {len(side_names)} sideboard card(s) reachable via "
                  + ", ".join(v["card"] for v in via)
                  + "; NOT reachable (no wish can fetch them): " + ", ".join(sorted(set(unreachable))))
    elif via:
        reason = (f"{len(side_names)} sideboard card(s) reachable via "
                  + ", ".join(v["card"] for v in via))
    else:
        reason = ("no mainboard card fetches from outside the game -- sideboard is unreachable "
                  "in this simulator (no game 2, no sideboarding) and is NOT scanned")

    if unverified:
        reason += (f"; {len(unverified)} contributed conservatively (characteristics unknown"
                   + (" offline" if offline else "") + "): " + ", ".join(unverified))
    return {"reachable": bool(reachable_names), "via": via,
            "names": reachable_names, "unreachable": unreachable, "reason": reason,
            "restriction_unverified": unverified}

# ---------------------------------------------------------------------------
# Vial target computation
# ---------------------------------------------------------------------------

def _ManaValue(mana_cost: str) -> int:
    total = 0
    for symbol in re.findall(r'\{([^}]+)\}', mana_cost):
        if symbol.isdigit():
            total += int(symbol)
        elif symbol != 'X':
            total += 1  # one generic mana per colored pip
    return total

def UpdateDeckProfile(deck_path: Path, updates: dict) -> None:
    """Merge `updates` into the deck's .profile.json, creating it if needed."""
    profile_path = deck_path.with_name(deck_path.stem + ".profile.json")
    data: dict = {"version": 1, "mulligan": {}}
    if profile_path.exists():
        try:
            with open(profile_path, encoding="utf-8") as f:
                data = json.load(f)
        except Exception:
            pass
    data.update(updates)
    with open(profile_path, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=2)
    print(f"  Profile updated: {profile_path.name}", file=sys.stderr)

# ---------------------------------------------------------------------------
# Card coverage
# ---------------------------------------------------------------------------

def LoadImplementedNames(cards_json: Path) -> set[str]:
    implemented = set()
    if cards_json.exists():
        with open(cards_json, encoding="utf-8") as f:
            data = json.load(f)
        for card in data.get("cards", []):
            if "name" in card:
                implemented.add(card["name"])
    if CUSTOM_DIR.exists():
        for cpp_file in CUSTOM_DIR.glob("*.cpp"):
            implemented.add(cpp_file.stem.replace("_", " "))
    return implemented

def LoadCardEntry(name: str, cards_json: Path) -> dict | None:
    if not cards_json.exists():
        return None
    with open(cards_json, encoding="utf-8") as f:
        data = json.load(f)
    for card in data.get("cards", []):
        if card.get("name") == name:
            return card
    return None


def FetchHoldReview(card_names: list[str], cards_json: Path) -> dict:
    """Surface fetch timing separately from card coverage for each deck analysis."""
    cards = []
    for name in card_names:
        entry = LoadCardEntry(name, cards_json)
        if not entry:
            continue
        params = entry.get("parameters", {})
        if not params.get("fetch_land_types"):
            continue
        cards.append({
            "name": name,
            "hold_modelled": "land_search_activation_cost" in params,
        })
    return {
        "required": bool(cards),
        "cards": cards,
        "question": "Does battlefield fetch hold improve this deck over holding the land in hand, "
                    "and in which states should its provider consider that timing?" if cards else "",
    }

def CheckExistingCoverage(card_names: list[str], cards_json: Path,
                          boards: dict[str, str] | None = None) -> list[dict]:
    """
    Deterministic oracle-text pattern check for cards already in the database.
    Checks: spectacle_cost, sacrifice_land, landfall_damage, stages_cards,
            death_trigger_damage, on_cast_trigger, attack_trigger_damage,
            upkeep_adds_charge, static effects, unbracketed triggers.

    `boards` optionally maps card name -> "main"/"side" so the report says which board a
    finding came from. A reachable sideboard card is held to the SAME standard as a mainboard
    one -- in a wish deck the sideboard is part of the deck.
    """
    coverage = []
    for name in card_names:
        entry = LoadCardEntry(name, cards_json)
        if not entry:
            continue

        oracle = entry.get("oracle_text", "")
        params = entry.get("parameters", {})
        gaps   = []
        deferred = re.findall(r'\[([^\]]+)\]', oracle)

        def is_d(kw: str) -> bool:
            return any(kw.lower() in d.lower() for d in deferred)

        # Spectacle
        if "Spectacle" in oracle and not params.get("spectacle_cost") and not is_d("spectacle"):
            gaps.append("Spectacle in oracle text but spectacle_cost not set")

        # Sacrifice land
        if "sacrifice a land" in oracle.lower() and not params.get("sacrifice_land") \
                and not is_d("sacrifice"):
            gaps.append("'Sacrifice a land' cost in oracle text but sacrifice_land not set")

        # Landfall. Two engine shapes: the resolution-time CONDITION (Searing Blaze's landfall_damage)
        # and the TRIGGERED payoffs (2026-10-15: landfall_creates_tokens / landfall_counters_each /
        # landfall_target_counters / landfall_lifegain / landfall_quest_counters, dispatched by the
        # OnLandEntered chokepoint). Any truthy landfall_* param satisfies the check -- it used to
        # demand landfall_damage alone, which flagged every landfall trigger as a gap.
        if "Landfall" in oracle and not is_d("landfall") \
                and not any(v for k, v in params.items() if k.startswith("landfall_")):
            gaps.append("Landfall in oracle text but no landfall_* param set")

        # The two landfall riders of 2026-10-23 (Scute Swarm / Scythecat Cub). Either one unparametered
        # resolves as the PLAIN payload -- a 1/1 Insect every time, a +1/+1 counter every time -- silently.
        if re.search(r"create a token that's a copy of this creature instead", oracle, re.I) \
                and "Landfall" in oracle and not params.get("landfall_copy_self_at_lands") \
                and not is_d("copy of this creature"):
            gaps.append("landfall 'create a token that's a copy of this creature instead' in oracle text "
                        "but landfall_copy_self_at_lands not set")
        if re.search(r"there's an additional combat phase after this phase", oracle, re.I) \
                and "Landfall" in oracle and not params.get("landfall_additional_combat") \
                and not is_d("additional combat"):
            gaps.append("landfall 'additional combat phase after this phase' in oracle text but "
                        "landfall_additional_combat not set")
        if re.search(r"for each time it has attacked this turn", oracle, re.I) \
                and not params.get("attack_count_team_power") and not is_d("attacked this turn"):
            gaps.append("'+1/+0 for each time it has attacked this turn' in oracle text but "
                        "attack_count_team_power not set")
        if re.search(r"second time this ability has resolved this turn, double", oracle, re.I) \
                and not params.get("landfall_target_second_doubles") and not is_d("second time"):
            gaps.append("'second time this ability has resolved this turn, double' in oracle text but "
                        "landfall_target_second_doubles not set")

        # "This creature enters with N +1/+1 counter(s) on it" (Mossborn Hydra, 2026-10-22): an
        # as-enters replacement read by FireEtbWatchers. A printed 0/0 entered without the param is a
        # creature that dies to the toughness SBA on arrival -- silently. (Turntimber's "additional",
        # Giada's / Mimic's "each other ... enters with" and devour's reminder text do not match.)
        if re.search(r"this creature enters with (?:a|an|one|two|three|four|five|six|x|\d+) \+1/\+1 counters?",
                     oracle, re.I) \
                and not (params.get("enters_with_plus_counters")
                         or params.get("enters_with_gy_creature_counters")) \
                and not is_d("enters with"):
            gaps.append("'This creature enters with N +1/+1 counters' in oracle text but "
                        "no fixed or graveyard-scaled as-enters counter param set")

        # Playing lands from the top of the library (Courser of Kruphix; Oracle of Mul Daya, Radha,
        # Augur later): the source-zone permission is its own param, read by every land-drop site
        # through TopLandPlayStaticSource. A card saying it without the param would silently play
        # lands from hand only.
        if "play lands from the top of your library" in oracle.lower() \
                and not params.get("play_lands_from_library_top"):
            gaps.append("'play lands from the top of your library' in oracle text but "
                        "play_lands_from_library_top not set")

        # Staged exile
        if ("end of your next turn" in oracle or "your next turn" in oracle) \
                and "exile" in oracle.lower() \
                and not params.get("stages_cards") \
                and not is_d("next turn") and not is_d("staged"):
            gaps.append("Staged exile in oracle text but stages_cards not set")

        # Death trigger. Also satisfied by the structural death models: persist ("when this
        # creature dies ... return it"), the dies_* watcher family (Voice of Resurgence's
        # dies-token), and Melira Pod's other dies-adjacent params.
        if ("creature dies" in oracle or "that creature dies" in oracle) \
                and not params.get("death_trigger_damage") \
                and not params.get("persist") \
                and not params.get("undying") \
                and not params.get("dies_trigger_creates_tokens") \
                and not params.get("dies_trigger_damage") \
                and not params.get("dies_watch_includes_self") \
                and not is_d("dies") and not is_d("death"):
            gaps.append("Death trigger in oracle text but death_trigger_damage not set")

        # On-cast trigger
        if ("casts a spell with mana value" in oracle
                or "casts a spell with converted mana cost" in oracle) \
                and not params.get("on_cast_trigger_max_mv") and not is_d("cast"):
            gaps.append("On-cast trigger in oracle text but on_cast_trigger params not set")

        # Static effects needing engine support
        if "can't gain life" in oracle and not params.get("players_cant_gain_life_this_turn") \
                and not is_d("life") and not is_d("gain"):
            gaps.append("Static 'can't gain life' not implemented — needs GameState flag")
        if "can't be prevented" in oracle and not params.get("damage_cant_be_prevented_this_turn") \
                and not is_d("prevent"):
            gaps.append("Static 'damage can't be prevented' not implemented — needs engine support")

        # Unbracketed triggered abilities
        # Skip the check if a param already implements a trigger on this card.
        #
        # This used to be a hand-written list of FOUR param names, which is the same defect
        # CardDatabase::LoadFromJson's subtype interning already fixed for itself ("naming the
        # param fields one at a time ... covered 4 of the ~15 token-subtype params"). It produced
        # a FALSE "partial" on every fully-implemented trigger outside those four -- Worthy
        # Knight's cast_trigger_creates_tokens among them. That false positive is the dangerous
        # direction: the only two ways to clear it are to implement something already implemented,
        # or to invent a deferral bracket note for a clause that IS modelled. The second is a
        # fabrication, and it is exactly what an inherited note on THIS card turned out to be.
        #
        # So match on the naming conventions instead. Every trigger-implementing param in
        # cards.json is named for the event it hangs off: *_trigger_*, etb_*/enters_*, attack_*,
        # upkeep_*/end_step_*, dies_*/death_*, cast_trigger_*, spore_*, combat_damage_*, plus a
        # short tail of params whose names predate the convention.
        #
        # LIMITATION, stated rather than hidden: this answers "does this card model SOME trigger",
        # not "is EVERY 'Whenever' clause modelled". A two-trigger card with one half dropped still
        # reads clean here. That was equally true of the four-name list, and the backstops for it
        # are elsewhere -- audit_card_fields.py's oracle-text diff against Scryfall, and
        # audit_viewer_decisions.py's hard failure on an unclassified param.
        TRIGGER_PARAM_RE = re.compile(
            r"(_trigger_|_trigger$|^trigger_|^etb_|^enters_watch_|^attack_|^upkeep_|^end_step_|^dies_|"
            r"^death_|^spore_|^combat_damage_|^landfall_|^sacrifice_watch_|^cast_trigger|"
            r"^coin_win_|^krark_cast_)")
        TRIGGER_PARAMS_LEGACY = {
            "persist",                        # "when this creature dies, return it"
            "undying",                        # "when this creature dies, return it" (+1/+1)
            "opp_loses_life_gain_that_much",  # Exquisite Blood: "whenever an opponent loses life"
            "battle_cry_power",               # "whenever this creature attacks" (CR 702.92)
            "quest_counter_per_attacker",     # "whenever you attack"
            "any_creature_enters_self_counters_power",
            "other_creature_gy_enter_team_counters",
            "doubles_tokens", "doubles_counters",   # replacement effects on trigger output
            "ascend",
            "karametra_cast_land_search",  # Karametra's whenever-you-cast-a-creature search
            "athreos_passage",              # Athreos's another-owned-creature death trigger
            "athreos_shroud",               # Athreos's coin end-step and death/exile triggers
            "xenagos_combat_pump",           # Xenagos's beginning-of-combat target trigger
            "opponent_discard_plus_counters",  # Tourach's whenever-an-opponent-discards counter
        }
        trigger_implemented = any(
            v and (TRIGGER_PARAM_RE.search(k) or k in TRIGGER_PARAMS_LEGACY)
            for k, v in params.items())
        # Chandra creates a player-owned emblem whose cast trigger is implemented
        # by this loyalty primitive, rather than a trigger on the walker itself.
        trigger_implemented |= any(
            a.get("effect") == "emblem_spell_cast_damage"
            for a in params.get("loyalty_abilities", []))
        # Prowess is implemented by Keyword::Prowess, not a CardParams trigger.
        # Strip only its reminder text when that keyword is actually populated;
        # a separate printed trigger on the same card must still be checked.
        trigger_oracle = oracle
        if "Prowess" in entry.get("keywords", []):
            trigger_oracle = re.sub(r"Prowess\s*\([^)]*\)", "Prowess", trigger_oracle)
        if "Suspend" in entry.get("keywords", []) and params.get("suspend_time_counters", 0) > 0:
            trigger_oracle = re.sub(r"Suspend\s+\d+[^()\n]*\([^)]*\)", "Suspend", trigger_oracle)
        if not trigger_implemented:
            for trigger in ("Whenever ", "At the beginning of "):
                if trigger in trigger_oracle and not deferred:
                    gaps.append(f"Triggered ability ('{trigger.strip()}') with no deferral bracket note — "
                                 "verify it is implemented or add a bracket note")
                    break

        record: dict = {"card": name, "status": "partial" if gaps else "full"}
        if boards and boards.get(name, "main") != "main":
            record["board"] = boards[name]
        if deferred:
            record["deferred"] = deferred
        if gaps:
            record["gaps"] = gaps
        coverage.append(record)

    return coverage

def EnterTriggerSentence(oracle: str) -> str:
    """The first ENTER-TRIGGER sentence of an oracle text, or "". Mirrors EnterTriggerSentence in
    src/cards/CardDatabase.cpp exactly: [bracket notes] removed, split at '.' and newlines, a sentence
    holding the word "when"/"whenever" (any case) and a word starting with "enter"."""
    out, depth = [], 0
    for ch in oracle:
        if ch == "[":
            depth += 1
            continue
        if ch == "]":
            depth = max(0, depth - 1)
            continue
        if depth == 0:
            out.append(ch)
    for sentence in re.split(r"[.\n]", "".join(out)):
        words = [w.lower() for w in re.findall(r"[A-Za-z]+", sentence)]
        if any(w in ("when", "whenever") for w in words) and any(w.startswith("enter") for w in words):
            return sentence.lstrip(" \t")
    return ""


def EnterDoublerReviewGaps(card_names: list[str], cards_json: Path) -> dict[str, str]:
    """THE DOUBLER HARD STOP, coverage half (Flicker items 4-6; USER 2026-12-20: "there is no way we can
    just keep running without addressing the problem"). When the scanned cards hold an enter-trigger doubler
    (Panharmonicon, `enter_trigger_doubler_types`), every scanned card whose enter triggers are not reviewed
    for doubling (src/cards/data/enter_trigger_doubler_review.json, the engine's
    CardDefinition::enter_doubler_reviewed) is a coverage gap -- the engine refuses to play that deck
    (GoldFishRunner::StampDeckTraits). Returns {card: reason}; empty for a deck without a doubler."""
    entries = {n: LoadCardEntry(n, cards_json) for n in card_names}
    doublers = [n for n, e in entries.items()
                if e and e.get("parameters", {}).get("enter_trigger_doubler_types")]
    if not doublers:
        return {}
    review_path = cards_json.parent / "enter_trigger_doubler_review.json"
    review = json.loads(review_path.read_text(encoding="utf-8")) if review_path.exists() else {}
    keywords = set(review.get("keywords", []))
    reviewed = set(review.get("cards", {}).keys())
    gaps: dict[str, str] = {}
    for n, e in entries.items():
        if not e:
            continue
        bad_kw = [k for k in e.get("keywords", []) if k not in keywords]
        if bad_kw:
            why = f"keyword '{bad_kw[0]}' not reviewed"
        else:
            sentence = EnterTriggerSentence(e.get("oracle_text", ""))
            if not sentence or n in reviewed:
                continue
            why = f'enter trigger not reviewed: "{sentence}"'
        gaps[n] = (f"Enter-trigger doubler ({doublers[0]}) in this deck, and this card's enter triggers are "
                   f"not reviewed for doubling ({why}) -- the engine HARD-STOPS this deck; implement the "
                   f"doubling and add the card to {review_path.name}")
    return gaps

def BlinkedAuraGaps(card_names: list[str], cards_json: Path) -> dict[str, str]:
    """THE BLINKED-AURA HARD STOP, coverage half (Flicker item 12a; USER 2026-12-20). A permanent blinker (Felidar
    Guardian's `etb_blink_permanent`, Venser, the Sojourner's +2 `blink_own_permanent_until_end_step`) beside an Aura
    card: blinking the Aura needs its owner's host choice as it returns (CR 303.4f), which the engine does not model,
    so it refuses the deck (GoldFishRunner BlinkedAuraDeckGate). Returns {aura: reason}; empty otherwise."""
    entries = {n: LoadCardEntry(n, cards_json) for n in card_names}
    blinkers = []
    for n, e in entries.items():
        params = (e or {}).get("parameters", {})
        if params.get("etb_blink_permanent") or any(
                (ab or {}).get("effect") == "blink_own_permanent_until_end_step"
                for ab in params.get("loyalty_abilities", []) or []):
            blinkers.append(n)
    if not blinkers:
        return {}
    return {n: (f"Aura card beside a permanent blinker ({blinkers[0]}): a blinked Aura returns attached to a host its "
                f"owner chooses (CR 303.4f), which is not modelled -- the engine HARD-STOPS this deck")
            for n, e in entries.items() if e and e.get("parameters", {}).get("is_aura")}

# ---------------------------------------------------------------------------
# Card dependency map (docs/design/card-dependency-map.md)
# ---------------------------------------------------------------------------

def DeriveDependencyMap(card_names: list[str], cards_json: Path) -> dict:
    """
    Mirror of the engine's param-derived dependency edges (GoldFishRunner::DeriveDependencyPulls
    + the generic CastOrderRank tiers), printed so a human reviews what the engine inferred --
    a missing edge is an implementation-review item, same as a coverage gap. Edge types:
      ENABLES      lifegain_to_loss enabler -> each opponent-lifegain payload
      CAST-PAYOFF  verse_damage card <- each instant/sorcery cast (benefits when cast after it)
      DESTROYS     destroy_all_enchantments card -> each enchantment (ordered last, needs a
                   surviving enabler or subset-level lethality)
    """
    entries = {}
    if cards_json.exists():
        with open(cards_json, encoding="utf-8") as f:
            data = json.load(f)
        for card in data.get("cards", []):
            if card.get("name") in card_names:
                entries[card["name"]] = card

    def params(n): return entries[n].get("parameters", {}) or {}
    def types(n):  return entries[n].get("types", []) or []

    enablers = [n for n in entries if params(n).get("lifegain_to_loss")]
    payloads = [n for n in entries if params(n).get("alt_lifegain_cost", 0) > 0
                or params(n).get("opponent_lifegain", 0) > 0
                or params(n).get("etb_opponent_lifegain", 0) > 0
                or params(n).get("tap_opponent_lifegain", 0) > 0
                or params(n).get("controller_lifegain_equals_power")]
    verses   = [n for n in entries if params(n).get("verse_damage")]
    casts    = [n for n in entries if "Instant" in types(n) or "Sorcery" in types(n)]
    destroys = [n for n in entries if params(n).get("destroy_all_enchantments")]
    enchants = [n for n in entries if "Enchantment" in types(n)]

    edges = []
    for a in enablers:
        for b in payloads:
            edges.append({"type": "ENABLES", "from": a, "to": b})
    for a in verses:
        for b in casts:
            if b != a:
                edges.append({"type": "CAST-PAYOFF", "payoff": a, "feeder": b})
    for a in destroys:
        for b in enchants:
            if b != a:
                edges.append({"type": "DESTROYS", "from": a, "to": b})
    return {"edges": edges} if edges else {"edges": []}

# ---------------------------------------------------------------------------
# Build
# ---------------------------------------------------------------------------

def RebuildProject() -> bool:
    if not BUILD_DIR.exists():
        print("  Build directory not found — run cmake configure first.", file=sys.stderr)
        return False
    print("  Rebuilding...", file=sys.stderr)
    result = subprocess.run(
        ["cmake", "--build", str(BUILD_DIR), "--config", "Release"],
        capture_output=True, text=True
    )
    if result.returncode != 0:
        print("  Build failed:\n" + result.stderr, file=sys.stderr)
        return False
    print("  Build OK.", file=sys.stderr)
    return True

# ---------------------------------------------------------------------------
# Run C++ analyzer
# ---------------------------------------------------------------------------

def RunAnalyzer(deck_path: Path, cards_json: Path, seed: int | None = None) -> dict:
    # The analyzer is a fixed-recipe profile generator: it takes no game-count,
    # depth, or budget knobs. Win-rate evaluation is the regression suite's job.
    analyzer_bin = AnalyzerBin()
    if not analyzer_bin.exists():
        raise RuntimeError(f"Analyzer binary not found: {analyzer_bin}")
    cmd = [
        str(analyzer_bin),
        str(deck_path),
        "--cards-json", str(cards_json),
    ]
    if seed is not None:
        cmd += ["--seed", str(seed)]
    # Capture ONLY stdout (the AnalysisResultToJson we must parse); let the analyzer's
    # stderr INHERIT our stderr so its phase-by-phase progress ("Analysing required
    # pieces...", "Computing card scores...", "Grid-searching...", "Done.") streams LIVE.
    # std::cerr is unbuffered, so with a plain redirect (`2> run.log`) a long run's
    # progress is visible via `tail -f`. Previously capture_output=True buffered stderr
    # until the process exited, so a multi-hour run (the land grid) looked hung with no
    # signal of which phase it was in. stdout stays piped so the JSON is unpolluted.
    result = subprocess.run(cmd, stdout=subprocess.PIPE, text=True)
    if result.returncode != 0:
        # The analyzer's stderr already streamed live (above / to the redirect log),
        # so point there rather than re-printing a captured copy we no longer hold.
        raise RuntimeError(
            f"Analyzer exited {result.returncode} — see its stderr above "
            f"(or the run log) for the failing phase."
        )
    return json.loads(result.stdout)

# ---------------------------------------------------------------------------
# Cost-aggregate diagnostic (automated onboarding test)
# ---------------------------------------------------------------------------
#
# Answers automatically the question the cost-reframe experiment left for onboarding: "does this
# deck's same-turn COST handling need attention?" -- so a new deck's cost interactions are a
# measured verdict, not tribal knowledge. See docs/design/enumeration-feasibility-via-executor.md.
#
# Each param below is a same-turn cost interaction that ALREADY has a generic, param-driven credit
# in the engine (TurnSolver) -- handled per-MECHANIC, not per-deck. A deck using only these needs no
# per-deck code. A cost-shaped param NOT listed here is a NOVEL mechanic (add a generic credit + list
# it here); until then the reframe still OFFERS its lines, so the deck works, just sub-optimally.
KNOWN_COST_MECHANICS = {
    "reduces_spell_color":  "cost reducer (Medallion-style)",   # SameTurnReducerGenericCredit
    "affinity_for_subtype": "affinity",                          # SameTurnAffinityGenericCredit
    "ritual_floating_mana": "ritual float",                      # BuildPool float credit
    "mana_rock":            "mana-rock ramp",                    # rock-ramp credit
    "cost_less_per_opponent_noncombat_damage": "same-turn noncombat damage discount",
}

def _CardsIndex(cards_json: Path) -> dict:
    if not cards_json.exists():
        return {}
    with open(cards_json, encoding="utf-8") as f:
        data = json.load(f)
    return {c["name"]: c for c in data.get("cards", []) if "name" in c}

def ScanCostMechanics(card_names: list[str], cards_json: Path) -> list[dict]:
    """Same-turn cost-interaction mechanics this deck uses (pure param scan, no game run)."""
    index = _CardsIndex(cards_json)
    seen  = []
    for name in card_names:
        params = (index.get(name) or {}).get("parameters", {})
        for p, mech in KNOWN_COST_MECHANICS.items():
            v = params.get(p)
            present = (v is True) \
                or (isinstance(v, (int, float)) and not isinstance(v, bool) and v) \
                or (isinstance(v, str) and v)
            if present:
                seen.append({"card": name, "param": p, "mechanic": mech})
    return seen

def _CostDiagProfile(deck_path: Path) -> Path | None:
    """The deck's shipped profile (directory-relative, the per-deck folder layout), or None."""
    prof = deck_path.parent / (deck_path.stem + ".profile.json")
    return prof if prof.exists() else None


def RunCostDiagBatch(deck_path: Path, games: int, seed: int, scratch: Path,
                     threads: int) -> tuple[float, float, str]:
    """Both cost-diagnostic arms (MTG_COST_REFRAME off / on) as ONE pooled `mtg --batch`, at the
    deck's PLAY settings. Returns (avg_base, avg_reframe, play_line).

    USER 2026-10-06 ("search should be used for almost everything"): the diagnostic used to run
    `--depth 3 --ignore-play-profile` with NO --budget-ms -- an UNBOUNDED d3 search, 200 games per arm,
    two serial single-arm runs -- which measured a policy nothing ships and never finished on Bruna.
    Now each job omits depth AND budget_ms, so the batch runner resolves them exactly as the regression
    suite's value_play-driven (d5) cases do: the deck's value_play block, else the built-in d5 / budget
    20 (ResolvePlaySettings). Still searched -- no greedy substitute. The arm rides the per-job heurarm
    slot (`flags`), so both arms share one work queue and are seed-paired game for game.
    """
    goldfish_bin = GoldfishBin()
    if not goldfish_bin.exists():
        raise RuntimeError(f"goldfish binary not found: {goldfish_bin} (build first)")
    prof = _CostDiagProfile(deck_path)
    jobs = []
    for tag, on in (("base", False), ("reframe", True)):
        job = {"name": f"costdiag_{tag}", "deck": str(deck_path), "games": games, "seed": seed,
               "weight": 0, "flags": {"MTG_COST_REFRAME": on}}
        if prof is not None:
            job["profile"] = str(prof)
        jobs.append(job)
    err = _RunBatch({"jobs": jobs}, scratch, threads=threads, extra_env={})
    play = next((ln.strip() for ln in _LogLines(err) if ln.startswith("[play] costdiag_base")), "")

    def _avg(tag: str) -> float:
        wins = _ParseWins(scratch / "wins" / f"costdiag_{tag}.wins")
        if len(wins) != games:
            raise RuntimeError(f"cost diagnostic arm {tag}: {len(wins)} of {games} games recorded")
        return sum(wins.values()) / len(wins)
    return _avg("base"), _avg("reframe"), play

def CostAggregateDiagnostic(deck_path: Path, cards_json: Path, card_names: list[str],
                            games: int = 200, seed: int = 90001, threads: int = 0) -> dict:
    """
    Automated onboarding test for same-turn cost handling. Verdicts:
      NO_COST_INTERACTIONS -- no cost-mechanic cards; base aggregate suffices (no game run).
      COST_NEUTRAL         -- reframe changes nothing within noise; handled by generic credits.
      REFRAME_HELPS        -- base aggregate under-credits; reframe recovers (faster avg). Enable
                              MTG_COST_REFRAME for the deck, or add/verify the mechanic's credit.
      HIGH_DISCOUNT_COMBO  -- reframe floods the fixed budget and plays worse; wants the ACCURATE
                              aggregate (its generic credit), NOT the reframe.
    Metric = avg-turn-to-win (lower = better); delta = reframe_on - base. seed disjoint from the
    regression suite's (1001/2002/3003/700001) so the diagnostic never overlaps its ground truth.
    Runs at the deck's PLAY settings (value_play, else d5 / budget 20) -- see RunCostDiagBatch.
    """
    mechanics = ScanCostMechanics(card_names, cards_json)
    out = {"cost_mechanics": mechanics}
    if not mechanics:
        out["verdict"] = "NO_COST_INTERACTIONS"
        out["detail"]  = "No same-turn cost-interaction cards; the base mana aggregate suffices."
        return out
    try:
        scratch = REPO_ROOT / "logs" / "analyze" / deck_path.stem / "cost_diag"
        base, reframe, play = RunCostDiagBatch(deck_path, games, seed, scratch,
                                               threads or AvailableThreads())
    except RuntimeError as e:
        out["verdict"] = "SKIPPED"
        out["detail"]  = f"cost A/B skipped: {e}"
        return out
    delta = round(reframe - base, 4)
    NOISE = 0.02
    out.update({"avg_base": round(base, 4), "avg_reframe": round(reframe, 4), "delta": delta,
                "games": games, "seed": seed, "play_settings": play})
    if delta <= -NOISE:
        out["verdict"] = "REFRAME_HELPS"
        out["detail"]  = ("base aggregate UNDER-credits this deck's same-turn cost lines; the reframe "
                          "recovers them. Enable MTG_COST_REFRAME for this deck, or add/verify the "
                          "generic credit for its mechanic(s).")
    elif delta >= NOISE:
        out["verdict"] = "HIGH_DISCOUNT_COMBO"
        out["detail"]  = ("reframe floods the fixed-budget search and plays WORSE -- high-discount combo; "
                          "keep the ACCURATE aggregate (generic credit), do NOT enable the reframe.")
    else:
        out["verdict"] = "COST_NEUTRAL"
        out["detail"]  = ("reframe neither helps nor hurts within noise -- cost interactions are already "
                          "handled by the base aggregate's generic credits.")
    return out

# ---------------------------------------------------------------------------
# Discard analysis — per-deck cleanup-discard policy, search-informed
# ---------------------------------------------------------------------------
# Process (user design 2026-08-07, docs/design/per-deck-discard-analysis-phase.md):
#   1. EVIDENCE: replay the deck with the retired probe re-enabled offline
#      (MTG_DISCARD_NODE=0 + MTG_DISCARD_TRACE=1) so every real cleanup discard emits a
#      searched trial table (per-candidate rollout win turn). The search LABELS the decision;
#      no rule is invented from scratch.
#   2. RULES: evaluate candidate visible-info rules against those labels (status quo = the
#      deck's current ranking; spare-copy band; a derived shed-order of names the search
#      likes shedding). Only rules that beat the status quo ON LABELS go to step 3.
#   3. OUTCOME A/B: paired-seed pooled batch, one arm per surviving rule (profile variants in
#      scratch dirs with symlinked sibling models, so arms differ ONLY in discard policy).
#   4. REPORT ONLY: prints the evidence, the label table, the A/B, and a recommendation.
#      Adoption (writing mulligan.spare_copy_band / mulligan.discard_order) is a separate,
#      USER-APPROVED step — this stage never touches the profile.
# A deck whose provider owns its ranking (TreasureHunt) reports DISCARD_INERT here: the probe
# fans the provider's candidate return, which is a single card.

DISCARD_TRACE_HEADER = re.compile(
    r"^\[discard_trace turn=(\d+) depth=(\d+) seed=(\d+) handsize=(\d+) heur=(.+)\]$")
DISCARD_TRACE_CAND = re.compile(
    r"^  discard (.+?) mv=(-?\d+) copies=(\d+) land=([01]) prot=([01]) -> win=(\d+)( \*)?$")

LOSS_TURN = 9   # THE metric: unwon = max_turns + 1


def _RunBatch(manifest: dict, log_dir: Path, threads: int, extra_env: dict,
              drop_prefixes: tuple[str, ...] = ()) -> Path:
    """Run one pooled mtg --batch over `manifest`; return the path of its stderr log.

    stdout and stderr STREAM to files in `log_dir` (batch.out / batch.err) and callers read the
    stderr log line by line. They used to be captured into Python strings, and a traced run
    (MTG_DISCARD_TRACE=1) on a deck that discards constantly writes gigabytes: on Coin Flip
    (2026-12-09) the analyzer held 6.7 GB after the 400-game evidence run, and the next
    subprocess fork failed with [Errno 12] Cannot allocate memory.
    """
    log_dir.mkdir(parents=True, exist_ok=True)
    manifest_path = log_dir / "manifest.json"
    with open(manifest_path, "w", encoding="utf-8") as f:
        json.dump(manifest, f, indent=1)
    env = os.environ.copy()
    env.update(extra_env)
    cmd = [str(GoldfishBin()), "--batch", str(manifest_path), "--threads", str(threads),
           "--game-log-dir", str(log_dir / "wins")]
    err_path = log_dir / "batch.err"
    with open(log_dir / "batch.out", "w", encoding="utf-8") as out_f, \
         open(err_path, "w", encoding="utf-8") as err_f:
        if not drop_prefixes:
            rc = subprocess.run(cmd, stdout=out_f, stderr=err_f, env=env, cwd=REPO_ROOT).returncode
        else:
            # Filter while streaming: lines a caller never parses are not worth gigabytes on disk.
            proc = subprocess.Popen(cmd, stdout=out_f, stderr=subprocess.PIPE, env=env,
                                    cwd=REPO_ROOT, text=True, errors="replace")
            for line in proc.stderr:
                if not line.startswith(drop_prefixes):
                    err_f.write(line)
            rc = proc.wait()
    if rc != 0:
        with open(err_path, "rb") as f:
            f.seek(max(0, err_path.stat().st_size - 500))
            tail = f.read().decode("utf-8", "replace")
        raise RuntimeError(f"batch exited {rc}: {tail}")
    return err_path


def _LogLines(path: Path):
    """Iterate a batch log's lines without loading the file."""
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            yield line.rstrip("\n")


# NOT anchored on the closing "===": the engine's SHED STATS line grew trailing fields
# ("cleanups-that-shed=N  sheds/cleanup=X") and an anchored pattern then silently matched NOTHING,
# so _ShedCensus returned (0, 0, 0) and the stage reported DISCARD_INERT for a deck that sheds
# hundreds of thousands of times in its rollouts (Soldiers 2026-10-04: rollout=467,425 per 4,400
# games). A census that cannot parse its own instrument must fail LOUDLY -- see _ShedCensus.
_SHED_STATS_RE = re.compile(
    r"=== SHED STATS: real=(\d+)\s+rollout=(\d+) \(low-land=(\d+)\)")


def _ShedCensus(deck_path: Path, profile_path: Path, scratch: Path,
                games: int = 40) -> tuple[int, int, int]:
    """(real, rollout, low_land) cleanup sheds -- the denominator the label trace cannot see.

    Short by design: this only has to separate "never reached" from "reached constantly, just not
    where the labeller looks", and the two are orders of magnitude apart.
    """
    manifest = {"jobs": [{
        "name": f"{deck_path.stem}_shedcensus", "deck": str(deck_path),
        "profile": str(profile_path), "games": games, "seed": 930000, "depth": 3,
        "ignore_play_profile": True, "weight": 0}]}
    err = _RunBatch(manifest, scratch / "shed_census", threads=0,
                    extra_env={"MTG_SHED_STATS": "1"})
    m = next((mm for mm in map(_SHED_STATS_RE.search, _LogLines(err)) if mm is not None), None)
    if m is None:
        # Never read an unparseable instrument as "zero sheds" -- that is how DISCARD_INERT was
        # reported for decks that shed constantly.
        raise RuntimeError("shed census: no '=== SHED STATS' line parsed from the batch stderr "
                           "(MTG_SHED_STATS output format changed?)")
    return (int(m.group(1)), int(m.group(2)), int(m.group(3)))


def _ParseWins(path: Path) -> dict[int, int]:
    """Parse a harness-format .wins file (gi wt digest); losses (wt=-1) -> LOSS_TURN."""
    out: dict[int, int] = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            parts = line.split()
            if len(parts) < 2:
                continue
            gi, wt = int(parts[0]), int(parts[1])
            out[gi] = LOSS_TURN if wt < 0 else wt
    return out


def _ParseTraceDecisions(lines) -> list[dict]:
    """Parse [discard_trace] blocks (an iterable of log lines) into decision dicts."""
    decisions: list[dict] = []
    cur = None
    for line in lines:
        h = DISCARD_TRACE_HEADER.match(line)
        if h:
            cur = {"turn": int(h.group(1)), "depth": int(h.group(2)), "seed": int(h.group(3)),
                   "handsize": int(h.group(4)), "heur": h.group(5), "cands": []}
            decisions.append(cur)
            continue
        c = DISCARD_TRACE_CAND.match(line)
        if c and cur is not None:
            cur["cands"].append({"name": c.group(1), "mv": int(c.group(2)),
                                 "copies": int(c.group(3)), "land": c.group(4) == "1",
                                 "prot": c.group(5) == "1", "win": int(c.group(6)),
                                 "opt": c.group(7) is not None})
    # Games finish in any order on a pooled run; sort so the derived order does not depend on that.
    decisions.sort(key=lambda d: (d["seed"], d["turn"]))
    return [d for d in decisions if d["cands"]]


def _RulePick(decision: dict, rule: str, order: list[str]) -> dict | None:
    """The candidate a rule sheds at this decision (None -> falls back to status quo)."""
    cands = decision["cands"]
    if rule == "status_quo":
        for c in cands:
            if c["name"] == decision["heur"]:
                return c
        return cands[0]
    if rule == "band":
        band = [c for c in cands if c["copies"] >= 2 and not c["land"] and not c["prot"]]
        if band:
            return max(band, key=lambda c: c["mv"])
        return None
    if rule == "order":
        for name in order:
            for c in cands:
                if c["name"] == name and not c["prot"]:
                    return c
        return None
    raise ValueError(rule)


def _LabelStats(decisions: list[dict], rule: str, order: list[str]) -> dict:
    """Mean regret (rule pick win - best win) and optimal rate of `rule` over the labels."""
    regret_sum, optimal, n = 0.0, 0, 0
    for d in decisions:
        pick = _RulePick(d, rule, order) or _RulePick(d, "status_quo", order)
        best = min(c["win"] for c in d["cands"])
        regret_sum += pick["win"] - best
        optimal += 1 if pick["win"] == best else 0
        n += 1
    return {"mean_regret": round(regret_sum / n, 4) if n else 0.0,
            "optimal_rate": round(optimal / n, 3) if n else 1.0, "decisions": n}


def _PairedDelta(base: dict[int, int], arm: dict[int, int]) -> dict:
    """Paired per-game stats: mean delta (negative = arm better), t-stat, games changed."""
    gis = sorted(set(base) & set(arm))
    diffs = [arm[g] - base[g] for g in gis]
    n = len(diffs)
    if n == 0:
        return {"n": 0, "mean_delta": 0.0, "t": 0.0, "changed": 0}
    mean = sum(diffs) / n
    var = sum((d - mean) ** 2 for d in diffs) / (n - 1) if n > 1 else 0.0
    t = mean / ((var / n) ** 0.5) if var > 0 else 0.0
    return {"n": n, "mean_delta": round(mean, 5), "t": round(t, 2),
            "changed": sum(1 for d in diffs if d != 0)}


def DiscardAnalysis(deck_path: Path, evidence_games: int, ab_games: int,
                    ab_threads: int = 0) -> dict:
    deck_name = deck_path.stem
    profile_path = deck_path.parent / (deck_name + ".profile.json")
    scratch = REPO_ROOT / "logs" / "discard_analysis" / deck_name
    out: dict = {"deck": deck_name}

    # -- 1. EVIDENCE: searched trial tables from the offline probe -----------------------
    print(f"  [discard] evidence run: {evidence_games} games d3, probe as "
          f"offline labeller...", file=sys.stderr)
    ev_manifest = {"jobs": [{
        "name": f"{deck_name}_evidence", "deck": str(deck_path), "profile": str(profile_path),
        "games": evidence_games, "seed": 930000, "depth": 3, "budget_ms": 10,
        "ignore_play_profile": True, "weight": 0}]}
    err = _RunBatch(ev_manifest, scratch / "evidence",
                    threads=ab_threads or os.cpu_count() or 8,
                    extra_env={"MTG_DISCARD_NODE": "0", "MTG_DISCARD_TRACE": "1"},
                    # MTG_DISCARD_TRACE also turns on the Gamble random-discard line, printed for
                    # every discard INSIDE the search: on Coin Flip ~50K lines/game, 99.9% of an
                    # 84 MB 10-game log, none of it read by _ParseTraceDecisions.
                    drop_prefixes=("[discard] real=0 ",))
    # Persist the trial tables: the residual-case audit (which label-suboptimal decisions are
    # clairvoyance vs a visible-info miss) needs them after the fact. A rename, not a copy: the
    # log can be gigabytes.
    trace_path = scratch / "evidence" / "trace.log"
    os.replace(err, trace_path)
    decisions = _ParseTraceDecisions(_LogLines(trace_path))
    out["evidence"] = {"games": evidence_games, "decisions": len(decisions)}
    if not decisions:
        # ZERO LABELS IS NOT THE SAME AS ZERO DECISIONS. The labeller above parses
        # [discard_trace], emitted inside AIEngine::ChooseDiscard -- the REAL cleanup only. The
        # search's own cleanup (TurnSolver::SimulateEndAndStartNextTurn) sheds too, takes index 0
        # of the same ranking with NO search above it, and is invisible here. A deck can therefore
        # shed zero times in play and hundreds of thousands of times inside the rollouts that pick
        # its plans: KittyEquipment is real=0 / rollout=145,888 per 50 games, and reporting that as
        # DISCARD_INERT once cost a session the wrong conclusion (see
        # docs/design/kitty-tutor-and-discard-heuristics.md §1). Count both callers before deciding
        # there is nothing here.
        real, rollout, lowland = _ShedCensus(deck_path, profile_path, scratch)
        out["evidence"]["shed_census"] = {"real": real, "rollout": rollout, "low_land": lowland}
        if rollout == 0:
            out["verdict"] = "DISCARD_INERT"
            out["detail"] = ("no cleanup shed is reached by EITHER caller (real or rollout); "
                             "no policy to derive.")
            return out
        out["verdict"] = "DISCARD_UNLABELLED"
        out["detail"] = (
            f"no LABELS (the trace covers real sheds only, and this deck sheds {real} times in "
            f"play) -- but the rollout sheds {rollout} times, {lowland} of them with under 4 lands "
            f"out, each taking index 0 of the ranking with no search above it. The stage cannot "
            f"author a rule without labels; BOUND the axis instead before assuming it is inert: "
            f"pair `MTG_SHED_WORST=1` (rollout sheds the LAST-ranked candidate) against the "
            f"default over >=150 games/cell -- see test/tools/kitty_ab/gen_shed_suite_manifest.py. "
            f"A zero delta there means no ranking can pay; a non-zero one means this deck needs a "
            f"policy the labeller structurally cannot see.")
        return out

    # Hand-size buckets: =8 is the easy shed-1-of-8 cleanup; bigger hands (and any future
    # pitch-site labels) are the harder small-margin cases the rule must also survive.
    by_bucket: dict[str, int] = {}
    for d in decisions:
        b = "hand8" if d["handsize"] == 8 else "hand9plus"
        by_bucket[b] = by_bucket.get(b, 0) + 1
    out["evidence"]["by_handsize"] = by_bucket

    # Ambiguity: how often the searched labels themselves near-tie (multiple optimal sheds).
    multi_opt = sum(1 for d in decisions if sum(1 for c in d["cands"] if c["opt"]) > 1)
    out["evidence"]["multi_optimal_rate"] = round(multi_opt / len(decisions), 3)

    # -- 2. RULES vs labels --------------------------------------------------------------
    # Per-name shed stats -> derived shed order (names the search prefers shedding).
    name_stats: dict[str, dict] = {}
    for d in decisions:
        best = min(c["win"] for c in d["cands"])
        seen = set()
        for c in d["cands"]:
            if c["name"] in seen:
                continue
            seen.add(c["name"])
            s = name_stats.setdefault(c["name"], {"offered": 0, "optimal": 0, "regret": 0.0})
            s["offered"] += 1
            s["optimal"] += 1 if c["win"] == best else 0
            s["regret"] += c["win"] - best
    sq = _LabelStats(decisions, "status_quo", [])
    eligible = {n: s for n, s in name_stats.items() if s["offered"] >= 5}
    order = sorted((n for n, s in eligible.items()
                    if s["regret"] / s["offered"] < sq["mean_regret"]),
                   key=lambda n: eligible[n]["regret"] / eligible[n]["offered"])[:8]
    label_table = {"status_quo": sq,
                   "band": _LabelStats(decisions, "band", []),
                   "order": _LabelStats(decisions, "order", order) if order else None}
    out["label_table"] = label_table
    out["derived_order"] = order
    out["name_stats"] = {n: {"offered": s["offered"], "optimal": s["optimal"],
                             "mean_regret": round(s["regret"] / s["offered"], 3)}
                         for n, s in sorted(eligible.items(),
                                            key=lambda kv: kv[1]["regret"] / kv[1]["offered"])}

    # -- 3. OUTCOME A/B: the derived order, trialled via the MTG_DISCARD_ORDER test lever ---
    # (Shipped rules are PROVIDER-owned -- user ruling 2026-08-07 -- so the arm uses the
    # testing-only env lever, not a shipped config. The band is a LABEL-ONLY hypothesis: it
    # lost to authored orders on every deck where duplicates mattered, so it has no engine
    # support; if a deck's labels ever demand it, implement it in that deck's provider.)
    out["ab"] = {}
    if order and label_table["order"]["mean_regret"] < sq["mean_regret"]:
        def _arm_jobs(tag: str) -> list[dict]:
            return [{"name": f"{deck_name}_{tag}_d0", "deck": str(deck_path),
                     "profile": str(profile_path), "games": ab_games, "seed": 910000,
                     "depth": 0, "budget_ms": 0, "ignore_play_profile": True, "weight": 0,
                     "flags": {"MTG_DISCARD_ORDER_ACTIVE": tag == "order"}},
                    {"name": f"{deck_name}_{tag}_d3", "deck": str(deck_path),
                     "profile": str(profile_path), "games": ab_games // 5, "seed": 920000,
                     "depth": 3, "budget_ms": 10, "ignore_play_profile": True, "weight": 0,
                     "flags": {"MTG_DISCARD_ORDER_ACTIVE": tag == "order"}}]
        print("  [discard] outcome A/B: order arm (MTG_DISCARD_ORDER lever) vs control, "
              "paired seeds...", file=sys.stderr)
        threads = ab_threads or AvailableThreads()
        _RunBatch({"jobs": _arm_jobs("control") + _arm_jobs("order")}, scratch / "ab",
                  threads=threads, extra_env={"MTG_DISCARD_ORDER": ";".join(order)})
        res = {}
        for cfg in ("d0", "d3"):
            base = _ParseWins(scratch / "ab" / "wins" / f"{deck_name}_control_{cfg}.wins")
            arm = _ParseWins(scratch / "ab" / "wins" / f"{deck_name}_order_{cfg}.wins")
            res[cfg] = _PairedDelta(base, arm)
        out["ab"]["order"] = res
        arms = {"order": {"discard_order": order}}
    else:
        arms = {}

    # -- 4. RECOMMENDATION (report only; adoption is user-approved) ----------------------
    best_tag, best_delta = None, 0.0
    for tag, res in out["ab"].items():
        # Adopt-worthy: SIGNIFICANTLY better (|t| >= 2) in at least one config and
        # significantly worse in none -- an insignificant positive delta is noise, not a veto.
        deltas = [res[c]["mean_delta"] for c in res]
        ts = [res[c]["t"] for c in res]
        if (any(d < 0 and abs(t) >= 2 for d, t in zip(deltas, ts))
                and not any(d > 0 and abs(t) >= 2 for d, t in zip(deltas, ts))):
            total = sum(deltas)
            if total < best_delta:
                best_tag, best_delta = tag, total
    if best_tag:
        out["verdict"] = "RULE_FOUND"
        out["recommendation"] = {"policy": arms[best_tag], "arm": best_tag,
                                 "summed_delta": round(best_delta, 5)}
        out["detail"] = (f"'{best_tag}' beats the current ranking on search labels AND on the "
                         f"paired outcome A/B; on user approval, implement it as the deck "
                         f"provider's CleanupDiscardCandidates override (rules are "
                         f"provider-owned; see HinataProvider for the simple-order shape).")
    elif sq["mean_regret"] > 0.1 and sq["optimal_rate"] < 0.9:
        out["verdict"] = "NO_RULE_CONSIDER_SEARCH"
        out["detail"] = (f"status quo leaves {sq['mean_regret']:.2f} mean label regret "
                         f"({(1-sq['optimal_rate'])*100:.0f}% of decisions suboptimal) but no "
                         f"candidate rule captured it -- a candidate for the searched-width "
                         f"escalation (a few options searched via Plan::discard_choice).")
    else:
        out["verdict"] = "STATUS_QUO_OK"
        out["detail"] = "the current ranking is at or near the searched optimum on this deck."
    return out


# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------

def Main():
    args      = ParseArgs()
    deck_path = Path(args.decklist).resolve()
    cards_json = Path(args.cards_json).resolve() if args.cards_json else CARDS_JSON

    if not deck_path.exists():
        print(f"Error: decklist not found: {deck_path}", file=sys.stderr)
        sys.exit(1)

    # Standalone discard-analysis stage (also runs as stage 8 of the full flow). Report only;
    # adoption of the recommended policy is a separate, user-approved provider override.
    if args.discard_analysis:
        result = DiscardAnalysis(deck_path, args.discard_evidence_games, args.discard_ab_games,
                                 args.discard_ab_threads)
        print(json.dumps(result, indent=2))
        return

    # 1. Parse
    deck_counts = LoadDeckCounts(deck_path)
    card_names  = list(deck_counts.keys())
    side_counts = LoadDeckCounts(deck_path, "side")
    side_names  = list(side_counts.keys())

    # 2. Coverage -- over the mainboard PLUS any sideboard the deck can actually reach.
    # A wish deck's sideboard is not optional colour: on EldraziDisplacerFlicker both win
    # conditions (Essence Depleter, Dimensional Infiltrator) live there, and scanning the
    # mainboard alone reported a clean two-card gap while staying silent on them.
    reach       = SideboardReachability(card_names, side_names, cards_json,
                                        offline=getattr(args, "offline", False))
    # Only the REACHABLE sideboard names are held to a mainboard card's standard. For an
    # unrestricted wish that is the whole sideboard (unchanged); for a name-restricted one
    # (Legion Angel) it is just the copies it can name, so the cards sitting beside them are not
    # reported as gaps the rules make impossible to ever reach.
    scanned     = card_names + [n for n in reach["names"] if n not in card_names]
    boards      = {n: "main" for n in card_names}
    for n in side_names:
        boards.setdefault(n, "side")

    implemented = LoadImplementedNames(cards_json)
    missing     = [n for n in scanned if n not in implemented]
    existing    = [n for n in scanned if n in implemented]
    coverage    = CheckExistingCoverage(existing, cards_json, boards)
    doubler_gaps = EnterDoublerReviewGaps(existing, cards_json)
    aura_gaps = BlinkedAuraGaps(existing, cards_json)
    for rec in coverage:
        for gaps in (doubler_gaps, aura_gaps):
            if rec["card"] in gaps:
                rec.setdefault("gaps", []).append(gaps[rec["card"]])
                rec["status"] = "partial"

    report = {
        "deck":     deck_path.stem,
        "cards":    card_names,
        "sideboard": {
            "cards":     side_names,
            "reachable": reach["reachable"],
            "reachable_names":   reach["names"],
            "unreachable_names": reach["unreachable"],
            "via":       reach["via"],
            "reason":    reach["reason"],
        },
        "missing":  missing,
        "coverage": coverage,
        # Engine-inferred card dependency edges (review item: a missing edge here means the
        # implementation lacks the param that would derive it -- same class as a coverage gap).
        "dependency_map": DeriveDependencyMap(existing, cards_json),
        "fetch_hold_review": FetchHoldReview(scanned, cards_json),
    }

    if args.coverage_only:
        print(json.dumps(report, indent=2))
        # HARD-STOP on missing OR partial gaps (workstream 2 / verify_deck.py 3). A `partial`
        # is an implemented clause the coverage scan could not confirm and that carries NO
        # deferral bracket note -- exactly the "hand-waved the gist" gap the process must not let
        # exit 0. A genuine deferral is reclassified `deferred` (status stays `full`) by a bracket
        # note, so signing one off keeps this green. This aligns the tool with the spine, which
        # already treats `partial` as a blocking finding.
        partial = [c for c in coverage if c.get("status") == "partial"]
        sys.exit(1 if (missing or partial) else 0)

    # 3. Block on missing cards
    if missing:
        report["error"] = (
            f"{len(missing)} card(s) missing from the database. "
            "Implement them first, then re-run without --coverage-only."
        )
        print(json.dumps(report, indent=2))
        sys.exit(1)

    # 4. (was: stamp vial_target_mv into the profile) -- REMOVED 2026-09-29. Aether Vial's charge
    #    ceiling is a function of the DECKLIST, so the engine derives it per game in
    #    GoldFishRunner::StampDeckTraits. Writing it into a profile gave three separate screens a
    #    silently-inert Vial whenever the profile came from a different list (or predated the key).

    # 5. Rebuild
    if not args.no_rebuild:
        if not RebuildProject():
            sys.exit(1)

    # 6. Analyze
    print("  Running analyzer (generating profile)...", file=sys.stderr)
    analysis = RunAnalyzer(deck_path, cards_json, seed=args.analyzer_seed)

    # Write card scores and threshold into the profile if the analyzer produced them.
    profile_updates: dict = {}
    if "card_scores" in analysis:
        profile_updates["card_scores"] = analysis["card_scores"]
    if "hand_score_threshold" in analysis:
        profile_updates["hand_score_threshold"] = analysis["hand_score_threshold"]
    if profile_updates:
        UpdateDeckProfile(deck_path, profile_updates)

    report["analysis"] = analysis

    # 7. Cost-aggregate diagnostic — automated onboarding test for same-turn cost handling.
    if not args.no_cost_diagnostic:
        print("  Running cost-aggregate diagnostic (reframe A/B)...", file=sys.stderr)
        try:
            diag = CostAggregateDiagnostic(deck_path, cards_json, existing,
                                           games=args.cost_diag_games)
        except Exception as e:  # never let the diagnostic sink the analysis
            diag = {"verdict": "ERROR", "detail": str(e)}
        report["cost_diagnostic"] = diag
        print(f"  Cost diagnostic: {diag.get('verdict')} — {diag.get('detail', '')}", file=sys.stderr)

    # 8. Discard analysis — search-informed per-deck discard policy (report only; adoption of
    # the recommendation is a separate, user-approved profile edit).
    print("  Running discard analysis (search-labelled evidence + rule A/B)...", file=sys.stderr)
    try:
        da = DiscardAnalysis(deck_path, args.discard_evidence_games, args.discard_ab_games,
                             args.discard_ab_threads)
    except Exception as e:  # never let the diagnostic sink the analysis
        da = {"verdict": "ERROR", "detail": str(e)}
    report["discard_analysis"] = da
    print(f"  Discard analysis: {da.get('verdict')} — {da.get('detail', '')}", file=sys.stderr)

    # 9. EXPECTED provider policies (USER 2026-11-20: "the analysis should be given a warning if we don't override the
    # policy ... this should be a red flag"). Same check as verify_deck.py's blocking `provider_policy` gate; printed
    # LOUDLY here and recorded in the report so a deck riding the engine's searched default cannot pass unnoticed.
    try:
        sys.path.insert(0, str(Path(__file__).resolve().parent))
        import verify_deck  # noqa: E402  (scripts/ sibling)
        g = verify_deck.gate_provider_policy(deck_path, _CostDiagProfile(Path(deck_path)))
        report["provider_policy"] = {"status": g.status, "summary": g.summary,
                                     "findings": [d for _, d in g.findings]}
        if g.status != "PASS":
            print("\n  !!!!!!!! PROVIDER POLICY RED FLAG !!!!!!!!", file=sys.stderr)
            print(f"  {g.summary}", file=sys.stderr)
            for _, d in g.findings:
                print(f"    * {d}", file=sys.stderr)
            print("  !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!\n", file=sys.stderr)
    except Exception as e:  # never let the check sink the analysis; an error is itself reported
        report["provider_policy"] = {"status": "ERROR", "summary": str(e), "findings": []}
        print(f"  provider policy check ERROR: {e}", file=sys.stderr)

    print(json.dumps(report, indent=2))

if __name__ == "__main__":
    Main()
