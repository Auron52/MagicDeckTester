// Resolution order of the heuristic defaults file (src/core/HeuristicDefaults.h). Built on temp
// directories only, so it does not depend on where the real tree or build dir lives.
//
// The defect it pins: the file was found ONLY by walking up from the executable, so a worktree binary
// whose build/ is a link onto the primary's build volume read the PRIMARY checkout's file. The baked
// source tree (rule c) now comes first.
#include <doctest/doctest.h>
#include "core/HeuristicDefaults.h"

#include <filesystem>
#include <fstream>
#include <random>
#include <string>

namespace fs = std::filesystem;

namespace {

// A fresh scratch directory under the system temp dir, removed on scope exit.
struct TempRoot
{
    fs::path root;
    TempRoot()
    {
        std::random_device rd;
        root = fs::temp_directory_path() / ("mtg_hdpath_" + std::to_string(rd()) + "_" + std::to_string(rd()));
        fs::create_directories(root);
    }
    ~TempRoot() { std::error_code ec; fs::remove_all(root, ec); }
};

void WriteFile(const fs::path& p, const std::string& body)
{
    fs::create_directories(p.parent_path());
    std::ofstream(p) << body;
}

const fs::path kRel = kHeuristicDefaultsRel;

// Layout mirroring the devcontainer: a PRIMARY checkout whose build/ holds a worktree's build dir, and the
// worktree (the baked source tree) somewhere else. Both trees carry a defaults file.
struct Layout
{
    TempRoot t;
    fs::path primary, worktree, exe;
    Layout()
    {
        primary  = t.root / "primary";
        worktree = t.root / "elsewhere" / "wt";
        WriteFile(primary / kRel, "# primary\nMTG_PRIMARY=1\n");
        WriteFile(worktree / kRel, "# worktree\nMTG_WORKTREE=1\n");
        exe = primary / "build" / "wt" / "wt" / "Release" / "mtg";
        WriteFile(exe, "");
    }
};

}  // namespace

TEST_CASE("heuristic defaults path: the baked source tree wins over the walk up from the executable")
{
    Layout L;
    const RepoPathResolution r = ResolveHeuristicDefaultsFileFrom(kRel, nullptr, L.worktree, L.exe);
    CHECK(std::string(r.via) == "source-tree");
    CHECK(r.path == L.worktree / kRel);
    const auto lines = ReadHeuristicDefaults(r.path);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0].first == "MTG_WORKTREE");
}

TEST_CASE("heuristic defaults path: a baked tree WITHOUT the file is authoritative (no borrowing)")
{
    Layout L;
    fs::remove(L.worktree / kRel);
    const RepoPathResolution r = ResolveHeuristicDefaultsFileFrom(kRel, nullptr, L.worktree, L.exe);
    CHECK(std::string(r.via) == "source-tree");
    CHECK(r.path == L.worktree / kRel);
    CHECK(ReadHeuristicDefaults(r.path).empty());     // absent -> no defaults, never the primary's
}

TEST_CASE("heuristic defaults path: a vanished source tree falls back to the walk up from the executable")
{
    Layout L;
    fs::remove_all(L.worktree);
    const RepoPathResolution r = ResolveHeuristicDefaultsFileFrom(kRel, nullptr, L.worktree, L.exe);
    CHECK(std::string(r.via) == "exe-walk");
    CHECK(r.path == L.primary / kRel);
    // ...and so does a binary with no baked tree at all.
    const RepoPathResolution n = ResolveHeuristicDefaultsFileFrom(kRel, nullptr, fs::path{}, L.exe);
    CHECK(std::string(n.via) == "exe-walk");
    CHECK(n.path == L.primary / kRel);
}

TEST_CASE("heuristic defaults path: the walk takes the NEAREST tree above the executable")
{
    Layout L;
    const fs::path nested = L.primary / "build" / "wt" / "wt" / kRel;   // build.sh's `src` link stand-in
    WriteFile(nested, "MTG_NESTED=1\n");
    const RepoPathResolution r = ResolveHeuristicDefaultsFileFrom(kRel, nullptr, fs::path{}, L.exe);
    CHECK(std::string(r.via) == "exe-walk");
    CHECK(r.path == nested);
}

TEST_CASE("heuristic defaults path: nothing found anywhere -> CWD-relative")
{
    TempRoot t;
    const fs::path exe = t.root / "bin" / "mtg";
    WriteFile(exe, "");
    const RepoPathResolution r = ResolveHeuristicDefaultsFileFrom(kRel, nullptr, t.root / "gone", exe);
    CHECK(std::string(r.via) == "cwd");
    CHECK(r.path == kRel);
    const RepoPathResolution e = ResolveHeuristicDefaultsFileFrom(kRel, nullptr, fs::path{}, fs::path{});
    CHECK(std::string(e.via) == "cwd");
}

TEST_CASE("heuristic defaults path: the env override beats the baked tree; an absolute path beats both")
{
    Layout L;
    const fs::path pinned = L.t.root / "staged" / "defaults.env";
    WriteFile(pinned, "MTG_PINNED=7\n");
    const std::string pinned_s = pinned.string();
    const RepoPathResolution r = ResolveHeuristicDefaultsFileFrom(kRel, pinned_s.c_str(), L.worktree, L.exe);
    CHECK(std::string(r.via) == "env:MTG_HEURISTIC_DEFAULTS_FILE");
    CHECK(r.path == pinned);
    const auto lines = ReadHeuristicDefaults(r.path);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0].second == "7");
    // An empty override is unset.
    CHECK(std::string(ResolveHeuristicDefaultsFileFrom(kRel, "", L.worktree, L.exe).via) == "source-tree");
    // An explicit absolute path is used as given, override or not.
    const fs::path abs = L.primary / kRel;
    const RepoPathResolution a = ResolveHeuristicDefaultsFileFrom(abs, pinned_s.c_str(), L.worktree, L.exe);
    CHECK(std::string(a.via) == "absolute");
    CHECK(a.path == abs);
}

TEST_CASE("heuristic defaults path: the general resolver never consults the defaults override")
{
    Layout L;
    WriteFile(L.worktree / "src/cards/data/cards.json", "{}");
    const RepoPathResolution r = ResolveRepoRelativeFrom("src/cards/data/cards.json", L.worktree, L.exe);
    CHECK(std::string(r.via) == "source-tree");
    CHECK(r.path == L.worktree / "src/cards/data/cards.json");
}

TEST_CASE("heuristic defaults file parsing: comments, blanks, malformed and empty keys are skipped")
{
    TempRoot t;
    const fs::path f = t.root / "d.env";
    WriteFile(f, "# comment\n\n  MTG_A = 1 \nnot a line\n=nokey\nMTG_B=x=y\r\n");
    const auto lines = ReadHeuristicDefaults(f);
    REQUIRE(lines.size() == 2);
    CHECK(lines[0] == std::pair<std::string, std::string>("MTG_A", "1"));
    CHECK(lines[1] == std::pair<std::string, std::string>("MTG_B", "x=y"));
    CHECK(ReadHeuristicDefaults(t.root / "missing.env").empty());
}

TEST_CASE("heuristic defaults path: this test binary bakes a source tree that holds the real file")
{
    const fs::path src = BuildSourceDir();
    REQUIRE_FALSE(src.empty());
    CHECK(fs::is_regular_file(src / kRel));
    CHECK(ResolveHeuristicDefaultsPath(kRel) == src / kRel);
}
