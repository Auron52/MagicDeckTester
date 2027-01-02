#!/usr/bin/env python3
"""Flag characteristic reads taken straight off a hand / library / graveyard / exile card.

Those cards are name-only placeholders (DeckLoader::MakePlaceholder): IsLand(), m_mana_cost, subtypes,
colours, keywords and P/T are always empty on them. Read them through ZoneCard(c) or LookupCached(c)->card
instead (docs/design/placeholder-card-reads.md). A legitimate read carries "zone-read-ok: <why>" in a
comment on its own line or the line above; on a function's `Card` parameter it covers the whole function.

    python3 test/lib/zone_card_read_check.py [file ...]      # exit 1 on any finding, 2 if its own self-test fails

What it follows: zone[i].X, zone.back().X, a variable / reference / pointer / iterator / range-for / lambda
parameter bound to a zone element, a Permanent whose card is one, and a zone element passed to a helper that reads its Card argument raw.
What it cannot follow: a card copied through a struct field or returned by a function. A clean run is
therefore not a proof.
"""
import bisect
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FIELD = (r"(?:Is(?:Land|Creature|Instant|Sorcery|Enchantment|Artifact|Planeswalker|PermanentCard|Multicolored|"
         r"Colorless|MonoColored)|Has(?:Type|Supertype|Color|Keyword)|ColorCount|m_(?:mana_cost|subtypes|power|"
         r"toughness|type_mask|supertype_mask|color_mask|keyword_mask))\b")
READ = re.compile(r"(\.|->)\s*(" + FIELD + ")")
VEC = re.compile(r"\b(?:std::)?(?:vector|deque|array|optional)\s*<\s*(?:const\s+)?Card\s*(?:,[^>]*)?>\s*[&*]?\s*(\w+)")
DECL = re.compile(r"(?<![\w.>])(?:const\s+)?(auto|(?:\w+::)*[A-Za-z_]\w*(?:<[^<>;{}()]*(?:<[^<>;{}()]*>)?[^<>;{}()]*>)?)"
                  r"(?:\s+const)?(?:\s*[&*]+\s*(?:const\s+)?|\s+)([A-Za-z_]\w*)\s*(?=[=:;,){\[(])")
PUT = re.compile(r"\b(\w+)\s*\.\s*card\s*=\s*([^;,=?]+)(?=[;,])")
NOT_TYPE = {"return", "else", "case", "goto", "new", "delete", "throw", "using", "namespace", "typename", "struct",
            "class", "enum", "operator", "sizeof", "co_return", "public", "private", "template"}
ZONES = {"hand", "library", "graveyard", "exile", "sideboard"}


def blank(text):
    """Comments and string literals replaced by spaces, same length."""
    pat = re.compile(r'//[^\n]*|/\*.*?\*/|R"(\w*)\(.*?\)\1"|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])\'', re.S)
    return pat.sub(lambda m: re.sub(r"[^\n]", " ", m.group(0)), text)


class Source:
    def __init__(self, path, text):
        self.path, self.t, self.text_lines = path, blank(text), text.split("\n")
        self.lines = [m.start() for m in re.finditer("^", text, re.M)]
        self.match, self.parent, self.opens = {}, {}, []
        stack = []
        for m in re.finditer(r"[(){}\[\]]", self.t):
            c, i = m.group(0), m.start()
            if c in "({[":
                self.parent[i] = stack[-1] if stack else -1
                self.opens.append(i)
                stack.append(i)
            elif stack:
                j = stack.pop()
                self.match[j] = i
                self.match[i] = j
        self.decls = {}
        for m in DECL.finditer(self.t):
            if m.group(1) not in NOT_TYPE:
                self.decls.setdefault(m.group(2), []).append((m.start(), m.end(2), m.group(1)))

    def line(self, pos):
        return bisect.bisect_right(self.lines, pos)

    def enclosing(self, pos):
        k = bisect.bisect_left(self.opens, pos) - 1
        o = self.opens[k] if k >= 0 else -1
        while o >= 0 and self.match.get(o, len(self.t)) < pos:
            o = self.parent[o]
        return o

    def scope_end(self, pos):
        o = self.enclosing(pos)
        if o < 0:
            return len(self.t)
        end = self.match.get(o, len(self.t))
        if self.t[o] != "(":
            return end
        m = re.compile(r"[{;]").search(self.t, end)       # parameter or for-header: the body that follows
        if not m:
            return len(self.t)
        return self.match.get(m.start(), len(self.t)) if m.group(0) == "{" else m.start()

    def receiver(self, dot):
        """The postfix expression that ends just before `dot`."""
        t, i = self.t, dot
        while True:
            while i > 0 and t[i - 1].isspace():
                i -= 1
            if i and t[i - 1] in ")]":
                i = self.match.get(i - 1, 0)
                while i > 0 and t[i - 1].isspace():
                    i -= 1
                if i and (t[i - 1].isalnum() or t[i - 1] in "_)]"):
                    continue
                return t[i:dot].strip()
            j = i
            while i > 0 and (t[i - 1].isalnum() or t[i - 1] == "_"):
                i -= 1
            if i == j:
                return t[i:dot].strip()
            k = i
            while k > 0 and t[k - 1].isspace():
                k -= 1
            if k and t[k - 1] == ".":
                i = k - 1
            elif t[max(0, k - 2):k] in ("->", "::"):
                i = k - 2
            else:
                return t[i:dot].strip()


