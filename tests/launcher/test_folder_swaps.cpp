// The player's own files through every stop of an update and an uninstall (BT-174; docs/launcher.md, The player's files
// in a game's folder). A stop is a throw out of disk_step, called before each change on disk: nothing after it runs,
// as a process stopped there.
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "check.h"
#include "frontend/sdl/family_games.h"
#include "frontend/sdl/sdl_games.h"
#include "rekit/folder_update.h"
#include "rekit/game_folder.h"
#include "rekit/hash.h"
#include "rekit/manifest.h"

#include <archive.h>
#include <archive_entry.h>

namespace {
namespace fs = std::filesystem;
namespace g = sdlfe::games;
using Files = std::map<std::string, std::string>;  // relative path, contents

#if defined(_WIN32)
const std::string kProgram = "mw3.exe";
#else
const std::string kProgram = "mw3";
#endif

g::u::Game mw3() { return upgrades::update::game_at(sdlfe::kMw3At); }

void put(const fs::path& f, const std::string& text) {
  std::error_code ec;
  fs::create_directories(f.parent_path(), ec);
  std::ofstream(f, std::ios::binary) << text;
}
void put_all(const fs::path& d, const Files& files) {
  for (const auto& [p, text] : files) put(d / p, text);
}
std::string read(const fs::path& f) {
  std::ifstream in(f, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}
Files tree(const fs::path& d) {
  Files out;
  std::error_code ec;
  for (auto it = fs::recursive_directory_iterator(d, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
    if (!it->is_directory(ec)) out[it->path().lexically_relative(d).generic_string()] = read(it->path());
  return out;
}

const Files kOld{{kProgram, "old program"}, {"lib/a.so", "old a"}, {"lib/old.so", "only the old one's"}, {"assets/x/one.txt", "old one"}, {"data.bin", "old data"}};
const Files kNew{{kProgram, "new program"}, {"lib/a.so", "new a"}, {"lib/new.so", "only the new one's"}, {"assets/x/one.txt", "new one"}, {"extra/readme.txt", "new folder"}};
// At the top, a folder of screenshots, inside two of the game's own folders, and the game files the player gave.
const Files kPlayer{{"notes.txt", "my notes"}, {"screenshots/one.png", "shot 1"}, {"screenshots/two.png", "shot 2"}, {"lib/mine.txt", "mine in lib"},
                    {"assets/x/my mod.txt", "mine in assets"}, {"install/Mech3.exe", "the original"}};
const std::string kOldRecord = "game=mw3\ntag=v1.8.2\nfrom=github\n";

enum class List { kWhole, kNone, kBroken };
void old_copy(const fs::path& L, List list = List::kWhole, bool player = true) {
  std::error_code ec;
  fs::remove_all(L, ec);
  put_all(L, kOld);
  std::string why;
  if (list == List::kWhole) EXPECT(rekit::write_manifest(L.string(), {}, nullptr, &why));
  if (list == List::kBroken) put(L / rekit::kFilesManifest, "not a list\n");
  put(L / rekit::kGameFolderMark, "game=mw3\n");
  put(L / "rebuild-game.txt", kOldRecord);
  if (player) put_all(L, kPlayer);
}
std::string new_zip(const fs::path& dir) {
  std::error_code ec;
  fs::create_directories(dir, ec);
  const std::string zip = (dir / "MW3-Rebuild-v1.8.3.zip").string();
  archive* a = archive_write_new();
  archive_write_set_format_zip(a);
  archive_write_open_filename(a, zip.c_str());
  for (const auto& [path, bytes] : kNew) {
    archive_entry* e = archive_entry_new();
    archive_entry_set_pathname(e, ("MechWarrior 3/" + path).c_str());
    archive_entry_set_size(e, static_cast<la_int64_t>(bytes.size()));
    archive_entry_set_filetype(e, AE_IFREG);
    archive_entry_set_perm(e, 0755);
    archive_write_header(a, e);
    archive_write_data(a, bytes.data(), bytes.size());
    archive_entry_free(e);
  }
  archive_write_close(a);
  archive_write_free(a);
  return zip;
}

struct Stopped {};
int steps = 0, stop_at = -1, fail_from = -1, fail_to = -1;
bool on_step(const char*, const std::string&) {
  const int n = steps++;
  if (n == stop_at) throw Stopped{};
  return n < fail_from || n > fail_to;
}
// `what` run with a stop before change `stop`, or changes `from` to `to` failing; the number of changes it came to.
int run(const std::function<void()>& what, int stop, int from = -1, int to = -2) {
  steps = 0, stop_at = stop, fail_from = from, fail_to = to;
  g::disk_step = on_step;
  try {
    what();
  } catch (const Stopped&) {
  }
  g::disk_step = nullptr;
  return steps;
}

bool same_files(const fs::path& L, const Files& want) {
  for (const auto& [p, text] : want)
    if (read(L / p) != text || !fs::is_regular_file(L / p)) return false;
  return true;
}
bool none_of(const fs::path& L, const Files& no, const Files& but) {
  for (const auto& [p, text] : no)
    if (!but.count(p) && fs::exists(L / p)) return false;
  return true;
}
bool no_working_folders(const fs::path& L) {
  std::error_code ec;
  for (const auto& e : fs::directory_iterator(L, ec))
    if (e.path().filename().string().rfind(".rebuild-", 0) == 0) return false;
  return true;
}
std::string tag(const fs::path& L) {
  const std::string r = read(L / "rebuild-game.txt");
  return r == kOldRecord ? "old" : r.find("game=mw3\n") != std::string::npos ? "new" : r.empty() ? "none" : "damaged";
}
bool whole_old(const fs::path& L) { return tag(L) == "old" && same_files(L, kOld) && none_of(L, kNew, kOld); }
bool whole_new(const fs::path& L) { return tag(L) == "new" && same_files(L, kNew) && none_of(L, kOld, kNew) && fs::exists(L / rekit::kFilesManifest); }
bool removed(const fs::path& L) { return tag(L) == "none" && none_of(L, kOld, {}) && !fs::exists(L / rekit::kFilesManifest); }
// Each of the player's files with its contents, in its own place or in "kept files" (`own`: its own place only).
bool player_whole(const fs::path& L, bool own) {
  for (const auto& [p, text] : kPlayer)
    if (read(L / p) != text && (own || read(L / "kept files" / p) != text)) return false;
  return true;
}
void show(const char* what, const fs::path& L) {
  std::printf("  %s:\n", what);
  for (const auto& [p, text] : tree(L)) std::printf("    %s = %.40s\n", p.c_str(), p == rekit::kFilesManifest ? "(the list)" : text.c_str());
}
// The game old, new or (`gone_ok`) removed, whole, with every file of the player's.
bool good(const fs::path& L, bool gone_ok, const std::string& at) {
  const bool ok = (whole_old(L) || whole_new(L) || (gone_ok && removed(L))) && player_whole(L, true) && no_working_folders(L);
  if (!ok) show(at.c_str(), L);
  return ok;
}

// `what` on a fresh old copy: stopped before every change, then the next start's mend, itself stopped before every
// change and started again; then each change failing alone, and each with all after it.
void every_step(const fs::path& L, const char* name, const std::function<void()>& what, bool gone_ok) {
  auto mend = [&] { g::mend(L.string(), mw3()); };
  old_copy(L);
  const int all = run(what, -1);
  int bad = 0, stops = 0;
  EXPECT(all > 10 && good(L, gone_ok, "untouched"));
  for (int k = 0; k < all; ++k) {
    old_copy(L);
    run(what, k);
    const int mends = run(mend, -1);
    bad += !good(L, gone_ok, std::string(name) + " stopped at " + std::to_string(k)), ++stops;
    for (int m = 0; m < mends && bad < 3; ++m) {
      std::error_code ec;
      fs::remove_all(L, ec);
      old_copy(L), run(what, k), run(mend, m), run(mend, -1);
      bad += !good(L, gone_ok, std::string(name) + " stopped at " + std::to_string(k) + ", its mend at " + std::to_string(m)), ++stops;
    }
    if (bad >= 3) break;
  }
  EXPECT(bad == 0);
  for (const bool alone : {true, false})
    for (int k = 0; k < all && bad < 6; ++k) {
      old_copy(L);
      run(what, -1, k, alone ? k : 1 << 30);
      const std::string at = std::string(name) + (alone ? ": failing at " : ": failing from ") + std::to_string(k);
      if (alone) {  // what failed is undone at once: whole before any mend
        const bool now = whole_old(L) || whole_new(L) || (gone_ok && removed(L));
        if (!now) show((at + ", before the mend").c_str(), L), ++bad;
      }
      run(mend, -1);
      bad += !good(L, gone_ok, at);
    }
  EXPECT(bad == 0);
  std::printf("%s: %d changes, %d stops, each change failing\n", name, all, stops);
}
}  // namespace

TEST(game_folder_uninstall_keeps_the_players_files_at_every_step) {
  const fs::path base = fs::path(MW3_TEST_TMP) / "swap_uninstall", L = base / "MechWarrior 3";
  std::error_code ec;
  std::string error;
  every_step(L, "uninstall", [&] { g::uninstall(L.string(), mw3(), &error); }, true);
  // One file that can't move: refused, and everything as it was without any mend.
  const int moves = 6;  // the record, the list, the program, lib, assets, data.bin
  int undone = 0;
  for (int k = 0; k < 60; ++k) {
    old_copy(L);
    const Files before = tree(L);
    bool ok = true;
    error.clear();
    run([&] { ok = g::uninstall(L.string(), mw3(), &error); }, -1, k, k);
    if (ok) continue;
    ++undone;
    if (tree(L) != before) show("a failed uninstall", L);
    EXPECT(tree(L) == before && error.find("close the game and try again") != std::string::npos);
  }
  std::printf("uninstall: %d failures refused, each put back at once\n", undone);
  EXPECT(undone > moves);
  // No list, or one that can't be read: only what is surely the program's goes.
  for (const List list : {List::kNone, List::kBroken}) {
    old_copy(L, list);
    EXPECT(g::uninstall(L.string(), mw3(), &error) && tag(L) == "none" && !fs::exists(L / kProgram, ec) && player_whole(L, true) && no_working_folders(L));
    EXPECT(read(L / "lib/a.so") == "old a" && read(L / "data.bin") == "old data");
  }
  if (!check::failures) fs::remove_all(base, ec);
}

TEST(game_folder_update_keeps_the_players_files_at_every_step) {
  const fs::path base = fs::path(MW3_TEST_TMP) / "swap_update", L = base / "MechWarrior 3";
  std::error_code ec;
  const std::string zip = new_zip(base / "dl");
  g::Done d;
  auto update = [&] { d = g::install_file((base / "games").string(), [&](g::u::Game) { return L.string(); }, zip, "", nullptr); };
  every_step(L, "update", update, false);
  // No list in the old copy, or a broken one: nothing of the player's goes, in its own place or in "kept files".
  for (const List list : {List::kNone, List::kBroken}) {
    old_copy(L, list);
    run(update, -1);
    if (!player_whole(L, false)) show("an update of a copy with no list", L);
    EXPECT(d.ok && tag(L) == "new" && same_files(L, kNew) && player_whole(L, false) && no_working_folders(L));
    int all = steps, bad = 0;
    for (int k = 0; k < all; ++k) {
      old_copy(L, list);
      run(update, k);
      g::mend(L.string(), mw3());
      const bool ok = ((tag(L) == "old" && same_files(L, kOld)) || (tag(L) == "new" && same_files(L, kNew))) && player_whole(L, false) && no_working_folders(L);
      if (!ok && ++bad < 3) show(("no list, stopped at " + std::to_string(k)).c_str(), L);
    }
    EXPECT(bad == 0);
  }
  // The new copy has a file where the player had one: both stay, the player's in "kept files".
  old_copy(L);
  put(L / "lib/new.so", "the player's own"), put(L / "extra.txt", "x");
  run(update, -1);
  EXPECT(d.ok && whole_new(L) && player_whole(L, true) && read(L / "kept files/lib/new.so") == "the player's own");
  // An older launcher's games/<key>, updated and removed the same way.
  const fs::path games = base / "older", K = games / "mw3", other = base / "someone";
  put(other / "theirs.txt", "not a game's folder");
  auto update_k = [&] { d = g::install_file(games.string(), [&](g::u::Game) { return other.string(); }, zip, "", nullptr); };
  auto mend_k = [&] { g::mend(games.string(), mw3()); };
  auto fresh_k = [&] { fs::remove_all(games, ec), put(games / "rebuild-games.txt", "# x\n"), old_copy(K), fs::remove(K / rekit::kGameFolderMark, ec); };
  fresh_k();
  const int all = run(update_k, -1);
  EXPECT(d.ok && whole_new(K) && player_whole(K, true) && no_working_folders(K));
  int bad = 0;
  for (int k = 0; k < all; ++k) {
    fresh_k(), run(update_k, k), run(mend_k, -1);
    bad += !good(K, false, "games/mw3 stopped at " + std::to_string(k));
  }
  EXPECT(bad == 0);
  std::string error;
  fresh_k();
  const int gone = run([&] { g::uninstall(games.string(), mw3(), &error); }, -1);
  EXPECT(removed(K) && player_whole(K, true));
  for (int k = 0; k < gone; ++k) {
    fresh_k(), run([&] { g::uninstall(games.string(), mw3(), &error); }, k), run(mend_k, -1);
    bad += !good(K, true, "games/mw3 uninstall stopped at " + std::to_string(k));
  }
  EXPECT(bad == 0);
  std::printf("games/mw3: an update of %d changes, an uninstall of %d\n", all, gone);
  if (!check::failures) fs::remove_all(base, ec);
}

namespace {
// What 2.6.0 and older did (their sdl_games.cpp), stopped before move `stop`: the record aside first, whole entries.
bool stays_260(const std::string& n) { return n == "install" || n == rekit::kGameFolderMark || n.rfind(".rebuild-", 0) == 0; }
std::vector<fs::path> entries_260(const fs::path& d, const fs::path& part, bool list) {
  std::vector<fs::path> out;
  if (fs::exists(d / "rebuild-game.txt")) out.push_back("rebuild-game.txt");
  for (const auto& e : fs::directory_iterator(d)) {
    const std::string n = e.path().filename().string();
    if (stays_260(n) || n == "rebuild-game.txt") continue;
    if (n == "notes.txt" || (n == "screenshots" && (list || !part.empty()))) continue;  // kept: not on its list, or not in the new copy
    if (!list && !part.empty() && n != rekit::kFilesManifest && !fs::exists(part / n)) continue;
    out.push_back(n);
  }
  std::sort(out.begin() + (out.empty() ? 0 : 1), out.end());
  return out;
}
// The moves of an update (`part` given) or of an uninstall, to stop `stop`; how many there are.
int moves_260(const fs::path& L, bool update, int stop, bool list = true) {
  const fs::path aside = L / ".rebuild-old", part = L / ".rebuild-part";
  if (update) {
    put_all(part, kNew);
    std::string why;
    EXPECT(rekit::write_manifest(part.string(), {}, nullptr, &why));
    put(part / ".rebuild-staging", "being installed by the launcher\n");
    put(part / "rebuild-game.txt", "game=mw3\ntag=v1.8.3\nfrom=github\n");
  }
  put(aside / ".rebuild-staging", "");
  std::vector<std::pair<fs::path, fs::path>> moves;
  for (const fs::path& n : entries_260(L, update ? part : fs::path(), list)) moves.push_back({L / n, aside / n});
  if (update) {
    std::vector<fs::path> in = entries_260(part, part, true);
    std::rotate(in.begin(), in.begin() + 1, in.end());
    for (const fs::path& n : in) moves.push_back({part / n, L / n});
  }
  for (int k = 0; k < static_cast<int>(moves.size()) && k != stop; ++k) fs::rename(moves[static_cast<size_t>(k)].first, moves[static_cast<size_t>(k)].second);
  return static_cast<int>(moves.size());
}
}  // namespace

TEST(game_folder_mends_what_an_older_launcher_left) {
  const fs::path base = fs::path(MW3_TEST_TMP) / "swap_older", L = base / "MechWarrior 3";
  std::error_code ec;
  int bad = 0, states = 0;
  auto mend = [&] { g::mend(L.string(), mw3()); };
  for (const bool update : {false, true}) {  // an uninstall that failed (or stopped) at each move, an update stopped at each
    old_copy(L);
    const int all = moves_260(L, update, -1);
    for (int k = 0; k <= all; ++k) {
      old_copy(L), moves_260(L, update, k);
      const int mends = run(mend, -1);
      bad += !good(L, false, std::string(update ? "2.6.0's update" : "2.6.0's uninstall") + " stopped at " + std::to_string(k)), ++states;
      for (int m = 0; m < mends && bad < 3; ++m) {
        old_copy(L), moves_260(L, update, k), run(mend, m), run(mend, -1);
        bad += !good(L, false, "2.6.0's, stopped at " + std::to_string(k) + ", its mend at " + std::to_string(m)), ++states;
      }
      // The mend held up at one change (a file in use), or from it on: nothing lost, and the one after it finishes.
      for (const bool alone : {true, false})
        for (int m = 0; m < mends && bad < 3; ++m) {
          old_copy(L), moves_260(L, update, k), run(mend, -1, m, alone ? m : 1 << 30), run(mend, -1);
          bad += !good(L, false, "2.6.0's, stopped at " + std::to_string(k) + ", its mend held at " + std::to_string(m) + (alone ? " alone" : "")), ++states;
        }
    }
  }
  EXPECT(bad == 0);
  // 2.6.0's own undo stopped part way: the record went back first, the rest still aside.
  old_copy(L);
  const int all = moves_260(L, false, -1);
  old_copy(L), moves_260(L, false, all);
  fs::rename(L / ".rebuild-old/rebuild-game.txt", L / "rebuild-game.txt"), fs::rename(L / ".rebuild-old/lib", L / "lib");
  mend();
  EXPECT(good(L, false, "2.6.0's undo stopped part way"));
  // Its mend of an update whose list was in and its record not: L emptied, then the old copy's entries back, the record
  // first and the rest in the disk's order (here by name, and backward), stopped after each.
  for (const bool backward : {false, true})
    for (size_t back = 0, n = 1; back <= n; ++back) {
      old_copy(L);
      const int in = moves_260(L, true, -1);
      old_copy(L), moves_260(L, true, in - 1);
      const fs::path aside = L / ".rebuild-old";
      for (const fs::path& e : entries_260(L, {}, true)) fs::remove_all(L / e, ec);
      std::vector<fs::path> names = entries_260(aside, {}, true);
      if (backward) std::reverse(names.begin() + 1, names.end());
      n = names.size();
      for (size_t i = 0; i < back; ++i) fs::rename(aside / names[i], L / names[i]);
      mend();
      bad += !good(L, false, "2.6.0's mend stopped after " + std::to_string(back) + (backward ? ", backward" : "")), ++states;
    }
  EXPECT(bad == 0);
  // Its update finished, the old copy still to go: under both its names, with its list and without.
  for (const char* name : {".rebuild-old", ".rebuild-gone"}) {
    old_copy(L);
    fs::rename((moves_260(L, true, -1), L / ".rebuild-old"), L / "x"), fs::rename(L / "x", L / name);
    mend();
    EXPECT(good(L, false, std::string("2.6.0's update done, ") + name));
    if (std::string(name) == ".rebuild-old") continue;
    old_copy(L), moves_260(L, true, -1), fs::rename(L / ".rebuild-old", L / name), fs::remove(L / name / rekit::kFilesManifest, ec);
    mend();
    EXPECT(whole_new(L) && player_whole(L, false) && no_working_folders(L) && read(L / "kept files/lib/old.so") == "only the old one's");
  }
  // No list in the old copy: nothing is deleted that no list names.
  for (const bool update : {false, true})
    for (int k = 0, n = 1; k <= n; ++k) {
      old_copy(L, List::kNone);
      n = moves_260(L, update, k, false);
      mend();
      const bool ok = same_files(L, tag(L) == "old" ? kOld : kNew) && player_whole(L, false) && no_working_folders(L);
      if (!ok && ++bad < 6) show(("no list, 2.6.0 stopped at " + std::to_string(k)).c_str(), L);
      ++states;
    }
  EXPECT(bad == 0);
  // An older layout's <key>: stopped between its two renames (back), and with its removal under way (only that goes on).
  const fs::path games = base / "games", K = games / "mw3";
  put(games / "rebuild-games.txt", "# x\n");
  old_copy(games / ".mw3.old"), fs::remove(games / ".mw3.old" / rekit::kGameFolderMark, ec);
  g::mend(games.string(), mw3());
  EXPECT(good(K, false, ".mw3.old brought back") && !fs::exists(games / ".mw3.old"));
  fs::rename(K, games / ".mw3.old"), fs::remove(games / ".mw3.old/data.bin", ec);
  g::mend(games.string(), mw3());
  EXPECT(removed(K) && player_whole(K, true) && !fs::exists(games / ".mw3.old"));
  // Another game's folder, picked by mistake: not looked into.
  old_copy(L), moves_260(L, false, 3), put(L / rekit::kGameFolderMark, "game=pm\n");
  const Files before = tree(L);
  mend();
  EXPECT(tree(L) == before);
  std::printf("what 2.6.0 left: %d states mended\n", states);
  if (!check::failures) fs::remove_all(base, ec);
}

namespace {
// The game's own update (BT-250, rekit/folder_update.h) from kOld to kMid in L, the launcher's copy.
const Files kMid{{kProgram, "own program"}, {"lib/a.so", "own a"}, {"lib/own.so", "only its own update's"}, {"assets/x/one.txt", "own one"}, {"data.bin", "own data"}};
const std::string kMidRecord = "game=mw3\ntag=v1.8.2.1\nfrom=github\n";
void own_update_prepared(const fs::path& L) {
  old_copy(L);
  std::string error;
  const std::string fresh = rekit::stage_folder_update(L.string(), &error);
  put_all(fresh, kMid);
  EXPECT(!fresh.empty() && rekit::write_manifest(fresh, {}, nullptr, &error));
  EXPECT(rekit::prepare_folder_update(L.string(), kProgram, {"install"}, kMidRecord, "rebuild-game.txt", &error));
}
// Its swap and what follows it, stopped before change `stop`; how many changes. `swapped`: the new program is in.
int own_update_stopped(const fs::path& L, int stop, bool* swapped) {
  own_update_prepared(L);
  std::string error;
  const int n = run([&] { if (rekit::swap_folder_update(L.string(), &error)) rekit::mend_folder_update(L.string()); }, stop);
  *swapped = read(L / kProgram) == "own program";
  return n;
}
bool whole_mid(const fs::path& L) { return read(L / "rebuild-game.txt") == kMidRecord && same_files(L, kMid) && none_of(L, kOld, kMid); }
}  // namespace

// An uninstall and an update of a copy whose own update stopped, before each of its changes: mended first, then done.
TEST(game_folder_mends_the_games_own_stopped_update) {
  const fs::path base = fs::path(MW3_TEST_TMP) / "swap_own", L = base / "MechWarrior 3";
  std::error_code ec;
  const std::string zip = new_zip(base / "dl");
  std::string error;
  g::Done d;
  bool ok = false, swapped = false;
  auto mend = [&] { g::mend(L.string(), mw3()); };
  auto uninstall = [&] { ok = g::uninstall(L.string(), mw3(), &error); };
  auto update = [&] { d = g::install_file((base / "games").string(), [&](g::u::Game) { return L.string(); }, zip, "", nullptr), ok = d.ok; };
  auto mended = [&] { return (whole_old(L) || whole_mid(L)) && player_whole(L, true) && no_working_folders(L); };
  auto gone = [&] { return removed(L) && none_of(L, kMid, {}) && player_whole(L, true) && no_working_folders(L); };
  auto fresh = [&] { return whole_new(L) && none_of(L, kMid, kNew) && player_whole(L, true) && no_working_folders(L); };
  int bad = 0, back = 0, on = 0, stops = 0;
  auto look = [&](bool good_now, const std::string& at) {
    if (!good_now && ++bad < 4) show(at.c_str(), L);
  };
  const int all = own_update_stopped(L, -1, &swapped);
  EXPECT(all > 10 && whole_mid(L) && player_whole(L, true));
  for (int k = 0; k < all; ++k) {
    const std::string at = "its own update stopped at " + std::to_string(k);
    own_update_stopped(L, k, &swapped);
    if (fs::exists(L / rekit::kUpdateStage)) ++(swapped ? on : back);
    mend();
    look(mended() && (swapped ? whole_mid(L) : whole_old(L)), at + ", a mend");
    own_update_stopped(L, k, &swapped), ok = false, uninstall();
    look(ok && gone(), at + ", an uninstall");
    own_update_stopped(L, k, &swapped), ok = false, update();
    look(ok && fresh(), at + ", an update");
  }
  EXPECT(bad == 0 && back > 3 && on > 3);
  // One stop with the program still the old one, one with the new one in: the launcher's own work stopped, or a file
  // held, at each change of the mend and of what follows it.
  int at_back = -1, at_on = -1;
  for (int k = 0; k < all; ++k) {
    own_update_stopped(L, k, &swapped);
    if (!swapped) at_back = k;
    else if (at_on < 0) at_on = k;
  }
  EXPECT(at_back > 0 && at_on > at_back);
  for (const int k : {at_back, at_on})
    for (const bool removing : {true, false}) {
      const std::string at = std::string(k == at_back ? "not swapped" : "swapped") + (removing ? ", an uninstall" : ", an update");
      auto work = [&] { removing ? uninstall() : update(); };
      own_update_stopped(L, k, &swapped);
      const int n = run(work, -1);
      for (int m = 0; m < n && bad < 4; ++m, ++stops) {
        own_update_stopped(L, k, &swapped), run(work, m), run(mend, -1);
        look(mended() || (removing ? gone() : fresh()), at + " stopped at " + std::to_string(m));
        own_update_stopped(L, k, &swapped), ok = false, run(work, -1, m, m);
        if (!ok) run(work, -1);
        run(mend, -1);  // what could not go yet of the update's own folder goes at the next start
        look(ok && (removing ? gone() : fresh()), at + ", a file held at " + std::to_string(m) + ", and again");
      }
    }
  EXPECT(bad == 0);
  // The game at it now: nothing is touched, and the player is told.
  for (const int k : {at_back, at_on}) {
    own_update_stopped(L, k, &swapped);
    bool busy = false;
    auto lock = rekit::FolderLock::take(L.string(), &busy);
    EXPECT(lock != nullptr);
    auto files = [&] { Files f = tree(L); f.erase(rekit::kUpdateLock); return f; };
    const Files before = files();
    error.clear(), uninstall();
    EXPECT(!ok && error.find("close the game and try again") != std::string::npos && files() == before);
    update();
    EXPECT(!ok && d.words.find("close the game and try again") != std::string::npos && files() == before);
    lock.reset();
    uninstall();
    EXPECT(ok && gone());
  }
  std::printf("the game's own update: %d stops not swapped, %d swapped; %d stops and held files after them\n", back, on, stops);
  if (!check::failures) fs::remove_all(base, ec);
}

// A signed Mac app that updated itself: the launcher's list is behind, the app's own seal names its files. A file the
// player put in the app goes to "kept files", its folder there no app. Links inside the copy go with it.
TEST(game_folder_uninstall_tells_an_apps_files_by_its_seal) {
  const fs::path base = fs::path(MW3_TEST_TMP) / "swap_app", L = base / "MechWarrior 3", C = L / "MechWarrior 3.app" / "Contents";
  std::error_code ec;
  fs::remove_all(base, ec);
  put(C / "MacOS" / "mw3", "program"), put(C / "Info.plist", "plist"), put(C / "Resources/assets/a.txt", "a");
  std::string why, error;
  EXPECT(rekit::write_manifest(L.string(), {}, nullptr, &why));
  put(C / "Resources/assets/b & c.txt", "newer"), put(C / "Frameworks/X.framework/X", "code"), put(C / "CodeResources", "ticket");
  put(C / "_CodeSignature/CodeResources", "<dict><key>Resources/assets/a.txt</key><key>Resources/assets/b &amp; c.txt</key><key>Frameworks/X.framework</key></dict>");
  put(C / "Resources/mine.txt", "mine"), put(L / "notes.txt", "my notes");
#if !defined(_WIN32)
  fs::create_symlink("a.txt", C / "Resources/assets/link.txt", ec);
#endif
  put(L / rekit::kGameFolderMark, "game=mw3\n"), put(L / "rebuild-game.txt", kOldRecord);
  EXPECT(g::uninstall(L.string(), mw3(), &error));
  const Files left = tree(L);
  show("left", L);
  EXPECT(left.size() == 3 && read(L / "notes.txt") == "my notes" && read(L / "kept files/MechWarrior 3 app/Contents/Resources/mine.txt") == "mine");
  // Installed again beside what it left: "kept files" is no stranger's.
  fs::remove(L / "notes.txt", ec);
  EXPECT(g::can_place(L.string(), mw3(), &why));
  if (!check::failures) fs::remove_all(base, ec);
}