def unwrap(e):
    e = e.strip()
    while True:
        m = re.fullmatch(r"(?:std::move|std::as_const|\*|&)\s*\((.*)\)|[&*]\s*(.*)|\((.*)\)", e, re.S)
        if not m:
            return e
        e = next(g for g in m.groups() if g is not None).strip()


class Checker:
    def __init__(self, sources):
        self.sources = sources
        self.vectors = set(ZONES)
        for s in sources:
            self.vectors.update(m.group(1) for m in VEC.finditer(s.t))
        self.memo = {}

    def is_vector(self, s, e, pos, depth=0):
        e = unwrap(e)
        last = re.search(r"(\w+)$", e)
        if not last:
            return False
        if re.fullmatch(r"\w+", e):
            d = self.decl(s, e, pos)
            if d:
                if re.search(r"\bCard\s*(?:,[^>]*)?>", d[2]) and "*" not in d[2]:
                    return True
                if d[2] == "auto" and depth < 4:
                    return self.is_vector(s, self.init(s, d)[1], d[0], depth + 1)
                return False
        return last.group(1) in self.vectors and not e.startswith("battlefield")

    def decl(self, s, name, pos):
        for d in reversed(s.decls.get(name, [])[:bisect.bisect_left(s.decls.get(name, []), (pos,))]):
            if pos - d[0] > 400000:
                return None
            if s.scope_end(d[0]) >= pos:
                return d
        return None

    def init(self, s, d):
        """(separator, initialiser text) of a declaration."""
        t, i = s.t, d[1]
        while t[i].isspace():
            i += 1
        sep = t[i]
        if sep not in "=:({":
            return sep, ""
        depth, j = 0, i + 1
        while j < len(t):
            c = t[j]
            if c in "([{":
                j = s.match.get(j, len(t))
            elif c in ")]};" or (c == "," and depth == 0):
                break
            j += 1
        return sep, t[i + 1:j].strip()

    def is_zone_card(self, s, e, pos, depth=0):
        """Does expression `e`, evaluated at `pos`, name a raw zone card?"""
        e = unwrap(e)
        if depth > 4 or not e or ("?" in e and re.search(r"(?:->|\.)\s*card\b", e)):   # `d ? d->card : hand[i]`
            return False
        m = re.fullmatch(r"(.*?)\s*(?:\[[^\[\]]*(?:\[[^\[\]]*\][^\[\]]*)*\]|\.\s*(?:front|back|at|begin|rbegin|end)\s*"
                         r"\((?:[^()]|\([^()]*\))*\))", e, re.S)
        if m and self.is_vector(s, m.group(1), pos):
            return True
        if not re.fullmatch(r"\w+", e):
            return False
        d = self.decl(s, e, pos)
        if not d or d[2] not in ("auto", "Card"):
            return False
        key = (s.path, d[0])
        if key not in self.memo:
            self.memo[key] = False
            self.memo[key] = self.bound(s, d, depth)
        return self.memo[key]

    def bound(self, s, d, depth):
        sep, init = self.init(s, d)
        if sep == ":":
            return self.is_vector(s, init, d[0])
        if sep == "=":
            if re.match(r"(?:std::)?(?:find_if|find_if_not|min_element|max_element)\s*\(", init):
                return self.algo(s, init, d[0])
            return self.is_zone_card(s, init, d[0], depth + 1)
        if sep in ",)":                                    # a lambda handed to an algorithm over a zone
            o = s.enclosing(d[0])
            k = o - 1
            while k > 0 and s.t[k].isspace():
                k -= 1
            if o >= 0 and s.t[k] == "]" and s.t[o] == "(":
                call = s.enclosing(s.match.get(k, k))
                if call >= 0 and s.t[call] == "(":
                    return self.algo(s, s.t[call:s.match.get(k, k)], d[0])
        return False

    def algo(self, s, text, pos):
        m = re.search(r"\(\s*(?:\w+::)*(?:c?begin\s*\((.*?)\)|(.*?)\.\s*c?r?begin\s*\(\))\s*[,+]", text, re.S)
        return bool(m) and self.is_vector(s, m.group(1) or m.group(2), pos)

    @staticmethod
    def fallback(s, pos):
        """`d ? d->card.X : c.X` reads the placeholder only when there is no definition."""
        start = max(s.t.rfind(ch, 0, pos) for ch in ";{}")
        return re.search(r"\?(?:[^?;]*)(?:->|\.)\s*card\b[^?;]*:[^?:;]*$", s.t[start + 1:pos + 1], re.S) is not None

    def param(self, s, e, pos):
        """(helper name, key, argument index) when `e` is a `Card` parameter of an enclosing function or lambda."""
        e = unwrap(e)
        d = self.decl(s, e, pos) if re.fullmatch(r"\w+", e) else None
        if not d or d[2] != "Card" or self.init(s, d)[0] not in ",)":
            return None
        o = s.enclosing(d[0])
        if o < 0 or s.t[o] != "(" or self.allowed(s, d[0]):
            return None
        head = s.t[max(0, o - 200):o]
        n = re.search(r"([A-Za-z_]\w*)\s*=\s*\[[^\]]*\]\s*$", head)
        index = len(self.args(s, o, d[0])) - 1
        if n:
            return n.group(1), (s.path, o - len(head) + n.start(1)), index
        n = re.search(r"([A-Za-z_]\w*)\s*$", head)
        if not n or n.group(1) in ("if", "for", "while", "switch", "return", "catch"):
            return None
        return n.group(1), (s.path if s.path.endswith(".cpp") else "", -1), index

    def raw_helpers(self):
        """name -> {key -> argument positions} of `Card` parameters read raw, directly or through another helper."""
        out = {}

        def note(hit):
            if hit:
                out.setdefault(hit[0], {}).setdefault(hit[1], set()).add(hit[2])

        def size():
            return sum(len(a) for keys in out.values() for a in keys.values())

        for s in self.sources:
            for m in READ.finditer(s.t):
                if not self.fallback(s, m.start()) and not self.allowed(s, m.start()):
                    note(self.param(s, s.receiver(m.start()), m.start()))
        before = -1
        while before != size():
            before = size()
            for s, pos, name, arg in list(self.calls(out)):
                if not self.allowed(s, pos):
                    note(self.param(s, arg, pos))
        return out

    def calls(self, helpers):
        """(source, position, name, argument) of every call that hands a helper the argument it reads raw."""
        if not helpers:
            return
        pat = re.compile(r"(?<![\w.>])(" + "|".join(sorted(map(re.escape, helpers))) + r")\s*\(")
        for s in self.sources:
            for m in pat.finditer(s.t):
                name, o = m.group(1), m.end() - 1
                local = self.decl(s, name, m.start())
                keys = helpers[name]
                where = set()
                if local and local[2] == "auto":
                    where |= keys.get((s.path, local[1] - len(name)), set())
                else:
                    where |= keys.get((s.path, -1), set()) | keys.get(("", -1), set())
                if where and not self.fallback(s, m.start()):
                    args = self.args(s, o)
                    for k in sorted(where):
                        if k < len(args):
                            yield s, m.start(), name, args[k].strip()

    @staticmethod
    def allowed(s, pos):
        ln = s.line(pos)
        return any("zone-read-ok:" in s.text_lines[k] for k in (ln - 1, ln - 2) if k >= 0)

    @staticmethod
    def args(s, o, upto=None):
        end = s.match.get(o, o)
        stop = end if upto is None else upto
        out, a, j = [], o + 1, o + 1
        while j < stop:
            if s.t[j] in "([{":
                j = s.match.get(j, stop)
            elif s.t[j] == ",":
                out.append(s.t[a:j])
                a = j + 1
            j += 1
        out.append(s.t[a:stop])
        return out

    def run(self):
        found = {}
        for s in self.sources:
            for m in READ.finditer(s.t):
                e = s.receiver(m.start())
                if self.is_zone_card(s, e, m.start()) and not self.fallback(s, m.start()):
                    found.setdefault((s, s.line(m.start())), (m.start(), e + m.group(1) + m.group(2)))
            for m in PUT.finditer(s.t):
                d = self.decl(s, m.group(1), m.start())     # a battlefield permanent needs the definition's card
                if d and d[2] == "Permanent" and self.is_zone_card(s, m.group(2), m.start()):
                    found.setdefault((s, s.line(m.start())), (m.start(), m.group(0)))
        for s, pos, name, arg in self.calls(self.raw_helpers()):
            if self.is_zone_card(s, arg, pos):
                found.setdefault((s, s.line(pos)), (pos, f"{name}({arg})"))
        return [(s.path, ln, " ".join(what.split())) for (s, ln), (pos, what) in
                sorted(found.items(), key=lambda kv: (kv[0][0].path, kv[0][1])) if not self.allowed(s, pos)]


BAD = """
struct P { std::vector<Card> hand; };
bool Raw(const Card& c) { return c.IsLand(); }
bool Outer(const Card& k) { return Raw(k); }
void f(const P& p, const std::vector<Card>& looked) {
    if (p.hand[i].IsLand()) {}                                                   // BAD
    if (p.hand.back().m_mana_cost.ManaValue() > 2) {}                            // BAD
    for (const Card& c : p.hand) { if (!x && c.HasType(CardType::Artifact)) {} } // BAD
    const auto& h = p.hand; const Card& q = h[static_cast<std::size_t>(i)];
    if (q.m_subtypes.size()) {}                                                  // BAD
    std::any_of(h.begin(), h.end(), [](const Card& c) { return c.IsCreature(); }); // BAD
    auto it = std::find_if(p.library.begin(), p.library.end(), g);
    if (it->IsLand()) {}                                                         // BAD
    if (Outer(looked[0])) {}                                                     // BAD
    Permanent m; m.card = p.hand[0];                                             // BAD
}
"""
GOOD = """
void f(const P& p) {
    for (const Card& c : p.hand) { const CardDefinition* d = L(c); if (d->card.IsLand()) {} if (ZoneCard(c).IsLand()) {} }
    const Card& z = d ? d->card : p.hand[i]; if (z.IsLand()) {}
    const bool b = d ? d->card.IsLand() : p.hand[i].IsLand();
    for (const Permanent& q : p.battlefield) { if (q.card.IsLand()) {} }
    for (const Card& c : p.hand) { use(c.m_name); } for (const Permanent& c : bf) { if (c.card.IsLand()) {} }
    if (p.hand[i].IsLand()) {}   // zone-read-ok: example
}
"""


def self_test():
    """The patterns above are flagged line for line; a checker that stopped seeing them must not pass the tree."""
    want = [n for n, line in enumerate(BAD.split("\n"), 1) if "// BAD" in line]
    got = [ln for _, ln, _ in Checker([Source("bad.cpp", BAD)]).run()]
    clean = Checker([Source("good.cpp", GOOD)]).run()
    if got != want or clean:
        print(f"zone_card_read_check: SELF-TEST FAILED: flagged {got}, expected {want}; false alarms {clean}")
        sys.exit(2)


def main():
    self_test()
    argv = [a for a in sys.argv[1:] if not a.startswith("--")]
    paths = [Path(a) for a in argv] or sorted(p for d in ("src/ai", "src/core") for p in (ROOT / d).glob("*")
                                               if p.suffix in (".cpp", ".h"))
    found = Checker([Source(str(p), p.read_text(encoding="utf-8")) for p in paths]).run()
    for path, ln, what in found:
        print(f"{path}:{ln}: {what}")
    print(f"zone_card_read_check: {len(found)} raw read(s) of a hand / library / graveyard / exile card")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
