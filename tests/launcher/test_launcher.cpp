// The launcher's tests (docs/launcher.md): its screens, the update check and games on demand, each game a
// stand-in script answering as the game would (docs/launcher-split.md, The tests that start mw3 beside the launcher).
#include <sstream>
#include "frontend/sdl/file_work.h"
#include "frontend/sdl/game_setup.h"
#include "frontend/sdl/launcher_job.h"
#include "frontend/sdl/launcher_settings.h"
#include "frontend/sdl/settings_buttons.h"
#include <SDL3/SDL.h>
#include "frontend/sdl/sdl_quit.h"
#if defined(__APPLE__)
#include <CoreServices/CoreServices.h>
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#include <algorithm>
#include <array>
#include <tuple>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <cctype>
#include <cmath>
#include <chrono>
#include <csignal>
#include <thread>
#include <memory>
#include <mutex>
#include <atomic>
#if !defined(_WIN32)
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#else
#include <cstdlib>
namespace {
int setenv(const char* name, const char* value, int) { return _putenv_s(name, value); }
int unsetenv(const char* name) { return _putenv_s(name, ""); }
}  // namespace
#endif
#include <set>
#include <optional>
#include <regex>
#include <string>
#include <vector>

#include "check.h"
#include "own_home.h"
// A test's own user folders (the kit's own_home.h, BT-119): refused, nothing written, unless the kit's resolve inside.
#define OWN_HOME(var, path)                                                                                       \
  const rekit_test::UserFolders var(path);                                                                        \
  if (!var.ok()) {                                                                                                \
    std::printf("  FAILED %s:%d: %s: nothing written\n", __FILE__, __LINE__, var.why().c_str());                 \
    ++check::failures;                                                                                            \
    return;                                                                                                       \
  }
#include "rekit/family_root.h"
#include "rekit/files.h"
#include "rekit/game_folder.h"
#include "rekit/hash.h"
#include "rekit/manifest.h"
#include "rekit/player_files.h"
#include "rekit/portable.h"
#include "test_keys.h"
#if MW3_HAVE_LIBARCHIVE
#if defined(_WIN32)  // archive_entry.h brings in <windows.h>: none of its macros (max, near, small) past here
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#endif
#include <archive.h>
#include <archive_entry.h>
#if defined(_WIN32)
#undef near
#undef far
#undef small
#endif
#endif
#include "frontend/sdl/sdl_games.h"
#include "frontend/sdl/sdl_catalog.h"
#include "upgrades/update/sources.h"
#include "upgrades/update/whats_new.h"
#include <archive.h>
#include <archive_entry.h>
#include "frontend/sdl/sdl_child.h"
#include "frontend/sdl/sdl_update.h"
#include "frontend/sdl/sdl_report.h"
#include "rekit/update.h"
#include "frontend/sdl/font_search.h"
#include "frontend/sdl/launcher.h"
#include "frontend/sdl/vulkan_check.h"
#include "frontend/sdl/log_start.h"
#include "frontend/sdl/text_fit.h"
#include "frontend/sdl/launcher_ui.h"  // updates_button, update_pulse
#include <SDL3_ttf/SDL_ttf.h>
#include "frontend/sdl/launcher_own.h"
#include "rekit/controls.h"
#include "rekit/status.h"
#include "frontend/sdl/system_pickers.h"
#include "platform/pointer_hands_off.h"

#include <cstdio>
#include <map>





#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
extern char** environ;




#endif



// No system picker opens in a run no player is at (system_pickers.h): every ask answered at once as cancelled
// (SDL's: a list whose first is null), the opener never reached; in a player's run the opener is. SDL's own opener is
// swapped for a stand-in first, so this test can never put a picker on the screen, whatever the guard does.
TEST(sdl_no_picker_opens_in_a_hands_off_run) {
  auto& opener = sdlfe::picker_opener();
  const auto real = opener;
  int opened = 0;
  opener = [&](const sdlfe::PickerAsk&) { ++opened; };
  struct Got {
    int calls = 0;
    bool cancelled = false;
  };
  auto done = [](void* user, const char* const* list, int) {
    auto* g = static_cast<Got*>(user);
    ++g->calls;
    g->cancelled = list && !list[0];
  };
  const bool hands_off = platform::pointer_hands_off();
  platform::set_pointer_hands_off(true);
  Got g;
  int refused = 0;
  for (sdlfe::PickerKind k : {sdlfe::PickerKind::kOpenFile, sdlfe::PickerKind::kOpenFolder, sdlfe::PickerKind::kSaveFile})
    refused += !sdlfe::open_picker({k, done, &g});
  const int opened_off = opened;
  platform::set_pointer_hands_off(false);
  Got p;
  const bool asked = sdlfe::open_picker({sdlfe::PickerKind::kOpenFile, done, &p});
  platform::set_pointer_hands_off(hands_off);
  opener = real;
  std::printf("  hands-off: %d of 3 refused, %d answered cancelled, %d opened; a player's: opened %d\n", refused, g.calls,
              opened_off, opened - opened_off);
  EXPECT(refused == 3 && g.calls == 3 && g.cancelled && opened_off == 0);
  EXPECT(asked && opened == 1 && p.calls == 0);
}




// On every system: the signed release lists' tests below run on Windows too.
namespace {
// Signed fixtures (test keys only, test_keys.h): <file>.sig by the test keys `seeds`, one line each.
void sign_fixture(const std::string& file, std::initializer_list<uint8_t> seeds) {
  std::ifstream in(file, std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  std::string sig;
  for (uint8_t s : seeds) sig += test_keys::sign(text, s);
  std::ofstream(file + ".sig", std::ios::binary) << sig;
}
// A sources.json (docs/launcher.md, Where the launcher looks) at `file`: the catalog's addresses and the test keys.
void write_sources(const std::string& file, const std::vector<std::string>& catalog, std::initializer_list<uint8_t> seeds) {
  std::string c, k;
  for (const std::string& s : catalog) c += (c.empty() ? "\"" : ", \"") + s + "\"";
  for (uint8_t s : seeds) k += (k.empty() ? "\"" : ", \"") + test_keys::public_key(s) + "\"";
  std::ofstream(file) << "{\"sources\": 1, \"catalog\": [" << c << "], \"keys\": [" << k << "]}\n";
}
}  // namespace

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
// No screen goes black unseen (after item 21's lab, resolution.md section 9):
// the program itself, one run a screen, all at once, each shot through the
// capture path the shots use (--shot). Each shot's share of lit pixels must be
// over a floor, and where a screen has a known colour (the lab's and the
// debriefing's green), that share too. About 20 s.
namespace {
struct ScreenShot {
  const char* name;
  std::vector<std::string> args;
  bool vmode13 = false;
  double lit_floor = 0.3, green_floor = 0.0;
  int width = 1280, height = 960;
};
pid_t spawn_bin(const char* bin, const std::vector<std::string>& args, const std::string& log) {
  std::vector<std::string> a = {bin};
  a.insert(a.end(), args.begin(), args.end());
  std::vector<char*> argv;
  for (std::string& s : a) argv.push_back(s.data());
  argv.push_back(nullptr);
  posix_spawn_file_actions_t fa;
  posix_spawn_file_actions_init(&fa);
  posix_spawn_file_actions_addopen(&fa, 1, log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
  posix_spawn_file_actions_adddup2(&fa, 1, 2);
  pid_t pid = 0;
  const int err = posix_spawn(&pid, bin, &fa, nullptr, argv.data(), environ);
  posix_spawn_file_actions_destroy(&fa);
  return err == 0 ? pid : -1;
}
// A stand-in mw3's first line: the launcher's asks of MechWarrior 3, answered as mw3 answers them (docs/launcher.md,
// The setup kit's contract): --status a ready copy in <write dir>/install with 1.2 data, lacking music (and saying so)
// until the write dir has a track; --setup --describe the find screen's words; any other setup verb refused. So the
// stand-in's own steps (its log, its args.txt) are only a start's. Its last line is our program version
// (kVersionLine), without which the launcher never runs a program for its status.
const std::string kAsksAsMw3 = R"sh(case "$1" in --status|--setup)
  W=; P=; for A in "$@"; do [ "$P" = --write-dir ] && W=$A; P=$A; done
  case "$1 $2" in
  '--status '*) L=; N=
    if [ ! -e "$W/music/track02.wav" ] && [ ! -e "$W/music/track02.ogg" ]; then L='"music"'
      N="\"No music yet: the original played it from the CD's audio tracks, which an install does not have. ADD FROM MY DISC takes it from your disc image (a .cue and its .bin, also in a .zip), or put your own rip of the music in $W/music as track02.ogg, track03.ogg and so on.\""; fi
    echo "{\"kit\": 1, \"game\": \"mech3\", \"version\": \"v0.0.0-test\", \"files\": {\"state\": \"ready\", \"where\": \"$W/install\", \"data\": \"1.2\", \"lacks\": [$L]}, \"first_run\": {\"pending\": []}, \"needs\": [], \"setup\": 1, \"notes\": [$N], \"user\": \"$W\", \"play\": 1}";;
  '--setup --describe') echo '{"done": true, "ok": true, "into": "'"$W"'/install", "title": "MechWarrior 3", "pick_words": "a disc image, a download, or Mech3.exe", "find_sub": "A disc image, a download (.zip .iso), or Mech3.exe in an installed copy", "find_words": "MechWarrior 3 needs your own copy of the game. Show us your disc, a disc image or download (.iso, .cue, .zip), or a folder where it'"'"'s installed. We copy what the game needs into your user folder; your own copy is left untouched."}';;
  *) echo '{"done": true, "ok": false, "error": "the stand-in answers --status and --setup --describe only"}';;
  esac
  exit 0;;
esac
)sh";
const std::string kVersionLine = std::string("# MW3-PROGRAM") + "-VERSION:v0.0.0-test" + std::string(1, '\0') + "\n";
// mw3launcher, the launcher's own program (docs/launcher.md, The two programs).
// A stale mw3pm beside the build's launcher would make PIRATE'S MOON a live
// entry and move every key walk: none, unless a test names its stand-in.
// A check run asking MW3_CATALOG_URL's catalogs (tests that are not about signing) has them signed by test key 1
// and a sources file naming that key, unless the test gives its own MW3_SOURCES_FILE.
pid_t spawn_launcher(const std::vector<std::string>& args, const std::string& log) {
  const bool named = std::getenv("MW3_PM_BIN") != nullptr;
  if (!named) setenv("MW3_PM_BIN", "", 1);
  const char* cat = std::getenv("MW3_CATALOG_URL");
  const bool sources = cat && !std::getenv("MW3_SOURCES_FILE");
  if (sources) {
    for (std::string s = cat; !s.empty();) {
      const size_t bar = s.find('|');
      const std::string url = s.substr(0, bar);
      s = bar == std::string::npos ? std::string() : s.substr(bar + 1);
      if (url.rfind("file://", 0) == 0 && std::filesystem::is_regular_file(url.substr(7))) sign_fixture(url.substr(7), {1});
    }
    const std::string file = log + ".sources.json";
    write_sources(file, {"file:///nowhere/catalog.json"}, {1});
    setenv("MW3_SOURCES_FILE", file.c_str(), 1);
  }
  const pid_t pid = spawn_bin(MW3_LAUNCHER_BIN, args, log);
  if (sources) unsetenv("MW3_SOURCES_FILE");
  if (!named) unsetenv("MW3_PM_BIN");
  return pid;
}
// waitpid with a limit: a launcher that never quits is killed and fails its
// test, where a bare wait would hang the whole run.
bool waited(pid_t pid, int* status, int seconds = 120) {
  if (pid <= 0) return false;
  for (int i = 0; i < seconds * 20; ++i) {
    const pid_t got = waitpid(pid, status, WNOHANG);
    if (got == pid) return true;
    if (got < 0) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }
  std::printf("the launcher ran past %d s: killed\n", seconds);
  kill(pid, SIGKILL);
  waitpid(pid, status, 0);
  return false;
}
}  // namespace



#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)


#endif

#if !defined(_WIN32)  // posix_spawn, waitpid
#endif

#if !defined(_WIN32)  // posix_spawn, waitpid
#endif

#if !defined(_WIN32)  // posix_spawn, waitpid
#endif

#if !defined(_WIN32)  // posix_spawn, waitpid
#endif

#if !defined(_WIN32)  // posix_spawn, waitpid
#endif

#if !defined(_WIN32)  // posix_spawn, waitpid
#endif

#if !defined(_WIN32)  // posix_spawn, waitpid
#endif

#if !defined(_WIN32)  // posix_spawn, waitpid
#endif

#if !defined(_WIN32)  // posix_spawn, waitpid
#endif

#if !defined(_WIN32)  // posix_spawn, waitpid
#endif

#if !defined(_WIN32)  // posix_spawn, waitpid
#endif

#if !defined(_WIN32)  // posix_spawn, waitpid
#endif

#if !defined(_WIN32)  // posix_spawn, waitpid
#endif

#if !defined(_WIN32)  // posix_spawn, waitpid
#endif

#if !defined(_WIN32)  // posix_spawn, waitpid, kill
#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
#endif

#if !defined(_WIN32)
// The launcher's first-start notes (lead's launcher list, item 5): the
// data's version and the music, in the launcher's words (SETUP's buttons);
// nothing to say for 1.2 data with music. 1.0's data and a mix need no note
// either: they load as 1.2 (docs/patch12.md); only data of an unknown
// version is told about the patch. The music is any CD track's file.
// The launcher's window is 16:9 unless --window gave a size (2026-11-10):
// the game's own 1280x960 default is not handed to it.
TEST(launcher_window_is_16_9_by_default) {
  sdlfe::LauncherOptions lo;
  EXPECT(lo.win_w == 1280 && lo.win_h == 720);
  lo.window_from(false, 1280, 960);  // the program's default, no --window
  EXPECT(lo.win_w * 9 == lo.win_h * 16 && lo.win_w == 1280 && lo.win_h == 720);
  lo.window_from(true, 800, 600);  // --window 800x600
  EXPECT(lo.win_w == 800 && lo.win_h == 600);
  lo.window_from(true, 0, 0);  // a size that did not parse: kept
  EXPECT(lo.win_w == 800 && lo.win_h == 600);
}


// The launcher's MW3 line with a long install folder (lead, after the PC's
// shot: it ran past the button's sides): shortened from the middle to the
// width, "Ready, official: data 1.2, program v1.1.0, " kept whole, the folder's end kept longer.
TEST(launcher_long_path_fits_the_button) {
  auto chars = [](const std::string& t) { return static_cast<int>(t.size()); };  // a width per character
  const std::string ready = "Ready, official: data 1.2, program v1.1.0, ";
  const std::string path = "C:\\Users\\SomebodyWithALongName\\Documents\\My Games\\MicroProse\\game\\mw3-1.2";
  const std::string fit = sdlfe::fit_middle(ready + path, ready.size(), 70, chars);  // about the plate's 500 px at 12 px
  std::printf("  %s\n", fit.c_str());
  EXPECT(static_cast<int>(fit.size()) <= 70 && fit.rfind(ready, 0) == 0 && fit.find("...") != std::string::npos);
  EXPECT(fit.size() > 64 && fit.compare(fit.size() - 7, 7, "mw3-1.2") == 0);  // its name, and as much as fits
  EXPECT(sdlfe::fit_middle("short", 0, 50, chars) == "short");
  EXPECT(sdlfe::fit_middle(ready + path, ready.size(), 10, chars) == ready + "...");  // too narrow: the words alone
  // BT-176: a character of more than one byte is never cut in two, at any width or start.
  const std::string far = "D:/\xd0\x98\xd0\xb3\xd1\x80\xd1\x8b/\xe6\x88\xa6\xe9\x97\x98/\xf0\x9f\x8e\xae Zo\xc3\xab/MechWarrior 3";
  bool whole = true;
  for (size_t keep = 0; keep < 14; ++keep)
    for (int width = 4; width < static_cast<int>(far.size()); ++width) {
      const std::string f = sdlfe::fit_middle(far, keep, width, chars);
      const size_t dots = f.find("...");
      const auto starts = [&](size_t at) { return at >= f.size() || (static_cast<unsigned char>(f[at]) & 0xc0) != 0x80; };
      const std::string head = f.substr(0, dots);
      if (dots == std::string::npos || !starts(dots + 3) || far.rfind(head, 0) != 0 || (static_cast<unsigned char>(far[head.size()]) & 0xc0) == 0x80) whole = false;
    }
  EXPECT(whole);
}


// No message runs under a button (lead, 2026-11-28: red text drawn behind the buttons): each is wrapped in its own
// area and cut with "..." past its last line. A folder wider than a line breaks inside, as the screens' word-break does.
TEST(launcher_messages_cut_to_their_lines) {
  auto chars = [](const std::string& t) {  // a width per character, the mark one
    int n = 0;
    for (unsigned char c : t) n += (c & 0xc0) != 0x80;
    return n;
  };
  const std::string more = "\xe2\x80\xa6";
  bool cut = true;
  EXPECT(sdlfe::clip_lines("short words", 2, 40, chars, &cut) == "short words" && !cut);
  const std::string path = "C:\\Users\\Christopher-Alexander\\AppData\\Local\\Programs\\BattleTech\\MechWarrior 1 Remake\\mw1\\logs\\setup.log";
  for (const std::vector<std::string>& w : {sdlfe::wrap_lines(path, 30, chars), sdlfe::wrap_lines("see " + path, 30, chars)}) {
    EXPECT(w.size() >= 4);
    for (const std::string& l : w) EXPECT(chars(l) <= 30);
  }
  const std::string msg = "MechWarrior 1 Remake: Its setup stopped unexpectedly; see its log, " + path;
  for (int lines : {1, 2, 3}) {
    const std::string c = sdlfe::clip_lines(msg, lines, 40, chars, &cut);
    const std::vector<std::string> w = sdlfe::wrap_lines(c, 40, chars);
    std::printf("  %d: %s\n", lines, c.c_str());
    EXPECT(cut && static_cast<int>(w.size()) <= lines && c.size() > more.size() && c.compare(c.size() - more.size(), more.size(), more) == 0);
    EXPECT(msg.rfind(c.substr(0, c.size() - more.size()), 0) == 0);  // its start, unchanged
    EXPECT(static_cast<int>(w.size()) == lines);  // as much as fits: every line used
  }
}

// The longest real messages on each screen, at the smallest scale and at 4K: each cut to its area, the whole of it in
// the log (shots: tools in docs/launcher.md, Messages and their room).
TEST(sdl_program_launcher_messages_stay_in_their_area) {
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_message_room";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec), std::filesystem::create_directories(dir + "/games", ec);
  setenv("MW3_GAMES_DIR", (dir + "/games").c_str(), 1);
  const std::string path = "C:\\Users\\Christopher-Alexander\\AppData\\Local\\Programs\\BattleTech\\MechWarrior 1 Remake\\mw1\\logs\\mechwarrior-setup-2026-11-28.log";
  const std::string status = "MechWarrior 1 Remake: Its setup stopped unexpectedly; see its log, " + path + " " + path;
  setenv("MW3_LAUNCHER_SHOT_STATUS", status.c_str(), 1);
  struct Room {
    const char* screen;
    const char* where;
  };
  for (const char* size : {"640x360", "3840x2160"})
    for (const Room& r : {Room{"setup", "find"}, Room{"data", "data"}, Room{"place", "ask"}, Room{"game:mw3", "game page"}, Room{"main", "top"}}) {
      setenv("MW3_LAUNCHER_SHOT_SIZE", size, 1);
      const std::string name = std::string(r.screen).substr(0, 5) + "-" + size, log = dir + "/" + name + ".log";
      const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--launcher-shot", dir + "/" + name + ".bmp", "--launcher-screen", r.screen}, log);
      int st = 0;
      EXPECT(waited(pid, &st) && WIFEXITED(st) && WEXITSTATUS(st) == 0);
      std::ifstream f(log);
      const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
      const bool said = text.find(std::string("cut to fit (") + r.where + "): " + status + "\n") != std::string::npos;
      std::printf("launcher %s at %s: cut and logged whole %d\n", r.screen, size, said);
      EXPECT(said);
    }
  unsetenv("MW3_LAUNCHER_SHOT_STATUS"), unsetenv("MW3_LAUNCHER_SHOT_SIZE"), unsetenv("MW3_GAMES_DIR");
}

// The launcher's narrow spaces (lead, setup.png: "No MechWarrior 3was
// found"): DIN Condensed's space is 2 pixels at 13 and its digits draw a
// pixel past their advance, so the space after a digit vanished. A space
// under a fifth of the size is doubled; with the Mac's font, the blank gap
// after "3" is then as wide as the font's own between "a" and "g".
// An Arch install's launcher had none of the fixed paths: empty buttons. The
// package's font is drawn from; without it, a walk finds what the system has.
TEST(launcher_font_search_finds_any_system_face) {
  const std::string root = std::string(MW3_TEST_TMP) + "/font_search";
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root + "/noto/deep");
  std::filesystem::create_directories(root + "/misc");
  auto touch = [&](const char* f) { std::ofstream(root + f) << "x"; };
  for (const char* f : {"/noto/NotoColorEmoji.ttf", "/noto/NotoSans-Italic.ttf", "/noto/deep/NotoSans-Regular.ttf", "/misc/readme.txt",
                        "/misc/AAA-Symbols-Bold.ttf"})
    touch(f);
  const std::vector<std::string> files = sdlfe::scan_fonts({root, root + "/absent"});
  EXPECT(files.size() == 4);
  EXPECT(sdlfe::pick_font(files, {"Liberation.ttf"}) == root + "/noto/deep/NotoSans-Regular.ttf");  // upright text
  touch("/noto/deep/NotoSans-Bold.ttf");
  const std::vector<std::string> more = sdlfe::scan_fonts({root});
  EXPECT(sdlfe::pick_font(more, {"Liberation.ttf"}) == root + "/noto/deep/NotoSans-Bold.ttf");  // bold before upright
  EXPECT(sdlfe::pick_font(more, {"Liberation.ttf", "notosans-regular.TTF"}) == root + "/noto/deep/NotoSans-Regular.ttf");  // named first
  EXPECT(sdlfe::pick_font({root + "/noto/NotoColorEmoji.ttf"}, {}).empty());
  EXPECT(sdlfe::pick_font({}, {"x.ttf"}).empty());
  // A script's own face has no letters of ours: passed over (NotoSansArabic-Bold sorts first).
  const std::vector<std::string> faces = {"/f/NotoSansArabic-Bold.ttf", "/f/NotoSansArabic-Regular.ttf", "/f/Noto-Regular.ttf", "/f/Text-Bold.ttf"};
  auto latin = [](const std::string& f) { return f.find("Arabic") == std::string::npos; };
  EXPECT(sdlfe::pick_font(faces, {}) == "/f/NotoSansArabic-Bold.ttf");
  EXPECT(sdlfe::pick_font(faces, {}, latin) == "/f/Text-Bold.ttf");
  EXPECT(sdlfe::has_latin(std::string(MW3_ASSETS_FOR_TESTS) + "/launcher/font.ttf"));
  EXPECT(!sdlfe::has_latin(root + "/noto/NotoColorEmoji.ttf"));  // not a font at all
  EXPECT(!sdlfe::font_folders().empty() && sdlfe::font_folders().back() == "/usr/share/fonts");
  std::filesystem::remove_all(root);
}

TEST(launcher_narrow_spaces_widen) {
  EXPECT(sdlfe::widen_spaces("MechWarrior 3 was", 2, 13) == "MechWarrior  3  was");
  EXPECT(sdlfe::widen_spaces("MechWarrior 3 was", 3, 13) == "MechWarrior 3 was");  // wide enough: as is
  EXPECT(sdlfe::widen_spaces("none", 1, 13) == "none");
  const char* din = "/System/Library/Fonts/Supplemental/DIN Condensed Bold.ttf";
  if (!std::filesystem::exists(din) || !TTF_Init()) return;
  TTF_Font* f = TTF_OpenFont(din, 13.0f);
  EXPECT(f != nullptr);
  if (!f) return;
  auto gap = [&](const std::string& s) {  // blank columns between the first two inked runs
    SDL_Surface* t = TTF_RenderText_Blended(f, s.c_str(), 0, SDL_Color{255, 255, 255, 255});
    SDL_Surface* c = t ? SDL_ConvertSurface(t, SDL_PIXELFORMAT_ARGB8888) : nullptr;
    int blank = 0, best = -1;
    bool run = false;
    for (int x = 0; c && x < c->w && best < 0; ++x) {
      bool ink = false;
      for (int y = 0; y < c->h; ++y) ink |= (static_cast<const uint32_t*>(c->pixels)[y * (c->pitch / 4) + x] >> 24) > 32;
      if (ink && run && blank) best = blank;
      else if (ink) run = true, blank = 0;
      else if (run) ++blank;
    }
    if (c) SDL_DestroySurface(c);
    if (t) SDL_DestroySurface(t);
    return best;
  };
  int adv = 0;
  TTF_GetGlyphMetrics(f, ' ', nullptr, nullptr, nullptr, nullptr, &adv);
  const int before = gap("3 w"), after = gap(sdlfe::widen_spaces("3 w", adv, 13)), word = gap("a g");
  std::printf("  DIN 13: space %d px; the gap after 3 %d, widened %d, a to g %d\n", adv, before, after, word);
  EXPECT(adv * 5 < 13 && after > before && after >= word - 1);
  TTF_CloseFont(f);
  TTF_Quit();
}

// The launcher (ours, docs/launcher.md), drawn once into a BMP: with a stand-in
// MechWarrior 3 found (kAsksAsMw3: ready, 1.2 data, no music), the games' screen;
// with none (MW3_FIND_INSTALL=1, an empty write dir), the setup screen; the
// progress screen. Each a lit 854x480 canvas (16:9), and the log says what it
// found. The games folder is the test's own, empty (2026-11-27: the computer's
// installed games, read before, made it pass or fail by what was installed).
TEST(sdl_program_launcher_screens) {
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  std::filesystem::create_directories(dir + "/wd", ec);
  std::filesystem::create_directories(dir + "/wd2", ec);
  std::filesystem::create_directories(dir + "/games", ec);
  std::filesystem::create_directories(dir + "/wd/install", ec);  // the stand-in's install (its status's "where")
  {
    std::ofstream sh(dir + "/mw3");
    sh << "#!/bin/sh\n" << kAsksAsMw3 << "exit 0\n" << kVersionLine;
  }
  std::filesystem::permissions(dir + "/mw3", std::filesystem::perms::owner_all, ec);
  setenv("MW3_GAME_BIN", (dir + "/mw3").c_str(), 1);
  setenv("MW3_GAMES_DIR", (dir + "/games").c_str(), 1);
  for (const char* other : {"MW3_MW1_BIN", "MW3_MW1R_BIN", "MW3_CHI_BIN", "MW3_CHIRM_BIN"}) setenv(other, "", 1);
  // The first entry hovered (the PC's fresh install): a square plate lights its edge (at edge_x, edge_y,
  // the plate's top, the 640 block 107 in) in amber. The main screen (2.5.0, the covers): the banner's game (the first,
  // with no featured one) has its PLAY and gear, every game its cover; PLAY, in the banner, lights.
  struct Shot {
    const char* screen;
    bool none;
    const char* says;
    const char* hover;
    int edge_x, edge_y;
  };
  for (const Shot& s : {Shot{"main", false, "screen main: MECHWARRIOR 3, MECHWARRIOR 3 SETTINGS, MECHWARRIOR 3 COVER, PIRATE'S MOON COVER, MECHWARRIOR 1 ORIGINAL COVER, MECHWARRIOR 1 COVER, INCEPTION ORIGINAL COVER, LAUNCHER SETTINGS, CHECK FOR UPDATES, QUIT\n", "hover MECHWARRIOR 3: edge\n", 440, 175},
                        Shot{"setup", true, "screen find: FIND THE GAME, PICK A FILE, PICK A FOLDER, BACK\n", "hover FIND THE GAME: edge\n", 427, 222},
                        Shot{"pick", true, "screen find: FIND THE GAME, PICK A FILE, PICK A FOLDER, BACK\n", "hover FIND THE GAME: edge\n", 427, 222},
                        Shot{"work", false, "launcher: Found MechWarrior 3", "hover CANCEL: edge\n", 427, 372},
                        Shot{"notes", false, "screen notes: ADD FROM MY DISC, OK\n", "hover ADD FROM MY DISC: edge\n", 427, 318},
                        Shot{"disc", false, "screen notes: ADD FROM MY DISC, OK\n", "hover ADD FROM MY DISC: edge\n", 427, 318}}) {
    const std::string bmp = dir + "/" + s.screen + ".bmp", log = dir + "/" + s.screen + ".log";
    if (s.none) setenv("MW3_FIND_INSTALL", "1", 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + (s.none ? "/wd2" : "/wd"), "--launcher-shot", bmp, "--launcher-screen", s.screen}, log);
    if (s.none) unsetenv("MW3_FIND_INSTALL");
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    std::ifstream f(log);
    const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    EXPECT(text.find("/launcher/font.ttf\n") != std::string::npos);  // the package's font, no system one asked
    EXPECT(text.find("BattleTech/games/") == std::string::npos);  // the computer's own installed games never read
    SDL_Surface* img = SDL_LoadBMP(bmp.c_str());
    int lit = 0, n = 0;
    bool edge = s.edge_x < 0;
    if (img) {
      SDL_Surface* c = SDL_ConvertSurface(img, SDL_PIXELFORMAT_ARGB8888);
      if (c && s.edge_x >= 0) {
        const uint32_t p = static_cast<const uint32_t*>(c->pixels)[s.edge_y * (c->pitch / 4) + s.edge_x];
        edge = (p >> 16 & 0xff) > 230 && (p >> 8 & 0xff) > 150 && (p >> 8 & 0xff) < 200 && (p & 0xff) < 100;  // amber
      }
      for (int y = 0; c && y < c->h; y += 7)
        for (int x = 0; x < c->w; x += 7) {
          const uint32_t p = static_cast<const uint32_t*>(c->pixels)[y * (c->pitch / 4) + x];
          ++n, lit += std::max({p >> 16 & 0xff, p >> 8 & 0xff, p & 0xff}) > 40;
        }
      std::printf("launcher %s: %dx%d, %d of %d lit, says \"%s\" %d\n", s.screen, img->w, img->h, lit, n, s.says,
                  text.find(s.says) != std::string::npos);
      if (c) SDL_DestroySurface(c);
    }
    EXPECT(img && img->w == 854 && img->h == 480 && lit > n / 25);  // 16:9; a flat dark ground since 2.5.0 (no stars): 4% lit at least
    EXPECT(text.find(s.says) != std::string::npos);
    EXPECT(text.find(s.hover) != std::string::npos && edge);
    // The setup screens name the game they set up, not the launcher (2026-11-22: the kit names no game); the cards keep its title.
    EXPECT((text.find("launcher: header MECHWARRIOR 3\n") != std::string::npos) == (std::string(s.screen) != "main"));
    if (img) SDL_DestroySurface(img);
  }
  for (const char* v : {"MW3_GAME_BIN", "MW3_GAMES_DIR", "MW3_MW1_BIN", "MW3_MW1R_BIN", "MW3_CHI_BIN", "MW3_CHIRM_BIN"}) unsetenv(v);
}

// The mouse on the launcher (2026-11-24; the covers' layout, 2.5.0): the list scrolls under it with the wheel and by
// the scrollbar, the button it is over follows the list, a click on the banner's gear opens the game's page and its BACK
// comes back to the list as it was scrolled, and a scrollbar press let go over the banner's button starts nothing.
// 854x480 points, the checks' catalog (one row of covers: the list scrolls 25 dp): (460,175) is on the banner's button
// at the top and off it scrolled, the button then at (460,150) and the gear at (596,150); (460,160) is on it either way; the scrollbar dragged to its end as the wheel.
TEST(sdl_program_launcher_follows_the_mouse) {
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_mouse";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  std::filesystem::create_directories(dir + "/wd", ec);
  std::filesystem::create_directories(dir + "/games", ec);
  setenv("MW3_GAMES_DIR", (dir + "/games").c_str(), 1);  // none of this computer's games
  setenv("MW3_LAUNCHER_FRAMES", "600", 1);
  // A step prints what it found under the mouse as it came; the moves by a pixel let the list settle (the wheel scrolls
  // at once under MW3_LAUNCHER_MOUSE).
  auto settle = [](int x, int y) {
    std::string s;
    for (int i = 0; i < 4; ++i) s += "move " + std::to_string(x) + "," + std::to_string(y + i % 2) + ";";
    return s;
  };
  setenv("MW3_LAUNCHER_MOUSE",
         (settle(460, 175) + "move 1,1;"                                                       // over MW3's button in the banner
          "move 460,175;wheel -1;" + settle(460, 175) + "move 2,2;"                                         // scrolled: off it
          "click 596,150;move 427,400;click 427,400;" + settle(460, 150) + "move 6,6;" +       // the gear, its page's BACK
          settle(460, 175) + "move 7,7;"                                                       // the list as it was
          "move 460,175;wheel 20;" + settle(460, 175) + "move 3,3;"                                         // back at the top
          "down 851,100;move 851,101;up 460,160;" + settle(460, 160) + "move 4,4;"             // the scrollbar let go over PLAY: no press
          "down 851,100;move 851,470;up 851,470;" + settle(460, 150) + "move 5,5")             // dragged to its end: as the wheel
             .c_str(),
         1);
  const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "854x480", "--nosound", "--hidden"}, dir + "/launcher.log");
  unsetenv("MW3_LAUNCHER_MOUSE"), unsetenv("MW3_LAUNCHER_FRAMES"), unsetenv("MW3_GAMES_DIR");
  int status = 0;
  EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
  std::ifstream f(dir + "/launcher.log");
  std::vector<std::string> over;  // what each step found under the mouse as it came, and the screens between
  for (std::string line; std::getline(f, line);) {
    if (const size_t at = line.find("mouse: "); at != std::string::npos) over.push_back(line.substr(at + 7));
    else if (line.find("launcher: screen ") != std::string::npos) over.push_back(line.substr(line.find("screen "), 11));
  }
  for (const std::string& o : over) std::printf("  %s\n", o.c_str());
  const auto at = [&](const char* step) {
    for (const std::string& o : over)
      if (o.rfind(std::string("move ") + step + ", ", 0) == 0) return o.substr(o.find("over ") + 5);
    return std::string("no step");
  };
  EXPECT(at("1,1") == "MECHWARRIOR 3" && at("3,3") == "MECHWARRIOR 3" && at("4,4") == "MECHWARRIOR 3" && at("6,6") == "MECHWARRIOR 3");
  EXPECT(at("2,2") != "MECHWARRIOR 3" && at("2,2") != "no step" && at("7,7") == at("2,2"));
  EXPECT(at("5,5") == "MECHWARRIOR 3");
  EXPECT(std::count(over.begin(), over.end(), "screen game") == 1 && std::count(over.begin(), over.end(), "screen main") == 2);
  EXPECT(std::none_of(over.begin(), over.end(), [](const std::string& o) { return o.rfind("screen work", 0) == 0; }));
}

























// mw3launcher starts the game as its own program (docs/launcher.md, The two
// programs): MECHWARRIOR 3 (--launcher-play) runs MW3_GAME_BIN, here a
// stand-in with the install and this start's options, as `script` says
// (it keeps its arguments; READY writes the ready file, DONE its end's
// mark, which it also writes when it reaches the script's end). The launcher stays
// open beside the game from its first frame (2026-11-26; it closed there from
// 2026-11-01) and, with --launcher-play, quits when the game exits; a game that
// ends first or is slow says so on its status line. Hidden, without sound.
namespace {
struct LauncherRun {
  std::string log;
  std::vector<std::string> args;
  bool exited = false;      // the launcher's process ended, with 0
  bool game_alive = false;  // the stand-in had not finished when it did
  bool game_finished = false;  // and finished on its own after
};
// `env` set for the launcher's run only; `before` gets the test's folder
// (its write dir is <dir>/wd) to lay out files first.
LauncherRun run_launcher_with(const std::string& name, const std::string& script, const char* ready_ms = nullptr,
                              const std::vector<std::pair<std::string, std::string>>& env = {},
                              const std::function<void(const std::string&)>& before = nullptr, bool play = true) {
  LauncherRun out;
  const std::string dir = std::string(MW3_TEST_TMP) + "/" + name;
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  std::filesystem::create_directories(dir + "/wd", ec);
  if (before) before(dir);
  const std::string game = dir + "/mw3", done = dir + "/done";
  {
    std::ofstream sh(game);
    std::string body = script;
    for (size_t at; (at = body.find("READY")) != std::string::npos;)
      body.replace(at, 5, "while [ $# -gt 0 ]; do if [ \"$1\" = --ready-file ]; then : > \"$2\"; fi; shift; done");
    for (size_t at; (at = body.find("DONE")) != std::string::npos;) body.replace(at, 4, ": > \"" + done + "\"");
    for (size_t at; (at = body.find("STATUS")) != std::string::npos;)  // the game's status line, beside the ready file
      body.replace(at, 6, "R=; P=; for A in \"$@\"; do [ \"$P\" = --ready-file ] && R=$A; P=$A; done; "
                          "printf 'Importing your movies (first start only): 3 of 19...' > \"$R.status\"");
    // TEST_ENV_DUMP: each call's environment, its first argument on the first line (a file a call)
    sh << "#!/bin/sh\n" << "[ -n \"$TEST_ENV_DUMP\" ] && { echo \"call: $1\"; env; } > \"$TEST_ENV_DUMP.$$\"\n" << kAsksAsMw3 << "printf '%s\\n' \"$@\" > \"" << dir << "/args.txt\"\n" << body << "\n: > \"" << done << "\"\n" << kVersionLine;
  }
  std::filesystem::permissions(game, std::filesystem::perms::owner_all, ec);
  setenv("MW3_GAME_BIN", game.c_str(), 1);
  if (ready_ms) setenv("MW3_LAUNCHER_READY_MS", ready_ms, 1);
  bool importer = false;
  for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1), importer = importer || k == "MW3_IMPORTER";
  if (!importer) setenv("MW3_NO_IMPORT", "1", 1);  // no movie conversion in the launcher unless a stand-in is given
  std::vector<std::string> args = {"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"};
  if (play) args.insert(args.begin() + 2, "--launcher-play");
  const pid_t pid = spawn_launcher(args, dir + "/launcher.log");
  for (const auto& [k, v] : env) unsetenv(k.c_str());
  unsetenv("MW3_NO_IMPORT");
  unsetenv("MW3_LAUNCHER_READY_MS");
  unsetenv("MW3_GAME_BIN");
  int status = 0;
  out.exited = waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0;
  out.game_alive = !std::filesystem::exists(done, ec);
  for (int i = 0; i < 100 && !std::filesystem::exists(done, ec); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  out.game_finished = std::filesystem::exists(done, ec);
  std::ifstream f(dir + "/launcher.log");
  out.log.assign((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  std::ifstream af(dir + "/args.txt");
  for (std::string l; std::getline(af, l);) out.args.push_back(l);
  return out;
}
bool has(const std::string& text, const char* what) { return text.find(what) != std::string::npos; }
}  // namespace

// The AppImage runtime's variables never reach a program the launcher starts (2026-11-28, bt dev 3: a game that
// trusted APPIMAGE took itself for the launcher's AppImage), its --status as well as its start; an entry of a list
// that points into the mount goes, the rest of the list stays. A program inside the launcher's own mount (MechWarrior
// 3 alone's AppImage) is that AppImage: it gets them as they were.
// The covers (2.5.0, BT-102, docs/launcher.md The covers): the catalog's featured game in the banner while its end date
// lasts (its last day included), the next one after; a cover clicked shows its game in the banner, one double-clicked
// presses that game's button as the banner shows it; MW3_LAUNCHER_PRESS picks a game not shown before pressing.
TEST(sdl_program_launcher_covers_pick_the_banner) {
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_covers";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  auto run = [&](const char* today, const std::string& mouse, const char* press, const std::string& name) {
    std::filesystem::create_directories(dir + "/" + name + "/wd", ec);
    std::filesystem::create_directories(dir + "/" + name + "/games", ec);
    setenv("MW3_TODAY", today, 1), setenv("MW3_GAMES_DIR", (dir + "/" + name + "/games").c_str(), 1);
    setenv("MW3_LAUNCHER_FRAMES", "300", 1);
    // The live catalog built in (the checks' own, revision 1, has no featured list), put back after.
    setenv("MW3_BUILTIN_CATALOG_FILE", (std::string(MW3_TEST_FIXTURES) + "/../../catalog/games.json").c_str(), 1);
    if (!mouse.empty()) setenv("MW3_LAUNCHER_MOUSE", mouse.c_str(), 1);
    if (press) setenv("MW3_LAUNCHER_PRESS", press, 1);
    const std::string log = dir + "/" + name + "/launcher.log";
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/" + name + "/wd", "--window", "854x480", "--nosound", "--hidden"}, log);
    for (const char* v : {"MW3_TODAY", "MW3_GAMES_DIR", "MW3_LAUNCHER_FRAMES", "MW3_LAUNCHER_MOUSE", "MW3_LAUNCHER_PRESS"}) unsetenv(v);
    setenv("MW3_BUILTIN_CATALOG_FILE", (std::string(MW3_TEST_FIXTURES) + "/builtin-catalog.json").c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    std::ifstream f(log);
    std::string said;
    for (std::string line; std::getline(f, line);)
      if (line.find("launcher: featured ") != std::string::npos || line.find("launcher: banner ") != std::string::npos ||
          line.find("launcher: cover ") != std::string::npos || line.find("launcher: picked ") != std::string::npos ||
          line.find("launcher: pressed ") != std::string::npos || line.find("mouse: ") != std::string::npos)
        said += line.substr(line.find("launcher: ") + 10) + "\n";
    std::printf("%s:\n%s", name.c_str(), said.c_str());
    return said;
  };
  // The second cover (MechWarrior 3, the featured MechCommander's first): clicked, then double-clicked.
  const std::string settle = "move 269,300;move 269,301;move 269,302;";
  const std::string a = run("2026-12-17", settle + "click 269,300;" + settle + "dclick 269,300;" + settle + "move 1,1", nullptr, "featured");
  EXPECT(a.find("featured mcg\nbanner mcg\n") != std::string::npos);
  EXPECT(a.find("mouse: move 269,302, over MECHWARRIOR 3 COVER") != std::string::npos);
  EXPECT(a.find("banner mw3\n") != std::string::npos && a.find("banner mw3\n") > a.find("banner mcg\n"));
  EXPECT(a.find("cover double-clicked: MECHWARRIOR 3") != std::string::npos);
  const std::string b = run("2027-01-17", "", nullptr, "last-day");
  EXPECT(b.find("featured mcg\nbanner mcg\n") != std::string::npos);
  const std::string c = run("2027-01-18", "", nullptr, "after");
  EXPECT(c.find("featured mw3\nbanner mw3\n") != std::string::npos);
  const std::string d = run("2026-12-17", "", "PIRATE'S MOON SETTINGS", "press");
  EXPECT(d.find("picked pm for PIRATE'S MOON SETTINGS") != std::string::npos && d.find("banner pm\n") != std::string::npos &&
         d.find("pressed PIRATE'S MOON SETTINGS") != std::string::npos);
}

// The badges stay in the catalog for launchers before 2.5.0, which draw them (the owner, 2026-12-17); 2.5.0 draws only
// covers and banners: on the live catalog (MechCommander's cover taken out: a plain cover, never its badge), its main
// screen and a game's page (Pirate's Moon's, by its gear) ask for no badge_ picture, and none is fetched into its cache.
TEST(sdl_program_launcher_never_asks_for_a_badge) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_no_badge";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir + "/wd", ec), fs::create_directories(dir + "/games", ec);
  setenv("MW3_TODAY", "2026-12-17", 1), setenv("MW3_GAMES_DIR", (dir + "/games").c_str(), 1), setenv("MW3_LAUNCHER_FRAMES", "300", 1);
  setenv("MW3_LAUNCHER_PICTURES", "1", 1), setenv("MW3_LAUNCHER_PRESS", "PIRATE'S MOON SETTINGS", 1);
  std::string revision;  // the live catalog's
  {
    std::ifstream in(std::string(MW3_TEST_FIXTURES) + "/../../catalog/games.json");
    std::string live((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const size_t rev = live.find("\"revision\": ");
    EXPECT(rev != std::string::npos);
    if (rev != std::string::npos) revision = std::to_string(std::atoi(live.c_str() + rev + 12));
    const size_t at = live.find("\"cover\": \"cover_mcg.png\"");
    EXPECT(at != std::string::npos);
    if (at != std::string::npos) live.erase(at, live.find("\"banner\"", at) - at);  // its cover and cover_sha256
    std::ofstream(dir + "/builtin.json") << live;
  }
  setenv("MW3_BUILTIN_CATALOG_FILE", (dir + "/builtin.json").c_str(), 1);
  const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "854x480", "--nosound", "--hidden"}, dir + "/launcher.log");
  for (const char* v : {"MW3_TODAY", "MW3_GAMES_DIR", "MW3_LAUNCHER_FRAMES", "MW3_LAUNCHER_PICTURES", "MW3_LAUNCHER_PRESS"}) unsetenv(v);
  setenv("MW3_BUILTIN_CATALOG_FILE", (std::string(MW3_TEST_FIXTURES) + "/builtin-catalog.json").c_str(), 1);
  int status = 0;
  EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
  std::ifstream f(dir + "/launcher.log");
  const std::string log((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  std::string asked;
  for (size_t a = 0; (a = log.find("picture asked: ", a)) != std::string::npos; ++a) asked += log.substr(a + 15, log.find('\n', a) - a - 15) + " ";
  std::printf("  pictures asked: %s\n", asked.c_str());
  EXPECT(has(log, "screen main: ") && has(log, "screen game: ") && has(log, "pressed PIRATE'S MOON SETTINGS"));
  EXPECT(has(log, ("catalog: the built-in one (revision " + revision + ")").c_str()) && !has(asked, "cover_mcg.png "));
  EXPECT(has(asked, "cover_mw3.png ") && has(asked, "banner_pm.png ") && has(asked, "cover_pm.png "));  // pm picked by its gear
  EXPECT(!has(asked, "badge_") && !has(log, "not found\n"));
  bool cached = false;
  for (const auto& e : fs::recursive_directory_iterator(dir + "/wd", ec)) cached |= e.path().filename().string().rfind("badge_", 0) == 0;
  EXPECT(!cached);
}

// A build whose own catalog can't be read, or lacks one of the family's games: said, and exit code 1, not a crash.
TEST(sdl_program_launcher_broken_built_in_catalog_exits) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_broken_built_in";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir + "/wd", ec);
  const std::string fixture = std::string(MW3_TEST_FIXTURES) + "/builtin-catalog.json";
  std::ifstream in(fixture, std::ios::binary);
  std::string lacks((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  const size_t at = lacks.find("\"key\": \"mw1\", \"family\"");
  EXPECT(at != std::string::npos);
  if (at != std::string::npos) lacks.replace(at, 12, "\"key\": \"zz\"");
  for (const std::string& text : {std::string("{\"games\": ["), lacks}) {
    std::ofstream(dir + "/builtin.json", std::ios::binary | std::ios::trunc) << text;
    setenv("MW3_BUILTIN_CATALOG_FILE", (dir + "/builtin.json").c_str(), 1), setenv("MW3_LAUNCHER_FRAMES", "2", 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--nosound", "--hidden"}, dir + "/launcher.log");
    unsetenv("MW3_LAUNCHER_FRAMES"), setenv("MW3_BUILTIN_CATALOG_FILE", fixture.c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 1);
    std::ifstream f(dir + "/launcher.log");
    const std::string log((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    const size_t said = log.find("the built-in games catalog (games.json) ");
    EXPECT(said != std::string::npos);
    if (said != std::string::npos) std::printf("  %s\n", log.substr(said, log.find('\n', said) - said).c_str());
  }
}

// The banner stays still (BT-107, the owner 2026-12-17): its series, name, description (BT-110: in place of the version
// line) and buttons only, each at the same place for every game in the live catalog (the longest names and
// descriptions included), drawn at 1.5x; the gear's cog in the middle of its square by its pixels. Pirate's Moon
// installed at 1.2.3 with 1.2.5 out shows its description, not its versions (its button split: the gear stays where it is).
TEST(sdl_program_launcher_banner_stays_still) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_banner_still";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir + "/games/pm", ec), fs::create_directories(dir + "/api", ec);
  std::ofstream(dir + "/games/pm/mw3pm") << "#!/bin/sh\nexit 0\n";
  fs::permissions(dir + "/games/pm/mw3pm", fs::perms::owner_all, ec);
  std::ofstream(dir + "/games/pm/rebuild-game.txt") << "# x\ngame=pm\ntag=pm-v1.2.3\nfile=x\nsha256=x\nfrom=github\n";
#if defined(__APPLE__)
  const std::string tail = "-mac.dmg";
#else
  const std::string tail = "-x86_64.AppImage";
#endif
  std::ofstream(dir + "/api/mech3-pm-re.json") << "[{\"tag_name\": \"pm-v1.2.5\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", "
                                              << "\"assets\": [{\"name\": \"PM-Rebuild-pm-v1.2.5" << tail << "\", \"size\": 1000, \"browser_download_url\": \"file://"
                                              << dir << "/x\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, \"browser_download_url\": \"file://" << dir << "/s\"}]}]";
  struct Shot {
    std::string line, title, ver, button, gear;
    int cx = -1, cy = -1;  // the cog's middle less its square's, in pixels (twice, to keep halves)
  };
  auto shoot = [&](const std::string& key) {
    Shot s;
    fs::create_directories(dir + "/wd-" + key, ec);
    setenv("MW3_TODAY", "2026-12-17", 1), setenv("MW3_GAMES_DIR", (dir + "/games").c_str(), 1);
    setenv("MW3_GAMES_API", ("file://" + dir + "/api/{repo}.json").c_str(), 1);
    setenv("MW3_LAUNCHER_SHOT_SIZE", "1280x720", 1), setenv("MW3_LAUNCHER_SHOT_GAME", key.c_str(), 1);
    setenv("MW3_BUILTIN_CATALOG_FILE", (std::string(MW3_TEST_FIXTURES) + "/../../catalog/games.json").c_str(), 1);
    const std::string bmp = dir + "/" + key + ".bmp", log = dir + "/" + key + ".log";
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd-" + key, "--launcher-shot", bmp, "--launcher-screen", "main"}, log);
    for (const char* v : {"MW3_TODAY", "MW3_GAMES_DIR", "MW3_GAMES_API", "MW3_LAUNCHER_SHOT_SIZE", "MW3_LAUNCHER_SHOT_GAME"}) unsetenv(v);
    setenv("MW3_BUILTIN_CATALOG_FILE", (std::string(MW3_TEST_FIXTURES) + "/builtin-catalog.json").c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    std::ifstream f(log);
    const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    auto after = [&](const std::string& what) {
      const size_t a = text.find(what);
      return a == std::string::npos ? std::string() : text.substr(a + what.size(), text.find('\n', a) - a - what.size());
    };
    EXPECT(has(text, ("banner " + key + "\n").c_str()));
    s.line = after("banner line: "), s.title = after("box #banner fit.title: "), s.ver = after("box #banner .desc: ");
    s.title = s.title.substr(0, s.title.find(" | "));  // its place, not its words (BT-110)
    s.button = after("box #banner btn: amber"), s.gear = after("box #banner btn: gear ");
    s.button = s.button.substr(s.button.rfind(' ') + 1);  // its place, whatever its state (off, split)
    if (int bx, by, bw, bh; std::sscanf(s.button.c_str(), "%d,%d,%d,%d", &bx, &by, &bw, &bh) == 4)
      s.button = std::to_string(bx) + "," + std::to_string(by) + ",h" + std::to_string(bh);  // split: narrower, UPDATE after it
    int x = 0, y = 0, w = 0, h = 0;
    SDL_Surface* img = SDL_LoadBMP(bmp.c_str());
    SDL_Surface* px = img ? SDL_ConvertSurface(img, SDL_PIXELFORMAT_ARGB8888) : nullptr;
    if (px && std::sscanf(s.gear.c_str(), "%d,%d,%d,%d", &x, &y, &w, &h) == 4) {
      int x0 = 1 << 20, y0 = 1 << 20, x1 = -1, y1 = -1;
      for (int j = y + 3; j < y + h - 3; ++j)  // inside its rim
        for (int i = x + 3; i < x + w - 3; ++i) {
          const Uint32 c = static_cast<const Uint32*>(px->pixels)[j * (px->pitch / 4) + i];
          if (((c >> 16) & 255) > 128 && ((c >> 8) & 255) > 128 && (c & 255) > 128)
            x0 = std::min(x0, i), y0 = std::min(y0, j), x1 = std::max(x1, i), y1 = std::max(y1, j);
        }
      if (x1 >= 0) s.cx = (x0 + x1 + 1) - (2 * x + w), s.cy = (y0 + y1 + 1) - (2 * y + h);
    }
    SDL_DestroySurface(px), SDL_DestroySurface(img);
    std::printf("  %s: '%s' title %s, version %s, button %s, gear %s, cog off by %d,%d half px\n", key.c_str(), s.line.c_str(), s.title.c_str(),
                s.ver.c_str(), s.button.c_str(), s.gear.c_str(), s.cx, s.cy);
    return s;
  };
  const Shot first = shoot("mw3");
  EXPECT(!first.title.empty() && !first.ver.empty() && !first.button.empty() && !first.gear.empty());
  for (const char* key : {"mw3", "pm", "mw1r", "mw1", "chi", "chr", "mcg"}) {
    const Shot s = key == std::string("mw3") ? first : shoot(key);
    EXPECT(s.title == first.title && s.ver == first.ver && s.button == first.button && s.gear == first.gear);
    EXPECT(s.cx >= -2 && s.cx <= 2 && s.cy >= -2 && s.cy <= 2);  // within a pixel of its square's middle
    if (key == std::string("pm")) EXPECT(s.line == "MechWarrior 3's expansion: a new campaign against pirates on a remote moon.");
  }
}

// A game's page: THE REBUILD, then its GAME FILES (BT-112 and BT-117, the owner 2026-12-17). The rebuild row: its
// name, state (not installed and what GitHub has; installed, up to date or an update waiting), its folder or what must
// be located first, LOCATE and DOWNLOAD or UNINSTALL. A files row for its own files, then one per game it needs, each
// linked or missing, with LOCATE (that game's find screen; a needed game not installed: its page) and, where the
// catalog has an original source, DOWNLOAD; a button it can't use yet dim. On the live catalog, for each game and file
// state: both rows' words and buttons, and the rebuild's DOWNLOAD (dim while a needed game's files are missing; a
// game's own never dims it). A row's LOCATE goes to the find screen and back to the page, the row then linked. The
// SETTINGS and WHAT'S NEW tabs centered on the page at 854, 1280 and 1708 wide.
TEST(sdl_program_launcher_page_lists_its_game_files) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string base = std::string(MW3_TEST_TMP) + "/launcher_game_files";
  fs::remove_all(base, ec);
  auto read = [](const std::string& f) {
    std::ifstream in(f);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  const std::string live = std::string(MW3_TEST_FIXTURES) + "/../../catalog/games.json";
  const std::map<std::string, std::pair<std::string, std::string>> progs = {
      {"mw3", {"mw3", "v1.12.0"}}, {"pm", {"mw3pm", "pm-v1.8.0"}}, {"mw1", {"mw1", "mw1-v1.6.0"}}, {"mw1r", {"mw1r", "mw1r-v1.3.0"}},
      {"chi", {"chi", "chi-v1.3.1"}}, {"chr", {"chr", "chr-v1.2.0"}}, {"mcg", {"mcg", "mcg-v1.0.0"}}};
  // A stand-in game: --status its files' state from <its folder>/st (where /Games/Originals/<key>); --setup --look and
  // --install take any pick, the install marking it ready.
  auto install = [&](const std::string& games, const std::string& key, const std::string& st) {
    const auto& [prog, tag] = progs.at(key);
    const std::string g = games + "/" + key;
    fs::create_directories(g, ec);
    std::ofstream sh(g + "/" + prog);
    sh << "#!/bin/sh\nD=$(dirname \"$0\")\ncase \"$1 $2\" in\n"
          "'--status '*) ST=$(cat \"$D/st\")\n"
          "  echo '{\"kit\": 1, \"game\": \"x\", \"version\": \"" << tag.substr(tag.find('v') + 1) << "\", \"files\": {\"state\": \"'$ST'\", "
          "\"where\": \"/Games/Originals/" << key << "\"}, \"first_run\": {\"pending\": []}, \"needs\": [], \"setup\": 1}';;\n"
          "'--setup --describe') echo '{\"done\": true, \"ok\": true, \"title\": \"T\", \"pick_words\": \"a download\", \"find_sub\": "
          "\"A download (.zip)\", \"find_words\": \"Show us your own copy.\"}';;\n"
          "'--setup --look') echo '{\"done\": true, \"ok\": true, \"summary\": \"A copy.\"}';;\n"
          "'--setup --install') echo ready > \"$D/st\"; echo '{\"done\": true, \"ok\": true, \"where\": \"/Games/Originals/" << key
       << "\", \"summary\": \"Linked.\"}';;\nesac\nexit 0\n" << kVersionLine;
    sh.close();
    fs::permissions(g + "/" + prog, fs::perms::owner_all, ec);
    std::ofstream(g + "/st") << st;
    std::ofstream(g + "/rebuild-game.txt") << "# x\ngame=" << key << "\ntag=" << tag << "\nfile=x\nsha256=x\nfrom=github\n";
  };
  struct Case {
    const char* name;
    const char* page;
    std::vector<std::pair<std::string, std::string>> games;  // installed: its files' state
    bool mw3_set_up, pm_set_up;
    const char* from;  // a files-from record: "<key>\t<source>\t<folder>"
    std::vector<std::string> rows;
    const char* download;  // the page's DOWNLOAD: lit, dim or "" (installed)
    std::string rebuild;   // BT-117: THE REBUILD's name | state | folder or what is missing | its buttons ({D} the case's folder)
  };
  const std::string N = "MECHWARRIOR 1 (1989)", M = "MECHWARRIOR 3", P = "MECHWARRIOR 3: PIRATE'S MOON", I = "THE CRESCENT HAWK'S INCEPTION (1988)";
  const std::string R1 = "MECHWARRIOR 1 REMAKE | ", lack = "Locate MechWarrior 3 and MechWarrior 3: Pirate's Moon below first.";
  const Case cases[] = {
      {"remake_nothing", "mw1", {}, false, false, "",
       {N + " | linked | Downloaded with the game. | LOCATE (dim) DOWNLOAD (dim)", M + " | missing | Missing. MechWarrior 3 isn't installed yet. | LOCATE",
        P + " | missing | Missing. MechWarrior 3: Pirate's Moon isn't installed yet. | LOCATE"}, "dim",
       R1 + "Not installed. Version 1.6.0 is on GitHub. | " + lack + " | LOCATE DOWNLOAD (dim)"},
      {"remake_mw3_in", "mw1", {{"mw3", "missing"}}, false, false, "",
       {N + " | linked | Downloaded with the game. | LOCATE (dim) DOWNLOAD (dim)", M + " | missing | Missing. Locate your own copy. | LOCATE",
        P + " | missing | Missing. MechWarrior 3: Pirate's Moon isn't installed yet. | LOCATE"}, "dim",
       R1 + "Not installed. Version 1.6.0 is on GitHub. | " + lack + " | LOCATE DOWNLOAD (dim)"},
      {"remake_mw3_set_up", "mw1", {{"mw1", "ready"}, {"mw3", "ready"}}, true, false, "",
       {N + " | linked | Linked: /Games/Originals/mw1 | LOCATE DOWNLOAD (dim)", M + " | linked | Linked: /Games/Originals/mw3 | LOCATE",
        P + " | missing | Missing. MechWarrior 3: Pirate's Moon isn't installed yet. | LOCATE"}, "",
       R1 + "Version 1.6.0, up to date. | Linked: {D}/games/mw1 | LOCATE UNINSTALL"},
      {"remake_all", "mw1", {{"mw1", "ready"}, {"mw3", "ready"}, {"pm", "ready"}}, true, true, "mw1\tthe Internet Archive\t/Games/Originals/mw1",
       {N + " | linked | Linked: downloaded from the Internet Archive | LOCATE DOWNLOAD (dim)", M + " | linked | Linked: /Games/Originals/mw3 | LOCATE",
        P + " | linked | Linked: /Games/Originals/pm | LOCATE"}, "", R1 + "Version 1.6.0, up to date. | Linked: {D}/games/mw1 | LOCATE UNINSTALL"},
      {"remake_update", "mw1", {{"mw1", "ready"}, {"mw3", "ready"}, {"pm", "ready"}}, true, true, "",
       {N + " | linked | Linked: /Games/Originals/mw1 | LOCATE DOWNLOAD (dim)", M + " | linked | Linked: /Games/Originals/mw3 | LOCATE",
        P + " | linked | Linked: /Games/Originals/pm | LOCATE"}, "", R1 + "Version 1.5.0. Update 1.6.0 is ready. | Linked: {D}/games/mw1 | LOCATE UNINSTALL"},
      {"remake_needs_ready", "mw1", {{"mw3", "ready"}, {"pm", "ready"}}, true, true, "",
       {N + " | linked | Downloaded with the game. | LOCATE (dim) DOWNLOAD (dim)", M + " | linked | Linked: /Games/Originals/mw3 | LOCATE",
        P + " | linked | Linked: /Games/Originals/pm | LOCATE"}, "lit", R1 + "Not installed. Version 1.6.0 is on GitHub. |  | LOCATE DOWNLOAD"},
      {"chi_nothing", "chi", {}, false, false, "", {I + " | linked | Downloaded with the game. | LOCATE (dim) DOWNLOAD (dim)"}, "dim",
       "THE CRESCENT HAWK'S INCEPTION | Not installed. No download for this computer yet. |  | LOCATE DOWNLOAD (dim)"},
      {"chi_missing", "chi", {{"chi", "missing"}}, false, false, "", {I + " | missing | Missing. Not downloaded yet. | LOCATE DOWNLOAD"}, "",
       "THE CRESCENT HAWK'S INCEPTION | Version 1.3.1, up to date. | Linked: {D}/games/chi | LOCATE UNINSTALL"},
      {"chi_moved", "chi", {{"chi", "ready"}}, false, false, "chi\treverse-engineered.com\t/elsewhere",
       {I + " | linked | Linked: /Games/Originals/chi | LOCATE DOWNLOAD (dim)"}, "",
       "THE CRESCENT HAWK'S INCEPTION | Version 1.3.1, up to date. | Linked: {D}/games/chi | LOCATE UNINSTALL"},
      {"mcg_nothing", "mcg", {}, false, false, "", {"MECHCOMMANDER GOLD | linked | Downloaded with the game. | LOCATE (dim) DOWNLOAD (dim)"}, "lit",
       "MECHCOMMANDER GOLD: REVERSE ENGINEERED | Not installed. Version 1.0.0 is on GitHub. |  | LOCATE DOWNLOAD"},
      {"mcg_missing", "mcg", {{"mcg", "missing"}}, false, false, "", {"MECHCOMMANDER GOLD | missing | Missing. Not downloaded yet. | LOCATE DOWNLOAD"}, "",
       "MECHCOMMANDER GOLD: REVERSE ENGINEERED | Version 1.0.0, up to date. | Linked: {D}/games/mcg | LOCATE UNINSTALL"},
      {"mw3_missing", "mw3", {{"mw3", "missing"}}, false, false, "", {M + " | missing | Missing. Locate your own copy. | LOCATE"}, "",
       "MECHWARRIOR 3 | Version 1.12.0, up to date. | Linked: {D}/games/mw3 | LOCATE UNINSTALL"},
  };
  auto lines = [](const std::string& log, const char* head) {
    std::vector<std::string> out;
    for (size_t a = 0; (a = log.find(head, a)) != std::string::npos; ++a) out.push_back(log.substr(a + strlen(head), log.find('\n', a) - a - strlen(head)));
    return out;
  };
  auto lay = [&](const std::string& d, const Case& c) {
    fs::create_directories(d + "/wd", ec), fs::create_directories(d + "/games", ec);
    for (const auto& [k, st] : c.games) install(d + "/games", k, st);
    if (std::string(c.name) == "remake_update")  // an older Remake installed: 1.6.0 waiting
      std::ofstream(d + "/games/mw1/rebuild-game.txt") << "# x\ngame=mw1\ntag=mw1-v1.5.0\nfile=x\nsha256=x\nfrom=github\n";
    std::string cfg;
    if (c.mw3_set_up) fs::create_directories(d + "/wd/install", ec), cfg += "install=" + d + "/wd/install\n";
    if (c.pm_set_up) fs::create_directories(d + "/wd/pm", ec), cfg += "pm_install=" + d + "/wd/pm\n";
    if (!cfg.empty()) std::ofstream(d + "/wd/mw3.cfg") << cfg;
    // Releases: the Remake's and MechCommander Gold's for this computer (the page's DOWNLOAD), no others.
    fs::create_directories(d + "/api", ec);
    for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"}) std::ofstream(d + "/api/" + repo + ".json") << "[]";
#if defined(__APPLE__)
    const std::string mw1_file = "MW1-Remake-mw1-v1.6.0-mac.dmg", mcg_file = "MCG-Rebuild-v1.0.0-mac.dmg";
#elif defined(_WIN32)
    const std::string mw1_file = "Mech1-Remake-v1.6.0-win64.zip", mcg_file = "MCG-Rebuild-v1.0.0-win64.zip";
#else
    const std::string mw1_file = "Mech1-Remake-v1.6.0-x86_64.AppImage", mcg_file = "MCG-Rebuild-v1.0.0-x86_64.AppImage";
#endif
    for (const auto& [repo, tag, file] : {std::tuple<const char*, const char*, std::string>{"mech1-remake-re", "mw1-v1.6.0", mw1_file},
                                          {"mechcommander-re", "mcg-v1.0.0", mcg_file}})
      std::ofstream(d + "/api/" + repo + ".json") << "[{\"tag_name\": \"" << tag << "\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", "
          << "\"assets\": [{\"name\": \"" << file << "\", \"size\": 1000, \"browser_download_url\": \"file://" << d << "/x\"}, "
          << "{\"name\": \"SHA256SUMS\", \"size\": 10, \"browser_download_url\": \"file://" << d << "/s\"}]}]";
    if (*c.from) {
      const std::string f = c.from;
      fs::create_directories(d + "/wd/files-from", ec);
      std::ofstream(d + "/wd/files-from/" + f.substr(0, f.find('\t')) + ".txt") << f.substr(f.find('\t') + 1) << "\n";
    }
  };
  auto env = [&](const std::string& d, const char* size) {
    setenv("MW3_TODAY", "2026-12-17", 1), setenv("MW3_GAMES_DIR", (d + "/games").c_str(), 1), setenv("MW3_CATALOG_START", "none", 1);
    setenv("MW3_LAUNCHER_SHOT_SIZE", size, 1), setenv("MW3_BUILTIN_CATALOG_FILE", live.c_str(), 1);
    setenv("MW3_PM_WRITE_DIR", (d + "/pmwd").c_str(), 1), setenv("MW3_GAMES_API", ("file://" + d + "/api/{repo}.json").c_str(), 1);
  };
  auto unenv = [&]() {
    for (const char* v : {"MW3_TODAY", "MW3_GAMES_DIR", "MW3_CATALOG_START", "MW3_LAUNCHER_SHOT_SIZE", "MW3_PM_WRITE_DIR", "MW3_LAUNCHER_SHOT_GAME", "MW3_GAMES_API"})
      unsetenv(v);
    setenv("MW3_BUILTIN_CATALOG_FILE", (std::string(MW3_TEST_FIXTURES) + "/builtin-catalog.json").c_str(), 1);
  };
  for (const Case& c : cases) {
    const std::string d = base + "/" + c.name;
    lay(d, c);
    env(d, "1280x720");
    const pid_t pid = spawn_launcher({"--write-dir", d + "/wd", "--launcher-shot", d + "/shot.bmp", "--launcher-screen", std::string("game:") + c.page},
                                     d + "/shot.log");
    unenv();
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    const std::string log = read(d + "/shot.log");
    const size_t last = log.rfind("screen game: ");  // the page as drawn: its last layout's rows
    const std::vector<std::string> rows = lines(last == std::string::npos ? std::string() : log.substr(last), "game files: ");
    std::vector<std::string> got;
    std::string download;
    for (const std::string& r : rows) (r.rfind("DOWNLOAD ", 0) == 0 ? download : got.emplace_back()) = r.rfind("DOWNLOAD ", 0) == 0 ? r.substr(9) : r;
    const std::vector<std::string> rebuild = lines(last == std::string::npos ? std::string() : log.substr(last), "rebuild: ");
    std::string want = c.rebuild;
    for (size_t at; (at = want.find("{D}")) != std::string::npos;) want.replace(at, 3, d);
    const bool ok = got == c.rows && download == c.download && rebuild == std::vector<std::string>{want};
    std::printf("  %s: %zu rows, DOWNLOAD %s%s\n", c.name, got.size(), download.empty() ? "none" : download.c_str(), ok ? "" : ":");
    if (!ok) {
      for (const std::string& r : got) std::printf("    %s\n", r.c_str());
      for (const std::string& r : rebuild) std::printf("    rebuild: %s\n", r.c_str());
    }
    EXPECT(ok);
  }
  // LINK YOUR COPY: MechCommander Gold's find screen, a pick, and its page again with the row linked.
  {
    const Case c = {"mcg_link", "mcg", {{"mcg", "missing"}}, false, false, "", {}, "", ""};
    const std::string d = base + "/" + c.name;
    lay(d, c);
    std::ofstream(d + "/MCG.zip") << "x";
    env(d, "1280x720");
    unsetenv("MW3_LAUNCHER_SHOT_SIZE");
    setenv("MW3_LAUNCHER_PRESS", "MECHCOMMANDER GOLD ORIGINAL SETTINGS", 1), setenv("MW3_LAUNCHER_PRESS_THEN", "GAME FILES|PICK A FILE", 1);
    setenv("MW3_LAUNCHER_PICKER", ("path:" + d + "/MCG.zip").c_str(), 1), setenv("MW3_LAUNCHER_GO", "1", 1), setenv("MW3_LAUNCHER_FRAMES", "900", 1);
    const pid_t pid = spawn_launcher({"--write-dir", d + "/wd"}, d + "/run.log");
    for (const char* v : {"MW3_LAUNCHER_PRESS", "MW3_LAUNCHER_PRESS_THEN", "MW3_LAUNCHER_PICKER", "MW3_LAUNCHER_GO", "MW3_LAUNCHER_FRAMES"}) unsetenv(v);
    unenv();
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    const std::string log = read(d + "/run.log");
    const size_t found = log.find("screen find: "), back = log.find("game files: MECHCOMMANDER GOLD | linked | Linked: /Games/Originals/mcg | LOCATE DOWNLOAD (dim)\n");
    const size_t missing = log.find("game files: MECHCOMMANDER GOLD | missing | Missing. Not downloaded yet. | LOCATE DOWNLOAD\n");
    if (back == std::string::npos)
      for (const char* what : {"pressed ", "screen ", "game files: ", "picker", "kit ", "status"})
        for (size_t a = 0; (a = log.find(what, a)) != std::string::npos; ++a) std::printf("    %s\n", log.substr(a, log.find('\n', a) - a).c_str());
    std::printf("  link: missing at %zd, find at %zd, linked at %zd\n", static_cast<ssize_t>(missing), static_cast<ssize_t>(found),
                static_cast<ssize_t>(back));
    EXPECT(missing != std::string::npos && found != std::string::npos && back != std::string::npos && missing < found && found < back);
    EXPECT(has(read(d + "/games/mcg/st"), "ready") && log.find("screen game: ", found) < back && !has(log.substr(found, back - found), "screen main: "));
  }
  // The tabs: SETTINGS and WHAT'S NEW centered on the page, an underline under the open one, at three sizes.
  for (const char* size : {"854x480", "1280x720", "1708x960"}) {
    const std::string d = base + "/tabs" + size;
    lay(d, cases[0]);
    env(d, size);
    setenv("MW3_LAUNCHER_SHOT_GAME", "mw1", 1);
    const pid_t pid = spawn_launcher({"--write-dir", d + "/wd", "--launcher-shot", d + "/shot.bmp", "--launcher-screen", "game:mw1"}, d + "/shot.log");
    unenv();
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    const std::string log = read(d + "/shot.log");
    const std::vector<std::string> tabs = lines(log, "box .gamepage .tabs btn: "), bar = lines(log, "box .gamepage .tabs: ");
    int l = 1 << 30, r = 0, bx = 0, bw = 0, dummy = 0;
    bool current = false;
    for (const std::string& t : tabs) {
      int x = 0, w = 0;
      std::sscanf(t.c_str() + t.rfind(' ', t.find(',')) + 1, "%d,%d,%d", &x, &dummy, &w);
      l = std::min(l, x), r = std::max(r, x + w), current |= has(t, "current");
    }
    if (!bar.empty()) std::sscanf(bar[0].c_str() + bar[0].rfind(' ', bar[0].find(',')) + 1, "%d,%d,%d", &bx, &dummy, &bw);
    const int width = std::atoi(size);
    std::printf("  tabs at %s: %d..%d in %d..%d (window %d)\n", size, l, r, bx, bx + bw, width);
    EXPECT(tabs.size() == 2 && bar.size() == 1 && current && std::abs((l + r) - (2 * bx + bw)) <= 2 && std::abs((2 * bx + bw) - width) <= 2);
  }
  if (!check::failures) fs::remove_all(base, ec);
}

// Every download goes where the player says (BT-117, the owner 2026-12-17: "i want people to be able to pick their
// install location"). A stand-in catalog of a MechWarrior-family game (the Remake's key) and a kit game, each with a
// release (a zip of its program) and the kit game an "original" source:
// - the rebuild's DOWNLOAD asks where for both: each lands in the picked folder, mw3.cfg keeps it, and a restart's page
//   says that folder;
// - a files row's DOWNLOAD asks where: the kit's --install gets the picked folder, kept for the next one (files_<key>=);
// - the rebuild row's LOCATE with a release's file (its SHA256SUMS beside it) installs into a picked folder, nothing of
//   the unpacking left;
// - a picked folder that holds someone else's files is refused, nothing written in it.
TEST(sdl_program_launcher_downloads_go_where_asked) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path base = fs::path(MW3_TEST_TMP) / "launcher_where";
  fs::remove_all(base, ec);
  auto read = [](const fs::path& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  auto put = [](const fs::path& f, const std::string& text) {
    std::error_code e;
    fs::create_directories(f.parent_path(), e);
    std::ofstream(f, std::ios::binary) << text;
  };
  // A stand-in kit game: --status its files from <its folder>/st (else ready); --setup --install writes its arguments.
  auto program = [](const std::string& key) {
    return "#!/bin/sh\nD=$(cd \"$(dirname \"$0\")\" && pwd)\ncase \"$1 $2\" in\n"
           "'--status '*) ST=$(cat \"$D/st\" 2>/dev/null || echo ready)\n"
           "  echo '{\"kit\": 1, \"game\": \"" + key + "\", \"version\": \"0.2.0\", \"files\": {\"state\": \"'$ST'\", \"where\": \"/x\"}, "
           "\"first_run\": {\"pending\": []}, \"needs\": [], \"setup\": 1}';;\n"
           "'--setup --describe') echo '{\"done\": true, \"ok\": true, \"title\": \"T\", \"pick_words\": \"a download\", \"find_sub\": \"A download\", "
           "\"find_words\": \"Your copy.\"}';;\n"
           "'--setup --look') echo '{\"done\": true, \"ok\": true, \"summary\": \"A copy.\"}';;\n"
           "'--setup --install') echo \"$@\" > \"$D/args\"; echo '{\"done\": true, \"ok\": true, \"where\": \"/x\", \"summary\": \"Set up.\"}';;\n"
           "esac\nexit 0\n" + kVersionLine;
  };
  auto zip_of = [&](const fs::path& zip, const std::string& name, const std::string& bytes) {
    fs::create_directories(zip.parent_path(), ec);
    archive* z = archive_write_new();
    archive_write_set_format_zip(z);
    archive_write_open_filename(z, zip.string().c_str());
    archive_entry* e = archive_entry_new();
    archive_entry_set_pathname(e, name.c_str());
    archive_entry_set_size(e, static_cast<la_int64_t>(bytes.size()));
    archive_entry_set_filetype(e, AE_IFREG);
    archive_entry_set_perm(e, 0755);
    archive_write_header(z, e);
    archive_write_data(z, bytes.data(), bytes.size());
    archive_entry_free(e);
    archive_write_close(z);
    archive_write_free(z);
    return read(zip);
  };
  auto lay = [&](const fs::path& dir) {
    for (const char* d : {"api", "wd", "tmp", "games"}) fs::create_directories(dir / d, ec);
    for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re", "mechcommander-re"})
      put(dir / "api" / (std::string(repo) + ".json"), "[]");
    std::string sums;
    for (const auto& [key, prefix, repo, asset] : {std::tuple<std::string, std::string, std::string, std::string>{"mw1", "mw1-v", "mech1-remake-re", "MW1-mw1-v1.7.0-test.zip"},
                                                   {"btech", "btech-v", "battletech-re", "BT-btech-v0.2.0-test.zip"}}) {
      const std::string z = zip_of(dir / "rel" / asset, key, program(key));
      sums += rekit::sha256_hex(reinterpret_cast<const uint8_t*>(z.data()), z.size()) + "  " + asset + "\n";
      put(dir / "api" / (repo + ".json"),
          "[{\"tag_name\": \"" + prefix + asset.substr(asset.find(prefix) + prefix.size(), asset.find("-test") - asset.find(prefix) - prefix.size()) +
              "\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"" + asset + "\", \"size\": " + std::to_string(z.size()) +
              ", \"browser_download_url\": \"file://" + (dir / "rel" / asset).string() + "\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, "
              "\"browser_download_url\": \"file://" + (dir / "rel" / "SHA256SUMS").string() + "\"}]}]");
    }
    put(dir / "rel" / "SHA256SUMS", sums);
    const std::string disc = zip_of(dir / "src" / "BT-disc.zip", "BT.DAT", "the original");
    put(dir / "catalog.json",
        "{\"catalog\": 1, \"revision\": 4, \"families\": [{\"key\": \"mw1\", \"name\": \"MechWarrior 1\", \"order\": 1}, {\"key\": \"bt\", \"name\": "
        "\"BattleTech\", \"order\": 2}], \"games\": [{\"key\": \"mw1\", \"family\": \"mw1\", \"order\": 1, \"state\": \"released\", \"name\": "
        "\"MechWarrior 1 Remake\", \"title\": \"MECHWARRIOR 1 REMAKE\", \"heading\": \"H\", \"button\": \"REMAKE\", \"description\": \"A line.\", \"repo\": "
        "\"mech1-remake-re\", \"tag_prefix\": \"mw1-v\", \"program\": \"mw1\", \"assets\": {\"windows\": \"MW1-{tag}-test.zip\", \"mac\": "
        "\"MW1-{tag}-test.zip\", \"linux\": \"MW1-{tag}-test.zip\"}, \"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}, {\"key\": \"btech\", "
        "\"family\": \"bt\", \"order\": 2, \"state\": \"released\", \"name\": \"BattleTech Rebuild\", \"title\": \"BATTLETECH\", \"heading\": \"H\", "
        "\"button\": \"BTECH\", \"description\": \"A line.\", \"repo\": \"battletech-re\", \"tag_prefix\": \"btech-v\", \"program\": \"btech\", \"assets\": "
        "{\"windows\": \"BT-{tag}-test.zip\", \"mac\": \"BT-{tag}-test.zip\", \"linux\": \"BT-{tag}-test.zip\"}, \"badge\": \"badge_mw3.png\", "
        "\"min_launcher\": \"1.5.2\", \"original\": [{\"url\": \"file://" + (dir / "src" / "BT-disc.zip").string() + "\", \"sha256\": \"" +
            rekit::sha256_hex(reinterpret_cast<const uint8_t*>(disc.data()), disc.size()) + "\", \"size\": " + std::to_string(disc.size()) +
            ", \"name\": \"BT disc.zip\", \"note\": \"a test server\"}]}]}");
  };
  auto run = [&](const fs::path& dir, const char* log, std::vector<std::pair<std::string, std::string>> more, std::vector<std::string> args = {}) {
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir.string() + "/api/{repo}.json"}, {"MW3_GAMES_DIR", (dir / "games").string()},
        {"MW3_CATALOG_URL", "file://" + dir.string() + "/catalog.json"}, {"MW3_LAUNCHER_FRAMES", "900"}, {"MW3_NO_IMPORT", "1"},
        {"TMPDIR", (dir / "tmp").string()}, {"MW3_DOWNLOAD_LOCAL_HTTP", "1"}, {"MW3_PM_WRITE_DIR", (dir / "pmwd").string()}, {"MW3_PM_BIN", ""},
        {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    env.insert(env.end(), more.begin(), more.end());
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    std::vector<std::string> a{"--write-dir", (dir / "wd").string(), "--window", "640x480", "--nosound", "--hidden"};
    a.insert(a.end(), args.begin(), args.end());
    const pid_t pid = spawn_launcher(a, (dir / log).string());
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    return read(dir / log);
  };
  auto said = [](const std::string& log, std::initializer_list<const char*> what) {
    for (const char* w : what)
      for (size_t at = 0; (at = log.find(w, at)) != std::string::npos; ++at) std::printf("    %s\n", log.substr(at, log.find('\n', at) - at).c_str());
  };
  auto cfg = [&](const fs::path& dir) { return read(dir / "wd" / "mw3.cfg"); };
  auto in = [](const std::string& s, const std::string& w) { return s.find(w) != std::string::npos; };
  // The rebuild's DOWNLOAD, both games: where asked, the pick kept across a restart.
  for (const auto& [key, folder] : {std::pair<std::string, std::string>{"btech", "BattleTech Rebuild"}, {"mw1", "MechWarrior 1 Remake"}}) {  // folder: L
    const fs::path dir = base / ("download_" + key), to = dir / "Picked";  // a new folder picked: the game's folder itself
    lay(dir);
    const std::string log = run(dir, "install.log", {{"MW3_LAUNCHER_GAME_INSTALL", key}, {"MW3_LAUNCHER_INSTALL_TO", to.string()}});
    const bool there = read(to / key) == program(key), kept = in(cfg(dir), "games_" + key + "=" + to.string() + "\n");
    const std::string page = run(dir, "page.log", {{"MW3_LAUNCHER_SHOT_SIZE", "1280x720"}}, {"--launcher-shot", (dir / "page.bmp").string(), "--launcher-screen", "game:" + key});
    const bool shown = in(page, " | Linked: " + to.string() + " | LOCATE UNINSTALL\n");
    std::printf("  download %s: in the picked folder %d, kept %d, its page says it %d\n", key.c_str(), there, kept, shown);
    if (!there || !kept || !shown) said(log + page, {"games: ", "goes into", "Nothing was", "rebuild: "});
    EXPECT(there && kept && shown && !fs::exists(dir / "games" / folder / key, ec));
  }
  // A files row's DOWNLOAD: the kit game installed, its files missing; where asked, then the same folder the next time.
  {
    const fs::path dir = base / "files", L = dir / "games" / "BattleTech Rebuild", to = dir / "Files";
    lay(dir);
    put(L / "btech", program("btech")), fs::permissions(L / "btech", fs::perms::owner_all, ec);
    put(L / "rebuild-game.txt", "game=btech\ntag=btech-v0.2.0\nfrom=github\n"), put(L / "rebuild-game-folder.txt", "game=btech\n"), put(L / "st", "missing");
    put(dir / "games" / "rebuild-games.txt", "# the launcher's games folder\n");
    const std::vector<std::pair<std::string, std::string>> press{{"MW3_LAUNCHER_PRESS", "BTECH SETTINGS"},
                                                                 {"MW3_LAUNCHER_PRESS_THEN", "GAME FILES DOWNLOAD"}};
    auto with = [&](const char* place) {
      auto e = press;
      e.push_back({"MW3_LAUNCHER_FILES_PLACE", place});
      return e;
    };
    const std::string first = run(dir, "files1.log", with(to.string().c_str()));
    const std::string args1 = read(L / "args");
    fs::remove(L / "args", ec);
    const std::string second = run(dir, "files2.log", with(""));
    const std::string args2 = read(L / "args");
    const bool asked = has(first, "screen confirm") && in(args1, "--folder " + to.string()), kept = in(cfg(dir), "files_btech=" + to.string() + "\n");
    const bool again = in(args2, "--folder " + to.string());
    std::printf("  files: asked and fetched there %d, kept %d, the next one there %d\n", asked, kept, again);
    if (!asked || !kept || !again) said(first + second, {"pressed ", "screen ", "original: ", "game files go", "Nothing was"});
    EXPECT(asked && kept && again);
  }
  // LOCATE with a release's file: installed into the picked folder (asked once the file is checked).
  {
    const fs::path dir = base / "locate_file", to = dir / "Into";
    lay(dir);
    const std::string log = run(dir, "locate.log", {{"MW3_LAUNCHER_PRESS", "BTECH SETTINGS"}, {"MW3_LAUNCHER_PRESS_THEN", "LOCATE THE REBUILD"},
                                                    {"MW3_LAUNCHER_PICKER", "path:" + (dir / "rel" / "BT-btech-v0.2.0-test.zip").string()},
                                                    {"MW3_LAUNCHER_INSTALL_TO", to.string()}});
    const bool there = read(to / "btech") == program("btech") && in(cfg(dir), "games_btech=" + to.string() + "\n");
    const bool clean = !fs::exists(to / ".incoming", ec) && !fs::exists(to / ".rebuild-part", ec) && !fs::exists(dir / ".incoming", ec);
    std::printf("  locate a file: installed in the picked folder %d, nothing left of the unpacking %d\n", there, clean);
    if (!there || !clean) said(log, {"pressed ", "screen ", "games: ", "goes into", "Nothing was", "picker"});
    EXPECT(there && clean && !fs::exists(dir / "games" / "BattleTech Rebuild" / "btech", ec));
  }
  // The same file dropped on the game's page (BT-176: it was refused): as LOCATE takes it.
  {
    const fs::path dir = base / "drop_file", to = dir / "Into";
    lay(dir);
    const std::string log = run(dir, "drop.log", {{"MW3_LAUNCHER_PRESS", "BTECH SETTINGS"},
                                                  {"MW3_LAUNCHER_PRESS_THEN", "DROP " + (dir / "rel" / "BT-btech-v0.2.0-test.zip").string()},
                                                  {"MW3_LAUNCHER_INSTALL_TO", to.string()}});
    const bool there = read(to / "btech") == program("btech") && in(cfg(dir), "games_btech=" + to.string() + "\n");
    std::printf("  a file dropped: installed in the picked folder %d\n", there);
    if (!there) said(log, {"pressed ", "dropped: ", "screen ", "games: ", "goes into", "Nothing was"});
    EXPECT(there && has(log, "launcher: dropped: "));
  }
  // Someone else's folder: refused, nothing written in it.
  {
    const fs::path dir = base / "theirs", to = dir / "Theirs" / "BattleTech Rebuild";
    lay(dir);
    put(to / "someone.txt", "not ours");
    const std::string log = run(dir, "install.log", {{"MW3_LAUNCHER_GAME_INSTALL", "btech"}, {"MW3_LAUNCHER_INSTALL_TO", (dir / "Theirs").string()}});
    size_t n = 0;
    for (const auto& e : fs::directory_iterator(to, ec)) n += e.path().filename() != "someone.txt";
    const bool refused = has(log, "Nothing was installed: ") && n == 0 && !has(cfg(dir), "games_btech=");
    std::printf("  someone's folder: refused %d (%zu files of ours in it)\n", refused, n);
    if (!refused) said(log, {"games: ", "goes into", "Nothing was"});
    EXPECT(refused && read(to / "someone.txt") == "not ours");
  }
  if (!check::failures) fs::remove_all(base, ec);
}

// The covers and the banner's button (BT-110, the owner 2026-12-17: the MW1 Remake's cover read "GET MECHWARRIOR 3:
// PIRATE'S MOON" past its card; his redesign). On the live catalog at three window sizes, in each state (nothing
// installed; every game installed; the MW1 Remake alone, with MW3 not set up, with MW3 set up): every cover the same
// height, its name the same distance under its top (right under the picture), its series on its bottom edge, both
// inside it, no action word on it; the banner's button one word (PLAY, DOWNLOAD, SET UP for a need) inside its
// button, never cut. Then the Remake's name made long and "series" taken out: every cover grows to it, the name
// still inside its card, and each series line is its section.
TEST(sdl_program_launcher_covers_hold_their_names) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_covers_names";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  const std::string live = std::string(MW3_TEST_FIXTURES) + "/../../catalog/games.json";
  {  // the live catalog, the Remake's name long enough for four lines or more, and no "series" (before revision 20)
    std::ifstream in(live);
    std::string cat((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::string was = "\"title\": \"MECHWARRIOR 1 REMAKE\"";
    const size_t at = cat.find(was);
    EXPECT(at != std::string::npos);
    if (at != std::string::npos)
      cat.replace(at, was.size(), "\"title\": \"MECHWARRIOR 1 REMAKE: THE LONGEST NAME A GAME COULD EVER HAVE IN THIS LAUNCHER, AND MORE\"");
    for (size_t s; (s = cat.find(" \"series\": \"")) != std::string::npos;) cat.erase(s, cat.find("\",", s + 12) + 2 - s);
    std::ofstream(dir + "/long.json") << cat;
  }
  const std::vector<std::tuple<std::string, std::string, std::string>> games = {
      {"mw3", "mw3", "v1.12.0"}, {"pm", "mw3pm", "pm-v1.8.0"}, {"mw1r", "mw1r", "mw1r-v1.3.0"}, {"mw1", "mw1", "mw1-v1.6.0"},
      {"chi", "chi", "chi-v1.3.1"}, {"chr", "chr", "chr-v1.2.0"}, {"mcg", "mcg", "mcg-v1.0.0"}};
  auto install = [&](const std::string& games_dir, const std::string& key, const std::string& prog, const std::string& tag) {
    fs::create_directories(games_dir + "/" + key, ec);
    std::ofstream(games_dir + "/" + key + "/" + prog) << "#!/bin/sh\nexit 0\n";
    fs::permissions(games_dir + "/" + key + "/" + prog, fs::perms::owner_all, ec);
    std::ofstream(games_dir + "/" + key + "/rebuild-game.txt") << "# x\ngame=" << key << "\ntag=" << tag << "\nfile=x\nsha256=x\nfrom=github\n";
  };
  struct State {
    const char* name;
    std::vector<std::string> keys;  // installed
    bool mw3_set_up, pm_set_up;  // their game files there
    const char* banner;          // the MW1 Remake's button
  };
  const std::vector<std::string> every = {"mw3", "pm", "mw1r", "mw1", "chi", "chr", "mcg"};
  const State states[] = {{"none", {}, false, false, "DOWNLOAD"}, {"all", every, true, true, "PLAY"},
                          {"all-no-pm-files", every, true, false, "SET UP"},  // BT-254
                          {"mw1", {"mw1"}, false, false, "SET UP"}, {"mw1-mw3", {"mw1", "mw3"}, false, false, "SET UP"},
                          {"mw1-mw3-set-up", {"mw1", "mw3"}, true, false, "SET UP"}};
  using Box = std::pair<std::array<int, 4>, std::string>;
  auto boxes = [](const std::string& log, const std::string& what) {
    std::vector<Box> out;
    const std::string head = "box " + what + ": ";
    for (size_t a = 0; (a = log.find(head, a)) != std::string::npos; ++a) {
      const std::string l = log.substr(a + head.size(), log.find('\n', a) - a - head.size());
      std::array<int, 4> r{};
      const size_t at = l.rfind(' ', l.find(','));  // after its class
      std::sscanf(l.c_str() + at + 1, "%d,%d,%d,%d", &r[0], &r[1], &r[2], &r[3]);
      const size_t bar = l.find(" | ");
      out.push_back({r, bar == std::string::npos ? std::string() : l.substr(bar + 3)});
    }
    return out;
  };
  auto plain = [](const std::string& s) {  // the drawn words, their widened spaces (narrow ones added) back to one space
    std::string out;
    for (char ch : s)
      if (static_cast<unsigned char>(ch) >= 0x80 || ch == ' ') {
        if (!out.empty() && out.back() != ' ') out += ' ';
      } else {
        out += ch;
      }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
  };
  // One shot: its covers checked; their height returned (-1: not all the same).
  auto shoot = [&](const std::string& name, const State& s, const char* size, const std::string& key, const std::string& catalog) {
    const std::string d = dir + "/" + name;
    fs::create_directories(d + "/wd", ec), fs::create_directories(d + "/games", ec);
    for (const auto& [k, prog, tag] : games)
      if (std::find(s.keys.begin(), s.keys.end(), k) != s.keys.end()) install(d + "/games", k, prog, tag);
    if (s.mw3_set_up) fs::create_directories(d + "/wd/install", ec), std::ofstream(d + "/wd/mw3.cfg") << "install=" << d << "/wd/install\n";
    const std::string pm_files = d + "/usual/Pirate's Moon/install";  // beside MechWarrior 3's usual folder
    if (s.pm_set_up) fs::create_directories(pm_files, ec), std::ofstream(pm_files + "/Mech3.exe") << "x";
    setenv("MW3_TODAY", "2026-12-17", 1), setenv("MW3_GAMES_DIR", (d + "/games").c_str(), 1);
    setenv("MW3_LAUNCHER_SHOT_SIZE", size, 1), setenv("MW3_LAUNCHER_SHOT_GAME", key.c_str(), 1);
    setenv("MW3_BUILTIN_CATALOG_FILE", catalog.c_str(), 1), setenv("MW3_USUAL_FOLDER", (d + "/usual/MechWarrior 3").c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", d + "/wd", "--launcher-shot", d + "/shot.bmp", "--launcher-screen", "main"}, d + "/shot.log");
    for (const char* v : {"MW3_TODAY", "MW3_GAMES_DIR", "MW3_LAUNCHER_SHOT_SIZE", "MW3_LAUNCHER_SHOT_GAME", "MW3_USUAL_FOLDER"}) unsetenv(v);
    setenv("MW3_BUILTIN_CATALOG_FILE", (std::string(MW3_TEST_FIXTURES) + "/builtin-catalog.json").c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    std::ifstream f(d + "/shot.log");
    const std::string log((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    const auto cards = boxes(log, "btn.cover"), names = boxes(log, "btn.cover .name"), feet = boxes(log, "btn.cover .foot");
    const auto series = boxes(log, "btn.cover fit.series"), button = boxes(log, "#banner btn"), label = boxes(log, "#banner btn fit.label");
    EXPECT(cards.size() == 7 && names.size() == cards.size() && feet.size() == cards.size() && series.size() == cards.size());
    EXPECT(!has(log, "fit.act") && !button.empty() && !label.empty());
    int height = cards.empty() ? -1 : cards[0].first[3];
    std::string said;
    for (size_t c = 0; c < cards.size() && c < names.size() && c < feet.size() && c < series.size(); ++c) {
      const auto& C = cards[c].first;
      const auto& N = names[c].first;
      const auto& F = feet[c].first;
      const auto& S = series[c].first;
      const auto& N0 = names[0].first;
      const auto& C0 = cards[0].first;
      const auto& F0 = feet[0].first;
      said += plain(series[c].second) + "; ";
      const bool same = C[3] == C0[3] && N[1] - C[1] == N0[1] - C0[1] && (C[1] + C[3]) - (F[1] + F[3]) == (C0[1] + C0[3]) - (F0[1] + F0[3]);
      const bool inside = N[0] >= C[0] && N[0] + N[2] <= C[0] + C[2] && N[1] + N[3] <= F[1] && F[0] >= C[0] && F[0] + F[2] <= C[0] + C[2] &&
                          F[1] + F[3] <= C[1] + C[3] && S[0] >= F[0] && S[0] + S[2] <= F[0] + F[2] && S[1] >= F[1];
      if (!same || !inside || has(series[c].second, "...") || series[c].second.empty())
        std::printf("  %s cover %zu: card %d,%d+%dx%d, name %d,%d+%dx%d, foot %d,%d+%dx%d, series '%s'\n", name.c_str(), c, C[0], C[1], C[2], C[3],
                    N[0], N[1], N[2], N[3], F[0], F[1], F[2], F[3], series[c].second.c_str());
      EXPECT(same && inside && !has(series[c].second, "...") && !series[c].second.empty());
      if (C[3] != C0[3]) height = -1;
    }
    const std::string shown = label.empty() ? std::string() : plain(label[0].second);
    const auto& B = button.empty() ? std::array<int, 4>{} : button[0].first;
    const auto& L = label.empty() ? std::array<int, 4>{} : label[0].first;
    std::printf("  %s: covers %d high, series %sbanner '%s'\n", name.c_str(), height, said.c_str(), shown.c_str());
    EXPECT(has(said, catalog == live ? "MECHCOMMANDER; MECHWARRIOR; MECHWARRIOR; MECHWARRIOR; POWERHITS: BATTLETECH;"
                                     : "MECHCOMMANDER; BUILT ON MECHWARRIOR 3; BUILT ON MECHWARRIOR 3;"));  // the catalog's series, else its section
    EXPECT(!shown.empty() && !has(shown, "...") && shown.find(' ') == (shown == "SET UP" || shown == "COMING SOON" ? 3u : std::string::npos) &&
           L[0] >= B[0] && L[0] + L[2] <= B[0] + B[2]);
    if (key == "mw1") EXPECT(shown == s.banner);
    const size_t hs = log.find("header status: ");  // BT-110b: a blocked card's tip is never the header's line
    EXPECT(hs != std::string::npos && !has(log.substr(hs, log.find('\n', hs) - hs), "Missing"));
    return height;
  };
  int shots = 0, tall = 0;
  for (const char* size : {"854x480", "1280x720", "1708x960"})
    for (const State& s : states) {
      std::vector<std::string> banners = {"mw1"};
      if (std::string(size) == "1280x720" && (s.name == std::string("none") || s.name == std::string("all")))
        banners = {"mw3", "pm", "mw1r", "mw1", "chi", "chr", "mcg"};
      for (const std::string& key : banners) {
        const int h = shoot(std::string(s.name) + "-" + size + "-" + key, s, size, key, live);
        EXPECT(h > 0);
        if (std::string(size) == "1280x720") tall = std::max(tall, h);
        ++shots;
      }
    }
  EXPECT(shots == 3 * 6 + 2 * 6);
  const int grown = shoot("long-1280x720-mw1", states[0], "1280x720", "mw1", dir + "/long.json");
  std::printf("  covers %d high, %d with the long name\n", tall, grown);
  EXPECT(grown > tall + 20);  // two lines more at least
}

TEST(sdl_program_launcher_keeps_the_appimage_from_its_games) {
  const char* const kRuntime[] = {"APPIMAGE", "APPDIR", "ARGV0", "OWD"};
  for (const bool own : {false, true}) {
    const std::string name = own ? "launcher_appimage_own" : "launcher_appimage", dir = std::string(MW3_TEST_TMP) + "/" + name;
    const std::string mount = own ? dir : dir + "-mount", path = std::getenv("PATH") ? std::getenv("PATH") : "/usr/bin:/bin";
    const LauncherRun r = run_launcher_with(name, "READY\nsleep 1", nullptr,
                                            {{"APPIMAGE", dir + "/BattleTech.AppImage"}, {"APPDIR", mount}, {"ARGV0", "BattleTech.AppImage"},
                                             {"OWD", "/home/someone"}, {"LD_LIBRARY_PATH", mount + "/usr/lib:/keep/lib"},
                                             {"PATH", mount + "/usr/bin:" + path}, {"XDG_DATA_DIRS", mount + "/usr/share"},
                                             {"TEST_ENV_DUMP", dir + "-env"}});
    std::error_code ec;
    std::vector<std::string> calls;
    for (const auto& e : std::filesystem::directory_iterator(std::filesystem::path(dir).parent_path(), ec))
      if (e.path().filename().string().rfind(name + "-env.", 0) == 0) {
        std::ifstream f(e.path());
        calls.emplace_back((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        std::filesystem::remove(e.path(), ec);
      }
    int status = 0, play = 0, clean = 0, kept = 0;
    for (const std::string& c : calls) {
      status += c.rfind("call: --status", 0) == 0, play += c.rfind("call: --status", 0) != 0 && c.rfind("call: --setup", 0) != 0;
      bool none = true, all = true;
      for (const char* v : kRuntime) {
        const bool there = c.find(std::string("\n") + v + "=") != std::string::npos;
        none = none && !there, all = all && there;
      }
      clean += none && c.find("\nLD_LIBRARY_PATH=/keep/lib\n") != std::string::npos && c.find(mount + "/usr/bin") == std::string::npos &&
               c.find("\nXDG_DATA_DIRS=") == std::string::npos && c.find("\nPATH=" + path + "\n") != std::string::npos;
      kept += all && c.find("\nLD_LIBRARY_PATH=" + mount + "/usr/lib:/keep/lib\n") != std::string::npos &&
              c.find("\nXDG_DATA_DIRS=" + mount + "/usr/share\n") != std::string::npos;
    }
    std::printf("%s: %zu calls (%d --status, %d starts): without the AppImage's %d, with them %d; logged %d\n", name.c_str(), calls.size(),
                status, play, clean, kept, has(r.log, "kept from the programs it starts (the AppImage's): "));
    EXPECT(r.exited && status >= 1 && play == 1);
    EXPECT(own ? kept == static_cast<int>(calls.size()) : clean == static_cast<int>(calls.size()));
    EXPECT(has(r.log, "kept from the programs it starts (the AppImage's): ") && has(r.log, "APPIMAGE") && has(r.log, "LD_LIBRARY_PATH"));
  }
}


// Every program the launcher starts is told so (RE_LAUNCHER, non-empty: re-kit's games then leave updates and
// the setup hint to the launcher; 2026-11-28, no launcher had set it), its --status as well as its start; and a game
// run from its own folder (not this AppImage's mount) gets no MW3_LAUNCHER_WATCHES at all: the games read the name
// alone, and the "" it was given turned their own crash box off while the launcher showed none.
TEST(sdl_program_launcher_tells_its_games_it_started_them) {
  const std::string name = "launcher_re_launcher", dir = std::string(MW3_TEST_TMP) + "/" + name;
  unsetenv("RE_LAUNCHER");  // the other is set, so the launcher has to take away that very name: games already installed know it
  const LauncherRun r = run_launcher_with(name, "READY\nsleep 1", nullptr, {{"TEST_ENV_DUMP", dir + "-env"}, {"MW3_LAUNCHER_WATCHES", "1"}});
  std::error_code ec;
  int calls = 0, told = 0, play = 0, watched = 0;
  for (const auto& e : std::filesystem::directory_iterator(std::filesystem::path(dir).parent_path(), ec))
    if (e.path().filename().string().rfind(name + "-env.", 0) == 0) {
      std::ifstream f(e.path());
      const std::string c((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
      std::filesystem::remove(e.path(), ec);
      const size_t at = c.find("\nRE_LAUNCHER=");
      ++calls, told += at != std::string::npos && c.size() > at + 14 && c[at + 14] != '\n';
      const bool starts = c.rfind("call: --status", 0) != 0 && c.rfind("call: --setup", 0) != 0;
      play += starts, watched += starts && c.find("\nMW3_LAUNCHER_WATCHES=") != std::string::npos;
    }
  std::printf("%d calls, %d told RE_LAUNCHER, %d starts, %d with MW3_LAUNCHER_WATCHES\n", calls, told, play, watched);
  EXPECT(r.exited && calls >= 2 && play == 1);
  EXPECT(told == calls);
  EXPECT(watched == 0);
}

TEST(sdl_program_launcher_starts_mw3_as_its_own_program) {
  // The first frame at once, then 3 s of play: the launcher stays open beside the game, then quits at its end.
  const LauncherRun r = run_launcher_with("launcher_game", "READY\nsleep 3");
  std::printf("launcher -> game: %zu arguments; the launcher ended %d after the game %d\n", r.args.size(), r.exited,
              !r.game_alive && r.game_finished);
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_game";
  // No copy passed (b6 piece 2, 2026-11-26): the game finds the one its status shows itself.
  EXPECT(r.args.size() == 8 && r.args[0] == "--write-dir" && r.args[1] == dir + "/wd" && r.args[2] == "--window" &&
         r.args[3] == "640x480" && r.args[4] == "--nosound" && r.args[5] == "--hidden" && r.args[6] == "--ready-file");
  EXPECT(r.exited && !r.game_alive && r.game_finished);
  EXPECT(has(r.log, "the game's first frame") && has(r.log, "the launcher stays open") && !has(r.log, "the launcher closes"));
  EXPECT(has(r.log, "MechWarrior 3 exited (0)"));
}


// Quit while a game runs (here the frames' end, 1 s in, the game 3 s): the game goes on. In an AppImage the
// launcher waits for it first: its end would unmount what the game is running from (docs/linux.md, Packaging).
TEST(sdl_program_launcher_waits_for_the_game_in_an_appimage) {
  const LauncherRun plain = run_launcher_with("launcher_game_quit", "READY\nsleep 3", nullptr, {{"MW3_LAUNCHER_FRAMES", "60"}});
  EXPECT(plain.exited && plain.game_alive && plain.game_finished && !has(plain.log, "MechWarrior 3 exited"));
  const LauncherRun r = run_launcher_with("launcher_game_image", "READY\nsleep 3", nullptr,
                                          {{"APPIMAGE", "/x.AppImage"}, {"MW3_LAUNCHER_FRAMES", "60"}});
  EXPECT(r.exited && !r.game_alive && r.game_finished);
  EXPECT(has(r.log, "the game's first frame") && has(r.log, "MechWarrior 3 exited (0)"));
}


TEST(sdl_program_launcher_stays_when_the_game_fails_or_is_slow) {
  // An error before any frame: the launcher up with its status line, until
  // the game's end (and, with --launcher-play, quits then).
  const LauncherRun bad = run_launcher_with("launcher_game_bad", "sleep 1\nDONE\nexit 3");
  std::printf("a failed start: the launcher saw the exit %d, stayed %d\n", has(bad.log, "MechWarrior 3 exited (3)"),
              !has(bad.log, "the launcher closes"));
  EXPECT(bad.exited && has(bad.log, "MechWarrior 3 exited (3)") && !has(bad.log, "the game's first frame"));
  // No frame within the wait (0.5 s here, 20 s in play): said, still
  // watching; the frame after it is the game's start all the same.
  const LauncherRun slow = run_launcher_with("launcher_game_slow", "sleep 2\nREADY\nsleep 2", "500");
  std::printf("a slow start: said %d, then the first frame seen %d, the game's end waited for %d\n",
              has(slow.log, "no first frame from the game after"), has(slow.log, "the launcher stays open"), !slow.game_alive);
  EXPECT(slow.exited && !slow.game_alive);
  EXPECT(has(slow.log, "no first frame from the game after") && has(slow.log, "the launcher stays open"));
  // A game that ends by starting itself again as a new process (Windows' restart, log_start.h's exit code), before
  // or after its first frame: the game goes on, the launcher stays without a word of an error, its panel no longer
  // following it (and --launcher-play quits, no game left to watch).
  const LauncherRun again = run_launcher_with("launcher_game_again", "sleep 1\nDONE\nexit " + std::to_string(sdlfe::kStartedAgainExit));
  std::printf("a game that started itself again: said %d, no error %d\n", has(again.log, "started itself again"),
              !has(again.log, "exited (93)"));
  EXPECT(again.exited && has(again.log, "MechWarrior 3 started itself again") && has(again.log, "no longer watched"));
  EXPECT(!has(again.log, "exited (93)") && !has(again.log, "closed with an error") && !has(again.log, "the launcher closes"));
  const LauncherRun later = run_launcher_with("launcher_game_again_later", "READY\nsleep 1\nDONE\nexit " + std::to_string(sdlfe::kStartedAgainExit));
  EXPECT(later.exited && has(later.log, "the launcher stays open") && has(later.log, "no longer watched"));
  EXPECT(!has(later.log, "closed with an error") && !has(later.log, "the launcher closes"));
}

// MechWarrior 3 failing before its first frame (2026-11-28, install matrix G4, as a kit game's: launcher item 3): the
// last line of this run's mw3.log on the status line and GAME FILES offered. A mw3.log older than the start is an
// earlier run's: not quoted ("see mw3.log"), the files offered all the same. Failing after its first frame: neither.
TEST(sdl_program_launcher_says_why_mw3_failed_at_its_start) {
  namespace fs = std::filesystem;
  const std::string base = std::string(MW3_TEST_TMP);
  const std::string say = "W=" + base + "/launcher_mw3_failed%d/wd; printf 'mw3 started\\nmw3: The game files in X are not MechWarrior 3 1.2 (zbd/mechlib.zbd is missing).\\n' > \"$W/mw3.log\"\n";
  char fresh_script[1024];
  std::snprintf(fresh_script, sizeof fresh_script, say.c_str(), 0);
  const LauncherRun fresh = run_launcher_with("launcher_mw3_failed0", std::string(fresh_script) + "DONE\nexit 1");
  const LauncherRun stale = run_launcher_with("launcher_mw3_failed1", "DONE\nexit 1", nullptr, {}, [](const std::string& d) {
    std::ofstream(d + "/wd/mw3.log") << "mw3: an earlier run's last line\n";
    std::error_code ec;
    fs::last_write_time(d + "/wd/mw3.log", fs::file_time_type::clock::now() - std::chrono::hours(1), ec);
  });
  char late_script[1024];
  std::snprintf(late_script, sizeof late_script, say.c_str(), 2);
  const LauncherRun late = run_launcher_with("launcher_mw3_failed2", "READY\nsleep 1\n" + std::string(late_script) + "DONE\nexit 1");
  for (const LauncherRun* r : {&fresh, &stale, &late}) {
    std::istringstream lines(r->log);
    for (std::string l; std::getline(lines, l);)
      if (has(l, "status line:") || has(l, "files offered")) std::printf("  %s\n", l.c_str());
  }
  EXPECT(fresh.exited && has(fresh.log, "status line: MechWarrior 3 stopped at its start: mw3: The game files in X are not MechWarrior 3 1.2 (zbd/mechlib.zbd is missing).\n"));
  EXPECT(has(fresh.log, "MechWarrior 3 failed ") && has(fresh.log, "its game files offered") && has(fresh.log, "screen find: FIND THE GAME"));
  EXPECT(stale.exited && has(stale.log, "status line: MechWarrior 3 closed with an error: see mw3.log.\n") && has(stale.log, "exited (1)"));
  EXPECT(!has(stale.log, "an earlier run's") && has(stale.log, "its game files offered"));
  EXPECT(late.exited && has(late.log, "the game's first frame") && !has(late.log, "status line:") && !has(late.log, "files offered"));
}



// A game with a newer release splits its card's button (2026-11-22: "the main button can be play, and there
// can be a divider on the end"): PLAY, then that game's UPDATE as the next button, its end. Pirate's Moon and MW1
// Remake installed older, their releases newer.
TEST(sdl_program_launcher_splits_play_with_its_update) {
  const auto lay = [](const std::string& d) {
    namespace fs = std::filesystem;
    for (const auto& [key, prog, tag] : {std::tuple<std::string, std::string, std::string>{"pm", "mw3pm", "pm-v1.2.3"},
                                        {"mw1", "mw1", "mw1-v1.0.7"}}) {
      fs::create_directories(d + "/games/" + key);
      std::ofstream(d + "/games/" + key + "/" + prog) << "#!/bin/sh\nexit 0\n";
      fs::permissions(d + "/games/" + key + "/" + prog, fs::perms::owner_all);
      std::ofstream(d + "/games/" + key + "/rebuild-game.txt") << "# x\ngame=" << key << "\ntag=" << tag << "\nfile=x\nsha256=x\nfrom=github\n";
    }
    fs::create_directories(d + "/api");
    fs::create_directories(d + "/wd/music");  // music there: no notes screen before the cards
    std::ofstream(d + "/wd/music/track02.wav") << "x";
    fs::create_directories(d + "/pmwd/install");  // Pirate's Moon's own game files (BT-209): without them its button is not PLAY
    std::ofstream(d + "/pmwd/install/Mech3.exe") << "x";
#if defined(__APPLE__)
    const std::string tail = "-mac.dmg";
#else
    const std::string tail = "-x86_64.AppImage";
#endif
    for (const auto& [repo, tag, stem] : {std::tuple<std::string, std::string, std::string>{"mech3-pm-re", "pm-v1.2.5", "PM-Rebuild-"},
                                         {"mech1-remake-re", "mw1-v1.0.9", "MW1-Remake-"}})
      std::ofstream(d + "/api/" + repo + ".json") << "[{\"tag_name\": \"" << tag << "\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", "
                                                  << "\"assets\": [{\"name\": \"" << stem << tag << tail << "\", \"size\": 1000, \"browser_download_url\": \"file://" << d
                                                  << "/x\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, \"browser_download_url\": \"file://" << d << "/s\"}]}]";
  };
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_split";
  const LauncherRun r = run_launcher_with("launcher_split", "exit 0", nullptr,
                                          {{"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_PM_WRITE_DIR", dir + "/pmwd"},
                                           {"MW3_LAUNCHER_FRAMES", "240"}},
                                          lay, false);
  const size_t at = r.log.rfind("screen main: ");
  const std::string line = at == std::string::npos ? std::string() : r.log.substr(at, r.log.find('\n', at) - at);
  std::printf("split: %s\n", line.c_str());
  // Since 2.5.0 only the game in the banner shows its buttons: each cover's own (logged as its card) says the split.
  auto card = [&](const std::string& name) {
    const size_t c = r.log.rfind("card " + name + ": ");
    return c == std::string::npos ? std::string() : r.log.substr(c, r.log.find('\n', c) - c);
  };
  std::printf("  %s\n  %s\n  %s\n", card("PIRATE'S MOON").c_str(), card("MECHWARRIOR 1").c_str(), card("MECHWARRIOR 3").c_str());
  EXPECT(card("PIRATE'S MOON") == "card PIRATE'S MOON: PLAY, UPDATE" && card("MECHWARRIOR 1") == "card MECHWARRIOR 1: PLAY, UPDATE");
  EXPECT(!card("MECHWARRIOR 3").empty() && !has(card("MECHWARRIOR 3"), "UPDATE"));  // beside this program: no update of its own
  EXPECT(line.find("MECHWARRIOR 3 UPDATE") == std::string::npos);
}

// RE_UPDATE_AVAILABLE (2026-11-29, re-kit's game_menu.h): a game the launcher installed is started with the
// full tag of the newer release this run found for it (its card's UPDATE), and nothing when it is up to date. One
// given to the launcher itself never reaches a game, MechWarrior 3 beside it (not its to update) included. Inception
// as the game (a kit game installed in the family folder), pressed once its check has answered.
TEST(sdl_program_launcher_tells_a_game_its_update) {
  namespace fs = std::filesystem;
#if defined(__APPLE__)
  const std::string tail = "-mac.dmg";
#else
  const std::string tail = "-x86_64.AppImage";
#endif
  struct Case {
    const char *name, *installed, *newest, *said, *want;
  };
  for (const Case& c : {Case{"newer", "chi-v0.1.0", "chi-v0.2.0", "Inception Rebuild 0.2.0 is out", "chi-v0.2.0"},
                        Case{"current", "chi-v0.2.0", "chi-v0.2.0", "Inception Rebuild 0.2.0 is the newest", ""}}) {
    const std::string name = std::string("launcher_update_env_") + c.name, d = std::string(MW3_TEST_TMP) + "/" + name;
    std::vector<std::thread> feeds;
    const LauncherRun r = run_launcher_with(
        name, "exit 0", nullptr,
        {{"MW3_GAMES_API", "file://" + d + "/api/{repo}.json"}, {"MW3_GAMES_DIR", d + "/games"}, {"MW3_USUAL_FOLDER", d + "/home"},
         {"MW3_LAUNCHER_FRAMES", "400"}, {"MW3_LAUNCHER_PRESS", "INCEPTION ORIGINAL"}, {"MW3_LAUNCHER_PRESS_WHEN", d + "/go"},
         {"RE_UPDATE_AVAILABLE", "v99.0.0"}, {"TEST_ENV_DUMP", d + "/mw3-env"}},
        [&](const std::string& dir) {
          fs::create_directories(dir + "/games/chi"), fs::create_directories(dir + "/api"), fs::create_directories(dir + "/wd/music");
          fs::create_directories(dir + "/home");
          std::ofstream(dir + "/wd/music/track02.wav") << "x";
          const std::string bin = dir + "/games/chi/chi";
          std::ofstream(bin) << "#!/bin/sh\nif [ \"$1\" = --status ]; then echo '{\"kit\": 1, \"game\": \"inception\", \"version\": \""
                             << std::string(c.installed).substr(5) << "\", \"files\": {\"state\": \"ready\", \"where\": \"" << dir
                             << "/games/chi\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'; exit 0; fi\nenv > \"" << dir << "/game-env\"\nexit 0\n";
          fs::permissions(bin, fs::perms::owner_all);
          std::ofstream(dir + "/games/chi/rebuild-game.txt") << "# x\ngame=chi\ntag=" << c.installed << "\nfile=x\nsha256=x\nfrom=github\n";
          for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-remake-re"}) std::ofstream(dir + "/api/" + repo + ".json") << "[]";
          std::ofstream(dir + "/api/inception-re.json")
              << "[{\"tag_name\": \"" << c.newest << "\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"CHI-Rebuild-"
              << c.newest << tail << "\", \"size\": 1000, \"browser_download_url\": \"file://" << dir << "/x\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, "
              << "\"browser_download_url\": \"file://" << dir << "/s\"}]}]";
          feeds.emplace_back([dir, c] {  // PLAY once the check has answered
            for (int i = 0; i < 400; ++i) {
              std::ifstream f(dir + "/launcher.log");
              const std::string log((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
              if (has(log, c.said)) break;
              std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            std::ofstream(dir + "/go") << "x";
          });
        },
        false);
    for (std::thread& th : feeds) th.join();
    std::ifstream f(d + "/game-env");
    const std::string env((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    const size_t at = env.find("\nRE_UPDATE_AVAILABLE=");
    const std::string got = at == std::string::npos ? "" : env.substr(at + 21, env.find('\n', at + 1) - at - 21);
    int mw3_calls = 0, mw3_told = 0;  // MechWarrior 3 beside it: its --status calls
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(d, ec))
      if (e.path().filename().string().rfind("mw3-env.", 0) == 0) {
        std::ifstream m(e.path());
        const std::string s((std::istreambuf_iterator<char>(m)), std::istreambuf_iterator<char>());
        ++mw3_calls, mw3_told += s.find("\nRE_UPDATE_AVAILABLE=") != std::string::npos;
      }
    std::printf("  %s: started %s, given \"%s\"; mw3 %d calls, %d given one\n", c.name, env.empty() ? "no" : "yes", got.c_str(), mw3_calls, mw3_told);
    if (got != c.want || env.empty())  // what it did, for the failure
      for (size_t s = 0, e; (e = r.log.find('\n', s)) != std::string::npos; s = e + 1)
        if (const std::string l = r.log.substr(s, e - s); l.find("chi") != std::string::npos || l.find("INCEPTION") != std::string::npos || l.find("press") != std::string::npos)
          std::printf("    | %s\n", l.c_str());
    EXPECT(r.exited && !env.empty());
    EXPECT(got == c.want);
    EXPECT(mw3_calls >= 1 && mw3_told == 0);
    EXPECT(has(r.log, "launcher: RE_UPDATE_AVAILABLE from whatever started it not passed on"));
    EXPECT(has(r.log, (std::string("RE_UPDATE_AVAILABLE=") + c.want + " for its start").c_str()) == (*c.want != 0));
  }
}

// CHECK FOR UPDATES on a launcher left open (2026-11-24): everything asked again in place. The launcher's and Pirate's
// Moon's lists have nothing new at the start, then (before the press) something: the start finds nothing, the button finds both, the panel gets its UPDATE, and the box offers the launcher or all of it. UPDATE ALL
// takes the games first (here a download that is not there: it stops, the launcher not touched).
TEST(sdl_program_launcher_rechecks_while_open) {
  namespace fs = std::filesystem;
  std::error_code ec;
#if defined(__APPLE__)
  const std::string tail = "-mac.dmg";
#else
  const std::string tail = "-x86_64.AppImage";
#endif
  auto rel = [&](const std::string& tag, const std::string& stem) {
    return "[{\"tag_name\": \"" + tag + "\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"" + stem + tail +
           "\", \"size\": 1000, \"browser_download_url\": \"file:///nowhere/x\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, \"browser_download_url\": \"file:///nowhere/s\"}]}]";
  };
  struct Case {
    const char* name;
    bool launcher, game, all;
  };
  for (const Case& c : {Case{"both", true, true, false}, Case{"all", true, true, true}, Case{"game", false, true, false}, Case{"none", false, false, false}}) {
    const std::string name = std::string("launcher_recheck_") + c.name, d = std::string(MW3_TEST_TMP) + "/" + name;
    std::vector<std::thread> feeds;
    std::vector<std::pair<std::string, std::string>> env = {{"MW3_GAMES_API", "file://" + d + "/api/{repo}.json"}, {"MW3_GAMES_DIR", d + "/games"},
                                                            {"MW3_UPDATE_API", "file://" + d + "/api/launcher.json"}, {"MW3_LAUNCHER_FRAMES", "400"}, {"MW3_LAUNCHER_FRAMES_HOLD", "checks"},
                                                            {"MW3_LAUNCHER_NAV", "next,prev,prev,press"}, {"MW3_LAUNCHER_NAV_LATE", d + "/go"}};
    if (c.all) env.push_back({"MW3_LAUNCHER_UPDATE_ALL", "1"});
    const LauncherRun r = run_launcher_with(
        name, "exit 0", nullptr, env,
        [&](const std::string& dir) {
          fs::create_directories(dir + "/games/pm"), fs::create_directories(dir + "/api"), fs::create_directories(dir + "/wd/music");
          std::ofstream(dir + "/wd/music/track02.wav") << "x";
          std::ofstream(dir + "/games/pm/mw3pm") << "#!/bin/sh\nexit 0\n";
          fs::permissions(dir + "/games/pm/mw3pm", fs::perms::owner_all);
          std::ofstream(dir + "/games/pm/rebuild-game.txt") << "# x\ngame=pm\ntag=pm-v1.2.3\nfile=x\nsha256=x\nfrom=github\n";
          std::ofstream(dir + "/games/rebuild-games.txt") << "# x\n";
          for (const char* repo : {"mech3-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re"}) std::ofstream(dir + "/api/" + repo + ".json") << "[]";
          std::ofstream(dir + "/api/mech3-pm-re.json") << rel("pm-v1.2.3", "PM-Rebuild-pm-v1.2.3");
          std::ofstream(dir + "/api/launcher.json") << rel("v0.0.1", "MW3-Rebuild-0.0.1");
          feeds.emplace_back([dir, c, rel] {  // once the start has had its answers: the new releases, then the press
            for (int i = 0; i < 400; ++i) {
              std::ifstream f(dir + "/launcher.log");
              const std::string log((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
              if (has(log, "MechWarrior 3: Pirate's Moon 1.2.3 is the newest") && has(log, "update check at the start: ")) break;
              std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            if (c.game) std::ofstream(dir + "/api/mech3-pm-re.json") << rel("pm-v1.2.5", "PM-Rebuild-pm-v1.2.5");
            if (c.launcher) std::ofstream(dir + "/api/launcher.json") << rel("v98.1.0", "MW3-Rebuild-98.1.0");
            std::ofstream(dir + "/go") << "x";
          });
        },
        false);
    for (std::thread& t : feeds) t.join();
    const size_t pressed = r.log.find("launcher: update check at the start");
    const std::string before = r.log.substr(0, std::min(pressed, r.log.size())), after = r.log.substr(std::min(pressed, r.log.size()));
    const size_t at = r.log.find("launcher: updates: ");
    std::printf("  %s: %s\n", c.name, at == std::string::npos ? "(nothing said)" : r.log.substr(at + 19, r.log.find('\n', at) - at - 19).c_str());
    EXPECT(r.exited && has(before, "launcher: ") && !has(before, "card PIRATE'S MOON: PLAY, UPDATE") && has(after, "CHECK FOR UPDATES, QUIT\n"));
    EXPECT(has(after, "card PIRATE'S MOON: PLAY, UPDATE\n") == c.game && has(after, "UPDATE AVAILABLE 98.1.0") == c.launcher);
    // Each found named on the status line, the launcher last; the button counts them (2026-11-30: UPDATE ALL (N)).
    EXPECT(has(after, c.launcher ? "launcher: updates: Ready to update: MechWarrior 3: Pirate's Moon 1.2.5, the BattleTech launcher 98.1.0.\n"
                                 : "launcher: updates: Ready to update: MechWarrior 3: Pirate's Moon 1.2.5.\n") == c.game);
    EXPECT(has(after, "launcher: updates: Ready to update: the BattleTech launcher 98.1.0.\n") == (c.launcher && !c.game));
    EXPECT(has(after, "launcher: updates: Everything is up to date.\n") == (!c.game && !c.launcher));
    const int n = (c.game ? 1 : 0) + (c.launcher ? 1 : 0);
    EXPECT(has(after, n ? ("UPDATE ALL (" + std::to_string(n) + "), QUIT\n").c_str() : "CHECK FOR UPDATES, QUIT\n"));
    EXPECT(has(after, "[x] ") == c.all && !has(after, "UPDATE ALL?") && !has(after, "NOT NOW"));  // nothing opens by itself
    EXPECT(!has(after, "screen work") && !has(r.log, "Downloaded and checked") && !has(after, "launcher: update: Could not"));
    if (c.all) {  // Pirate's Moon's download failed; after a failure the launcher waits for UPDATE LAUNCHER
      const size_t box = std::min(after.find("pressed UPDATE ALL (2)"), after.size());
      std::printf("    %s\n", after.substr(box, 900).c_str());
      EXPECT(has(after, "screen main: ") && has(after, ", UPDATE ALL (2), QUIT, [x] MechWarrior 3: Pirate's Moon, [x] BattleTech launcher, UPDATE ALL, CANCEL\n"));
      EXPECT(has(after, "update all: MechWarrior 3: Pirate's Moon 1.2.5: failed: ") && has(after, ", UPDATE LAUNCHER, CLOSE\n"));
      EXPECT(has(after, "; BattleTech launcher 98.1.0: not yet: it restarts\n") && !has(after, "BattleTech launcher 98.1.0: at work"));
      EXPECT(has(after, "job: Updates: game:pm 0.0 MB, launcher 0.0 MB (0.0 MB in all)") && has(after, "job: ended at "));  // one bar for them all
    }
    if (!check::failures) fs::remove_all(d, ec);
  }
}



// Copies installed without the launcher (2026-11-24, docs/launcher.md): Pirate's Moon's own record in its user folder
// links it at the start (a development build's never); its gear's page links another by hand, unlinks one (not
// linked again by itself) and uninstalls the launcher's copy, with its game files only when asked and only a folder
// our copying made (here the files are links to game/pm, which stays whole).
// INSTALL FROM A DOWNLOADED FILE's check (sdlfe::games::check_file, rekit's SHA-256 since b6): the file's sum, and
// the SHA256SUMS beside it matched, mismatched or missing.
TEST(sdl_games_check_file_reads_its_sums) {
  namespace fs = std::filesystem;
  using FC = sdlfe::games::FileCheck;
  const std::string dir = std::string(MW3_TEST_TMP) + "/games_check_file";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  const std::string file = dir + "/Game-x.zip", abc = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
  std::ofstream(file, std::ios::binary) << "abc";
  const FC none = sdlfe::games::check_file(file);
  EXPECT(none.kind == FC::kNoSums && none.sha256 == abc && none.words == "It can't be checked: put the SHA256SUMS file from the same release page beside it.");
  std::ofstream(dir + "/SHA256SUMS") << abc << "  Game-x.zip\n";
  const FC ok = sdlfe::games::check_file(file);
  EXPECT(ok.kind == FC::kMatches && ok.sha256 == abc);
  std::ofstream(dir + "/SHA256SUMS") << std::string(64, '0') << "  Game-x.zip\n";
  EXPECT(sdlfe::games::check_file(file).kind == FC::kMismatch);
  std::ofstream(dir + "/SHA256SUMS") << abc << "  Other.zip\n";
  EXPECT(sdlfe::games::check_file(file).kind == FC::kNoSums);
  if (!check::failures) fs::remove_all(dir, ec);
}


// The panels (2026-11-24, docs/launcher.md): a game whose repo has no release says COMING SOON (MW1's ORIGINAL
// here), one whose repo has one offers DOWNLOAD (Inception Remake, its own panel once it has a release), and a game
// on the setup kit's contract beside the launcher (Inception Rebuild, a stand-in) shows its --status; its PLAY starts
// it plain.
TEST(sdl_program_launcher_family_cards) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_families";
  const auto lay = [](const std::string& d) {
    fs::create_directories(d + "/api");
    fs::create_directories(d + "/games");
    fs::create_directories(d + "/wd/music");  // music there: no notes screen before the cards
    std::ofstream(d + "/wd/music/track02.wav") << "x";
#if defined(__APPLE__)
    const std::string tail = "-mac.dmg";
#else
    const std::string tail = "-x86_64.AppImage";
#endif
    for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re"}) std::ofstream(d + "/api/" + repo + ".json") << "[]";
    std::ofstream(d + "/api/inception-remake-re.json")
        << "[{\"tag_name\": \"chirm-v0.1.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": "
        << "\"CHI-Remake-chirm-v0.1.0" << tail << "\", \"size\": 1000, \"browser_download_url\": \"file://" << d << "/x\"}, "
        << "{\"name\": \"SHA256SUMS\", \"size\": 10, \"browser_download_url\": \"file://" << d << "/s\"}]}]";
    std::ofstream sh(d + "/chi");
    sh << "#!/bin/sh\nif [ \"$1\" = --status ]; then echo '{\"kit\": 1, \"game\": \"inception\", \"version\": \"0.1.0\", "
          "\"files\": {\"state\": \"ready\", \"where\": \"/games/chi\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'; exit 0; fi\n"
       << "printf '%s\\n' \"$#\" > \"" << d << "/chi-ran\"\nexit 0\n";
    sh.close();
    fs::permissions(d + "/chi", fs::perms::owner_all);
  };
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir + "/wd", ec);
  lay(dir);
  // Drawn once (its repos asked first): each game's line.
  setenv("MW3_GAMES_API", ("file://" + dir + "/api/{repo}.json").c_str(), 1), setenv("MW3_GAMES_DIR", (dir + "/games").c_str(), 1);
  setenv("MW3_CHI_BIN", (dir + "/chi").c_str(), 1);
  const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--launcher-shot", dir + "/main.bmp", "--launcher-screen", "main"}, dir + "/shot.log");
  for (const char* v : {"MW3_GAMES_API", "MW3_GAMES_DIR", "MW3_CHI_BIN"}) unsetenv(v);
  int status = 0;
  EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
  std::ifstream sf(dir + "/shot.log");
  const std::string shot((std::istreambuf_iterator<char>(sf)), std::istreambuf_iterator<char>());
  auto entry = [&](const std::string& name) {
    const size_t at = shot.find("entry " + name + ": ");
    return at == std::string::npos ? std::string() : shot.substr(at, shot.find('\n', at) - at);
  };
  std::printf("families:\n  %s\n  %s\n  %s\n", entry("MECHWARRIOR 1 ORIGINAL").c_str(), entry("INCEPTION ORIGINAL").c_str(),
              entry("INCEPTION REMAKE").c_str());
  EXPECT(entry("MECHWARRIOR 1 ORIGINAL") == "entry MECHWARRIOR 1 ORIGINAL: Coming soon");
  EXPECT(entry("INCEPTION ORIGINAL") == "entry INCEPTION ORIGINAL: Ready \xc2\xb7 0.1.0: /games/chi");
  EXPECT(entry("INCEPTION REMAKE").rfind("entry INCEPTION REMAKE: Not installed: DOWNLOAD gets 0.1.0", 0) == 0);
  EXPECT(has(shot, "games: chi: status ready"));
  EXPECT(has(shot, "INCEPTION ORIGINAL COVER, INCEPTION REMAKE COVER, LAUNCHER SETTINGS, CHECK FOR UPDATES"));  // the remake's cover, its release out
  // Run: Inception's PLAY starts the stand-in plain. By keys (2.5.0): to MW3's PLAY in the banner, past its gear and
  // the covers before Inception's, pressed (Inception in the banner, the focus on its PLAY), pressed again. (The remake's own panel comes when its repo answers, on a thread: the shot above checks it.)
  const LauncherRun r = run_launcher_with("launcher_families_run", "exit 0", nullptr,
                                          {{"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"},
                                           {"MW3_CHI_BIN", dir + "/chi"}, {"MW3_LAUNCHER_FRAMES", "240"},
                                           {"MW3_LAUNCHER_NAV", "next,next,next,next,next,next,next,press,press"}},  // MW3, its gear, 5 covers
                                          [&](const std::string& d) { fs::create_directories(d + "/wd/music"), std::ofstream(d + "/wd/music/track02.wav") << "x"; },
                                          false);
  std::ifstream ran(dir + "/chi-ran");
  std::string args;
  std::getline(ran, args);
  std::printf("  started %d with %s arguments\n", fs::exists(dir + "/chi-ran"), args.c_str());
  for (size_t at = 0; (at = r.log.find("focus ", at)) != std::string::npos; ++at) std::printf("  %s\n", r.log.substr(at, r.log.find('\n', at) - at).c_str());
  EXPECT(r.exited && has(r.log, "focus INCEPTION ORIGINAL COVER\n") && has(r.log, "focus INCEPTION ORIGINAL\n") &&
         has(r.log, "Inception Rebuild exited (0)"));
  EXPECT(args == "0");  // plain: its own setup opens when its game files are missing
}

// The games catalog fetched (b7, docs/launcher.md, The games catalog): a stand-in's catalog adds a game (its badge
// fetched beside it), flips Inception's remake to released and removes MechWarrior 1 Rebuild (not installed: gone)
// and Inception (installed: shown, and it still plays); an entry under another owner and one for a newer launcher
// left out. Then offline with that cache, and offline with none (the built-in catalog).
TEST(sdl_program_launcher_takes_a_fetched_catalog) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_catalog";
  std::error_code ec;
  fs::remove_all(dir, ec);
  for (const char* d : {"/api", "/games", "/cat/art", "/wd/music", "/wd2/music"}) fs::create_directories(dir + d, ec);
  for (const char* w : {"/wd", "/wd2"}) std::ofstream(dir + w + "/music/track02.wav") << "x";
#if defined(__APPLE__)
  const std::string tail = "-mac.dmg";
#else
  const std::string tail = "-x86_64.AppImage";
#endif
  for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re"}) std::ofstream(dir + "/api/" + repo + ".json") << "[]";
  std::ofstream(dir + "/api/battletech-re.json")
      << "[{\"tag_name\": \"btech-v0.1.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": "
      << "\"BT-btech-v0.1.0" << tail << "\", \"size\": 1000, \"browser_download_url\": \"file://" << dir << "/x\"}, "
      << "{\"name\": \"SHA256SUMS\", \"size\": 10, \"browser_download_url\": \"file://" << dir << "/s\"}]}]";
  fs::copy_file(std::string(MW3_ASSETS_FOR_TESTS) + "/../catalog/art/badge_mw3.png", dir + "/cat/art/badge_bt.png", ec);
  fs::copy_file(std::string(MW3_ASSETS_FOR_TESTS) + "/launcher/cover_mw3.png", dir + "/cat/art/cover_bt.png", ec);
  auto entry = [](const std::string& key, const std::string& family, int order, const std::string& state, const std::string& name,
                  const std::string& title, const std::string& button, const std::string& repo, const std::string& prefix,
                  const std::string& program, const std::string& stem, const std::string& badge, const std::string& min = "1.5.2") {
    return "{\"key\": \"" + key + "\", \"family\": \"" + family + "\", \"order\": " + std::to_string(order) + ", \"state\": \"" + state +
           "\", \"name\": \"" + name + "\", \"title\": \"" + title + "\", \"heading\": \"" + title + "\", \"button\": \"" + button +
           "\", \"description\": \"A line.\", \"repo\": \"" + repo + "\", \"tag_prefix\": \"" + prefix + "\", \"program\": \"" + program +
           "\", \"assets\": {\"windows\": \"" + stem + "-{tag}-win64.zip\", \"mac\": \"" + stem + "-{tag}-mac.dmg\", \"linux\": \"" + stem +
           "-{tag}-x86_64.AppImage\"}, \"badge\": \"" + badge + "\", \"min_launcher\": \"" + min + "\"}";
  };
  std::ofstream(dir + "/cat/games.json")
      << "{\"catalog\": 1, \"revision\": 2, \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": ["
      << entry("mw1r", "mw1", 3, "removed", "MechWarrior 1 Rebuild", "MECHWARRIOR 1: REVERSE ENGINEERED", "MECHWARRIOR 1 ORIGINAL", "mech1-re",
               "mw1r-v", "mw1r", "MW1-Rebuild", "badge_mw1o.png")
      << ", " << entry("chi", "inception", 5, "removed", "Inception Rebuild", "THE CRESCENT HAWK'S INCEPTION", "INCEPTION ORIGINAL",
                       "inception-re", "chi-v", "chi", "CHI-Rebuild", "badge_inception.png")
      << ", {\"panel_before_release\": false, " << entry("chirm", "inception", 6, "released", "Inception Remake", "INCEPTION REMAKE", "INCEPTION REMAKE",
                                                           "inception-remake-re", "chirm-v", "chirm", "CHI-Remake", "badge_inception.png").substr(1)
      << ", " << entry("btech", "bt", 7, "released", "BattleTech Rebuild", "BATTLETECH", "BATTLETECH", "battletech-re", "btech-v", "btech", "BT", "badge_bt.png")
      << ", " << entry("evil", "bt", 8, "released", "E", "E", "EVIL", "someoneelse/evil-re", "e-v", "e", "E", "badge_bt.png")
      << ", " << entry("future", "bt", 9, "released", "F", "F", "FUTURE", "future-re", "f-v", "f", "F", "badge_bt.png", "99.0.0") << "]}";
  {  // its badge and cover vouched for by the catalog (their sha256s): the cover fetched only then, the badge never (2.5.0)
    std::ifstream in(dir + "/cat/games.json");
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    const std::string at = "\"badge\": \"badge_bt.png\"";
    text.replace(text.find(at), at.size(), at + ", \"badge_sha256\": \"" + rekit::sha256_path_hex(dir + "/cat/art/badge_bt.png") + "\", \"cover\": \"cover_bt.png\", " +
                 "\"cover_sha256\": \"" + rekit::sha256_path_hex(dir + "/cat/art/cover_bt.png") + "\"");
    std::ofstream(dir + "/cat/games.json") << text;
  }
  {
    std::ofstream sh(dir + "/chi");
    sh << "#!/bin/sh\nif [ \"$1\" = --status ]; then echo '{\"kit\": 1, \"game\": \"inception\", \"version\": \"0.1.0\", "
          "\"files\": {\"state\": \"ready\", \"where\": \"/games/chi\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'; exit 0; fi\n"
       << "printf '%s\\n' \"$#\" > \"" << dir << "/chi-ran\"\nexit 0\n";
  }
  fs::permissions(dir + "/chi", fs::perms::owner_all);
  auto read = [](const std::string& f) {
    std::ifstream in(f);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  // The others' programs not taken from beside the launcher (a build folder may hold them).
  static const char* const kOthers[] = {"MW3_PM_BIN", "MW3_MW1_BIN", "MW3_MW1R_BIN", "MW3_CHIRM_BIN"};
  auto shot = [&](const std::string& wd, const std::string& url, const std::string& name) {
    setenv("MW3_GAMES_API", ("file://" + dir + "/api/{repo}.json").c_str(), 1), setenv("MW3_GAMES_DIR", (dir + "/games").c_str(), 1);
    setenv("MW3_CHI_BIN", (dir + "/chi").c_str(), 1), setenv("MW3_CATALOG_URL", url.c_str(), 1);
    for (const char* v : kOthers) setenv(v, "", 1);
    const pid_t pid = spawn_launcher({"--write-dir", wd, "--launcher-shot", dir + "/" + name + ".bmp", "--launcher-screen", "main"}, dir + "/" + name + ".log");
    for (const char* v : {"MW3_GAMES_API", "MW3_GAMES_DIR", "MW3_CHI_BIN", "MW3_CATALOG_URL"}) unsetenv(v);
    for (const char* v : kOthers) unsetenv(v);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    return read(dir + "/" + name + ".log");
  };
  auto line = [](const std::string& log, const std::string& head) {
    const size_t at = log.find(head);
    return at == std::string::npos ? std::string() : log.substr(at, log.find('\n', at) - at);
  };
  const std::string fetched = shot(dir + "/wd", "file://" + dir + "/cat/games.json", "fetched");
  std::printf("fetched catalog:\n  %s\n  %s\n  %s\n  %s\n", line(fetched, "catalog: revision").c_str(), line(fetched, "entry BATTLETECH").c_str(),
              line(fetched, "entry INCEPTION ORIGINAL").c_str(), line(fetched, "entry INCEPTION REMAKE").c_str());
  EXPECT(has(fetched, "catalog: revision 2 cached") && has(fetched, "catalog: revision 2, fetched (7 games)"));
  EXPECT(has(fetched, "left out: games (evil): its repo someoneelse/evil-re is not under telltaleatheist"));
  EXPECT(has(fetched, "left out: games (future): it needs launcher 99.0.0 or newer"));
  EXPECT(line(fetched, "entry BATTLETECH").rfind("entry BATTLETECH: Not installed: DOWNLOAD gets 0.1.0", 0) == 0);
  EXPECT(line(fetched, "entry INCEPTION REMAKE") == "entry INCEPTION REMAKE: Coming soon");  // released in the catalog, its repo has none yet
  EXPECT(line(fetched, "entry INCEPTION ORIGINAL") == "entry INCEPTION ORIGINAL: Ready \xc2\xb7 0.1.0: /games/chi");
  const std::string main_screen = line(fetched, "screen main: ");
  std::printf("  %s\n", main_screen.c_str());
  EXPECT(has(main_screen, "INCEPTION ORIGINAL COVER, INCEPTION REMAKE COVER, BATTLETECH COVER, LAUNCHER SETTINGS, CHECK FOR UPDATES"));
  EXPECT(!main_screen.empty() && !has(main_screen, "MECHWARRIOR 1 ORIGINAL"));  // removed, not installed: no panel
  EXPECT(fs::exists(dir + "/wd/catalog/games.json") && fs::exists(dir + "/wd/catalog/cover_bt.png") && !fs::exists(dir + "/wd/catalog/badge_bt.png"));
  EXPECT(!has(fetched, "not found\n"));  // its cover drawn from the cache, no badge asked for
  // Offline with that cache: the same.
  const std::string cached = shot(dir + "/wd", "file://" + dir + "/missing.json", "cached");
  EXPECT(has(cached, "missing.json: ") && has(cached, "catalog: revision 2, fetched (7 games)") && line(cached, "screen main: ") == main_screen);
  // Offline with none: the built-in one, as before.
  const std::string none = shot(dir + "/wd2", "file://" + dir + "/missing.json", "builtin");
  std::printf("  offline, no cache: %s\n", line(none, "catalog: the built-in").c_str());
  std::printf("  %s\n", line(none, "screen main: ").c_str());
  EXPECT(has(none, "catalog: the built-in one (revision 1)") && has(line(none, "screen main: "), "MECHWARRIOR 1 ORIGINAL COVER, MECHWARRIOR 1 COVER, INCEPTION ORIGINAL COVER, LAUNCHER SETTINGS, CHECK FOR UPDATES"));
  EXPECT(!has(none, "BATTLETECH") && !has(line(none, "screen main: "), "INCEPTION REMAKE"));  // coming_soon, no release: no panel
  // Inception, removed but installed, still plays: its PLAY, by keys (MW3's PLAY, its gear, the covers to Inception's,
  // pressed: Inception in the banner, its PLAY pressed).
  const LauncherRun r = run_launcher_with("launcher_catalog_run", "exit 0", nullptr,
                                          {{"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"},
                                           {"MW3_CHI_BIN", dir + "/chi"}, {"MW3_CATALOG_URL", "file://" + dir + "/cat/games.json"},
                                           {"MW3_LAUNCHER_FRAMES", "240"}, {"MW3_LAUNCHER_NAV", "next,next,next,next,next,next,press,press"}, {"MW3_PM_BIN", ""},
                                           {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHIRM_BIN", ""}},
                                          [&](const std::string& d) { fs::create_directories(d + "/wd/music"), std::ofstream(d + "/wd/music/track02.wav") << "x"; },
                                          false);
  std::printf("  removed, installed: started %d\n", static_cast<int>(fs::exists(dir + "/chi-ran")));
  for (size_t at = 0; (at = r.log.find("focus ", at)) != std::string::npos; ++at) std::printf("    %s\n", r.log.substr(at, r.log.find('\n', at) - at).c_str());
  EXPECT(r.exited && has(r.log, "catalog: revision 2, fetched (7 games)") && has(r.log, "focus INCEPTION ORIGINAL\n") && has(r.log, "Inception Rebuild exited (0)"));
  if (!check::failures) fs::remove_all(dir, ec);
}

// A kit game that serves its setup (its status says `"setup": 1`; re-kit's rekit/sdl/setup_serve.h) has its game
// files found and copied in on the launcher's own screens; its own setup window never opens. A stand-in answers.
TEST(sdl_program_launcher_sets_a_kit_game_up) {
  namespace fs = std::filesystem;
  std::error_code ec;
  auto stand_in = [](const std::string& root, const char* found, const char* look, const char* key = "chi", const char* id = "inception") {
    std::error_code err;
    fs::remove_all(root, err);
    fs::create_directories(root + "/api"), fs::create_directories(root + "/games");
    for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re"})
      std::ofstream(root + "/api/" + repo + ".json") << "[]";
    std::ofstream sh(root + "/" + key);
    sh << "#!/bin/sh\nR='" << root << "'\necho \"$*\" >> \"$R/asked\"\n"
       << "case \"$1 $2\" in\n"
          "'--status ') NOTE=; if [ -f \"$R/done\" ]; then ST=ready; elif [ -f \"$R/searched\" ]; then ST=ready; NOTE='found by the search, not set up yet'; else ST=missing; fi\n"
          "  echo '{\"kit\": 1, \"game\": \"" << id << "\", \"version\": \"0.2.0\", \"files\": {\"state\": \"'$ST'\"}, \"first_run\": "
          "{\"pending\": []}, \"needs\": [], \"note\": \"'\"$NOTE\"'\", \"setup\": 1}';;\n"
          "'--setup --describe') echo '{\"done\": true, \"ok\": true, \"title\": \"T\", \"pick_words\": \"a download\", \"find_sub\": "
          "\"A download (.zip)\", \"find_words\": \"Show us your own copy.\"}';;\n"
          "'--setup --search') echo '{\"done\": true, \"ok\": true" << found << "}';;\n"
          "'--setup --look') echo 'a log line'; echo '{\"done\": false, \"at\": 500000, \"stage\": \"Looking\", \"message\": \"\"}'\n"
          "  echo '{\"done\": true, " << look << "}';;\n"
          "'--setup --install') echo '{\"done\": false, \"at\": 250000, \"stage\": \"Copying\", \"message\": \"x\"}'; : > \"$R/done\"\n"
          "  echo '{\"done\": true, \"ok\": true, \"where\": \"/user/install\", \"summary\": \"Inception is set up.\"}';;\n"
          "*) echo \"plain $#\" >> \"$R/started\";;\nesac\nexit 0\n";
    sh.close();
    fs::permissions(root + "/" + key, fs::perms::owner_all);
  };
  auto run = [](const std::string& root, const char* name, const std::string& nav, std::vector<std::pair<std::string, std::string>> more) {
    std::vector<std::pair<std::string, std::string>> env{{"MW3_GAMES_API", "file://" + root + "/api/{repo}.json"}, {"MW3_GAMES_DIR", root + "/games"},
                                                         {"MW3_LAUNCHER_FRAMES", "400"}, {"MW3_LAUNCHER_NAV", nav}};
    if (!std::filesystem::exists(root + "/games/chi")) env.push_back({"MW3_CHI_BIN", root + "/chi"});  // else the launcher's own copy
    for (auto& e : more) env.push_back(e);
    return run_launcher_with(name, "exit 0", nullptr, env, [](const std::string& d) {
      fs::create_directories(d + "/wd/music"), std::ofstream(d + "/wd/music/track02.wav") << "x";
    }, false);
  };
  auto read = [](const std::string& f) {
    std::ifstream in(f);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  const std::string found = ", \"path\": \"/copy/CHI.zip\"", look = "\"ok\": true, \"words\": \"A download of Inception.\", \"into\": \"/user/install\"";
  // PLAY, FIND THE GAME (the first button): its search's find on the plate, INSTALL, then the game, plain.
  const std::string a = std::string(MW3_TEST_TMP) + "/launcher_kit_a";
  stand_in(a, found.c_str(), look.c_str());
  const LauncherRun r = run(a, "launcher_kit_a_run", "next,next,next,next,next,next,next,press,press,next,press", {{"MW3_LAUNCHER_GO", "1"}});
  const std::string asked = read(a + "/asked"), started = read(a + "/started");
  std::printf("kit setup: asked %d lines, started \"%s\"\n", static_cast<int>(std::count(asked.begin(), asked.end(), '\n')), started.c_str());
  EXPECT(r.exited && has(r.log, "screen find: FIND THE GAME, PICK A FILE, PICK A FOLDER, BACK") && has(r.log, "found plate: CHI.zip (A download of Inception.)"));
  EXPECT(has(r.log, "game files into /user/install") && has(r.log, "work: INSTALLING INCEPTION REBUILD") && has(r.log, "Inception is set up."));
  EXPECT(asked.find("--setup --search\n--setup --look /copy/CHI.zip\n--setup --install /copy/CHI.zip\n--status\n") != std::string::npos);
  EXPECT(started == "plain 0\n");
  // Nothing found: the picker, whose file goes to the game as it is (no folder taken for it); CHANGE FOLDER's folder asked for.
  const std::string b = std::string(MW3_TEST_TMP) + "/launcher_kit_b", to = b + "/drive";
  stand_in(b, "", look.c_str());
  fs::create_directories(to);
  std::ofstream(b + "/BTECH.EXE") << "x";
  const LauncherRun p = run(b, "launcher_kit_b_run", "next,next,next,next,next,next,next,press,press,next,press",
                            {{"MW3_LAUNCHER_GO", "1"}, {"MW3_LAUNCHER_PICKER", "path:" + b + "/BTECH.EXE"}, {"MW3_LAUNCHER_FILES_TO", to}});
  const std::string asked_b = read(b + "/asked");
  EXPECT(p.exited && has(p.log, "picker asked for") && has(asked_b, ("--setup --look " + b + "/BTECH.EXE\n").c_str()));
  EXPECT(has(asked_b, ("--setup --install " + b + "/BTECH.EXE --folder " + to + "\n").c_str()));  // empty: the game's as it is
  // Refused: why on the find screen; nothing installed or started.
  const std::string c = std::string(MW3_TEST_TMP) + "/launcher_kit_c";
  stand_in(c, found.c_str(), "\"ok\": false, \"summary\": \"No copy of it there.\"");
  const LauncherRun n = run(c, "launcher_kit_c_run", "next,next,next,next,next,next,next,press,press,next,press", {{"MW3_LAUNCHER_GO", "1"}});
  EXPECT(n.exited && has(n.log, "No copy of it there.") && !has(read(c + "/asked"), "--install") && read(c + "/started").empty());
  // Its files in already (2026-11-24): the gear's GAME FILES opens a picker, never the search, which finds the copy in
  // use and goes home; the pick, a .zip, is copied in. The same .zip given to LINK A COPY is game files too.
  const std::string in_use = ", \"path\": \"/user/install\"";
  std::string gone[2];
  int which = 0;
  // On the page the keys go down it (BT-117): the tabs, then 0: GAME FILES (a copy beside: no rebuild buttons); 1: the
  // rebuild row's LOCATE.
  for (const char* nav : {"next,next,next,next,next,next,next,press,next,press,next,next,press,next,press", "next,next,next,next,next,next,next,press,next,press,next,next,press"}) {
    const std::string e = gone[which] = std::string(MW3_TEST_TMP) + "/launcher_kit_ready" + std::to_string(which);
    stand_in(e, in_use.c_str(), look.c_str());
    std::ofstream(e + "/done") << "x";
    std::ofstream(e + "/CHI.zip") << "x";
    if (which == 1) {  // installed by the launcher: the rebuild row's LOCATE is there
      fs::create_directories(e + "/games/chi");
      fs::rename(e + "/chi", e + "/games/chi/chi");
      std::ofstream(e + "/games/chi/rebuild-game.txt") << "# x\ngame=chi\ntag=chi-v1.0.0\nfile=x\nsha256=x\nfrom=github\n";
      std::ofstream(e + "/games/rebuild-games.txt") << "# x\n";
    }
    const LauncherRun g = run(e, ("launcher_kit_ready_run" + std::to_string(which)).c_str(), nav,
                              {{"MW3_LAUNCHER_GO", "1"}, {"MW3_LAUNCHER_PICKER", "path:" + e + "/CHI.zip"}});
    const std::string asked_e = read(e + "/asked");
    EXPECT(g.exited && has(g.log, which ? "screen game: SETTINGS, WHAT'S NEW, LOCATE THE REBUILD, UNINSTALL, GAME FILES, BACK\n" : "screen game: SETTINGS, WHAT'S NEW, GAME FILES, BACK\n") && has(g.log, "screen find: PICK A FILE, PICK A FOLDER, BACK\n"));
    EXPECT(has(g.log, "the file picker asked for") && !has(asked_e, "--search") && has(asked_e, ("--setup --install " + e + "/CHI.zip\n").c_str()));
    EXPECT(has(g.log, "Inception is set up."));
    ++which;
  }
  // Found by its own search, not set up (2026-11-25): MechWarrior 1 Rebuild says ready with that note, and PLAY goes
  // through the launcher's screens all the same; set up after, it starts.
  const std::string s = std::string(MW3_TEST_TMP) + "/launcher_kit_searched";
  stand_in(s, found.c_str(), look.c_str(), "mw1r", "mech1");
  std::ofstream(s + "/searched") << "x";
  const LauncherRun q = run(s, "launcher_kit_searched_run", "next,next,next,next,next,press,press,next,press", {{"MW3_LAUNCHER_GO", "1"}, {"MW3_CHI_BIN", ""}, {"MW3_MW1R_BIN", s + "/mw1r"}});
  const std::string asked_s = read(s + "/asked"), started_s = read(s + "/started");
  std::printf("kit setup, found by its search: started \"%s\"\n%s", started_s.c_str(), asked_s.c_str());
  EXPECT(q.exited && has(q.log, "Game files found, not set up yet") && has(q.log, "screen find: FIND THE GAME, PICK A FILE, PICK A FOLDER, BACK"));
  EXPECT(has(q.log, "work: INSTALLING MECHWARRIOR 1 REBUILD") && has(asked_s, "--setup --install /copy/CHI.zip\n--status\n") && started_s == "plain 0\n");
  // A program is a game's own by its --status: Inception's is not MechWarrior 1 Rebuild's, whatever mw3.cfg says.
  const std::string w = std::string(MW3_TEST_TMP) + "/launcher_kit_wrong";
  stand_in(w, found.c_str(), look.c_str());
  for (const char* game : {"mw1r", "chi"}) {
    const LauncherRun l = run_launcher_with("launcher_kit_wrong_run", "exit 0", nullptr,
                                            {{"MW3_GAMES_API", "file://" + w + "/api/{repo}.json"}, {"MW3_GAMES_DIR", w + "/games"}, {"MW3_LAUNCHER_FRAMES", "60"}},
                                            [&](const std::string& d) {
                                              fs::create_directories(d + "/wd/music"), std::ofstream(d + "/wd/music/track02.wav") << "x";
                                              std::ofstream(d + "/wd/mw3.cfg") << "link_" << game << "=" << w << "/chi\n";
                                            }, false);
    const bool refused = has(l.log, ("the linked " + w + "/chi is gone or not this game's now").c_str());
    std::printf("kit setup: Inception linked as %s: refused %d\n", game, refused);
    EXPECT(l.exited && refused == !std::strcmp(game, "mw1r"));
  }
  for (const std::string& d : {a, b, c, gone[0], gone[1], s, w})
    if (!check::failures) fs::remove_all(d, ec);
}

// A kit game whose status cannot be read is never started as if ready (2026-11-28, launcher item 2: Revenge 1.0.2 was
// started while its status read "',' or '}' expected at 218"). The stand-in's status cut short after first_run, as
// that one came: always (PLAY asks again, then offers its setup on the launcher's screens, nothing started), and only
// at the start (PLAY's ask reads it, and the game starts).
TEST(sdl_program_launcher_never_plays_an_unread_status) {
  namespace fs = std::filesystem;
  std::error_code ec;
  auto stand_in = [](const std::string& root) {
    std::error_code err;
    fs::remove_all(root, err);
    fs::create_directories(root + "/api"), fs::create_directories(root + "/games");
    for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
      std::ofstream(root + "/api/" + repo + ".json") << "[]";
    std::ofstream sh(root + "/chi");
    sh << "#!/bin/sh\nR='" << root << "'\necho \"$*\" >> \"$R/asked\"\n"
       << "case \"$1 $2\" in\n"
          "'--status ') S='{\"kit\": 1, \"game\": \"inception\", \"version\": \"0.2.0\", \"files\": {\"state\": \"ready\"}, \"first_run\": {\"pending\": []}'\n"
          "  if [ -f \"$R/cut\" ]; then printf '%s, \"needs\": [], \"se' \"$S\"; [ -f \"$R/once\" ] && rm -f \"$R/cut\"\n"
          "  else echo \"$S, \\\"needs\\\": [], \\\"note\\\": \\\"\\\", \\\"setup\\\": 1}\"; fi;;\n"
          "'--setup --describe') echo '{\"done\": true, \"ok\": true, \"title\": \"T\", \"pick_words\": \"a download\", \"find_sub\": "
          "\"A download (.zip)\", \"find_words\": \"Show us your own copy.\"}';;\n"
          "'--setup --search') echo '{\"done\": true, \"ok\": true}';;\n"
          "*) echo \"plain $#\" >> \"$R/started\";;\nesac\nexit 0\n";
    sh.close();
    fs::permissions(root + "/chi", fs::perms::owner_all);
  };
  auto read = [](const std::string& f) {
    std::ifstream in(f);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  std::string dirs[2];
  for (int once = 0; once < 2; ++once) {
    const std::string root = dirs[once] = std::string(MW3_TEST_TMP) + "/launcher_unread" + std::to_string(once);
    stand_in(root);
    std::ofstream(root + "/cut") << "x";
    if (once) std::ofstream(root + "/once") << "x";
    const LauncherRun r = run_launcher_with(("launcher_unread_run" + std::to_string(once)).c_str(), "exit 0", nullptr,
                                            {{"MW3_GAMES_API", "file://" + root + "/api/{repo}.json"}, {"MW3_GAMES_DIR", root + "/games"},
                                             {"MW3_CHI_BIN", root + "/chi"}, {"MW3_LAUNCHER_FRAMES", "400"}, {"MW3_LAUNCHER_NAV", "next,next,next,next,next,next,next,press,press"}},
                                            [](const std::string& d) { fs::create_directories(d + "/wd/music"), std::ofstream(d + "/wd/music/track02.wav") << "x"; },
                                            false);
    const std::string started = read(root + "/started"), asked = read(root + "/asked");
    std::printf("unread status (%s): started \"%s\", asked %d times\n", once ? "at the start only" : "always", started.c_str(),
                static_cast<int>(std::count(asked.begin(), asked.end(), '\n')));
    EXPECT(r.exited && has(r.log, "games: chi: status no answer (its status could not be read"));
    EXPECT(has(r.log, "games: chi: status asked on its own thread"));  // PLAY asked again
    if (once) {
      EXPECT(has(r.log, "games: chi: status ready") && started == "plain 0\n");
    } else {
      EXPECT(started.empty() && has(r.log, "games: chi: its status could not be read again"));
      EXPECT(has(r.log, "screen find: FIND THE GAME, PICK A FILE, PICK A FOLDER, BACK"));  // its setup offered instead
    }
  }
  for (const std::string& d : dirs)
    if (!check::failures) fs::remove_all(d, ec);
}

// A kit game that fails at its start (2026-11-28, launcher item 3: the status line said only "closed with an error (1):
// see its log"). Its output goes to a file of the launcher's; failing, its last line is on the status line and its game
// files are offered, its last lines in the launcher's log. One that closes well: "closed.", nothing offered.
TEST(sdl_program_launcher_says_why_a_game_failed_at_its_start) {
  namespace fs = std::filesystem;
  std::error_code ec;
  std::string dirs[2];
  for (int fails = 0; fails < 2; ++fails) {
    const std::string root = dirs[fails] = std::string(MW3_TEST_TMP) + "/launcher_failed" + std::to_string(fails);
    fs::remove_all(root, ec);
    fs::create_directories(root + "/api"), fs::create_directories(root + "/games");
    for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
      std::ofstream(root + "/api/" + repo + ".json") << "[]";
    std::ofstream sh(root + "/chi");
    sh << "#!/bin/sh\ncase \"$1 $2\" in\n"
          "'--status ') echo '{\"kit\": 1, \"game\": \"inception\", \"version\": \"0.2.0\", \"files\": {\"state\": \"ready\"}, "
          "\"first_run\": {\"pending\": []}, \"needs\": [], \"note\": \"\", \"setup\": 1}';;\n"
          "'--setup --describe') echo '{\"done\": true, \"ok\": true, \"title\": \"T\", \"pick_words\": \"a download\", \"find_sub\": "
          "\"A download (.zip)\", \"find_words\": \"Show us your own copy.\"}';;\n"
          "*) echo 'chi 0.2.0 starting'; echo 'chi: loading the game files'\n"
       << (fails ? "  echo 'chi: cannot open INCEPT.DAT: no such file' >&2; exit 1;;\n" : "  echo 'chi: goodbye'; exit 0;;\n")
       << "esac\nexit 0\n";
    sh.close();
    fs::permissions(root + "/chi", fs::perms::owner_all);
    const LauncherRun r = run_launcher_with(("launcher_failed_run" + std::to_string(fails)).c_str(), "exit 0", nullptr,
                                            {{"MW3_GAMES_API", "file://" + root + "/api/{repo}.json"}, {"MW3_GAMES_DIR", root + "/games"},
                                             {"MW3_CHI_BIN", root + "/chi"}, {"MW3_LAUNCHER_FRAMES", "400"}, {"MW3_LAUNCHER_NAV", "next,next,next,next,next,next,next,press,press"}},
                                            [](const std::string& d) { fs::create_directories(d + "/wd/music"), std::ofstream(d + "/wd/music/track02.wav") << "x"; },
                                            false);
    std::printf("failed at its start (%s): exited %d\n", fails ? "fails" : "closes well", r.exited);
    std::istringstream lines(r.log);
    for (std::string l; std::getline(lines, l);)
      if (has(l, "Inception Rebuild")) std::printf("  %s\n", l.c_str());
    EXPECT(r.exited && has(r.log, "Inception Rebuild started, its output to ") && has(r.log, "/wd/chi-output.log") && !fs::exists(root + "/chi-output.log", ec));
    EXPECT(has(r.log, "  | chi 0.2.0 starting") && has(r.log, "  | chi: loading the game files"));  // its last lines, ours
    if (fails) {
      EXPECT(has(r.log, "  | chi: cannot open INCEPT.DAT: no such file"));  // its stderr too
      EXPECT(has(r.log, "Inception Rebuild stopped at its start: chi: cannot open INCEPT.DAT: no such file\n"));
      EXPECT(has(r.log, "its game files offered") && has(r.log, "screen find: PICK A FILE, PICK A FOLDER, BACK"));
    } else {
      EXPECT(has(r.log, "  | chi: goodbye") && !has(r.log, "status line:") && !has(r.log, "its game files offered"));
      EXPECT(!has(r.log, "screen find:"));
    }
  }
  for (const std::string& d : dirs)
    if (!check::failures) fs::remove_all(d, ec);
}

// A linked game removed outside the launcher while it is open (2026-11-28, install matrix G5: Add/Remove, its folder
// deleted). The stand-in deletes itself after its second status answer; PLAY then looks for it again instead of
// starting a program no longer there: not installed now, said, nothing started.
TEST(sdl_program_launcher_sees_a_game_removed_while_open) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string root = std::string(MW3_TEST_TMP) + "/launcher_removed";
  fs::remove_all(root, ec);
  fs::create_directories(root + "/api"), fs::create_directories(root + "/games"), fs::create_directories(root + "/copy");
  for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
    std::ofstream(root + "/api/" + repo + ".json") << "[]";
  std::ofstream sh(root + "/copy/chi");
  sh << "#!/bin/sh\nR='" << root << "'\necho \"$*\" >> \"$R/asked\"\n"
     << "case \"$1 $2\" in\n"
        "'--status ') echo '{\"kit\": 1, \"game\": \"inception\", \"version\": \"0.2.0\", \"files\": {\"state\": \"ready\"}, "
        "\"first_run\": {\"pending\": []}, \"needs\": [], \"note\": \"\", \"setup\": 1}'\n"
        "  [ \"$(grep -c -- --status \"$R/asked\")\" -ge 2 ] && rm -f \"$R/copy/chi\";;\n"
        "*) echo started >> \"$R/started\";;\nesac\nexit 0\n";
  sh.close();
  fs::permissions(root + "/copy/chi", fs::perms::owner_all);
  const LauncherRun r = run_launcher_with("launcher_removed_run", "exit 0", nullptr,
                                          {{"MW3_GAMES_API", "file://" + root + "/api/{repo}.json"}, {"MW3_GAMES_DIR", root + "/games"},
                                           {"MW3_LAUNCHER_FRAMES", "400"}, {"MW3_LAUNCHER_NAV_LATE", "1"}, {"MW3_LAUNCHER_NAV", "next,next,next,next,next,next,next,press,press"}},
                                          [&root](const std::string& d) {
                                            fs::create_directories(d + "/wd/music"), std::ofstream(d + "/wd/music/track02.wav") << "x";
                                            std::ofstream(d + "/wd/mw3.cfg") << "link_chi=" << root << "/copy/chi\n";
                                          },
                                          false);
  std::ifstream af(root + "/asked");
  const std::string asked((std::istreambuf_iterator<char>(af)), std::istreambuf_iterator<char>());
  std::printf("removed while open: linked %d, gone %d, asked %d times, started %d\n", has(r.log, "games: chi: linked 0.2.0"),
              has(r.log, "is gone (removed outside the launcher)"), static_cast<int>(std::count(asked.begin(), asked.end(), '\n')),
              fs::exists(root + "/started", ec));
  EXPECT(r.exited && has(r.log, "games: chi: linked") && !fs::exists(root + "/copy/chi", ec));
  EXPECT(has(r.log, ("games: chi: " + root + "/copy/chi is gone (removed outside the launcher): looked for again").c_str()));
  EXPECT(has(r.log, "games: chi: not installed") && !fs::exists(root + "/started", ec) && !has(r.log, "Inception Rebuild started"));
  if (!check::failures) fs::remove_all(root, ec);
}

// A game uninstalled from its page (2026-11-28, from a playtest): MechWarrior 3 installed by the launcher, its page's
// UNINSTALL. The page then says it is not installed and offers its DOWNLOAD; GAME FILES shows the files still there,
// its LOCATE dim: that asked a program no longer here ("MechWarrior 3 is not installed here.").
TEST(sdl_program_launcher_page_after_an_uninstall) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_uninstalled";
#if defined(__APPLE__)
  const std::string tail = "-mac.dmg";
#else
  const std::string tail = "-x86_64.AppImage";
#endif
  const auto lay = [&](const std::string& d) {
    fs::create_directories(d + "/games/mw3"), fs::create_directories(d + "/api"), fs::create_directories(d + "/wd/music");
    std::ofstream(d + "/wd/music/track02.wav") << "x";
    std::ofstream(d + "/games/mw3/mw3") << "#!/bin/sh\n" << kAsksAsMw3 << "exit 0\n" << kVersionLine;
    fs::permissions(d + "/games/mw3/mw3", fs::perms::owner_all);
    std::ofstream(d + "/games/mw3/rebuild-game.txt") << "# x\ngame=mw3\ntag=v1.8.1\nfile=x\nsha256=x\nfrom=github\n";
    std::ofstream(d + "/games/rebuild-games.txt") << "# x\n";
    for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
      std::ofstream(d + "/api/" + repo + ".json") << "[]";
    std::ofstream(d + "/api/mech3-re.json") << "[{\"tag_name\": \"v1.8.2\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", "
                                             << "\"assets\": [{\"name\": \"MW3-alone-v1.8.2" << tail << "\", \"size\": 1000, \"browser_download_url\": \"file://" << d
                                             << "/x\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, \"browser_download_url\": \"file://" << d << "/s\"}]}]";
    fs::create_directories(d + "/wd/install");  // its game files, kept by the uninstall
    std::ofstream(d + "/wd/mw3.cfg") << "install=" << d << "/wd/install\n";
  };
  // Its card's gear (after PLAY and UPDATE), the page's UNINSTALL (after the tabs and LOCATE), the confirm's UNINSTALL.
  const LauncherRun r = run_launcher_with("launcher_uninstalled", "exit 0", nullptr,
                                          {{"MW3_GAME_BIN", ""}, {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"},
                                           {"MW3_LAUNCHER_FRAMES", "400"}, {"MW3_LAUNCHER_NAV_LATE", "1"},
                                           {"MW3_LAUNCHER_NAV", "next,next,next,press,next,next,next,press,next,press"}},
                                          lay, false);
  const size_t gone = r.log.find("MechWarrior 3 was uninstalled.");
  const size_t after = r.log.find("screen game: ", gone == std::string::npos ? r.log.size() : gone);
  const std::string page = after == std::string::npos ? std::string() : r.log.substr(after, r.log.find('\n', after) - after);
  std::printf("uninstalled: %s\n", page.c_str());
  EXPECT(r.exited && has(r.log, "screen game: SETTINGS, WHAT'S NEW, LOCATE THE REBUILD, UNINSTALL, GAME FILES, BACK\n"));
  EXPECT(page == "screen game: SETTINGS, WHAT'S NEW, LOCATE THE REBUILD, DOWNLOAD, GAME FILES, BACK");
  EXPECT(has(r.log.substr(after == std::string::npos ? r.log.size() : after), " | LOCATE (dim)\n"));  // no program to ask
  EXPECT(!has(r.log, "is not installed here"));
  std::error_code ec;
  if (!check::failures) fs::remove_all(dir, ec);
}

// BT-193: UNINSTALL AND REMOVE GAME FILES with the player's own files among the original's. "listed": the question names
// a few of them and counts the rest; only what the list names goes, and theirs are in "kept files". "no list": nothing
// says which are the game's, so the button isn't there and the files stay.
TEST(sdl_program_launcher_uninstall_keeps_what_the_player_put_in_the_game_files) {
  namespace fs = std::filesystem;
  std::error_code ec;
  auto read = [](const fs::path& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  const std::vector<std::string> mine = {"DATA/patch.dll", "mods/big/map.dat", "scores.txt", "zz notes.txt"};
  for (const bool listed : {true, false}) {
    const std::string name = listed ? "launcher_uninstall_listed" : "launcher_uninstall_no_list";
    const std::string dir = std::string(MW3_TEST_TMP) + "/" + name;
    const auto lay = [&](const std::string& d) {
      for (const char* n : {"/games/mw3", "/api", "/wd/music", "/wd/install/DATA", "/wd/install/mods/big"}) fs::create_directories(d + n);
      std::ofstream(d + "/wd/music/track02.wav") << "x";
      std::ofstream(d + "/games/mw3/mw3") << "#!/bin/sh\n" << kAsksAsMw3 << "exit 0\n" << kVersionLine;
      fs::permissions(d + "/games/mw3/mw3", fs::perms::owner_all);
      std::ofstream(d + "/games/mw3/rebuild-game.txt") << "# x\ngame=mw3\ntag=v1.8.1\nfile=x\nsha256=x\nfrom=github\n";
      std::ofstream(d + "/games/rebuild-games.txt") << "# x\n";
      for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
        std::ofstream(d + "/api/" + repo + ".json") << "[]";
      for (const char* f : {"Mech3.exe", "DATA/map.zbd", "mw3-install.txt"}) std::ofstream(d + "/wd/install/" + f) << "the game's " << f;
      std::string why;
      if (listed) EXPECT(rekit::write_manifest(d + "/wd/install", {}, nullptr, &why));
      for (const std::string& f : mine) std::ofstream(d + "/wd/install/" + f) << "mine: " << f;
      std::ofstream(d + "/wd/mw3.cfg") << "install=" << d << "/wd/install\n";
    };
    const LauncherRun r = run_launcher_with(name, "exit 0", nullptr,
                                            {{"MW3_GAME_BIN", ""}, {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"},
                                             {"MW3_LAUNCHER_FRAMES", "400"}, {"MW3_LAUNCHER_PRESS", "MECHWARRIOR 3 SETTINGS"},
                                             {"MW3_LAUNCHER_PRESS_THEN", listed ? "UNINSTALL|UNINSTALL AND REMOVE GAME FILES" : "UNINSTALL|UNINSTALL"}},
                                            lay, false);
    const fs::path in = fs::path(dir) / "wd" / "install", kept = fs::path(dir) / "wd" / "kept files" / "install";
    for (size_t at = 0; (at = r.log.find("screen game: ", at)) != std::string::npos; ++at) std::printf("  %s\n", r.log.substr(at, r.log.find('\n', at) - at).c_str());
    EXPECT(r.exited && !fs::exists(fs::path(dir) / "games/mw3/mw3", ec));
    bool whole = true;
    for (const std::string& f : mine) whole = whole && read((listed ? kept : in) / f) == "mine: " + f;
    EXPECT(whole);
    if (listed) {
      EXPECT(has(r.log, "Not the game's, to \"kept files\": DATA/patch.dll, mods/big/map.dat and 2 more"));
      EXPECT(has(r.log, "MechWarrior 3 was uninstalled, with its game files.") && has(r.log, "Files that weren't the game's are in "));
      EXPECT(!fs::exists(in, ec) && !fs::exists(kept / "Mech3.exe", ec) && !fs::exists(fs::path(dir) / "wd/.install.removing", ec));
    } else {
      EXPECT(!has(r.log, "UNINSTALL AND REMOVE GAME FILES") && read(in / "DATA/map.zbd") == "the game's DATA/map.zbd");
    }
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// BT-99: UNINSTALL on the launcher's copy of a game whose status says "uninstall": 1 asks the game (`--uninstall`,
// nothing more: its saves kept), then finds the program gone; a game that refuses keeps its copy, its words shown, and
// the launcher removes nothing itself (no fallback).
TEST(sdl_program_launcher_asks_its_own_copy_to_uninstall_itself) {
  namespace fs = std::filesystem;
  std::error_code ec;
#if defined(__APPLE__)
  const std::string tail = "-mac.dmg";
#else
  const std::string tail = "-x86_64.AppImage";
#endif
  std::string serving = kAsksAsMw3;
  serving.replace(serving.find("\\\"play\\\": 1}"), 12, "\\\"play\\\": 1, \\\"uninstall\\\": 1}");  // inside the echo's quotes
  for (const bool refuses : {false, true}) {
    const std::string name = refuses ? "launcher_uninstall_refused" : "launcher_uninstall_asked", dir = std::string(MW3_TEST_TMP) + "/" + name;
    const auto lay = [&](const std::string& d) {
      fs::create_directories(d + "/games/mw3"), fs::create_directories(d + "/api"), fs::create_directories(d + "/wd/music");
      std::ofstream(d + "/wd/music/track02.wav") << "x";
      std::ofstream(d + "/games/mw3/mw3") << "#!/bin/sh\nif [ \"$1\" = --uninstall ]; then echo \"$*\" > '" << d << "/uargs'\n"
                                          << (refuses ? "  echo '{\"done\": true, \"ok\": false, \"why\": \"The game kept itself.\"}'; exit 2\n"
                                                      : "  rm -f '" + d + "/games/mw3/rebuild-game.txt' \"$0\"; echo '{\"done\": true, \"ok\": true}'; exit 0\n")
                                          << "fi\n" << serving << "exit 0\n" << kVersionLine;
      fs::permissions(d + "/games/mw3/mw3", fs::perms::owner_all);
      std::ofstream(d + "/games/mw3/rebuild-game.txt") << "# x\ngame=mw3\ntag=v1.8.1\nfile=x\nsha256=x\nfrom=github\n";
      std::ofstream(d + "/games/rebuild-games.txt") << "# x\n";
      for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
        std::ofstream(d + "/api/" + repo + ".json") << "[]";
      std::ofstream(d + "/api/mech3-re.json") << "[{\"tag_name\": \"v1.8.2\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", "
                                               << "\"assets\": [{\"name\": \"MW3-alone-v1.8.2" << tail << "\", \"size\": 1000, \"browser_download_url\": \"file://" << d
                                               << "/x\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, \"browser_download_url\": \"file://" << d << "/s\"}]}]";
      fs::create_directories(d + "/wd/install");
      std::ofstream(d + "/wd/mw3.cfg") << "install=" << d << "/wd/install\n";
    };
    const LauncherRun r = run_launcher_with(name.c_str(), "exit 0", nullptr,
                                            {{"MW3_GAME_BIN", ""}, {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"},
                                             {"MW3_LAUNCHER_FRAMES", "400"}, {"MW3_LAUNCHER_NAV_LATE", "1"},
                                             {"MW3_LAUNCHER_NAV", "next,next,next,press,next,next,next,press,next,press"}},
                                            lay, false);
    std::ifstream uf(dir + "/uargs");
    const std::string uargs((std::istreambuf_iterator<char>(uf)), std::istreambuf_iterator<char>());
    std::printf("uninstall, %s: asked \"%s\"\n", refuses ? "refused" : "asked", uargs.substr(0, uargs.find('\n')).c_str());
    for (const char* what : {"removes itself", "--uninstall", "uninstalled", "Nothing was removed", "kept itself"})
      for (size_t a = 0; (a = r.log.find(what, a)) != std::string::npos; ++a) std::printf("    %s\n", r.log.substr(a, r.log.find('\n', a) - a).c_str());
    EXPECT(r.exited && uargs == "--uninstall --write-dir " + dir + "/wd\n");  // no --remove-saves
    EXPECT(has(r.log, "games: mw3: the launcher's copy removes itself (its status serves --uninstall)"));
    if (refuses) {
      EXPECT(has(r.log, "Nothing was removed: The game kept itself.") && !has(r.log, "MechWarrior 3 was uninstalled."));
      EXPECT(fs::exists(dir + "/games/mw3/mw3", ec) && fs::exists(dir + "/games/mw3/rebuild-game.txt", ec));  // nothing removed by the launcher
    } else {
      EXPECT(has(r.log, "MechWarrior 3 removed itself") && has(r.log, "MechWarrior 3 was uninstalled."));
      EXPECT(!fs::exists(dir + "/games/mw3/mw3", ec) && fs::exists(dir + "/wd/install", ec));
    }
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// A status the launcher could not have is never an older program (mech1-remake-re #2, 2026-11-26: Remake 1.1.3 was
// told it was older than launcher 1.7.0). MECHWARRIOR 1 pressed with the Remake's stand-in: one without our version
// beside the launcher (never run), one too slow for the ask (MW3_STATUS_SECONDS), one slow only the first time (PLAY's
// ask answers and the press goes on), an AppImage linked (asked though its version is packed away), and one that
// serves no setup (the older message, still).
TEST(sdl_program_launcher_says_an_unknown_status_is_not_older) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string root = std::string(MW3_TEST_TMP) + "/launcher_unknown";
  fs::remove_all(root, ec);
  for (const char* d : {"/api", "/games", "/inst/mw3", "/inst/pm"}) fs::create_directories(root + d, ec);
  for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re"})
    std::ofstream(root + "/api/" + repo + ".json") << "[]";
  auto program = [&](const std::string& name, const std::string& game, const std::string& files, const std::string& before,
                     const char* setup, bool tagged) {
    std::ofstream sh(root + "/" + name);
    sh << "#!/bin/sh\ncase \"$1\" in --status) " << before << "echo '{\"kit\": 1, \"game\": \"" << game
       << "\", \"version\": \"v0.0.0-test\", \"files\": " << files << ", \"first_run\": {\"pending\": []}, \"needs\": [], \"setup\": "
       << setup << ", \"play\": 1}';;\n--setup) echo '{\"done\": true, \"ok\": true, \"title\": \"T\", \"pick_words\": \"x\", "
       << "\"find_sub\": \"x\", \"find_words\": \"x\"}';;\nesac\nexit 0\n";
    if (tagged) sh << "# MW3-PROGRAM" << "-VERSION:" << (game == "mech1-remake" ? "mw1-v1.1.3" : "v0.0.0-test") << '\0' << "\n";
    sh.close();
    fs::permissions(root + "/" + name, fs::perms::owner_all, ec);
  };
  const std::string missing = "{\"state\": \"missing\"}";
  program("mw3", "mech3", "{\"state\": \"ready\", \"where\": \"" + root + "/inst/mw3\", \"data\": \"1.2\"}", "", "1", true);
  program("mw3pm", "mech3-pm", "{\"state\": \"ready\", \"where\": \"" + root + "/inst/pm\", \"data\": \"1.0\"}", "", "1", true);
  program("untagged", "mech1-remake", missing, "", "1", false);
  program("slow", "mech1-remake", missing, "sleep 4; ", "1", true);
  program("once", "mech1-remake", missing, "[ -f \"$0.asked\" ] || { : > \"$0.asked\"; sleep 4; }; ", "1", true);
  program("mw1.AppImage", "mech1-remake", missing, "", "1", false);
  program("old", "mech1-remake", missing, "", "0", true);
  const std::string mw3_files = "{\"state\": \"ready\", \"where\": \"" + root + "/inst/mw3\", \"data\": \"1.2\"}";
  program("mw3_once", "mech3", mw3_files, "[ -f \"$0.asked\" ] || { : > \"$0.asked\"; sleep 4; }; ", "1", true);
  program("mw3_untagged", "mech3", mw3_files, "", "1", false);
  // MECHWARRIOR 1 pressed (--launcher-mw1), or MECHWARRIOR 3 (`mw3` given: --launcher-play, no Remake)
  auto run = [&](const char* name, const std::string& mw1, const std::string& link, const std::string& mw3 = "") {
    const std::string dir = root + "/run_" + name;  // beside the stand-ins, not in their names
    fs::create_directories(dir + "/wd", ec);
    if (!link.empty()) std::ofstream(dir + "/wd/mw3.cfg") << "link_mw1=" << link << "\n";
    const std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + root + "/api/{repo}.json"}, {"MW3_GAMES_DIR", root + "/games"},
        {"MW3_GAME_BIN", mw3.empty() ? root + "/mw3" : mw3},
        {"MW3_PM_BIN", root + "/mw3pm"}, {"MW3_PM_WRITE_DIR", dir + "/pmwd"}, {"MW3_MW1_BIN", mw1}, {"MW3_NO_IMPORT", "1"},
        {"MW3_LAUNCHER_FRAMES", "300"}, {"MW3_STATUS_SECONDS", "2"}};
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden",
                                      mw3.empty() ? "--launcher-mw1" : "--launcher-play"}, dir + "/launcher.log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    int status = 0;
    const bool exited = waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    std::ifstream f(dir + "/launcher.log");
    const std::string log((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    const bool older = has(log, "older than the launcher") || has(log, "cannot be given its MechWarrior");
    std::printf("unknown status, %s: exited %d, checking %d, did not answer %d, its screens %d, older %d\n", name, exited,
                has(log, "Checking MechWarrior"), has(log, "did not answer the launcher"),
                has(log, "its game files, on the launcher's screens"), older);
    if (!exited) std::printf("its log's end:\n%s\n", log.substr(log.size() > 1500 ? log.size() - 1500 : 0).c_str());
    EXPECT(exited);
    return log;
  };
  for (const char* name : {"untagged", "slow"}) {  // asked again at PLAY, and still none: said, never "older"
    const std::string log = run(name, root + "/" + name, "");
    EXPECT(has(log, "Checking MechWarrior 1 Remake..."));
    EXPECT(has(log, "MechWarrior 1 Remake did not answer the launcher (see mw3launcher.log)."));
    EXPECT(!has(log, "older than the launcher") && !has(log, "cannot be given its MechWarrior"));
    EXPECT(has(log, std::strcmp(name, "slow") ? "carries no version of ours" : "no answer in 2 s"));
  }
  {  // none at the start, PLAY's ask answers: the press goes on to its setup's screens
    const std::string log = run("once", root + "/once", "");
    EXPECT(has(log, "no answer in 2 s") && has(log, "Checking MechWarrior 1 Remake..."));
    EXPECT(has(log, "games: mw1: its game files, on the launcher's screens"));
    EXPECT(!has(log, "did not answer the launcher") && !has(log, "older than the launcher"));
  }
  {  // a linked AppImage: no version readable in its file, asked because its status said it is the Remake
    const std::string log = run("appimage", "", root + "/mw1.AppImage");
    EXPECT(has(log, ("games: mw1: linked v0.0.0-test at " + root + "/mw1.AppImage").c_str()));
    EXPECT(has(log, "games: mw1: status missing") && has(log, "games: mw1: its game files, on the launcher's screens"));
    EXPECT(!has(log, "Checking MechWarrior 1 Remake...") && !has(log, "older than the launcher"));
  }
  {  // one that answers without a served setup is older: its update offered or said, as before
    const std::string log = run("old", root + "/old", "");
    EXPECT(has(log, "games: mw1: status missing") && has(log, "cannot be given its MechWarrior (1989)"));
    EXPECT(!has(log, "Checking MechWarrior 1 Remake..."));
  }
  {  // MechWarrior 3's start ask gave none: asked once more on its own thread, then found, and PLAY starts it
    const std::string log = run("mw3_once", "", "", root + "/mw3_once");
    EXPECT(has(log, "games: mw3: status no answer (no answer in 2 s: stopped)") && has(log, "games: mw3: status ready"));
    EXPECT(has(log, ("Found MechWarrior 3 1.2 at " + root + "/inst/mw3.").c_str()) && has(log, "MechWarrior 3 exited (0)"));
    EXPECT(!has(log, "older than the launcher") && !has(log, "did not answer the launcher"));
    EXPECT(!has(log, "Checking MechWarrior 3..."));  // known before PLAY: the retry's, not PLAY's own ask
  }
  {  // MechWarrior 3's PLAY with its status unknown: asked again, and still none said (older_game's callers)
    const std::string log = run("mw3_untagged", "", "", root + "/mw3_untagged");
    EXPECT(has(log, "Checking MechWarrior 3...") && has(log, "MechWarrior 3 did not answer the launcher (see mw3launcher.log)."));
    EXPECT(!has(log, "older than the launcher") && !has(log, "does not set up its game files here"));
  }
  if (!check::failures) fs::remove_all(root, ec);
}

// A game installed here keeps its catalog entry when a later fetched catalog drops it (2026-11-26; DEPLOY.md: entries
// are set to removed, never deleted, but a deletion by mistake must not take an installed game's panel away). Catalog
// revision 2 adds BattleTech (fetched only), installed in the games folder; revision 3 leaves it out: its panel stays
// and plays, from <cache>/kept/btech.json. Once it is not installed any more, its kept entry is forgotten.
// In an older launcher's games/<key>, and in today's <family>/<Game> (BT-176: looked for in the first alone, it was gone).
static void keeps_an_installed_games_entry(const std::string& name, const std::string& folder) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_kept_" + name, game = "/games/" + folder;
  fs::remove_all(dir, ec);
  for (const std::string& d : {std::string("/api"), game, std::string("/wd/music")}) fs::create_directories(dir + d, ec);
  if (folder != "btech") std::ofstream(dir + game + "/" + rekit::kGameFolderMark) << "game=btech\n";
  std::ofstream(dir + "/wd/music/track02.wav") << "x";
  for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "battletech-re"})
    std::ofstream(dir + "/api/" + repo + ".json") << "[]";
  std::ofstream(dir + "/v2.json")
      << "{\"catalog\": 1, \"revision\": 2, \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": "
         "\"btech\", \"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"BattleTech Rebuild\", \"title\": \"BATTLETECH\", "
         "\"heading\": \"BATTLETECH\", \"button\": \"BATTLETECH\", \"description\": \"A line.\", \"repo\": \"battletech-re\", \"tag_prefix\": "
         "\"btech-v\", \"program\": \"btech\", \"assets\": {\"windows\": \"BT-{tag}-win64.zip\", \"mac\": \"BT-{tag}-mac.dmg\", \"linux\": "
         "\"BT-{tag}-x86_64.AppImage\"}, \"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}]}";
  std::ofstream(dir + "/v3.json") << "{\"catalog\": 1, \"revision\": 3, \"families\": [], \"games\": []}";
  std::ofstream(dir + game + "/rebuild-game.txt") << "game=btech\ntag=btech-v0.1.0\nfrom=github\n";
  {
    std::ofstream sh(dir + game + "/btech");
    sh << "#!/bin/sh\nif [ \"$1\" = --status ]; then echo '{\"kit\": 1, \"game\": \"btech\", \"version\": \"0.1.0\", \"files\": {\"state\": "
          "\"ready\", \"where\": \"/games/btech\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'; exit 0; fi\n"
       << "sleep 6\n: > \"" << dir << "/btech-ran\"\nexit 0\n";  // outlives the 240 frames (4 s): FRAMES_HOLD=running waits
  }
  fs::permissions(dir + game + "/btech", fs::perms::owner_all, ec);
  auto run = [&](const char* name, const char* catalog, const std::string& nav) {
    const std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/" + catalog},
        {"MW3_LAUNCHER_FRAMES", "240"}, {"MW3_LAUNCHER_NAV", nav}, {"MW3_NO_IMPORT", "1"}, {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""},
        {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}, {"MW3_LAUNCHER_FRAMES_HOLD", "running"}};  // the game's end read: not quit before it
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/" + name + ".log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    std::ifstream f(dir + "/" + std::string(name) + ".log");
    const std::string log((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    const size_t at = log.find("screen main: ");
    std::printf("kept entry, %s: %s\n", name, at == std::string::npos ? "no main screen" : log.substr(at, log.find('\n', at) - at).c_str());
    for (const char* what : {"catalog: ", "focus ", "BattleTech Rebuild "})
      for (size_t a = 0; (a = log.find(what, a)) != std::string::npos; ++a)
        std::printf("    %s\n", log.substr(a, log.find('\n', a) - a).c_str());
    return log;
  };
  const std::string kept = dir + "/wd/catalog/kept/btech.json";
  const std::string a = run("v2", "v2.json", "");  // installed under revision 2: its entry copied beside the cache
  EXPECT(has(a, "catalog: revision 2, fetched") && has(a, "catalog: btech's entry kept beside the cache") && fs::exists(kept, ec));
  EXPECT(has(a, "entry BATTLETECH: "));
  // Left out under revision 3: kept, and its PLAY starts it (its cover the sixth stop, MW3's PLAY grayed; pressed, then
  // its PLAY in the banner).
  const std::string b = run("v3", "v3.json", "next,next,next,next,next,next,press,press");
  EXPECT(has(b, "catalog: revision 3 cached") && has(b, "catalog: btech kept: installed here"));
  EXPECT(has(b, "entry BATTLETECH: ") && has(b, "focus BATTLETECH COVER\n") && has(b, "focus BATTLETECH\n") && has(b, "BattleTech Rebuild exited (0)") &&
         fs::exists(dir + "/btech-ran", ec));
  fs::remove(dir + game + "/rebuild-game.txt", ec);  // uninstalled: forgotten, no panel
  const std::string c = run("gone", "v3.json", "");
  EXPECT(has(c, "catalog: btech forgotten") && !has(c, "entry BATTLETECH") && !fs::exists(kept, ec));
  if (!check::failures) fs::remove_all(dir, ec);
}
TEST(sdl_program_launcher_keeps_an_installed_games_entry) {
  keeps_an_installed_games_entry("older", "btech");
  keeps_an_installed_games_entry("today", "BattleTech Rebuild");
}

// BT-230: a dropped game's kept entry is as good as the signature kept with it. Signed: the game updates as before.
// Without one (an earlier launcher kept the text alone), or with the entry changed since: it is shown, plays and
// uninstalls, but its releases aren't asked, nor those of the repo a changed entry names. Listed again: signed again.
TEST(sdl_program_launcher_fetches_nothing_for_an_unsigned_kept_entry) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_kept_unsigned", folder = dir + "/games/BattleTech Rebuild", kept = dir + "/wd/catalog/kept/btech.json";
  fs::remove_all(dir, ec);
  for (const std::string& d : {dir + "/api", folder, dir + "/wd/music"}) fs::create_directories(d, ec);
  std::ofstream(dir + "/wd/music/track02.wav") << "x";
  for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re"}) std::ofstream(dir + "/api/" + repo + ".json") << "[]";
  const auto release = [&](const std::string& repo, const std::string& tag) {
    std::string files;
    for (const char* tail : {"-win64.zip", "-mac.dmg", "-x86_64.AppImage"}) files += (files.empty() ? "" : ", ") + ("{\"name\": \"BT-" + tag + tail + "\", \"size\": 5, \"browser_download_url\": \"file://" + dir + "/x\"}");
    std::ofstream(dir + "/api/" + repo + ".json") << "[{\"tag_name\": \"" << tag << "\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [" << files << "]}]";
  };
  release("battletech-re", "btech-v0.2.0"), release("changed-re", "btech-v0.3.0");
  const auto names = [&](const char* file, int revision) {
    std::ofstream(dir + "/" + file)
        << "{\"catalog\": 1, \"revision\": " << revision << ", \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": "
           "\"btech\", \"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"BattleTech Rebuild\", \"title\": \"BATTLETECH\", "
           "\"heading\": \"BATTLETECH\", \"button\": \"BATTLETECH\", \"description\": \"A line.\", \"repo\": \"battletech-re\", \"tag_prefix\": "
           "\"btech-v\", \"program\": \"btech\", \"assets\": {\"windows\": \"BT-{tag}-win64.zip\", \"mac\": \"BT-{tag}-mac.dmg\", \"linux\": "
           "\"BT-{tag}-x86_64.AppImage\"}, \"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}]}";
  };
  names("v2.json", 2), names("v4.json", 4);
  std::ofstream(dir + "/v3.json") << "{\"catalog\": 1, \"revision\": 3, \"families\": [], \"games\": []}";
  std::ofstream(dir + "/v5.json") << "{\"catalog\": 1, \"revision\": 5, \"families\": [], \"games\": []}";
  std::ofstream(folder + "/" + rekit::kGameFolderMark) << "game=btech\n";
  std::ofstream(folder + "/rebuild-game.txt") << "game=btech\ntag=btech-v0.1.0\nfrom=github\n";
  std::ofstream(folder + "/btech") << "#!/bin/sh\nif [ \"$1\" = --status ]; then echo '{\"kit\": 1, \"game\": \"btech\", \"version\": \"0.1.0\", \"files\": {\"state\": "
                                      "\"ready\", \"where\": \"/games/btech\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'; exit 0; fi\n: > \""
                                   << dir << "/ran\"\n";
  fs::permissions(folder + "/btech", fs::perms::owner_all, ec);
  const auto run = [&](const char* name, const char* catalog, const char* press = "", const char* then = "") {
    const std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/" + catalog},
        {"MW3_LAUNCHER_FRAMES", "200"}, {"MW3_LAUNCHER_PRESS", press}, {"MW3_LAUNCHER_PRESS_THEN", then}, {"MW3_NO_IMPORT", "1"}, {"MW3_PM_BIN", ""},
        {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}, {"MW3_LAUNCHER_FRAMES_HOLD", "running"}};
    for (const auto& [k, v] : env)
      if (!v.empty() || k.find("PRESS") == std::string::npos) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/" + name + ".log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    std::ifstream f(dir + "/" + name + ".log");
    const std::string log((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    for (const char* what : {"catalog: btech", "games: btech", "rebuild: BATTLETECH", "BattleTech Rebuild "})
      for (size_t a = 0; (a = log.find(what, a)) != std::string::npos; ++a) std::printf("    %s: %s\n", name, log.substr(a, log.find('\n', a) - a).c_str());
    return log;
  };
  const auto text = [](const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  };
  const std::string out = "games: btech: BattleTech Rebuild 0.2.0 is out", asked = "games: btech at ";
  EXPECT(has(run("v2", "v2.json"), out.c_str()) && fs::exists(kept, ec) && !text(kept + ".sig").empty());
  const std::string signed_run = run("dropped", "v3.json");
  EXPECT(has(signed_run, "catalog: btech kept: installed here\n") && has(signed_run, out.c_str()) && has(signed_run, asked.c_str()));
  EXPECT(!has(signed_run, "nothing is downloaded or updated from it"));

  const std::string whole = text(kept), sig = text(kept + ".sig");
  fs::remove(kept + ".sig", ec);  // as an earlier launcher left it
  const std::string old = run("unsigned", "v3.json", "BATTLETECH");
  EXPECT(has(old, "catalog: btech kept: saved without a signature: it plays and uninstalls, and nothing is downloaded or updated from it"));
  EXPECT(has(old, "entry BATTLETECH: ") && fs::remove(dir + "/ran", ec) && !has(old, " is out") && !has(old, asked.c_str()) && !has(old, "BATTLETECH UPDATE"));

  std::string changed = whole;
  changed.replace(changed.find("battletech-re"), 13, "changed-re");
  std::ofstream(kept, std::ios::binary) << changed;
  std::ofstream(kept + ".sig", std::ios::binary) << sig;
  const std::string bad = run("changed", "v3.json", "BATTLETECH SETTINGS");
  EXPECT(has(bad, "catalog: btech kept: its signature does not check against the launcher's keys: it plays"));
  EXPECT(has(bad, "entry BATTLETECH: ") && !has(bad, " is out") && !has(bad, asked.c_str()));
  EXPECT(has(bad, "Version 0.1.0. No updates: it is no longer in the games list."));

  EXPECT(has(run("again", "v4.json"), out.c_str()) && text(kept).find("battletech-re") != std::string::npos && !text(kept + ".sig").empty());
  EXPECT(has(run("dropped_again", "v5.json"), out.c_str()));

  fs::remove(kept + ".sig", ec);
  const std::string gone = run("uninstalled", "v5.json", "BATTLETECH SETTINGS", "UNINSTALL|UNINSTALL");
  EXPECT(has(gone, "rebuild: BATTLETECH | Not installed. It is no longer in the games list. |") && has(gone, "BattleTech Rebuild was uninstalled.") && !fs::exists(folder + "/btech", ec));
  EXPECT(has(run("forgotten", "v5.json"), "catalog: btech forgotten") && !fs::exists(kept, ec) && !fs::exists(kept + ".sig", ec));
  if (!check::failures) fs::remove_all(dir, ec);
}

// BT-176: a game past the family's first ones, and one of those (Inception), found by the record it keeps in its own
// folder, <family's settings>/<its catalog name>, and linked.
TEST(sdl_program_launcher_reads_every_games_own_record) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_records";
  fs::remove_all(dir, ec);
  for (const char* d : {"/api", "/games", "/wd", "/bin", "/tmp", "/usual/MechWarrior 3", "/usual/Game X", "/usual/Inception Rebuild"}) fs::create_directories(dir + d, ec);
  for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "btx-re"})
    std::ofstream(dir + "/api/" + repo + ".json") << "[]";
  std::ofstream(dir + "/catalog.json")
      << "{\"catalog\": 1, \"revision\": 4, \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btx\", "
         "\"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"Game X\", \"title\": \"GAME X\", \"heading\": \"H\", \"button\": \"GAME X\", "
         "\"description\": \"A line.\", \"repo\": \"btx-re\", \"tag_prefix\": \"btx-v\", \"program\": \"btx\", \"assets\": {\"windows\": \"{tag}-test.zip\", "
         "\"mac\": \"{tag}-test.zip\", \"linux\": \"{tag}-test.zip\"}, \"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}]}";
  for (const auto& [key, tag, folder] : {std::tuple<std::string, std::string, std::string>{"btx", "btx-v0.1.0", "Game X"}, {"chi", "chi-v1.0.0", "Inception Rebuild"}}) {
    const std::string prog = dir + "/bin/" + key;
    std::ofstream(prog, std::ios::binary) << "#!/bin/sh\nexit 0\n# " << std::string("MW3-PROGRAM") + "-VERSION:" + tag << '\0' << "\n";
    fs::permissions(prog, fs::perms::owner_all, ec);
    std::ofstream(dir + "/usual/" + folder + "/rebuild-program.txt") << "# where it is\ngame=" << key << "\nprogram=" << prog << "\nversion=" << tag << "\n";
  }
  const std::vector<std::pair<std::string, std::string>> env{
      {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
      {"MW3_USUAL_FOLDER", dir + "/usual/MechWarrior 3"}, {"MW3_LAUNCHER_FRAMES", "30"}, {"MW3_NO_IMPORT", "1"}, {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""},
      {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}, {"MW3_COUNTS_TO", "http://127.0.0.1:9/"}, {"MW3_REPORT_TO", "http://127.0.0.1:9/"}};
  for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
  const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/launcher.log");
  for (const auto& [k, v] : env) unsetenv(k.c_str());
  int status = 0;
  EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
  std::ifstream f(dir + "/launcher.log");
  const std::string log((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  for (size_t at = 0; (at = log.find("games: ", at)) != std::string::npos; ++at) std::printf("    %s\n", log.substr(at, log.find('\n', at) - at).c_str());
  EXPECT(has(log, ("games: btx: found " + dir + "/bin/btx (its record), linked").c_str()) && has(log, ("games: chi: found " + dir + "/bin/chi (its record), linked").c_str()));
  if (!check::failures) fs::remove_all(dir, ec);
}

// BT-201: a check run (hidden, a shot, or a check's variable set) never uses the player's own folders: without a stand-in
// for the usual one it doesn't start and says which variable is missing. With one it reads nothing of the player's:
// their usual folder, the family record, a game installed where it says and one that recorded itself stay unread and
// unasked. A plain start uses them all. The "real" home here is a stand-in, for macOS (CFFIXED_USER_HOME) and SDL too.
TEST(sdl_program_launcher_check_runs_never_use_the_players_folders) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_own_folders", home = dir + "/home";
#if defined(__APPLE__)
  const std::string data = home + "/Library/Application Support/BattleTech";
#else
  const std::string data = home + "/.local/share/BattleTech";
#endif
  fs::remove_all(dir, ec);
  for (const std::string& d : {dir + "/api", dir + "/tmp", data + "/MechWarrior 3", data + "/Inception Rebuild", home + "/Games/Inception Rebuild"}) fs::create_directories(d, ec);
  for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re"}) std::ofstream(dir + "/api/" + repo + ".json") << "[]";
  const std::string prog = home + "/Games/Inception Rebuild/chi", asked = dir + "/asked";
  std::ofstream(prog, std::ios::binary) << "#!/bin/sh\necho \"$@\" >> '" + asked + "'\nexit 1\n# " << std::string("MW3-PROGRAM") + "-VERSION:chi-v1.0.0" << '\0' << "\n";
  fs::permissions(prog, fs::perms::owner_all, ec);
  std::ofstream(home + "/Games/Inception Rebuild/rebuild-game-folder.txt") << "game=chi\n";
  std::ofstream(data + "/battletech-root.txt") << "root=" + home + "/Games\nscope=user\nby=launcher\nat=2026-12-23\n";
  std::ofstream(data + "/Inception Rebuild/rebuild-program.txt") << "game=chi\nprogram=" + prog + "\nversion=chi-v1.0.0\n";
  std::ofstream(data + "/MechWarrior 3/mw3.cfg") << "volume=7\n";
  const auto all = [&](const std::string& root) {  // every file and folder, its size and time
    std::string t;
    std::set<std::string> lines;
    for (const auto& e : fs::recursive_directory_iterator(root, ec))
      lines.insert(e.path().string().substr(root.size()) + "|" + (e.is_regular_file(ec) ? std::to_string(e.file_size(ec)) : "-") + "|" +
                   (e.is_directory(ec) ? "" : std::to_string(static_cast<long long>(e.last_write_time(ec).time_since_epoch().count()))));
    for (const std::string& l : lines) t += l + "\n";
    return t;
  };
  const std::string before = all(home);
  const char* vars[] = {"HOME", "XDG_DATA_HOME", "TMPDIR", "MW3_PREF_ROOT", "MW3_LAUNCHER_APP_ID"};  // the last two: this program's own guard (main.cpp)
  struct Run {
    int code = -1;
    std::string log;
  };
  // `stop`: ended by a SIGTERM once its log says this (a plain start ends by itself never).
  const auto run = [&](const std::string& name, std::vector<std::string> args, std::vector<std::pair<std::string, std::string>> env, const char* stop = nullptr) {
    std::map<std::string, std::string> was;
    for (const char* v : vars)
      if (const char* x = std::getenv(v)) was[v] = x;
    unsetenv("MW3_PREF_ROOT"), unsetenv("MW3_LAUNCHER_APP_ID");
    env.insert(env.begin(), {{"HOME", home}, {"CFFIXED_USER_HOME", home}, {"XDG_DATA_HOME", home + "/.local/share"}, {"TMPDIR", dir + "/tmp"},
                             {"RE_KIT_TEST", "1"},  // no /Applications (rekit::applications_folder)
                             {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_UPDATE_API", "file://" + dir + "/api/mech3-re.json"}, {"MW3_CATALOG_START", "none"},
                             {"MW3_NO_IMPORT", "1"}, {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""},
                             {"MW3_COUNTS_TO", "http://127.0.0.1:9/"}, {"MW3_REPORT_TO", "http://127.0.0.1:9/"}});
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    args.insert(args.end(), {"--window", "640x480", "--nosound"});
    const std::string file = dir + "/" + name + ".log";
    const pid_t pid = spawn_launcher(args, file);
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    for (const auto& [k, v] : was) setenv(k.c_str(), v.c_str(), 1);
    const auto read = [](const std::string& p) {
      std::ifstream f(p, std::ios::binary);
      return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    };
    if (stop) {
      for (int i = 0; i < 600 && read(file).find(stop) == std::string::npos; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
      kill(pid, SIGTERM);
    }
    Run r;
    int status = 0;
    if (waited(pid, &status, 60) && WIFEXITED(status)) r.code = WEXITSTATUS(status);
    r.log = read(file);
    std::printf("  %s: exit %d%s%s\n", name.c_str(), r.code, r.log.find("Not started.") != std::string::npos ? ", not started" : "",
                r.log.find("games: chi: found") != std::string::npos ? ", the player's Inception found" : "");
    return r;
  };
  const auto untouched = [&](const std::string& name) {
    const std::string now = all(home);
    if (now != before) std::printf("  %s: the player's folders are now:\n%s", name.c_str(), now.c_str());
    if (fs::exists(asked, ec)) std::printf("  %s: the player's game was asked\n", name.c_str());
    return now == before && !fs::exists(asked, ec);
  };
  const std::pair<std::string, std::string> frames{"MW3_LAUNCHER_FRAMES", "30"}, usual{"MW3_USUAL_FOLDER", dir + "/usual/MechWarrior 3"}, pref{"MW3_PREF_ROOT", dir + "/pref"};
  const std::string wd = dir + "/wd";
  // No stand-in: not started, the variable named, in its own log too.
  for (const auto& [name, args, env] : std::vector<std::tuple<std::string, std::vector<std::string>, std::vector<std::pair<std::string, std::string>>>>{
           {"hidden", {"--hidden", "--write-dir", wd}, {frames}},
           {"hidden, no write dir", {"--hidden"}, {frames}},
           {"a shot", {"--write-dir", wd, "--launcher-shot", dir + "/none.bmp"}, {}},
           {"frames", {"--write-dir", wd}, {frames}},
           {"a live check", {"--write-dir", wd}, {frames, {"MW3_LIVE_CHECK", "1"}, {"MW3_SOURCES_FILE", dir + "/none.json"}}},
           {"a games folder alone", {"--hidden", "--write-dir", wd}, {frames, {"MW3_GAMES_DIR", dir + "/games"}}}}) {
    fs::remove_all(wd, ec);
    const Run r = run(name, args, env);
    EXPECT(r.code == 2 && has(r.log, "mw3launcher: a check run never uses the player's own folders: MW3_USUAL_FOLDER is missing ("));
    EXPECT(untouched(name) && !fs::exists(dir + "/none.bmp", ec));
    if (name == "hidden") {
      std::ifstream f(wd + "/mw3launcher.log");
      EXPECT(has(std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()), "MW3_USUAL_FOLDER is missing"));
    }
  }
  // One stand-in: started, nothing of the player's read, asked or written. No games folder given: none used.
  for (const auto& [name, args, env] : std::vector<std::tuple<std::string, std::vector<std::string>, std::vector<std::pair<std::string, std::string>>>>{
           {"hidden, in place of the usual folder", {"--hidden", "--write-dir", wd}, {frames, usual}},
           {"hidden, no write dir, in place of them all", {"--hidden"}, {frames, pref}},
           {"a shot, in place of the usual folder", {"--write-dir", wd, "--launcher-shot", dir + "/shot.bmp"}, {usual}},
           {"frames, in place of the usual folder", {"--write-dir", wd}, {frames, usual}}}) {
    fs::remove_all(wd, ec);
    const Run r = run(name, args, env);
    EXPECT(r.code == 0 && has(r.log, "games: chi: not installed") && !has(r.log, home.c_str()));
    EXPECT(untouched(name));
  }
  EXPECT(fs::exists(dir + "/pref/BattleTech/MechWarrior 3/mw3launcher.log", ec));
  // A player's start, as ever: the usual folder in use, the installed game found and asked.
  const Run plain = run("a plain start", {}, {}, "games: chi: found ");
  EXPECT(has(plain.log, ("games: chi: found " + prog + " (its record), linked").c_str()) && has(plain.log, (", write dir " + data + "/MechWarrior 3\n").c_str()));
  EXPECT(has(plain.log, ("the family folder: " + home + "/Games\n").c_str()));
  EXPECT(fs::exists(data + "/MechWarrior 3/mw3launcher.log", ec) && fs::exists(asked, ec));
  if (!check::failures) fs::remove_all(dir, ec);
}

// A live check (MW3_LIVE_CHECK=1, 2026-11-27): a hidden run asks the real addresses, as a player's start does, so a
// release is checked without a window. Here every real address is https://127.0.0.1/ (nothing listens: refused at
// once, no network): a signed catalog naming that home cached by a first run, and a sources file naming a catalog
// there. The same hidden run without the flag asks none of them (curl never started for them); with it, the
// catalog's, a game's and the launcher's own releases are asked. The other check-run rules hold: its own games folder.
TEST(sdl_program_launcher_live_check_asks_the_real_addresses) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_live";
  fs::remove_all(dir, ec);
  for (const char* d : {"/games", "/wd/music"}) fs::create_directories(dir + d, ec);
  std::ofstream(dir + "/wd/music/track02.wav") << "x";
  std::ofstream(dir + "/local.json")
      << "{\"catalog\": 1, \"revision\": 9, \"homes\": [{\"key\": \"lo\", \"releases\": \"https://127.0.0.1/{repo}.json\", \"order\": 1}], "
         "\"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btech\", \"family\": \"bt\", "
         "\"order\": 7, \"state\": \"released\", \"name\": \"BattleTech Rebuild\", \"title\": \"BATTLETECH\", \"heading\": \"BATTLETECH\", "
         "\"button\": \"BATTLETECH\", \"description\": \"A line.\", \"repo\": \"battletech-re\", \"tag_prefix\": \"btech-v\", \"program\": "
         "\"btech\", \"assets\": {\"windows\": \"BT-{tag}-win64.zip\", \"mac\": \"BT-{tag}-mac.dmg\", \"linux\": \"BT-{tag}-x86_64.AppImage\"}, "
         "\"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}]}";
  const std::string sources = dir + "/sources.json";
  write_sources(sources, {"https://127.0.0.1/catalog.json"}, {1});
  struct Got {
    std::string log, asked;
  };
  auto run = [&](const char* name, std::vector<std::pair<std::string, std::string>> env) {
    const std::string args = dir + "/" + name + ".args";
    env.insert(env.end(), {{"MW3_LAUNCHER_FRAMES", "60"}, {"MW3_NO_IMPORT", "1"}, {"MW3_CURL_ARGS_TO", args}, {"MW3_PM_BIN", ""},
                           {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}});
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/" + name + ".log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    std::ifstream f(dir + "/" + std::string(name) + ".log"), a(args);
    Got g{std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()),
          std::string((std::istreambuf_iterator<char>(a)), std::istreambuf_iterator<char>())};
    for (size_t at = 0; (at = g.log.find("127.0.0.1", at)) != std::string::npos; at = g.log.find('\n', at)) {
      const size_t from = g.log.rfind('\n', at) + 1;
      std::printf("  %s: %s\n", name, g.log.substr(from, g.log.find('\n', at) - from).c_str());
    }
    return g;
  };
  // The fixture catalog cached (a stand-in's file://, signed by test key 1 as spawn_launcher does).
  const Got cache = run("cache", {{"MW3_CATALOG_URL", "file://" + dir + "/local.json"}, {"MW3_GAMES_DIR", dir + "/games"}});
  EXPECT(has(cache.log, "catalog: revision 9, fetched") && has(cache.log, "catalog: homes: lo\n"));
  const auto asked = [](const Got& g, const std::string& url) { return g.asked.find("\n" + url + "\n") != std::string::npos; };
  // A check run as before: nothing real asked.
  const Got plain = run("plain", {{"MW3_SOURCES_FILE", sources}, {"MW3_GAMES_DIR", dir + "/games"}});
  EXPECT(has(plain.log, "catalog: homes: lo\n") && has(plain.log, "catalog at https://127.0.0.1/catalog.json: not asked in a check run\n"));
  EXPECT(has(plain.log, "games: not asked in a check run\n") && has(plain.log, "update check at the start: not asked in a check run\n"));
  EXPECT(plain.asked.find("127.0.0.1") == std::string::npos && !has(plain.log, "a live check"));
  // A live check: the catalog, a game's releases and the launcher's own asked at their real addresses; its own games
  // folder still (none given: never the computer's).
  const Got live = run("live", {{"MW3_SOURCES_FILE", sources}, {"MW3_LIVE_CHECK", "1"}});
  EXPECT(has(live.log, "catalog: a live check: the real addresses asked\n") && has(live.log, "catalog: homes: lo\n"));
  EXPECT(asked(live, "https://127.0.0.1/catalog.json") && !has(live.log, "not asked in a check run"));
  EXPECT(asked(live, "https://127.0.0.1/mech3-pm-re.json"));  // a game's own (the games' thread may close before the last)
  EXPECT(asked(live, "https://127.0.0.1/mw3-re.json") && asked(live, "https://127.0.0.1/mech3-re.json"));
  EXPECT(live.log.find("BattleTech/games/") == std::string::npos);
  if (!check::failures) fs::remove_all(dir, ec);
}

// The homes in use (2026-11-26, docs/launcher.md, Where the launcher looks), said at the start: the built-in list with
// no catalog fetched; a fetched one's (revision 4, a stand-in host) once cached; a later one with a bad list leaves the
// built-in one in force. A game's "original" is said, and fetched only after its DOWNLOAD (not here).
TEST(sdl_program_launcher_uses_the_catalogs_homes) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_homes";
  fs::remove_all(dir, ec);
  for (const char* d : {"/api", "/games", "/wd/music"}) fs::create_directories(dir + d, ec);
  std::ofstream(dir + "/wd/music/track02.wav") << "x";
  for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "battletech-re", "revenge-re"})
    std::ofstream(dir + "/api/" + repo + ".json") << "[]";
  const auto catalog = [&](int revision, const std::string& homes) {
    return "{\"catalog\": 1, \"revision\": " + std::to_string(revision) + ", \"homes\": " + homes +
           ", \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btech\", \"family\": \"bt\", "
           "\"order\": 7, \"state\": \"released\", \"name\": \"BattleTech Rebuild\", \"title\": \"BATTLETECH\", \"heading\": \"BATTLETECH\", "
           "\"button\": \"BATTLETECH\", \"description\": \"A line.\", \"repo\": \"battletech-re\", \"tag_prefix\": \"btech-v\", \"program\": "
           "\"btech\", \"assets\": {\"windows\": \"BT-{tag}-win64.zip\", \"mac\": \"BT-{tag}-mac.dmg\", \"linux\": \"BT-{tag}-x86_64.AppImage\"}, "
           "\"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\", \"original\": [{\"url\": \"https://files.example.org/bt.zip\", \"sha256\": \"" +
           std::string(64, 'a') + "\", \"size\": 10, \"name\": \"bt.zip\"}]}]}";
  };
  std::ofstream(dir + "/v4.json") << catalog(4, "[{\"key\": \"re\", \"releases\": \"https://releases.reverse-engineered.com/{repo}.json\", \"order\": 1}]");
  std::ofstream(dir + "/v5.json") << catalog(5, "[{\"key\": \"re\", \"releases\": \"http://releases.reverse-engineered.com/{repo}.json\", \"order\": 1}]");
  auto run = [&](const char* name, const char* cat) {
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_LAUNCHER_FRAMES", "60"},
        {"MW3_NO_IMPORT", "1"}, {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    if (cat) env.push_back({"MW3_CATALOG_URL", "file://" + dir + "/" + cat});
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/" + name + ".log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    std::ifstream f(dir + "/" + std::string(name) + ".log");
    const std::string log((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    for (size_t a = 0; (a = log.find("catalog: ", a)) != std::string::npos; ++a)
      std::printf("  %s: %s\n", name, log.substr(a, log.find('\n', a) - a).c_str());
    return log;
  };
  const std::string a = run("builtin", nullptr);
  EXPECT(has(a, "catalog: homes: gh, om\n") && !has(a, "names an original"));
  const std::string b = run("v4", "v4.json");
  EXPECT(has(b, "catalog: revision 4, fetched") && has(b, "catalog: homes: re\n"));
  EXPECT(has(b, "catalog: btech names an original download\n") && !has(b, "files.example.org"));
  const std::string c = run("v5", "v5.json");
  EXPECT(has(c, "catalog: revision 5, fetched") && has(c, "left out: homes[0]: http://releases.reverse-engineered.com/{repo}.json is not https://") &&
         has(c, "catalog: homes: gh, om\n") && has(c, "entry BATTLETECH: "));
  if (!check::failures) fs::remove_all(dir, ec);
}

// The launcher's open-file limit (BT-96): one above 10,240 lowered to it (SDL's process start visits every descriptor
// up to the limit), one below left alone. In a child, so this process keeps its own.
TEST(sdl_launcher_lowers_a_high_open_file_limit) {
  const auto in_child = [](rlim_t start) {
    const pid_t pid = fork();
    if (pid == 0) {
      rlimit l{};
      getrlimit(RLIMIT_NOFILE, &l);
      l.rlim_cur = std::min(start, l.rlim_max);
      setrlimit(RLIMIT_NOFILE, &l);
      const rlim_t before = l.rlim_cur;
      sdlfe::lower_open_file_limit();
      getrlimit(RLIMIT_NOFILE, &l);
      _exit(before > 10240 ? (l.rlim_cur == 10240 ? 0 : 1) : (l.rlim_cur == before ? 0 : 2));
    }
    int status = 0;
    return waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
  };
  rlimit l{};
  getrlimit(RLIMIT_NOFILE, &l);
  std::printf("  hard limit %llu\n", static_cast<unsigned long long>(l.rlim_max));
  if (l.rlim_max > 10240) EXPECT(in_child(1048576) == 0);  // a hard limit at or under 10,240: no high case to make
  else std::printf("  no high case: the hard limit is %llu\n", static_cast<unsigned long long>(l.rlim_max));
  EXPECT(in_child(256) == 0);
}

// The start's asks together (BT-96): each game's releases list on its own thread, so a home that never answers (a
// FIFO no one writes) holds back only its own game; the catalog's addresses at once, the first signed answer at least
// the signed cache's revision ending the asking, the others not waited for; an answer below it does not.
TEST(sdl_program_launcher_asks_together) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_asks_together";
  fs::remove_all(dir, ec);
  for (const char* d : {"/api", "/games", "/src"}) fs::create_directories(dir + d, ec);
  for (const char* repo : {"mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "battletech-re", "revenge-re"})
    std::ofstream(dir + "/api/" + repo + ".json") << "[]";
  EXPECT(::mkfifo((dir + "/api/mech3-pm-re.json").c_str(), 0600) == 0);  // Pirate's Moon's home: never answers
  EXPECT(::mkfifo((dir + "/src/slow.json").c_str(), 0600) == 0);         // a catalog address that never answers
  const auto src = [&](const char* n) { return dir + "/src/" + n + ".json"; };
  const auto url = [&](const char* n) { return "file://" + src(n); };
  const auto read = [](const std::string& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  const auto put = [&](const char* n, int revision) {
    std::ofstream(src(n)) << "{\"catalog\": 1, \"revision\": " << revision
                          << ", \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btech\", "
                             "\"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"BattleTech Rebuild\", \"title\": \"BATTLETECH\", "
                             "\"heading\": \"BATTLETECH\", \"button\": \"BATTLETECH\", \"description\": \"From "
                          << n << ".\", \"repo\": \"battletech-re\", \"tag_prefix\": \"btech-v\", \"program\": \"btech\", \"assets\": {\"windows\": "
                             "\"BT-{tag}-win64.zip\", \"mac\": \"BT-{tag}-mac.dmg\", \"linux\": \"BT-{tag}-x86_64.AppImage\"}, \"badge\": "
                             "\"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}]}";
    sign_fixture(src(n), {1});
  };
  const std::string sources = dir + "/sources.json", wd = dir + "/wd";
  fs::create_directories(wd, ec);
  auto run = [&](const char* name, double* secs = nullptr) {
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_LAUNCHER_FRAMES", "300"},
        {"MW3_NO_IMPORT", "1"}, {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""},
        {"MW3_SOURCES_FILE", sources}};
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const auto t0 = std::chrono::steady_clock::now();
    const pid_t pid = spawn_launcher({"--write-dir", wd, "--window", "640x480", "--nosound", "--hidden"}, dir + "/" + name + ".log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    if (secs) *secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return read(dir + "/" + name + ".log");
  };
  // The catalog cached at revision 2; Pirate's Moon's home silent, the games after it answered all the same.
  put("b", 2);
  write_sources(sources, {url("b")}, {1});
  std::string log = run("seed");
  const std::string pm_line = "games: pm at file://" + dir + "/api/mech3-pm-re.json: ";
  if (const size_t at = log.find(pm_line); at != std::string::npos) std::printf("  pm: %s\n", log.substr(at, log.find('\n', at) - at).c_str());
  for (const char* g : {"mw1r", "mw1", "chi"}) {
    const std::string line = std::string("games: ") + g + " at file://";
    const size_t at = log.find(line);
    std::printf("  %s: %s\n", g, at == std::string::npos ? "(none)" : log.substr(at, log.find('\n', at) - at).c_str());
    EXPECT(at != std::string::npos && log.compare(log.find(": ", at + line.size()), 11, ": answered\n") == 0);
  }
  EXPECT(has(log, "catalog: revision 2 cached") && !has(log, (pm_line + "answered").c_str()));
  // A silent address first: b's answer at the cache's revision ends the asking, the silent one not waited for.
  write_sources(sources, {url("slow"), url("b")}, {1});
  double secs = 0;
  log = run("silent-first", &secs);
  std::printf("  silent address first: %.1f s\n", secs);
  EXPECT(has(log, ("catalog at " + url("slow") + ": not waited for: " + url("b") + " answered with revision 2, the cache's 2\n").c_str()));
  EXPECT(has(log, "catalog: revision 2, the cache's is 2: kept") && secs < 15);  // the close waits for the fetch: never the 20 s a silent address takes
  // An answer below the cache's revision ends nothing: the next address's newer one taken.
  put("a", 1), put("c", 3);
  write_sources(sources, {url("a"), url("c")}, {1});
  log = run("lagging");
  EXPECT(has(log, ("catalog at " + url("c") + ": answered, signed\n").c_str()));
  EXPECT(has(log, "catalog: revision 3 cached") && read(wd + "/catalog/games.json") == read(src("c")));
  if (!check::failures) fs::remove_all(dir, ec);
}

// Signed catalogs (2026-11-26, docs/launcher.md, Where the launcher looks): sources.json's addresses asked in order,
// each with its .sig, the newest signed by a key the launcher knows cached (the first on a tie); one missing, unsigned,
// signed by another key or not its own text passed over for the next; none left, the built-in catalog. A signed
// catalog's next_keys learned (<cache>/keys.txt) so a catalog signed only by the next key is taken there, not in a
// fresh write dir; its catalog_sources asked first on the next start. sources.json missing: its built-in copy, which
// lists no key yet, so nothing fetched is taken, and a check run never asks its real addresses.
TEST(sdl_program_launcher_takes_only_a_signed_catalog) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_signed_catalog";
  fs::remove_all(dir, ec);
  for (const char* d : {"/api", "/games", "/src"}) fs::create_directories(dir + d, ec);
  for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "battletech-re", "revenge-re"})
    std::ofstream(dir + "/api/" + repo + ".json") << "[]";
  const auto src = [&](const char* n) { return dir + "/src/" + n + ".json"; };
  const auto url = [&](const char* n) { return "file://" + src(n); };
  const auto read = [](const std::string& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  // A catalog from `from` (its description says which), at `revision`, with `extra` fields; signed by `seeds`.
  const auto put = [&](const char* n, int revision, std::initializer_list<uint8_t> seeds, const std::string& extra = "") {
    std::ofstream(src(n)) << "{\"catalog\": 1, \"revision\": " << revision << extra
                          << ", \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btech\", "
                             "\"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"BattleTech Rebuild\", \"title\": \"BATTLETECH\", "
                             "\"heading\": \"BATTLETECH\", \"button\": \"BATTLETECH\", \"description\": \"From "
                          << n << ".\", \"repo\": \"battletech-re\", \"tag_prefix\": \"btech-v\", \"program\": \"btech\", \"assets\": {\"windows\": "
                             "\"BT-{tag}-win64.zip\", \"mac\": \"BT-{tag}-mac.dmg\", \"linux\": \"BT-{tag}-x86_64.AppImage\"}, \"badge\": "
                             "\"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}]}";
    fs::remove(src(n) + ".sig", ec);
    if (seeds.size()) sign_fixture(src(n), seeds);
  };
  const std::string sources = dir + "/sources.json";
  auto run = [&](const char* name, const std::string& wd, const char* sources_file = nullptr) {
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_LAUNCHER_FRAMES", "30"},
        {"MW3_NO_IMPORT", "1"}, {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""},
        {"MW3_SOURCES_FILE", sources_file ? sources_file : sources}};
    fs::create_directories(wd, ec);
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", wd, "--window", "640x480", "--nosound", "--hidden"}, dir + "/" + name + ".log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    const std::string log = read(dir + "/" + name + ".log");
    for (size_t a = 0; (a = log.find("catalog at ", a)) != std::string::npos; ++a)
      std::printf("  %s: %s\n", name, log.substr(a + 11, log.find('\n', a) - a - 11).c_str());
    return log;
  };
  const auto cached = [&](const std::string& wd) { return read(wd + "/catalog/games.json"); };
  int fresh = 0;
  const auto wd = [&]() { return dir + "/wd" + std::to_string(++fresh); };
  write_sources(sources, {url("a"), url("b"), url("c")}, {1});
  // In order, each failing in turn; all three answering, the first (a tie).
  put("a", 2, {1}), put("b", 2, {1}), put("c", 2, {1});
  std::string w = wd(), log = run("all", w);
  EXPECT(cached(w) == read(src("a")) && read(w + "/catalog/games.json.sig") == read(src("a") + ".sig"));
  EXPECT(log.find("catalog at " + url("a")) < log.find("catalog at " + url("b")) && log.find("catalog at " + url("b")) < log.find("catalog at " + url("c")));
  fs::remove(src("a"), ec);
  w = wd(), run("no-a", w);
  EXPECT(cached(w) == read(src("b")));
  fs::remove(src("b"), ec);
  w = wd(), run("no-b", w);
  EXPECT(cached(w) == read(src("c")));
  fs::remove(src("c"), ec);
  w = wd(), log = run("none", w);
  EXPECT(!fs::exists(w + "/catalog/games.json") && has(log, "catalog: the built-in one (revision 1)"));
  put("a", 2, {1}), put("b", 3, {1});  // the newest wins (one may lag)
  w = wd(), run("newest", w);
  EXPECT(cached(w) == read(src("b")));
  // Signatures: none, another key's, another text's, not one; each passed over for b.
  put("b", 2, {1});
  put("a", 2, {});
  w = wd(), log = run("unsigned", w);
  EXPECT(cached(w) == read(src("b")) && has(log, ("catalog at " + url("a") + ": not used: no signature").c_str()));
  put("a", 2, {9});
  w = wd(), log = run("other-key", w);
  EXPECT(cached(w) == read(src("b")) && has(log, ("catalog at " + url("a") + ": not used: its signature does not check").c_str()));
  put("a", 2, {1});
  std::ofstream(src("a"), std::ios::app) << " ";  // its text changed after signing
  w = wd(), run("changed", w);
  EXPECT(cached(w) == read(src("b")));
  put("a", 2, {1});
  std::ofstream(src("a") + ".sig") << "not a signature\n";
  w = wd(), run("garbage", w);
  EXPECT(cached(w) == read(src("b")));
  // Key rotation: a (key 1) names key 2 next; a signed by key 2 alone is then taken there, not in a fresh write dir;
  // signed by both, anywhere.
  fs::remove(src("b"), ec), fs::remove(src("c"), ec);
  put("a", 2, {1}, ", \"next_keys\": [\"" + test_keys::public_key(2) + "\"]");
  const std::string rot = wd();
  log = run("rotate-1", rot);
  EXPECT(cached(rot) == read(src("a")) && has(log, "catalog: its keys taken (1 next, 0 revoked)") && read(rot + "/catalog/keys.txt") == test_keys::public_key(2) + "\n");
  put("a", 3, {2});
  log = run("rotate-2", rot);
  EXPECT(cached(rot) == read(src("a")) && has(log, "catalog: revision 3 cached"));
  w = wd(), log = run("rotate-fresh", w);
  EXPECT(!fs::exists(w + "/catalog/games.json") && has(log, "its signature does not check"));
  put("a", 3, {2, 1});
  w = wd(), run("rotate-both", w);
  EXPECT(cached(w) == read(src("a")));
  // The catalog's own addresses: a names d; on the next start d is asked first, and its newer catalog taken.
  put("a", 2, {1}, ", \"catalog_sources\": [\"" + url("d") + "\"]");
  const std::string follow = wd();
  log = run("follow-1", follow);  // said after the fetch: the cached catalog's address first
  EXPECT(cached(follow) == read(src("a")) && has(log, ("catalog: asked at " + url("d") + ", " + url("a") + ", " + url("b") + ", " + url("c") + "\n").c_str()));
  put("d", 4, {1});
  fs::remove(src("a"), ec);  // a at the cache's revision would end the asking if it answered before d (BT-96)
  log = run("follow-2", follow);
  EXPECT(cached(follow) == read(src("d")) && log.find("catalog at " + url("d")) < log.find("catalog at " + url("a")));
  // An older launcher's cache (1.7.1 and before fetched it unsigned, no games.json.sig): not used at the start, and
  // replaced by a signed catalog of the same revision, or a lower one.
  fs::remove(src("d"), ec), fs::remove(src("a"), ec);
  for (int old_rev : {3, 5}) {
    const std::string old = wd();
    fs::create_directories(old + "/catalog", ec);
    put("old", old_rev, {});
    fs::copy_file(src("old"), old + "/catalog/games.json", fs::copy_options::overwrite_existing, ec);
    fs::remove(src("a"), ec);
    log = run(("unsigned-cache-" + std::to_string(old_rev)).c_str(), old);
    EXPECT(has(log, "catalog: the cache is not signed: not used\n") && has(log, "catalog: the built-in one (revision 1)") && cached(old) == read(src("old")));
    put("a", 3, {1});
    log = run(("unsigned-cache-" + std::to_string(old_rev) + "-signed").c_str(), old);
    EXPECT(cached(old) == read(src("a")) && read(old + "/catalog/games.json.sig") == read(src("a") + ".sig") && has(log, "catalog: revision 3 cached") &&
           has(log, "catalog: revision 3, fetched"));
  }
  // Revocation: a (key 1) names key 2; a (key 2) revokes key 1, the shipped one: a catalog by key 1 alone is then
  // refused there, and key 1 can no longer vouch for a key 3. Then a (keys 2 and 3, the next named) revokes key 2,
  // a learned one: key 2 alone refused, key 3 taken. The revocations kept across starts (keys.txt).
  const std::string rev = wd();
  put("a", 2, {1}, ", \"next_keys\": [\"" + test_keys::public_key(2) + "\"]");
  run("revoke-1", rev);
  put("a", 3, {2}, ", \"revoked_keys\": [\"" + test_keys::public_key(1) + "\"]");
  log = run("revoke-2", rev);
  EXPECT(cached(rev) == read(src("a")) && has(log, "catalog: its keys taken (0 next, 1 revoked)"));
  EXPECT(read(rev + "/catalog/keys.txt") == test_keys::public_key(2) + "\nrevoked " + test_keys::public_key(1) + "\n");
  const std::string by_two = read(src("a"));
  put("a", 4, {1}, ", \"next_keys\": [\"" + test_keys::public_key(3) + "\"]");  // the leaked key minting a successor
  log = run("revoke-3", rev);
  EXPECT(cached(rev) == by_two && has(log, ("catalog at " + url("a") + ": not used: its signature does not check").c_str()));
  EXPECT(read(rev + "/catalog/keys.txt") == test_keys::public_key(2) + "\nrevoked " + test_keys::public_key(1) + "\n");
  put("a", 4, {2, 3}, ", \"next_keys\": [\"" + test_keys::public_key(3) + "\"], \"revoked_keys\": [\"" + test_keys::public_key(2) + "\"]");
  log = run("revoke-4", rev);
  EXPECT(cached(rev) == read(src("a")) && has(log, "catalog: its keys taken (1 next, 1 revoked)") && !has(log, "the cache is not signed"));
  put("a", 5, {2});
  log = run("revoke-5", rev);
  EXPECT(!has(log, "catalog: revision 5 cached") && has(log, "catalog: revision 4, fetched"));  // its cache, signed by key 3, still in use
  put("a", 5, {3});
  log = run("revoke-6", rev);
  EXPECT(has(log, "catalog: revision 5 cached"));
  // Art (2026-11-26; a cover since 2.5.0, which never fetches a badge): a cover the launcher does not carry is fetched
  // from art/ beside the catalog only with the catalog's cover_sha256, and kept only when it is that; a wrong PNG not
  // kept, one with no sum never asked for; art an older launcher cached unchecked removed at the start. The catalog and
  // .sig asked with no-cache headers.
  fs::remove(src("b"), ec), fs::remove(src("c"), ec), fs::remove(src("d"), ec);
  fs::create_directories(dir + "/src/art", ec);
  const std::string good_png = std::string(MW3_ASSETS_FOR_TESTS) + "/launcher/cover_mw3.png", other_png = std::string(MW3_ASSETS_FOR_TESTS) + "/launcher/cover_pm.png";
  const std::string good_sum = rekit::sha256_path_hex(good_png);
  const auto put_badge = [&](int revision, const std::string& sum) {
    put("a", revision, {});
    std::string text = read(src("a"));
    const std::string at = "\"badge\": \"badge_mw3.png\"";
    text.replace(text.find(at), at.size(), at + ", \"cover\": \"cover_new.png\"" + (sum.empty() ? std::string() : ", \"cover_sha256\": \"" + sum + "\""));
    std::ofstream(src("a"), std::ios::binary) << text;
    sign_fixture(src("a"), {1});
  };
  fs::copy_file(good_png, dir + "/src/art/cover_new.png", fs::copy_options::overwrite_existing, ec);
  put_badge(2, good_sum);
  const std::string art = wd();
  const std::string args_file = dir + "/curl-args.txt";
  setenv("MW3_CURL_ARGS_TO", args_file.c_str(), 1);
  log = run("art-good", art);
  unsetenv("MW3_CURL_ARGS_TO");
  EXPECT(rekit::sha256_path_hex(art + "/catalog/cover_new.png") == good_sum && !has(log, "art cover_new.png"));
  {
    const std::string a = read(args_file);
    const auto asked_fresh = [&](const std::string& u) {  // each request's arguments end with its address
      const size_t at = a.find("\n" + u + "\n");
      // From its User-Agent ("MW3-Rebuild-launcher/<version>" since 2.1.0; this looked for the bare name, never found).
      const size_t from = at == std::string::npos ? at : a.rfind("\nMW3-Rebuild-launcher", at);
      return at != std::string::npos && from != std::string::npos &&
             a.substr(from, at - from).find("\n--header\nCache-Control: no-cache\n--header\nPragma: no-cache\n") != std::string::npos;
    };
    EXPECT(asked_fresh(url("a")) && asked_fresh(url("a") + ".sig") && !asked_fresh("file://" + dir + "/src/art/cover_new.png"));
  }
  fs::copy_file(other_png, dir + "/src/art/cover_new.png", fs::copy_options::overwrite_existing, ec);  // another PNG served
  w = wd(), log = run("art-wrong", w);
  EXPECT(has(log, "catalog: art cover_new.png not kept: not the catalog's sha256") && !fs::exists(w + "/catalog/cover_new.png") &&
         has(log, "catalog: revision 2 cached"));
  put_badge(2, "");
  w = wd(), log = run("art-no-sum", w);
  EXPECT(has(log, "catalog: art cover_new.png not fetched: the catalog gives no sha256 for it") && !fs::exists(w + "/catalog/cover_new.png"));
  put_badge(3, good_sum);
  fs::copy_file(other_png, art + "/catalog/cover_new.png", fs::copy_options::overwrite_existing, ec);  // an unchecked one in the cache
  fs::remove(dir + "/src/art/cover_new.png", ec);
  log = run("art-cached", art);
  EXPECT(has(log, "catalog: art cover_new.png in the cache: not its sha256: removed") && !fs::exists(art + "/catalog/cover_new.png"));
  // sources.json missing: the built-in copy (the release key; no test key), nothing taken, its real addresses not
  // asked.
  w = wd(), log = run("builtin", w, (dir + "/missing-sources.json").c_str());
  EXPECT(has(log, ("launcher: sources: the built-in copy (" + dir + "/missing-sources.json: it is not there)\n").c_str()));
  EXPECT(!has(log, "catalog: sources.json lists no key") && !fs::exists(w + "/catalog/games.json"));
  EXPECT(has(log, "catalog at https://reverse-engineered.com/launcher/catalog.json: not asked in a check run"));
  if (!check::failures) fs::remove_all(dir, ec);
}

// A game's original files fetched after its DOWNLOAD (2026-11-26, docs/launcher.md, Games on demand): its catalog
// entry lists sources, its status (a stand-in, setup served) says its files are missing, so the first source that is
// whole and its SHA-256 is downloaded and handed to its setup (--look, then --install the file), no question asked;
// the file and the launcher's temp folder are gone afterwards. A wrong sum, a cut file, a missing one (the next tried),
// a setup refusing the file: the game installed as before, the reason said and logged. No "original": nothing fetched.
TEST(sdl_program_launcher_gets_a_games_original_files) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string base = std::string(MW3_TEST_TMP) + "/launcher_original";
  fs::remove_all(base, ec);
  const std::string good(300000, 'o'), other(300000, 'x');
  const std::string good_sum = rekit::sha256_hex(reinterpret_cast<const uint8_t*>(good.data()), good.size());
  const std::string other_sum = rekit::sha256_hex(reinterpret_cast<const uint8_t*>(other.data()), other.size());
  struct Case {
    const char* name;
    std::string sources;  // the entry's "original", "" for none
    bool refuse;          // its setup says no to the file
    bool set_up;          // the files in, through its setup
    const char* said;     // in the log
    bool foreign = false;  // the temp folder's name taken by someone's own folder (no mark): never written to
    bool ready = false;    // its files in already: nothing fetched
  };
  auto src = [&](const std::string& file, const std::string& sum, size_t size) {
    return "{\"url\": \"file://" + base + "/src/" + file + "\", \"sha256\": \"" + sum + "\", \"size\": " + std::to_string(size) + ", \"name\": \"BT disc.zip\"}";
  };
  const Case cases[] = {
      {"good", "[" + src("good.zip", good_sum, good.size()) + "]", false, true, "original: btech: set up at "},
      {"sum", "[" + src("good.zip", other_sum, good.size()) + "]", false, false, "it does not match its SHA-256"},
      {"cut", "[" + src("good.zip", good_sum, good.size() * 2) + "]", false, false, "bytes, not 600000"},
      {"next", "[" + src("gone.zip", good_sum, good.size()) + ", " + src("good.zip", good_sum, good.size()) + "]", false, true, "original: btech: set up at "},
      {"refused", "[" + src("good.zip", good_sum, good.size()) + "]", true, false, "its setup did not install the file: Not a copy of BattleTech."},
      {"none", "", false, false, ""},
      {"foreign", "[" + src("good.zip", good_sum, good.size()) + "]", false, false, "MW3-Rebuild-originals is not the launcher's folder", true},
      {"ready", "[" + src("good.zip", good_sum, good.size()) + "]", false, true, "original: btech: not fetched: it has its game files", false, true},
  };
  for (const Case& c : cases) {
    const std::string dir = base + "/" + c.name;
    for (const char* d : {"/api", "/games", "/wd/music", "/tmp", "/rel", "/pkg"}) fs::create_directories(dir + d, ec);
    fs::create_directories(base + "/src", ec);
    std::ofstream(base + "/src/good.zip", std::ios::binary) << good;
    std::ofstream(dir + "/wd/music/track02.wav") << "x";
    for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
      std::ofstream(dir + "/api/" + repo + ".json") << "[]";
    if (c.foreign) fs::create_directories(dir + "/tmp/MW3-Rebuild-originals", ec), std::ofstream(dir + "/tmp/MW3-Rebuild-originals/mine.txt") << "mine";
    if (c.ready) std::ofstream(dir + "/files-in") << "x";
    // The stand-in game, as its release's .zip holds it.
    std::string sh = "#!/bin/sh\nR='" + dir + "'\necho \"$*\" >> \"$R/asked\"\ncase \"$1 $2\" in\n"
                     "'--status ') if [ -f \"$R/files-in\" ]; then ST=ready; else ST=missing; fi\n"
                     "  echo '{\"kit\": 1, \"game\": \"btech\", \"version\": \"0.1.0\", \"files\": {\"state\": \"'$ST'\"}, \"first_run\": {\"pending\": []}, "
                     "\"needs\": [], \"setup\": 1}';;\n"
                     "'--setup --search') echo '{\"done\": true, \"ok\": true, \"path\": \"\"}';;\n"
                     "'--setup --look') if [ -f \"$3\" ]; then echo '{\"done\": true, \"ok\": true, \"words\": \"A copy of BattleTech.\", \"into\": \"'\"$R\"'/files\"}';"
                     " else echo '{\"done\": true, \"ok\": false, \"summary\": \"No such file.\"}'; fi;;\n"
                     "'--setup --install') cp \"$3\" \"$R/handed\"\n";
    sh += c.refuse ? "  echo '{\"done\": true, \"ok\": false, \"summary\": \"Not a copy of BattleTech.\"}';;\n"
                   : "  : > \"$R/files-in\"; echo '{\"done\": false, \"at\": 500000, \"stage\": \"Copying\", \"message\": \"\"}'\n"
                     "  echo '{\"done\": true, \"ok\": true, \"where\": \"'\"$R\"'/files\", \"summary\": \"BattleTech is set up.\"}';;\n";
    sh += "*) : > \"$R/played\";;\nesac\nexit 0\n";
    {
      archive* a = archive_write_new();
      archive_write_set_format_zip(a);
      archive_write_open_filename(a, (dir + "/rel/BT-btech-v0.1.0-test.zip").c_str());
      archive_entry* e = archive_entry_new();
      archive_entry_set_pathname(e, "btech");
      archive_entry_set_size(e, static_cast<la_int64_t>(sh.size()));
      archive_entry_set_filetype(e, AE_IFREG);
      archive_entry_set_perm(e, 0755);
      archive_write_header(a, e);
      archive_write_data(a, sh.data(), sh.size());
      archive_entry_free(e);
      archive_write_close(a);
      archive_write_free(a);
    }
    const std::string zip = dir + "/rel/BT-btech-v0.1.0-test.zip";
    std::ifstream zf(zip, std::ios::binary);
    const std::string zbytes((std::istreambuf_iterator<char>(zf)), std::istreambuf_iterator<char>());
    std::ofstream(dir + "/rel/SHA256SUMS") << rekit::sha256_hex(reinterpret_cast<const uint8_t*>(zbytes.data()), zbytes.size()) << "  BT-btech-v0.1.0-test.zip\n";
    std::ofstream(dir + "/api/battletech-re.json")
        << "[{\"tag_name\": \"btech-v0.1.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"BT-btech-v0.1.0-test.zip\", "
           "\"size\": " << zbytes.size() << ", \"browser_download_url\": \"file://" << zip << "\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, "
           "\"browser_download_url\": \"file://" << dir << "/rel/SHA256SUMS\"}]}]";
    std::ofstream(dir + "/catalog.json")
        << "{\"catalog\": 1, \"revision\": 4, \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btech\", "
           "\"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"BattleTech Rebuild\", \"title\": \"BATTLETECH\", \"heading\": "
           "\"BATTLETECH\", \"button\": \"BATTLETECH\", \"description\": \"A line.\", \"repo\": \"battletech-re\", \"tag_prefix\": \"btech-v\", "
           "\"program\": \"btech\", \"assets\": {\"windows\": \"BT-{tag}-test.zip\", \"mac\": \"BT-{tag}-test.zip\", \"linux\": \"BT-{tag}-test.zip\"}, "
           "\"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\""
        << (c.sources.empty() ? std::string() : ", \"original\": " + c.sources) << "}]}";
    const std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
        {"MW3_LAUNCHER_FRAMES", "600"}, {"MW3_LAUNCHER_GAME_INSTALL", "btech"}, {"MW3_NO_IMPORT", "1"}, {"TMPDIR", dir + "/tmp"}, {"MW3_PM_BIN", ""},
        {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/launcher.log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    std::ifstream lf(dir + "/launcher.log");
    const std::string log((std::istreambuf_iterator<char>(lf)), std::istreambuf_iterator<char>());
    std::ifstream af(dir + "/asked");
    const std::string asked((std::istreambuf_iterator<char>(af)), std::istreambuf_iterator<char>());
    std::ifstream hf(dir + "/handed", std::ios::binary);
    const std::string handed((std::istreambuf_iterator<char>(hf)), std::istreambuf_iterator<char>());
    std::printf("original, %s:\n", c.name);
    for (const char* what : {"original: ", "games: btech now", "focus ", "BattleTech is set up", "could not be fetched"})
      for (size_t a = 0; (a = log.find(what, a)) != std::string::npos; ++a) std::printf("    %s\n", log.substr(a, log.find('\n', a) - a).c_str());
    EXPECT(has(log, "games: btech now btech-v0.1.0 at "));  // the game itself installed every time
    if (c.foreign) EXPECT(fs::exists(dir + "/tmp/MW3-Rebuild-originals/mine.txt", ec) && !fs::exists(dir + "/tmp/MW3-Rebuild-originals/BT disc.zip", ec));
    else EXPECT(!fs::exists(dir + "/tmp/MW3-Rebuild-originals", ec));  // the download and its folder gone
    if (c.sources.empty() || c.ready) {
      EXPECT(has(log, c.said) && !has(log, "GETTING THE ORIGINAL") && !has(asked, "--setup"));
    } else {
      EXPECT(has(log, c.said) && has(log, "work: GETTING THE ORIGINAL GAME FILES"));
      EXPECT(fs::exists(dir + "/files-in", ec) == c.set_up);
      const bool handed_it = c.set_up || c.refuse;
      EXPECT(handed_it ? handed == good && has(asked, ("--setup --look " + dir + "/tmp/MW3-Rebuild-originals/BT disc.zip").c_str())
                       : !has(asked, "--setup --install"));
      if (c.set_up) EXPECT(has(log, "BattleTech is set up."));
      else EXPECT(has(log, "BattleTech Rebuild is installed. Its original game files could not be fetched: "));
    }
    EXPECT(!fs::exists(dir + "/played", ec));  // DOWNLOAD never starts the game
  }
  if (!check::failures) fs::remove_all(base, ec);
}

// A DOWNLOAD from the catalog's newest release (BT-97): the catalog names btech's release and its file's sum and the
// home's downloads address, so the start asks no releases list (btech's has none here) and the file comes straight
// from the address, checked against the catalog's sum, with no SHA256SUMS anywhere; a wrong sum: nothing installed.
// The launcher's own update judged from the catalog too, asked nowhere.
TEST(sdl_program_launcher_installs_from_the_catalogs_latest) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string base = std::string(MW3_TEST_TMP) + "/launcher_catalog_latest";
  fs::remove_all(base, ec);
  const std::string sh = "#!/bin/sh\necho '{\"kit\": 1, \"game\": \"btech\", \"version\": \"0.1.0\", \"files\": {\"state\": \"ready\"}, \"first_run\": "
                         "{\"pending\": []}, \"needs\": [], \"setup\": 1}'\nexit 0\n";
  for (const bool right : {true, false}) {
    const std::string dir = base + (right ? "/right" : "/wrong"), rel = dir + "/rel/battletech-re/btech-v0.1.0";
    for (const std::string& d : {dir + "/api", dir + "/games", dir + "/tmp", rel}) fs::create_directories(d, ec);
    for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
      std::ofstream(dir + "/api/" + repo + ".json") << "[]";
    const std::string zip = rel + "/BT-btech-v0.1.0-test.zip";
    {
      archive* a = archive_write_new();
      archive_write_set_format_zip(a);
      archive_write_open_filename(a, zip.c_str());
      archive_entry* e = archive_entry_new();
      archive_entry_set_pathname(e, "btech");
      archive_entry_set_size(e, static_cast<la_int64_t>(sh.size()));
      archive_entry_set_filetype(e, AE_IFREG);
      archive_entry_set_perm(e, 0755);
      archive_write_header(a, e);
      archive_write_data(a, sh.data(), sh.size());
      archive_entry_free(e);
      archive_write_close(a);
      archive_write_free(a);
    }
    std::ifstream zf(zip, std::ios::binary);
    const std::string zbytes((std::istreambuf_iterator<char>(zf)), std::istreambuf_iterator<char>());
    const std::string sum = right ? rekit::sha256_hex(reinterpret_cast<const uint8_t*>(zbytes.data()), zbytes.size()) : std::string(64, 'e');
    std::string launcher_files;
    for (const char* n : {"BattleTech-Launcher-Setup-v9.9.9.exe", "BattleTech-Launcher-v9.9.9-mac.dmg", "BattleTech-Launcher-v9.9.9-x86_64.AppImage"})
      launcher_files += std::string(launcher_files.empty() ? "" : ", ") + "{\"name\": \"" + n + "\", \"size\": 5, \"sha256\": \"" + std::string(64, 'f') + "\"}";
    std::ofstream(dir + "/catalog.json")
        << "{\"catalog\": 1, \"revision\": 4, \"homes\": [{\"key\": \"here\", \"releases\": \"file://" << dir << "/api/{repo}.json\", \"order\": 1, "
           "\"downloads\": \"file://" << dir << "/rel/{repo}/{tag}/{name}\"}], \"launcher\": {\"latest\": {\"tag\": \"v9.9.9\", \"files\": [" << launcher_files
        << "]}}, \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btech\", "
           "\"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"BattleTech Rebuild\", \"title\": \"BATTLETECH\", \"heading\": "
           "\"BATTLETECH\", \"button\": \"BATTLETECH\", \"description\": \"A line.\", \"repo\": \"battletech-re\", \"tag_prefix\": \"btech-v\", "
           "\"program\": \"btech\", \"assets\": {\"windows\": \"BT-{tag}-test.zip\", \"mac\": \"BT-{tag}-test.zip\", \"linux\": \"BT-{tag}-test.zip\"}, "
           "\"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\", \"latest\": {\"tag\": \"btech-v0.1.0\", \"notes\": \"The first.\", \"files\": [{\"name\": "
           "\"BT-btech-v0.1.0-test.zip\", \"size\": " << zbytes.size() << ", \"sha256\": \"" << sum << "\"}]}}]}";
    const std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
        {"MW3_UPDATE_API", "file://" + dir + "/api/launcher.json"}, {"MW3_LAUNCHER_FRAMES", "600"}, {"MW3_LAUNCHER_GAME_INSTALL", "btech"},
        {"MW3_NO_IMPORT", "1"}, {"TMPDIR", dir + "/tmp"}, {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    // The first start fetches and caches the catalog; the second uses it from the start (the asks follow it).
    for (const char* run : {"first", "second"}) {
      for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
      if (std::string(run) == "first") unsetenv("MW3_LAUNCHER_GAME_INSTALL");
      const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/" + run + ".log");
      for (const auto& [k, v] : env) unsetenv(k.c_str());
      if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
      int status = 0;
      EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    }
    std::ifstream lf(dir + "/second.log");
    const std::string log((std::istreambuf_iterator<char>(lf)), std::istreambuf_iterator<char>());
    std::printf("catalog's latest, %s sum:\n", right ? "right" : "wrong");
    for (const char* what : {"from the catalog", "games: btech", "download of", "SHA256SUMS", "update check"})
      for (size_t a = 0; (a = log.find(what, a)) != std::string::npos; ++a) std::printf("    %s\n", log.substr(a, log.find('\n', a) - a).c_str());
    EXPECT(has(log, "games: btech: btech-v0.1.0 from the catalog, nothing asked") && !has(log, "games: btech at "));
    EXPECT(has(log, "update check: v9.9.9 from the catalog, nothing asked") && !has(log, "update check at file:"));
    EXPECT(!has(log, "SHA256SUMS from") && !has(log, "SHA256SUMS says"));  // never fetched
    const bool in = fs::exists(dir + "/games/BattleTech Rebuild/btech", ec);
    if (right) EXPECT(has(log, "games: btech now btech-v0.1.0 at ") && in);
    else EXPECT(has(log, (", the signed catalog says " + std::string(64, 'e')).c_str()) && !has(log, "games: btech now") && !in);
  }
  if (!check::failures) fs::remove_all(base, ec);
}

// A DOWNLOAD whose game needs another not installed (2.0.1, docs/launcher.md, A game's needs): asked once with how much
// may come ("Up to": the packages and the need's original files, its game files not known), then the need installed
// as its own DOWNLOAD would be (its package, its original files through its setup), then the game, one job. Not
// pressed: nothing installed. CANCEL while the need's original files come: the need stays, the game is not installed.
TEST(sdl_program_launcher_installs_what_a_game_needs) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string base = std::string(MW3_TEST_TMP) + "/launcher_needs";
  fs::remove_all(base, ec);
  const std::string good(300000, 'o');
  const std::string good_sum = rekit::sha256_hex(reinterpret_cast<const uint8_t*>(good.data()), good.size());
  auto read = [](const std::string& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  std::atomic<bool> stop{false};
  auto feed = [&stop](const std::string& path, const std::string& bytes, size_t chunk, int ms) {  // a slow server (FIFO)
    return std::thread([&stop, path, bytes, chunk, ms] {
      int fd = -1;
      while (!stop && (fd = ::open(path.c_str(), O_WRONLY | O_NONBLOCK)) < 0) std::this_thread::sleep_for(std::chrono::milliseconds(20));
      if (fd < 0) return;
      ::fcntl(fd, F_SETFL, ::fcntl(fd, F_GETFL) & ~O_NONBLOCK);
      for (size_t at = 0; at < bytes.size() && !stop; at += chunk) {
        if (::write(fd, bytes.data() + at, std::min(chunk, bytes.size() - at)) < 0) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(ms));
      }
      ::close(fd);
    });
  };
  const auto pipe_was = std::signal(SIGPIPE, SIG_IGN);
  struct Case {
    const char* name;
    bool go;      // INSTALL ALL pressed
    bool cancel;  // CANCEL while the need's original files come (served slowly)
  };
  for (const Case& c : {Case{"all", true, false}, Case{"not_pressed", false, false}, Case{"cancel", true, true}}) {
    const std::string dir = base + "/" + c.name;
    for (const char* d : {"/api", "/games", "/wd/music", "/tmp", "/rel"}) fs::create_directories(dir + d, ec);
    std::ofstream(dir + "/wd/music/track02.wav") << "x";
    for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
      std::ofstream(dir + "/api/" + repo + ".json") << "[]";
    // Each stand-in game in its release's .zip: its status (files in or not), its setup taking the original files.
    uint64_t packages = 0;
    for (const char* key : {"btneed", "btech"}) {
      const std::string k = key, repo = k == "btech" ? "battletech-re" : "btneed-re";
      const std::string sh = "#!/bin/sh\nR='" + dir + "'\necho \"" + k + " $*\" >> \"$R/asked\"\ncase \"$1 $2\" in\n"
                             "'--status ') if [ -f \"$R/" + k + "-in\" ]; then ST=ready; else ST=missing; fi\n"
                             "  echo '{\"kit\": 1, \"game\": \"" + k + "\", \"version\": \"0.1.0\", \"files\": {\"state\": \"'$ST'\", \"where\": \"'\"$R\"'/" + k +
                             "\"}, \"first_run\": {\"pending\": []}, \"needs\": [], \"setup\": 1}';;\n"
                             "'--setup --search') echo '{\"done\": true, \"ok\": true, \"path\": \"\"}';;\n"
                             "'--setup --look') echo '{\"done\": true, \"ok\": true, \"words\": \"A copy.\", \"into\": \"'\"$R\"'/" + k + "\"}';;\n"
                             "'--setup --install') : > \"$R/" + k + "-in\"; echo '{\"done\": true, \"ok\": true, \"where\": \"'\"$R\"'/" + k +
                             "\", \"summary\": \"" + k + " is set up.\"}';;\n*) : > \"$R/played\";;\nesac\nexit 0\n";
      const std::string zip = dir + "/rel/" + k + "-v0.1.0-test.zip";
      archive* a = archive_write_new();
      archive_write_set_format_zip(a);
      archive_write_open_filename(a, zip.c_str());
      archive_entry* e = archive_entry_new();
      archive_entry_set_pathname(e, key);
      archive_entry_set_size(e, static_cast<la_int64_t>(sh.size()));
      archive_entry_set_filetype(e, AE_IFREG);
      archive_entry_set_perm(e, 0755);
      archive_write_header(a, e);
      archive_write_data(a, sh.data(), sh.size());
      archive_entry_free(e);
      archive_write_close(a);
      archive_write_free(a);
      const std::string zbytes = read(zip);
      packages += zbytes.size();
      std::ofstream(dir + "/rel/" + k + "-SHA256SUMS") << rekit::sha256_hex(reinterpret_cast<const uint8_t*>(zbytes.data()), zbytes.size()) << "  " << k << "-v0.1.0-test.zip\n";
      std::ofstream(dir + "/api/" + repo + ".json")
          << "[{\"tag_name\": \"" << k << "-v0.1.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"" << k
          << "-v0.1.0-test.zip\", \"size\": " << zbytes.size() << ", \"browser_download_url\": \"file://" << zip << "\"}, {\"name\": \"SHA256SUMS\", "
          << "\"size\": 10, \"browser_download_url\": \"file://" << dir << "/rel/" << k << "-SHA256SUMS\"}]}]";
    }
    const std::string src = dir + "/need-disc.zip";
    std::thread server;
    if (c.cancel) {
      EXPECT(::mkfifo(src.c_str(), 0600) == 0);
      server = feed(src, good, 4096, 150);
    } else {
      std::ofstream(src, std::ios::binary) << good;
    }
    auto game = [](const char* key, const char* name, const char* repo, int order, const std::string& more) {
      return std::string("{\"key\": \"") + key + "\", \"family\": \"bt\", \"order\": " + std::to_string(order) + ", \"state\": \"released\", \"name\": \"" + name +
             "\", \"title\": \"T\", \"heading\": \"H\", \"button\": \"B\", \"description\": \"A line.\", \"repo\": \"" + repo + "\", \"tag_prefix\": \"" + key +
             "-v\", \"program\": \"" + key + "\", \"assets\": {\"windows\": \"{tag}-test.zip\", \"mac\": \"{tag}-test.zip\", \"linux\": \"{tag}-test.zip\"}, \"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"" + more + "}";
    };
    std::ofstream(dir + "/catalog.json")
        << "{\"catalog\": 1, \"revision\": 4, \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": ["
        << game("btneed", "Need Rebuild", "btneed-re", 7,
                ", \"original\": [{\"url\": \"file://" + src + "\", \"sha256\": \"" + good_sum + "\", \"size\": 300000, \"name\": \"need disc.zip\"}]")
        << ", " << game("btech", "BattleTech Rebuild", "battletech-re", 8, ", \"needs\": [\"btneed\"]") << "]}";
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
        {"MW3_LAUNCHER_FRAMES", c.cancel ? "900" : "600"}, {"MW3_LAUNCHER_GAME_INSTALL", "btech"}, {"MW3_NO_IMPORT", "1"}, {"TMPDIR", dir + "/tmp"},
        {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    if (c.go) env.push_back({"MW3_LAUNCHER_NEEDS_GO", "1"});
    if (c.cancel) env.push_back({"MW3_LAUNCHER_CANCEL_AT", "original:btneed"});
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/launcher.log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    stop = true;
    if (server.joinable()) server.join();
    stop = false;
    const std::string log = read(dir + "/launcher.log"), asked = read(dir + "/asked");
    std::printf("needs, %s:\n", c.name);
    for (const char* what : {"needs: ", "job: BattleTech", "games: bt", "original: bt", "CANCEL pressed"})
      for (size_t a = 0; (a = log.find(what, a)) != std::string::npos; ++a) std::printf("    %s\n", log.substr(a, log.find('\n', a) - a).c_str());
    char up_to[64];
    std::snprintf(up_to, sizeof up_to, "Up to %.1f MB.", static_cast<double>(packages + good.size()) / 1e6);
    EXPECT(has(log, (std::string("needs: BattleTech Rebuild needs Need Rebuild. Install both? ") + up_to).c_str()));
    const size_t need_at = log.find("games: btneed now btneed-v0.1.0 at "), game_at = log.find("games: btech now btech-v0.1.0 at ");
    if (!c.go) {
      EXPECT(need_at == std::string::npos && game_at == std::string::npos && !has(log, "job: "));
    } else if (!c.cancel) {
      EXPECT(need_at != std::string::npos && game_at != std::string::npos && need_at < game_at);  // the need first
      EXPECT(has(log, "original: btneed: set up at ") && fs::exists(dir + "/btneed-in", ec));
      // One job for the press: the need's package, its original files and their setup, then the game.
      EXPECT(has(log, "job: BattleTech Rebuild: game:btneed ") && has(log, ", original:btneed 0.3 MB, setup:btneed, game:btech "));
      size_t jobs = 0;
      for (size_t a = 0; (a = log.find(" in all)\n", a)) != std::string::npos; ++a) ++jobs;  // each job's first line
      EXPECT(jobs == 1 && !has(log, "job: Need Rebuild: "));
    } else {
      EXPECT(has(log, "CANCEL pressed during original:btneed") && need_at != std::string::npos && game_at == std::string::npos);
      EXPECT(has(log, "original: btneed: not set up: ") && !fs::exists(dir + "/btneed-in", ec));
    }
    EXPECT(!fs::exists(dir + "/played", ec));  // DOWNLOAD never starts a game
  }
  std::signal(SIGPIPE, pipe_was);
  if (!check::failures) fs::remove_all(base, ec);
}

// A game installed whose original files are missing (2.3.0, docs/launcher.md, Original files on their own): fetched
// without a press when the catalog lists a source (installed before the source was listed, as MechWarrior 1 Remake's
// before revision 6; or a linked copy), once: a failed download is not tried again (its card says GET GAME FILES).
// A check run fetches only with MW3_LAUNCHER_AUTO_ORIGINAL. A card a need blocks says what it lacks (GET <GAME>, the
// tooltip listing it), and its press asks the needs question for the need alone, then installs it; a need with no
// release is named in the question with its reason, and INSTALL ANYWAY installs the game alone.
TEST(sdl_program_launcher_fetches_missing_original_files_and_names_what_blocks_a_card) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string base = std::string(MW3_TEST_TMP) + "/launcher_blocked";
  fs::remove_all(base, ec);
  const std::string good(300000, 'o');
  const std::string good_sum = rekit::sha256_hex(reinterpret_cast<const uint8_t*>(good.data()), good.size());
  const std::string bad_sum(64, '0');
  auto read = [](const std::string& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  auto count = [](const std::string& log, const char* what) {
    size_t n = 0;
    for (size_t a = 0; (a = log.find(what, a)) != std::string::npos; ++a) ++n;
    return n;
  };
  struct Case {
    const char* name;
    bool installed;        // btech installed by a first run (its catalog then listing no source)
    bool linked;           // btech a linked copy instead
    const char* sum;       // btech's source's SHA-256 in the second run ("" none listed)
    bool automatic;        // MW3_LAUNCHER_AUTO_ORIGINAL in the second run
    bool needs;            // btech needs btneed in the second run's catalog
    bool need_released;    // btneed has a release
    const char* press;     // MW3_LAUNCHER_PRESS in the second run ("" none)
    bool install;          // the second run is btech's first DOWNLOAD instead (MW3_LAUNCHER_GAME_INSTALL)
    bool shared = false;   // btech's --setup --shared copies another game's install of the same files
    bool own_copy = false; // btech's --setup --search finds the player's own copy
    bool search_hangs = false;  // btech's search says nothing until it is told to stop (its card's CANCEL)
    bool stale = false;         // btech's source in the older catalog in use (revision 4); the start's fetch (revision 5) lists none: nothing may be fetched (BT-63)
  };
  const Case cases[] = {
      {"installed", true, false, good_sum.c_str(), true, false, true, "", false},
      {"linked", false, true, good_sum.c_str(), true, false, true, "", false},
      {"failed", true, false, bad_sum.c_str(), true, false, true, "", false},
      {"check_run", true, false, good_sum.c_str(), false, false, true, "", false},
      {"need", true, false, "", false, true, true, "BTECH", false},
      {"need_failed", false, false, "", false, true, false, "", true},
      {"shared", true, false, good_sum.c_str(), true, false, true, "", false, true},
      {"own_copy", true, false, good_sum.c_str(), true, false, true, "", false, false, true},
      {"search_cancel", true, false, good_sum.c_str(), true, false, true, "BTECH CANCEL", false, false, false, true},
      {"stale_cache", true, false, "", true, false, true, "", false, false, false, false, true},
  };
  for (const Case& c : cases) {
    const std::string dir = base + "/" + c.name;
    for (const char* d : {"/api", "/games", "/wd/music", "/tmp", "/rel", "/copy"}) fs::create_directories(dir + d, ec);
    std::ofstream(dir + "/wd/music/track02.wav") << "x";
    std::ofstream(dir + "/disc.zip", std::ios::binary) << good;
    for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
      std::ofstream(dir + "/api/" + repo + ".json") << "[]";
    for (const char* key : {"btneed", "btech"}) {  // the stand-ins, as in the needs check: their status, their setup
      const std::string k = key, repo = k + "-re";
      const std::string sh = "#!/bin/sh\nR='" + dir + "'\necho \"" + k + " $*\" >> \"$R/asked\"\ncase \"$1 $2\" in\n"
                             "'--status ') if [ -f \"$R/" + k + "-in\" ]; then ST=ready; else ST=missing; fi\n"
                             "  echo '{\"kit\": 1, \"game\": \"" + k + "\", \"version\": \"0.1.0\", \"files\": {\"state\": \"'$ST'\", \"where\": \"'\"$R\"'/" + k +
                             "\"}, \"first_run\": {\"pending\": []}, \"needs\": [], \"setup\": " + (c.shared && k == "btech" ? "2" : "1") + "}';;\n"
                             // --shared served only where the status says setup 2; elsewhere, as every release before it,
                             // the unknown verb starts the game (played): the launcher must not ask it
                             + (c.shared && k == "btech"
                                    ? "'--setup --shared') : > \"$R/btech-in\"; echo '{\"done\": true, \"ok\": true, \"where\": \"'\"$R\"'/btech\", "
                                      "\"summary\": \"Copied from your other game.\"}';;\n"
                                    : "") +
                             (c.search_hangs && k == "btech" ? "'--setup --search') : > \"$R/searching\"; read -r l; echo \"$l\" > \"$R/told\"; exit 0;;\n" :
                              c.own_copy && k == "btech" ? "'--setup --search') echo '{\"done\": true, \"ok\": true, \"path\": \"'\"$R\"'/mycopy\"}';;\n"
                                                         : "'--setup --search') echo '{\"done\": true, \"ok\": true, \"path\": \"\"}';;\n") +
                             "'--setup --look') echo '{\"done\": true, \"ok\": true, \"words\": \"A copy.\", \"into\": \"'\"$R\"'/" + k + "\"}';;\n"
                             "'--setup --install') : > \"$R/" + k + "-in\"; echo '{\"done\": true, \"ok\": true, \"where\": \"'\"$R\"'/" + k +
                             "\", \"summary\": \"" + k + " is set up.\"}';;\n*) : > \"$R/played\";;\nesac\nexit 0\n";
      if (k == "btech" && c.linked) {
        std::ofstream(dir + "/copy/btech") << sh;
        fs::permissions(dir + "/copy/btech", fs::perms::owner_all, ec);
        std::ofstream(dir + "/wd/mw3.cfg") << "link_btech=" << dir << "/copy/btech\n";
      }
      const std::string zip = dir + "/rel/" + k + "-v0.1.0-test.zip";
      archive* a = archive_write_new();
      archive_write_set_format_zip(a);
      archive_write_open_filename(a, zip.c_str());
      archive_entry* e = archive_entry_new();
      archive_entry_set_pathname(e, key);
      archive_entry_set_size(e, static_cast<la_int64_t>(sh.size()));
      archive_entry_set_filetype(e, AE_IFREG);
      archive_entry_set_perm(e, 0755);
      archive_write_header(a, e);
      archive_write_data(a, sh.data(), sh.size());
      archive_entry_free(e);
      archive_write_close(a);
      archive_write_free(a);
      const std::string zbytes = read(zip);
      std::ofstream(dir + "/rel/" + k + "-SHA256SUMS") << rekit::sha256_hex(reinterpret_cast<const uint8_t*>(zbytes.data()), zbytes.size()) << "  " << k << "-v0.1.0-test.zip\n";
      std::ofstream(dir + "/api/" + repo + ".json")
          << "[{\"tag_name\": \"" << k << "-v0.1.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"" << k
          << "-v0.1.0-test.zip\", \"size\": " << zbytes.size() << ", \"browser_download_url\": \"file://" << zip << "\"}, {\"name\": \"SHA256SUMS\", "
          << "\"size\": 10, \"browser_download_url\": \"file://" << dir << "/rel/" << k << "-SHA256SUMS\"}]}]";
    }
    if (!c.need_released) std::ofstream(dir + "/api/btneed-re.json") << "[]";
    auto game = [](const char* key, const char* name, const char* button, int order, const std::string& more) {
      return std::string("{\"key\": \"") + key + "\", \"family\": \"bt\", \"order\": " + std::to_string(order) + ", \"state\": \"released\", \"name\": \"" + name +
             "\", \"title\": \"T\", \"heading\": \"H\", \"button\": \"" + button + "\", \"description\": \"A line.\", \"repo\": \"" + key + "-re\", \"tag_prefix\": \"" +
             key + "-v\", \"program\": \"" + key + "\", \"assets\": {\"windows\": \"{tag}-test.zip\", \"mac\": \"{tag}-test.zip\", \"linux\": \"{tag}-test.zip\"}, " +
             "\"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"" + more + "}";
    };
    auto source = [&](const std::string& sum) {
      return ", \"original\": [{\"url\": \"file://" + dir + "/disc.zip\", \"sha256\": \"" + sum + "\", \"size\": 300000, \"name\": \"disc.zip\"}]";
    };
    auto catalog = [&](bool second) {
      std::string btech;
      if (second && *c.sum) btech += source(c.sum);
      if (second && c.needs) btech += ", \"needs\": [\"btneed\"]";
      std::ofstream(dir + "/catalog.json")
          << "{\"catalog\": 1, \"revision\": " << (second ? 5 : 4) << ", \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": ["
          << game("btneed", "Need Rebuild", "BTNEED", 7, source(good_sum)) << ", " << game("btech", "BattleTech Rebuild", "BTECH", 8, btech) << "]}";
    };
    auto run = [&](const char* log_name, const std::vector<std::pair<std::string, std::string>>& more) {
      std::vector<std::pair<std::string, std::string>> env{
          {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
          {"MW3_LAUNCHER_FRAMES", "600"}, {"MW3_NO_IMPORT", "1"}, {"TMPDIR", dir + "/tmp"}, {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""},
          {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
      env.insert(env.end(), more.begin(), more.end());
      // Each put back as it was (TMPDIR, and MW3_BUILTIN_CATALOG_FILE, which tests/main.cpp sets for every test after).
      std::vector<std::pair<std::string, std::optional<std::string>>> was;
      for (const auto& [k, v] : env)
        if (const char* old = std::getenv(k.c_str())) was.push_back({k, std::string(old)});
        else was.push_back({k, std::nullopt});
      for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
      const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/" + log_name);
      for (auto it = was.rbegin(); it != was.rend(); ++it)
        if (it->second) setenv(it->first.c_str(), it->second->c_str(), 1);
        else unsetenv(it->first.c_str());
      int status = 0;
      EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
      return read(dir + "/" + log_name);
    };
    if (c.installed) {
      catalog(false);
      const std::string first = run("first.log", {{"MW3_LAUNCHER_GAME_INSTALL", "btech"}});
      EXPECT(has(first, "games: btech now btech-v0.1.0 at ") && !fs::exists(dir + "/btech-in", ec));  // installed without its files
    }
    if (c.stale) {  // the built-in (an older launcher's, or an old cache) is revision 4 with btech's source; the start's fetch (5) drops it
      std::string b = read(std::string(MW3_TEST_FIXTURES) + "/builtin-catalog.json");
      b.replace(b.find("\"revision\": 1"), 13, "\"revision\": 4");
      b.replace(b.find("\"order\": 3}\n  ]"), 15, "\"order\": 3},\n    {\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}\n  ]");
      b.insert(b.rfind(']'), ",\n" + game("btneed", "Need Rebuild", "BTNEED", 7, source(good_sum)) + ", " + game("btech", "BattleTech Rebuild", "BTECH", 8, source(good_sum)) + "\n  ");
      std::ofstream(dir + "/builtin.json") << b;
    }
    catalog(true);
    std::vector<std::pair<std::string, std::string>> more;
    if (c.stale) more.push_back({"MW3_BUILTIN_CATALOG_FILE", dir + "/builtin.json"}), more.push_back({"MW3_CATALOG_START", "late"}), more.push_back({"MW3_CATALOG_FETCH_DELAY_MS", "2500"}), more.push_back({"MW3_LAUNCHER_FRAMES", "3000"});
    if (c.automatic) more.push_back({"MW3_LAUNCHER_AUTO_ORIGINAL", "1"});
    if (*c.press) more.push_back({"MW3_LAUNCHER_PRESS", c.press});
    const std::string searching = dir + "/searching";
    if (c.search_hangs) more.push_back({"MW3_LAUNCHER_PRESS_WHEN", searching.c_str()});  // its CANCEL once the search is running
    if (*c.press && c.needs) more.push_back({"MW3_LAUNCHER_NEEDS_GO", "1"});
    if (c.install) more.push_back({"MW3_LAUNCHER_GAME_INSTALL", "btech"}), more.push_back({"MW3_LAUNCHER_NEEDS_GO", "1"});
    const std::string log = run("launcher.log", more);
    std::printf("blocked, %s:\n", c.name);
    for (const char* what : {"original: bt", "card BT", "needs: ", "pressed ", "games: bt", "focus ", "screen game", "game files"})
      for (size_t a = 0; (a = log.find(what, a)) != std::string::npos; ++a) std::printf("    %s\n", log.substr(a, log.find('\n', a) - a).c_str());
    const size_t fetched = count(log, "original: btech: its game files are missing: fetched without a press");
    const std::string name = c.name;
    if (name == "installed" || name == "linked") {
      EXPECT(has(log, "original: btech: --shared not asked: its setup (1) does not serve it") && has(log, "original: no copy of yours found"));
      EXPECT(fetched == 1 && has(log, "original: btech: getting its original game files (1 sources: 1 original, 0 compact), on its card"));
      EXPECT(has(log, "original: btech: set up at ") && fs::exists(dir + "/btech-in", ec));
      EXPECT(has(log, "card BTECH: CANCEL") || has(log, "card BTECH: GET GAME FILES"));  // the card, not the work screen
      EXPECT(!has(log, "screen work"));
    } else if (name == "stale_cache") {  // the cached revision 4 lists a source, the start's fetch does not: nothing is downloaded
      EXPECT(has(log, "catalog: the start's fetch left to the launcher's own") && has(log, "catalog: fetched again (the start)"));
      EXPECT(fetched == 0 && !has(log, "getting its original game files") && !fs::exists(dir + "/btech-in", ec));
      EXPECT(!has(log, "GETTING THE ORIGINAL") && !fs::exists(dir + "/tmp/MW3-Rebuild-originals", ec));
    } else if (name == "failed") {
      EXPECT(fetched == 1 && has(log, "original: btech: not set up: ") && !fs::exists(dir + "/btech-in", ec));  // once, not again
      EXPECT(has(log, "card BTECH: GET GAME FILES (Missing: its game files)"));
    } else if (name == "check_run") {
      EXPECT(fetched == 0 && !has(log, "GETTING THE ORIGINAL") && !fs::exists(dir + "/btech-in", ec));
      EXPECT(has(log, "card BTECH: GET GAME FILES (Missing: its game files)"));
    } else if (name == "need") {
      EXPECT(has(log, "card BTECH: GET NEED REBUILD (Missing: Need Rebuild)") && has(log, "pressed BTECH"));
      // BT-112: its SET UP opens its page at the first missing GAME FILES row (its own: nothing of its files yet), the
      // need's row under it with LOCATE opening that page (BT-117); nothing is installed from the card.
      EXPECT(has(log, "screen game: SETTINGS, WHAT'S NEW, LOCATE THE REBUILD, UNINSTALL, GAME FILES, T FILES, ") && has(log, "focus GAME FILES\n") && !has(log, "needs: BattleTech Rebuild needs"));
      EXPECT(has(log, "game files: T | missing | Missing. Locate your own copy. | LOCATE\n") &&
             has(log, "game files: T | missing | Missing. Need Rebuild isn't installed yet. | LOCATE DOWNLOAD (dim)\n"));  // its source: dim till installed
      EXPECT(!has(log, "games: btneed now") && !fs::exists(dir + "/btneed-in", ec));
    } else if (name == "shared") {  // another game's install copied: nothing downloaded, nothing handed over
      EXPECT(fetched == 1 && has(log, "original: copied from another game's install at ") && fs::exists(dir + "/btech-in", ec));
      const std::string asked = read(dir + "/asked");
      EXPECT(has(asked, "btech --setup --shared") && !has(asked, "btech --setup --look") && !fs::exists(dir + "/tmp/MW3-Rebuild-originals", ec));
    } else if (name == "search_cancel") {  // a silent search: the window goes on (its CANCEL pressed from the run loop) and stops it
      EXPECT(fetched == 1 && has(log, "pressed BTECH CANCEL (its card: Looking for your copy of the game)") && has(log, "original: btech: not set up: canceled"));
      EXPECT(!fs::exists(dir + "/btech-in", ec) && !fs::exists(dir + "/tmp/MW3-Rebuild-originals", ec));
      EXPECT(has(log, "card BTECH: GET GAME FILES (Missing: its game files)"));  // after the cancel, not tried again
      EXPECT(read(dir + "/told") == "cancel\n");  // told by the window, not left to run out its time
      EXPECT(!has(log, "original: no copy of yours found") && !has(read(dir + "/asked"), "--setup --look"));  // nothing after the cancel
    } else if (name == "own_copy") {  // the player's copy found by the game's own search: set up from it, nothing downloaded
      EXPECT(fetched == 1 && has(log, "original: your own copy at ") && has(log, "/mycopy set up: nothing downloaded"));
      const std::string asked = read(dir + "/asked");
      EXPECT(has(asked, ("btech --setup --install " + dir + "/mycopy").c_str()) && fs::exists(dir + "/btech-in", ec));
      EXPECT(!has(asked, "MW3-Rebuild-originals") && !fs::exists(dir + "/tmp/MW3-Rebuild-originals", ec));
    } else if (name == "need_failed") {
      EXPECT(has(log, "needs: btech needs btneed, which cannot be installed from here now ("));
      EXPECT(has(log, "needs: BattleTech Rebuild needs Need Rebuild, which can't be downloaded right now (") &&
             has(log, "). Install BattleTech Rebuild on its own?"));
      EXPECT(has(log, "games: btech now btech-v0.1.0 at ") && !has(log, "games: btneed now"));  // INSTALL ANYWAY: the game alone
    }
    EXPECT(!fs::exists(dir + "/played", ec));  // nothing here starts a game
    if (!c.shared) EXPECT(!has(read(dir + "/asked"), "--setup --shared"));  // a setup 1 game is never asked it
  }
  if (!check::failures) fs::remove_all(base, ec);
}

// One bar for a DOWNLOAD (2026-11-27, docs/launcher.md, One bar for a press), served slowly (FIFOs fed at a pace):
// the game's .zip and its original files (the catalog's size and note) one rising total, each part named on the smaller
// line, the speed once settled, then the setup; a status that says the game has its files leaves the original out
// (said, the total smaller); CANCEL while the original comes keeps the game installed and leaves no .part.
TEST(sdl_program_launcher_shows_one_bar_for_a_download) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string base = std::string(MW3_TEST_TMP) + "/launcher_one_bar";
  fs::remove_all(base, ec);
  fs::create_directories(base + "/src", ec);
  const std::string good(300000, 'o');
  const std::string good_sum = rekit::sha256_hex(reinterpret_cast<const uint8_t*>(good.data()), good.size());
  std::ofstream(base + "/src/good.zip", std::ios::binary) << good;
  std::string pad(200000, '\0');  // the game's .zip about 0.2 MB: bytes that do not compress
  uint32_t x = 12345;
  for (char& c : pad) x = x * 1103515245u + 12345u, c = static_cast<char>(x >> 24);
  auto read = [](const std::string& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  struct Run {
    std::string log;
    bool exited = false;
    std::string dir;
  };
  // A slow server: `bytes` into the FIFO `path`, `chunk` at a time every `ms`, once a reader opens it (curl's file://).
  std::atomic<bool> stop{false};
  auto feed = [&stop](const std::string& path, const std::string& bytes, size_t chunk, int ms) {
    return std::thread([&stop, path, bytes, chunk, ms] {
      int fd = -1;
      while (!stop && (fd = ::open(path.c_str(), O_WRONLY | O_NONBLOCK)) < 0) std::this_thread::sleep_for(std::chrono::milliseconds(20));
      if (fd < 0) return;
      ::fcntl(fd, F_SETFL, ::fcntl(fd, F_GETFL) & ~O_NONBLOCK);
      for (size_t at = 0; at < bytes.size() && !stop; at += chunk) {
        if (::write(fd, bytes.data() + at, std::min(chunk, bytes.size() - at)) < 0) break;  // its reader gone (a CANCEL)
        std::this_thread::sleep_for(std::chrono::milliseconds(ms));
      }
      ::close(fd);
    });
  };
  const auto pipe_was = std::signal(SIGPIPE, SIG_IGN);  // a CANCEL closes the reading end
  auto run = [&](const char* name, bool has_files, int original_ms, const char* cancel_at) {
    Run r;
    const std::string dir = r.dir = base + "/" + name;
    for (const char* d : {"/api", "/games", "/wd/music", "/tmp", "/rel"}) fs::create_directories(dir + d, ec);
    std::ofstream(dir + "/wd/music/track02.wav") << "x";
    if (has_files) std::ofstream(dir + "/files-in") << "x";
    for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
      std::ofstream(dir + "/api/" + repo + ".json") << "[]";
    const std::string sh = "#!/bin/sh\nR='" + dir + "'\necho \"$*\" >> \"$R/asked\"\ncase \"$1 $2\" in\n"
                           "'--status ') if [ -f \"$R/files-in\" ]; then ST=ready; else ST=missing; fi\n"
                           "  echo '{\"kit\": 1, \"game\": \"btech\", \"version\": \"0.1.0\", \"files\": {\"state\": \"'$ST'\"}, \"first_run\": {\"pending\": []}, "
                           "\"needs\": [], \"setup\": 1}';;\n"
                           "'--setup --search') echo '{\"done\": true, \"ok\": true, \"path\": \"\"}';;\n"
                           "'--setup --look') echo '{\"done\": true, \"ok\": true, \"words\": \"A copy of BattleTech.\", \"into\": \"'\"$R\"'/files\"}';;\n"
                           "'--setup --install') echo '{\"done\": false, \"at\": 500000, \"stage\": \"Copying the game files\", \"message\": \"\"}'; sleep 1\n"
                           "  : > \"$R/files-in\"; echo '{\"done\": true, \"ok\": true, \"where\": \"'\"$R\"'/files\", \"summary\": \"BattleTech is set up.\"}';;\n"
                           "*) : > \"$R/played\";;\nesac\nexit 0\n";
    const std::string zip = dir + "/rel/BT-btech-v0.1.0-test.zip";
    archive* a = archive_write_new();
    archive_write_set_format_zip(a);
    archive_write_open_filename(a, (zip + ".real").c_str());
    for (const auto& [path, bytes] : {std::pair<std::string, const std::string*>{"btech", &sh}, {"pad.bin", &pad}}) {
      archive_entry* e = archive_entry_new();
      archive_entry_set_pathname(e, path.c_str());
      archive_entry_set_size(e, static_cast<la_int64_t>(bytes->size()));
      archive_entry_set_filetype(e, AE_IFREG);
      archive_entry_set_perm(e, 0755);
      archive_write_header(a, e);
      archive_write_data(a, bytes->data(), bytes->size());
      archive_entry_free(e);
    }
    archive_write_close(a);
    archive_write_free(a);
    const std::string zbytes = read(zip + ".real");
    const std::string src = dir + "/good.zip";
    EXPECT(::mkfifo(zip.c_str(), 0600) == 0 && ::mkfifo(src.c_str(), 0600) == 0);
    std::ofstream(dir + "/rel/SHA256SUMS") << rekit::sha256_hex(reinterpret_cast<const uint8_t*>(zbytes.data()), zbytes.size()) << "  BT-btech-v0.1.0-test.zip\n";
    std::ofstream(dir + "/api/battletech-re.json")
        << "[{\"tag_name\": \"btech-v0.1.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"BT-btech-v0.1.0-test.zip\", "
           "\"size\": " << zbytes.size() << ", \"browser_download_url\": \"file://" << zip << "\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, "
           "\"browser_download_url\": \"file://" << dir << "/rel/SHA256SUMS\"}]}]";
    std::ofstream(dir + "/catalog.json")
        << "{\"catalog\": 1, \"revision\": 4, \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btech\", "
           "\"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"BattleTech Rebuild\", \"title\": \"BATTLETECH\", \"heading\": "
           "\"BATTLETECH\", \"button\": \"BATTLETECH\", \"description\": \"A line.\", \"repo\": \"battletech-re\", \"tag_prefix\": \"btech-v\", "
           "\"program\": \"btech\", \"assets\": {\"windows\": \"BT-{tag}-test.zip\", \"mac\": \"BT-{tag}-test.zip\", \"linux\": \"BT-{tag}-test.zip\"}, "
           "\"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\", \"original\": [{\"url\": \"file://" << src << "\", \"sha256\": \""
        << good_sum << "\", \"size\": " << good.size() << ", \"name\": \"BT disc.zip\", \"note\": \"a test server\"}]}]}";
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
        {"MW3_LAUNCHER_FRAMES", "1200"}, {"MW3_LAUNCHER_GAME_INSTALL", "btech"}, {"MW3_NO_IMPORT", "1"}, {"TMPDIR", dir + "/tmp"}, {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    if (cancel_at) env.push_back({"MW3_LAUNCHER_CANCEL_AT", cancel_at});
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    stop = false;
    std::thread zip_feed = feed(zip, zbytes, 16000, 150), src_feed = feed(src, good, 16000, original_ms);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/launcher.log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    int status = 0;
    r.exited = waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    stop = true;
    zip_feed.join(), src_feed.join();
    r.log = read(dir + "/launcher.log");
    std::printf("one bar, %s:\n", name);
    std::string last;
    for (size_t at = 0; (at = r.log.find("launcher: job: ", at)) != std::string::npos; ++at) {
      const std::string l = r.log.substr(at + 15, r.log.find('\n', at) - at - 15);
      const size_t bar = l.find(" | ");
      const std::string part = bar == std::string::npos ? l : l.substr(bar);
      if (part != last) std::printf("    %s\n", l.c_str());
      last = part;
    }
    return r;
  };
  // Every logged line's total, its fraction never falling, the parts named.
  auto lines = [](const std::string& log) {
    std::vector<std::string> out;
    for (size_t at = 0; (at = log.find("launcher: job: ", at)) != std::string::npos; ++at) out.push_back(log.substr(at + 15, log.find('\n', at) - at - 15));
    return out;
  };
  {  // the game, then its original files: one total, rising
    const Run r = run("total", false, 300, nullptr);  // the original's 0.3 MB over some 6 s: seconds of speed past the settle
    const std::vector<std::string> ls = lines(r.log);
    double last = -1;
    bool rising = true, totals = true, speed = false;
    std::string zip_mb;
    for (const std::string& l : ls) {
      const size_t open = l.rfind(" ("), of = l.find(" of ");
      if (l.find(" | ") != std::string::npos && open != std::string::npos) {
        const double f = std::atof(l.c_str() + open + 2);
        if (f < last) std::printf("    fell: %s\n", l.c_str());
        rising = rising && f >= last, last = f;
      }
      if (l.rfind("BattleTech Rebuild: ", 0) == 0 && of != std::string::npos) totals = totals && l.compare(of, 13, " of 0.5 MB \xc2\xb7") == 0;
      speed = speed || l.find(" KB/s \xc2\xb7 ") != std::string::npos;
    }
    EXPECT(r.exited && has(r.log, "job: BattleTech Rebuild: game:btech 0.2 MB, original:btech 0.3 MB, setup:btech (0.5 MB in all)"));
    EXPECT(rising && totals && speed);
    EXPECT(has(r.log, " | the game (0.2 MB) (") && has(r.log, " | the original game files from a test server (0.3 MB) (") &&
           has(r.log, "BattleTech Rebuild: Copying the game files | setting up ("));
    EXPECT(has(r.log, "job: ended at 0.5 of 0.5 MB: ") && has(r.log, "(1.000)\n") && has(r.log, "BattleTech is set up.") && fs::exists(r.dir + "/files-in"));
  }
  {  // its status says it has its files: the original left out, said
    const Run r = run("has-files", true, 150, nullptr);
    EXPECT(r.exited && has(r.log, "job: original:btech left out: BattleTech Rebuild has its game files already: nothing more to download (0.2 MB in all)"));
    EXPECT(has(r.log, "job: ended at 0.2 of 0.2 MB: ") && has(r.log, "| BattleTech Rebuild has its game files already: nothing more to download (1.000)"));
    EXPECT(!has(r.log, "work: GETTING THE ORIGINAL GAME FILES"));
  }
  {  // CANCEL while the original comes: the game installed, no .part, nothing set up
    const Run r = run("cancel", false, 400, "original:btech");
    EXPECT(r.exited && has(r.log, "CANCEL pressed during original:btech") && has(r.log, "games: btech now btech-v0.1.0 at "));
    bool part_left = false;
    for (const auto& e : fs::recursive_directory_iterator(r.dir + "/tmp", ec)) part_left = part_left || e.path().extension() == ".part" || e.path().filename() == "BT disc.zip";
    EXPECT(!part_left && !fs::exists(r.dir + "/files-in") && fs::exists(r.dir + "/games"));
    EXPECT(has(r.log, "job: ended at ") && !has(r.log, "BattleTech is set up."));
  }
  std::signal(SIGPIPE, pipe_was);
  if (!check::failures) fs::remove_all(base, ec);
}

// A catalog fetched while the launcher is open (2026-11-27, docs/launcher.md, A catalog fetched while open): put in use
// as soon as it lands and checks, never one start later; the list on screen at once, the new cards swapped in. A
// stand-in serves a newer catalog (signed by test key 1) adding a game. "open": the start's fetch on its thread (as a
// player's start; MW3_CATALOG_START=late), BATTLETECH added in that run. "install": one served while btech's original
// files are set up (its setup's --install puts revision 3 there and takes 3 s, a fetch every second) waits for the
// end, then adds BATTLETECH TWO. "check": no fetch at the start; CHECK FOR UPDATES fetches and adds BATTLETECH.
// "relaunch" (Mac, Linux): the launcher's own update installed (a DMG's app or the AppImage, MW3_UPDATE_TARGET) and
// started as it starts after an update (no arguments); the new one (a stand-in app running this build's launcher)
// finds the catalog newer than at the update and shows its card in its first run.
TEST(sdl_program_launcher_takes_a_catalog_while_open) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string base = std::string(MW3_TEST_TMP) + "/launcher_catalog_open";
  fs::remove_all(base, ec);
  fs::create_directories(base, ec);
  auto read = [](const std::string& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  auto line = [](const std::string& log, const std::string& head, bool last = false) {
    const size_t at = last ? log.rfind(head) : log.find(head);
    return at == std::string::npos ? std::string() : log.substr(at, log.find('\n', at) - at);
  };
  auto at = [](const std::string& log, const std::string& s) { return log.find(s); };
  const std::string good(200000, 'o');
  const std::string good_sum = rekit::sha256_hex(reinterpret_cast<const uint8_t*>(good.data()), good.size());
  std::ofstream(base + "/good.zip", std::ios::binary) << good;
  auto entry = [](const char* key, int order, const char* button, const char* repo, const std::string& original) {
    return std::string("{\"key\": \"") + key + "\", \"family\": \"bt\", \"order\": " + std::to_string(order) +
           ", \"state\": \"released\", \"name\": \"" + button + " Rebuild\", \"title\": \"" + button + "\", \"heading\": \"" + button +
           "\", \"button\": \"" + button + "\", \"description\": \"A line.\", \"repo\": \"" + repo + "\", \"tag_prefix\": \"" + key +
           "-v\", \"program\": \"" + key + "\", \"assets\": {\"windows\": \"BT-{tag}-test.zip\", \"mac\": \"BT-{tag}-test.zip\", \"linux\": "
           "\"BT-{tag}-test.zip\"}, \"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"" +
           (original.empty() ? std::string() : ", \"original\": " + original) + "}";
  };
  // Revision 2 adds BATTLETECH (its original files listed); 3 adds BATTLETECH TWO beside it.
  const std::string original = "[{\"url\": \"file://" + base + "/good.zip\", \"sha256\": \"" + good_sum + "\", \"size\": " +
                               std::to_string(good.size()) + ", \"name\": \"BT disc.zip\"}]";
  auto catalog = [&](int revision) {
    std::string games = entry("btech", 7, "BATTLETECH", "battletech-re", original);
    if (revision >= 3) games += ", " + entry("btwo", 8, "BATTLETECH TWO", "battletech-two-re", "");
    return "{\"catalog\": 1, \"revision\": " + std::to_string(revision) +
           ", \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [" + games + "]}";
  };
  std::ofstream(base + "/cat2.json") << catalog(2);
  std::ofstream(base + "/cat3.json") << catalog(3);
  sign_fixture(base + "/cat2.json", {1});
  sign_fixture(base + "/cat3.json", {1});
  // btech's release: a stand-in game whose setup's --install serves revision 3 and takes 3 s.
  auto release = [&](const std::string& dir) {
    for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re", "battletech-two-re"})
      std::ofstream(dir + "/api/" + repo + ".json") << "[]";
    std::string sh = "#!/bin/sh\nR='" + dir + "'\necho \"$*\" >> \"$R/asked\"\ncase \"$1 $2\" in\n"
                     "'--status ') if [ -f \"$R/files-in\" ]; then ST=ready; else ST=missing; fi\n"
                     "  echo '{\"kit\": 1, \"game\": \"btech\", \"version\": \"0.1.0\", \"files\": {\"state\": \"'$ST'\"}, \"first_run\": {\"pending\": []}, "
                     "\"needs\": [], \"setup\": 1}';;\n"
                     "'--setup --search') echo '{\"done\": true, \"ok\": true, \"path\": \"\"}';;\n"
                     "'--setup --look') echo '{\"done\": true, \"ok\": true, \"words\": \"A copy of BattleTech.\", \"into\": \"'\"$R\"'/files\"}';;\n"
                     "'--setup --install') cp '" + base + "/cat3.json' \"$R/served.json\"; cp '" + base + "/cat3.json.sig' \"$R/served.json.sig\"\n"
                     "  echo '{\"done\": false, \"at\": 500000, \"stage\": \"Copying\", \"message\": \"\"}'; sleep 3; : > \"$R/files-in\"\n"
                     "  echo '{\"done\": true, \"ok\": true, \"where\": \"'\"$R\"'/files\", \"summary\": \"BattleTech is set up.\"}';;\n"
                     "*) : > \"$R/played\";;\nesac\nexit 0\n";
    const std::string zip = dir + "/rel/BT-btech-v0.1.0-test.zip";
    archive* a = archive_write_new();
    archive_write_set_format_zip(a);
    archive_write_open_filename(a, zip.c_str());
    archive_entry* e = archive_entry_new();
    archive_entry_set_pathname(e, "btech");
    archive_entry_set_size(e, static_cast<la_int64_t>(sh.size()));
    archive_entry_set_filetype(e, AE_IFREG);
    archive_entry_set_perm(e, 0755);
    archive_write_header(a, e);
    archive_write_data(a, sh.data(), sh.size());
    archive_entry_free(e);
    archive_write_close(a);
    archive_write_free(a);
    const std::string zbytes = read(zip);
    std::ofstream(dir + "/rel/SHA256SUMS") << rekit::sha256_hex(reinterpret_cast<const uint8_t*>(zbytes.data()), zbytes.size()) << "  BT-btech-v0.1.0-test.zip\n";
    std::ofstream(dir + "/api/battletech-re.json")
        << "[{\"tag_name\": \"btech-v0.1.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"BT-btech-v0.1.0-test.zip\", "
           "\"size\": " << zbytes.size() << ", \"browser_download_url\": \"file://" << zip << "\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, "
           "\"browser_download_url\": \"file://" << dir << "/rel/SHA256SUMS\"}]}]";
  };
  struct Run {
    std::string log;
    bool exited = false;
  };
  auto run = [&](const char* name, const std::vector<std::pair<std::string, std::string>>& extra, int served, const std::string& frames) {
    const std::string dir = base + "/" + name;
    for (const char* d : {"/api", "/games", "/wd/music", "/tmp", "/rel"}) fs::create_directories(dir + d, ec);
    std::ofstream(dir + "/wd/music/track02.wav") << "x";
    release(dir);
    if (served) std::ofstream(dir + "/served.json") << read(base + "/cat" + std::to_string(served) + ".json");
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/served.json"},
        {"MW3_LAUNCHER_FRAMES", frames}, {"MW3_NO_IMPORT", "1"}, {"TMPDIR", dir + "/tmp"}, {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""},
        {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    env.insert(env.end(), extra.begin(), extra.end());
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/launcher.log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    int status = 0;
    Run r;
    r.exited = waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    r.log = read(dir + "/launcher.log");
    std::printf("catalog while open, %s:\n", name);
    for (const char* what : {"catalog: the built-in", "catalog: fetched again", "catalog: a newer one waits", "(fetched while open", "BattleTech is set up", "focus ", " frames, "})
      for (size_t a = 0; (a = r.log.find(what, a)) != std::string::npos; ++a) std::printf("    %s\n", r.log.substr(a, r.log.find('\n', a) - a).c_str());
    std::printf("    first %s\n    last  %s\n", line(r.log, "screen main: ").c_str(), line(r.log, "screen main: ", true).c_str());
    return r;
  };
  {  // open: the start's fetch lands while the built-in list is on screen
    const Run r = run("open", {{"MW3_CATALOG_START", "late"}}, 2, "600");
    EXPECT(r.exited && has(r.log, "catalog: the built-in one (revision 1)") && has(r.log, "catalog: fetched again (the start)"));
    EXPECT(has(r.log, "catalog: revision 2 in use (fetched while open"));
    EXPECT(!has(line(r.log, "screen main: "), "BATTLETECH") && has(line(r.log, "screen main: ", true), "BATTLETECH COVER, LAUNCHER SETTINGS, CHECK FOR UPDATES"));
    std::printf("    %s\n", line(r.log, "games: btech: ", true).c_str());
    EXPECT(has(r.log, "/api/battletech-re.json: answered") && has(r.log, "games: btech: "));  // its releases asked once it is known
  }
  {  // install: revision 3 served during btech's setup waits for its end
    const Run r = run("install", {{"MW3_LAUNCHER_GAME_INSTALL", "btech"}, {"MW3_CATALOG_EVERY_S", "1"}}, 2, "1500");
    const size_t waits = at(r.log, "catalog: a newer one waits: an install, an update or a setup is running");
    const size_t set_up = at(r.log, "BattleTech is set up."), used = at(r.log, "catalog: revision 3 in use (fetched while open");
    EXPECT(r.exited && has(r.log, "catalog: revision 2, fetched"));  // the start's (a check run's, before the window)
    EXPECT(waits != std::string::npos && set_up != std::string::npos && used != std::string::npos && waits < set_up && set_up < used);
    EXPECT(has(line(r.log, "screen main: ", true), "BATTLETECH COVER, BATTLETECH TWO COVER, LAUNCHER SETTINGS, CHECK FOR UPDATES"));
  }
  {  // check: nothing at the start; CHECK FOR UPDATES fetches and adds the card
    const Run r = run("check", {{"MW3_CATALOG_START", "none"}, {"MW3_LAUNCHER_NAV", "next,prev,prev,press"}}, 2, "600");
    EXPECT(r.exited && has(r.log, "focus CHECK FOR UPDATES\n") && !has(r.log, "catalog: fetched again (the start)"));
    EXPECT(has(r.log, "catalog: fetched again (CHECK FOR UPDATES)") && has(r.log, "catalog: revision 2 in use (fetched while open"));
    EXPECT(at(r.log, "catalog: fetched again (CHECK FOR UPDATES)") < at(r.log, "catalog: revision 2 in use (fetched while open"));
    EXPECT(!has(line(r.log, "screen main: "), "BATTLETECH") && has(line(r.log, "screen main: ", true), "BATTLETECH COVER, LAUNCHER SETTINGS, CHECK FOR UPDATES"));
  }
#if defined(__APPLE__) || defined(__linux__)
  {  // relaunch: the launcher's own update installed and started; the new one shows the catalog newer than at the update
    const std::string dir = base + "/relaunch";
    for (const char* d : {"/api", "/games", "/wd/music", "/tmp", "/rel", "/pkg"}) fs::create_directories(dir + d, ec);
    std::ofstream(dir + "/wd/music/track02.wav") << "x";
    release(dir);
    // The new launcher: this build's, started as after an update (no arguments of its own); it serves revision 2 first
    // (the catalog moved on while the update ran), and is told not to update again.
    const std::string start = "#!/bin/sh\nR='" + dir + "'\ncp '" + base + "/cat2.json' \"$R/served.json\"; cp '" + base + "/cat2.json.sig' \"$R/served.json.sig\"\n"
                              "unset MW3_LAUNCHER_UPDATE_GO MW3_UPDATE_TARGET MW3_UPDATE_API MW3_UPDATE_NO_RESTART MW3_LAUNCHER_NAV\n"
                              "MW3_CATALOG_START=late MW3_LAUNCHER_FRAMES=600 '" + std::string(MW3_LAUNCHER_BIN) + "' --write-dir \"$R/wd\" --window 640x480 "
                              "--nosound --hidden > \"$R/relaunched.log\" 2>&1\necho $? > \"$R/relaunched.done\"\n";
#if defined(__APPLE__)
    const std::string ours = "MW3-Rebuild-98.1.0-mac.dmg";
    const std::string target = dir + "/Applications/MW3 Rebuild.app";
    fs::create_directories(target + "/Contents/MacOS", ec);
    std::ofstream(target + "/Contents/MacOS/mw3launcher") << "#!/bin/sh\necho old\n";
    fs::create_directories(dir + "/dmg-src/MW3 Rebuild.app/Contents/MacOS", ec);
    std::ofstream(dir + "/dmg-src/MW3 Rebuild.app/Contents/MacOS/mw3launcher") << start;
    fs::permissions(dir + "/dmg-src/MW3 Rebuild.app/Contents/MacOS/mw3launcher", fs::perms::owner_all);
    std::ofstream(dir + "/dmg-src/MW3 Rebuild.app/Contents/Info.plist") << "<plist/>\n";
    const std::string make = "/usr/bin/hdiutil create -quiet -fs HFS+ -volname 'MW3 Rebuild' -srcfolder '" + dir + "/dmg-src' -format UDZO '" + dir + "/pkg/" + ours + "'";
    EXPECT(std::system(make.c_str()) == 0);
#else
    const std::string ours = "MW3-Rebuild-98.1.0-x86_64.AppImage";
    const std::string target = dir + "/MW3-Rebuild.AppImage";
    std::ofstream(target) << "#!/bin/sh\necho old\n";
    std::ofstream(dir + "/pkg/" + ours) << start;
#endif
    const std::string bytes = read(dir + "/pkg/" + ours);
    std::ofstream(dir + "/pkg/SHA256SUMS") << rekit::sha256_hex(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()) << "  " << ours << "\n";
    sign_fixture(dir + "/pkg/SHA256SUMS", {1});
    std::ofstream(dir + "/update.json")
        << "[{\"tag_name\": \"v98.1.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"" << ours << "\", \"size\": "
        << bytes.size() << ", \"browser_download_url\": \"file://" << dir << "/pkg/" << ours << "\"}, {\"name\": \"SHA256SUMS\", "
        << "\"browser_download_url\": \"file://" << dir << "/pkg/SHA256SUMS\"}, {\"name\": \"SHA256SUMS.sig\", \"browser_download_url\": \"file://"
        << dir << "/pkg/SHA256SUMS.sig\"}]}]";
    write_sources(dir + "/sources.json", {"file:///nowhere/catalog.json"}, {1});
    // Its temp on the system's volume, as a player's: macOS refuses a DMG mounted on an external volume's folder.
    const std::string sys_tmp = (fs::temp_directory_path(ec) / ("mw3-relaunch-" + std::to_string(getpid()))).string();
    fs::create_directories(sys_tmp, ec);
    const std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/served.json"},
        {"MW3_SOURCES_FILE", dir + "/sources.json"}, {"MW3_UPDATE_API", "file://" + dir + "/update.json"}, {"MW3_LAUNCHER_UPDATE_GO", "1"},
        {"MW3_LAUNCHER_NAV", "next,prev,prev,press"},  // CHECK FOR UPDATES, then UPDATE ALL (1)'s box, the launcher ticked
        {"MW3_UPDATE_TARGET", target}, {"MW3_LAUNCHER_FRAMES", "600"}, {"MW3_NO_IMPORT", "1"}, {"TMPDIR", sys_tmp}, {"MW3_PM_BIN", ""},
        {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/launcher.log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    for (int i = 0; i < 1200 && !fs::exists(dir + "/relaunched.done", ec); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    const std::string old_log = read(dir + "/launcher.log"), log = read(dir + "/relaunched.log");
    fs::remove_all(sys_tmp, ec);
    std::printf("catalog while open, relaunch:\n    %s\n    %s\n", line(old_log, "launcher: update: ").c_str(), line(old_log, "catalog: the built-in").c_str());
    for (const char* what : {"catalog: the built-in", "catalog: fetched again", "(fetched while open"})
      std::printf("    new: %s\n", line(log, what).c_str());
    std::printf("    new: first %s\n    new: last  %s\n", line(log, "screen main: ").c_str(), line(log, "screen main: ", true).c_str());
    if (!has(old_log, "starts again now"))
      for (const char* what : {"update", "UPDATE", "SHA256", "catalog"})
        for (size_t a = 0; (a = old_log.find(what, a)) != std::string::npos; a = old_log.find('\n', a))
          std::printf("    old: %s\n", old_log.substr(old_log.rfind('\n', a) + 1, old_log.find('\n', a) - old_log.rfind('\n', a) - 1).c_str());
    EXPECT(has(old_log, "launcher: update: Installed. The BattleTech launcher starts again now.") && !has(old_log, "BATTLETECH"));
    EXPECT(has(old_log, "job: The BattleTech launcher: launcher ") && has(old_log, " | the launcher's update ("));  // its one bar
    EXPECT(read(dir + "/relaunched.done") == "0\n" && has(log, "catalog: the built-in one (revision 1)"));
    // The update counted by the new launcher (2.1.0): the old one's note taken once; 98.1.0 is not this build, so dropped.
    EXPECT(has(log, "counts: an update note to 98.1.0, but this is ") && !fs::exists(dir + "/wd/launcher-updated.txt", ec));
    EXPECT(has(log, "catalog: revision 2 in use (fetched while open") && !has(line(log, "screen main: "), "BATTLETECH") &&
           has(line(log, "screen main: ", true), "BATTLETECH COVER, LAUNCHER SETTINGS, CHECK FOR UPDATES"));
  }
#endif
  if (!check::failures) fs::remove_all(base, ec);
}

// A present that does not wait for the display (macOS: a window not on screen) does not run away: 1.5.0 drew some 950
// frames a second behind a fullscreen game, and its drawables took tens of gigabytes. MW3_LAUNCHER_UNPACED stands in.
TEST(sdl_program_launcher_never_runs_away) {
  const LauncherRun r = run_launcher_with("launcher_unpaced", "exit 0", nullptr, {{"MW3_LAUNCHER_UNPACED", "1"}, {"MW3_LAUNCHER_FRAMES", "600"}},
                                          [](const std::string& d) {
                                            std::filesystem::create_directories(d + "/wd/music");
                                            std::ofstream(d + "/wd/music/track02.wav") << "x";
                                          }, false);
  const size_t at = r.log.find("600 frames, ");
  const double fps = at == std::string::npos ? -1 : std::atof(r.log.c_str() + at + 12);
  std::printf("unpaced: %.1f frames a second\n", fps);
  EXPECT(r.exited && fps > 10 && fps < 600);  // a tenth over the display's, at most a 500 Hz one's
}




// No Vulkan on Linux (a player on Arch, 1.1.1: the game's fatal box, "No supported SDL_GPU backend
// found!", until lib32-vulkan-intel brought the 64-bit driver along): the launcher, whose window needs
// no Vulkan, says what to install at its start and on PLAY, and never starts the game without it;
// TRY AGAIN checks again. MW3_VULKAN_CHECK answers for the checks (any system).
TEST(sdl_vulkan_help_names_the_packages) {
  const std::string none = sdlfe::vulkan_help(sdlfe::Vulkan::kOk, "MechWarrior 3");
  const std::string loader = sdlfe::vulkan_help(sdlfe::Vulkan::kNoLoader, "MechWarrior 3"), driver = sdlfe::vulkan_help(sdlfe::Vulkan::kNoDriver, "MechWarrior 3");
  auto has = [](const std::string& t, const char* w) { return t.find(w) != std::string::npos; };
  EXPECT(none.empty());
  for (const std::string* t : {&loader, &driver})
    for (const char* w : {"64-bit", "not the lib32", "vulkan-icd-loader", "vulkan-intel", "vulkan-radeon", "nvidia-utils",
                          "libvulkan1", "mesa-vulkan-drivers", "vulkan-loader"})
      EXPECT(has(*t, w));
  EXPECT(has(loader, "no Vulkan library") && has(driver, "no Vulkan driver"));
  setenv("MW3_VULKAN_CHECK", "noloader", 1);
  EXPECT(sdlfe::vulkan_check() == sdlfe::Vulkan::kNoLoader);
  setenv("MW3_VULKAN_CHECK", "nodriver", 1);
  EXPECT(sdlfe::vulkan_check() == sdlfe::Vulkan::kNoDriver);
  unsetenv("MW3_VULKAN_CHECK");
#if !defined(__linux__)
  EXPECT(sdlfe::vulkan_check() == sdlfe::Vulkan::kOk);  // only Linux draws through Vulkan
#endif
}

TEST(sdl_program_launcher_says_what_vulkan_needs_and_holds_play) {
  auto count = [](const std::string& log, const std::string& w) {
    int n = 0;
    for (size_t at = 0; (at = log.find(w, at)) != std::string::npos; ++at) ++n;
    return n;
  };
  const auto env = std::vector<std::pair<std::string, std::string>>{
      {"MW3_VULKAN_CHECK", "nodriver"}, {"MW3_LAUNCHER_FRAMES", "60"}, {"MW3_LAUNCHER_NAV", "next,press"}};
  const LauncherRun r = run_launcher_with("launcher_vulkan", "READY\nsleep 1", nullptr, env);
  const int said = count(r.log, "needs Vulkan graphics"), again = count(r.log, "Vulkan checked again: still missing");
  std::printf("  said %d times, checked again %d, the game started %d, exited %d\n", said, again, !r.args.empty(), r.exited);
  EXPECT(r.exited && r.args.empty() && !r.game_finished);  // the game never started
  EXPECT(said >= 2 && again == 1);                           // at the start, on PLAY and on TRY AGAIN
}

// A disk image attached read-only and unseen, its own checksum check (2-4 s on a file hdiutil has not seen) skipped
// only for a file whose SHA-256 the launcher checked against sums it trusts (BT-98); a file the player picked keeps it.
TEST(sdl_dmg_attach_skips_its_check_only_for_a_checked_file) {
  const std::vector<std::string> checked = sdlfe::dmg_attach_args("/m", "/f.dmg", true), picked = sdlfe::dmg_attach_args("/m", "/f.dmg", false);
  auto has_arg = [](const std::vector<std::string>& v, const char* a) { return std::find(v.begin(), v.end(), a) != v.end(); };
  for (const auto* v : {&checked, &picked}) {
    EXPECT(v->size() >= 8 && (*v)[0] == "/usr/bin/hdiutil" && (*v)[1] == "attach" && v->back() == "/f.dmg");
    EXPECT(has_arg(*v, "-nobrowse") && has_arg(*v, "-readonly") && has_arg(*v, "-noautoopen"));
    EXPECT(v->size() >= 3 && (*v)[v->size() - 3] == "-mountpoint" && (*v)[v->size() - 2] == "/m");
  }
  EXPECT(has_arg(checked, "-noverify") && !has_arg(picked, "-noverify") && checked.size() == picked.size() + 1);
}

// The system's picker blocks while it comes up (about a second on the Mac, 9 s
// seen on a cold start; docs/launcher.md, The picker's wait): the launcher
// shows a frame that says so first, then asks. MW3_LAUNCHER_PICKER=cancel
// answers the ask without a window; the frame at the ask is saved.
TEST(sdl_program_launcher_says_the_picker_is_opening_before_it_asks) {
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_picker_notice";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  std::filesystem::create_directories(dir + "/wd", ec);
  const std::string shot = dir + "/ask.bmp";
  // INSTALL FROM A DOWNLOADED FILE pressed on the main screen (b5: before, the raw port's PLAY ORIGINAL asked for its
  // folder here); music there, so no first notes come before it.
  std::filesystem::create_directories(dir + "/wd/music", ec);
  std::ofstream(dir + "/wd/music/track02.wav") << "x";
  setenv("MW3_LAUNCHER_INSTALL_FILE", "1", 1);
  setenv("MW3_GAMES_DIR", (dir + "/games").c_str(), 1);  // never this computer's own games folder
  setenv("MW3_LAUNCHER_PICKER", "cancel", 1);
  setenv("MW3_LAUNCHER_PICKER_SHOT", shot.c_str(), 1);
  setenv("MW3_LAUNCHER_FRAMES", "20", 1);
  const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/launcher.log");
  unsetenv("MW3_LAUNCHER_FRAMES");
  unsetenv("MW3_LAUNCHER_PICKER_SHOT");
  unsetenv("MW3_LAUNCHER_PICKER");
  unsetenv("MW3_GAMES_DIR"), unsetenv("MW3_LAUNCHER_INSTALL_FILE");
  int status = 0;
  const bool exited = waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0;
  std::ifstream f(dir + "/launcher.log");
  const std::string log((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  const size_t frame = log.find("first frame shown"), notice = log.find("the picker's notice shown"),
               asked = log.find("the file picker asked for"), answered = log.find("the picker answered (cancelled)");
  std::printf("the picker's notice: exited %d, first frame %d, notice %d, asked %d, answered %d\n", exited, frame != std::string::npos,
              notice != std::string::npos, asked != std::string::npos, answered != std::string::npos);
  EXPECT(exited);
  EXPECT(frame != std::string::npos && notice != std::string::npos && asked != std::string::npos && answered != std::string::npos);
  EXPECT(frame < notice && notice < asked && asked < answered);  // a frame on screen before the blocking call
  EXPECT(log.find("frames, ") != std::string::npos);            // and the launcher draws on after the answer
  // The frame at the ask carries the notice: its box's amber edge and dark inside, low in the middle.
  SDL_Surface* bmp = SDL_LoadBMP(shot.c_str());
  EXPECT(bmp != nullptr);
  if (bmp) {
    Uint8 r = 0, g = 0, b = 0, a = 0;
    EXPECT(bmp->w == 854 && bmp->h == 480);
    SDL_ReadSurfacePixel(bmp, 854 / 2 - 151, 480 - 26, &r, &g, &b, &a);
    std::printf("the notice's edge %d %d %d\n", r, g, b);
    EXPECT(r > 120 && r < 160 && g > 85 && g < 115 && b > 35 && b < 65);
    SDL_ReadSurfacePixel(bmp, 854 / 2 - 145, 480 - 38, &r, &g, &b, &a);
    EXPECT(r < 30 && g < 30 && b < 30);
    SDL_DestroySurface(bmp);
  }
  std::filesystem::remove_all(dir, ec);
}




// The game's own status before its first frame (its first start's movie
// import, sdl_child.h set_ready_status): on the launcher's status line in
// place of the wait's "not shown a picture yet".
TEST(sdl_program_launcher_shows_the_games_status) {
  const LauncherRun r = run_launcher_with("launcher_game_status", "STATUS\nsleep 2\nREADY\nsleep 1", "500");
  std::printf("a game importing: said %d, waited quietly %d, then its first frame %d\n",
              has(r.log, "the game says: Importing your movies (first start only): 3 of 19..."),
              !has(r.log, "no first frame from the game after"), has(r.log, "the launcher stays open"));
  EXPECT(r.exited && has(r.log, "the game says: Importing your movies (first start only): 3 of 19...") &&
         !has(r.log, "no first frame from the game after") && has(r.log, "the launcher stays open"));
}

// The launcher has no sounds (2.5.0, BT-105: its hover.wav and click.wav, made by a sound model, are gone): run
// without --nosound, it plays and loads nothing, and carries no .wav.
TEST(sdl_program_launcher_has_no_sounds) {
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_no_sounds";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  std::filesystem::create_directories(dir + "/wd", ec);
  const std::string log = dir + "/launcher.log";
  setenv("MW3_LAUNCHER_FRAMES", "5", 1);
  setenv("SDL_AUDIO_DRIVER", "dummy", 1);
  const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--hidden"}, log);
  unsetenv("MW3_LAUNCHER_FRAMES");
  unsetenv("SDL_AUDIO_DRIVER");
  int status = 0;
  EXPECT(pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
  std::ifstream f(log);
  const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  EXPECT(text.find("sounds from") == std::string::npos && text.find("launcher: font ") != std::string::npos);
  int wavs = 0;
  for (const auto& e : std::filesystem::directory_iterator(std::string(MW3_ASSETS_FOR_TESTS) + "/launcher", ec))
    wavs += e.path().extension() == ".wav";
  std::printf("  .wav files in assets/launcher: %d\n", wavs);
  EXPECT(wavs == 0);
}



#if !defined(_WIN32)

#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
#endif
#endif  // !_WIN32: the updater's own tests, from here to the Mac's install, run on Windows too (curl.exe, file://)

// The updater's fetch (docs/launcher.md, Updates, sitting 1): the system's curl as a child, its arguments an array.
// A file:// fixture read only when allowed (checks), a missing one said in curl's words, an http address refused.
// 2026-11-23: the launcher's checks flashed a console for each curl on Windows. A helper program starts
// quietly (on Windows SDL's background flag, CREATE_NO_WINDOW) and its real exit code still comes back (the flag
// alone reports 0, and curl's code is how a failed check is told).
TEST(sdl_update_helpers_start_quietly_with_their_exit_code) {
#if defined(_WIN32)
  const char* comspec = std::getenv("ComSpec");
  const std::string shell = comspec ? comspec : "C:\\Windows\\System32\\cmd.exe";
  const char* args[] = {shell.c_str(), "/c", "exit 3", nullptr};
#else
  const char* args[] = {"/bin/sh", "-c", "exit 3", nullptr};
#endif
  const SDL_PropertiesID props = SDL_CreateProperties();
  SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, const_cast<char**>(args));
  SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
  SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
  SDL_Process* p = sdlfe::start_quiet(props);
  SDL_DestroyProperties(props);
  EXPECT(p != nullptr);
  if (!p) return;
#if defined(_WIN32)
  EXPECT(SDL_GetBooleanProperty(SDL_GetProcessProperties(p), SDL_PROP_PROCESS_BACKGROUND_BOOLEAN, false));  // no console
#endif
  int code = -1;
  EXPECT(sdlfe::wait_quiet(p, true, &code));
  std::printf("  exit code %d\n", code);
  EXPECT(code == 3);
  SDL_DestroyProcess(p);
}

// A child's whole output read back (2026-11-28, launcher item 2): a status of 257 to 1023 bytes printed at once lost
// its end on Windows, read 256 bytes at a time through SDL's read-ahead (sdl_update.cpp kPipeRead), and Revenge's
// 334-byte status could not be read. Here 334, 700 and 5000 bytes, each written at once, then the process ends.
TEST(sdl_update_reads_a_programs_whole_output) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/whole_output";
  std::error_code ec;
  fs::create_directories(dir, ec);
  for (const size_t size : {size_t{334}, size_t{700}, size_t{5000}}) {
    std::string text = "{\"kit\": 1";
    while (text.size() + 1 < size) text += 'x';
    text += '}';
    const std::string file = dir + "/out" + std::to_string(size) + ".txt";
    std::ofstream(file, std::ios::binary) << text;
#if defined(_WIN32)
    const char* comspec = std::getenv("ComSpec");
    const std::vector<std::string> args = {comspec ? comspec : "C:\\Windows\\System32\\cmd.exe", "/c", "type", fs::path(file).make_preferred().string()};
#else
    const std::vector<std::string> args = {"/bin/cat", file};
#endif
    std::string said;
    sdlfe::Ran ran = sdlfe::Ran::kEnded;
    const int code = sdlfe::run_program(args, 20, &said, &ran, false);
    std::printf("  %zu bytes printed, %zu read (exit %d)\n", text.size(), said.size(), code);
    EXPECT(code == 0 && said == text);
  }
  if (!check::failures) fs::remove_all(dir, ec);
}

// A portable copy's own update (2026-11-28, launcher item 4): the release's zip, its BattleTech folder's files moved in
// over the copy's, a file of the player's kept. A replacement that cannot be put in place undoes it all; what an update
// left is cleared at the next start; the zip is the file asked for only by a portable copy.
TEST(sdl_update_replaces_a_portable_copy_in_place) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path dir = fs::path(MW3_TEST_TMP) / "update_portable";
  fs::remove_all(dir, ec);
#if defined(_WIN32)
  const std::string exe = "mw3launcher.exe";
#else
  const std::string exe = "mw3launcher";
#endif
  auto read = [](const fs::path& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  auto copy_at = [&](const std::string& name) {
    const fs::path c = dir / name;
    fs::create_directories(c / "assets" / "launcher", ec);
    for (const char* f : {"SDL3.dll", "README.txt", "assets/launcher/font.ttf"}) std::ofstream(c / f) << "old " << f;
    std::ofstream(c / exe) << "old launcher";
    std::ofstream(c / "my notes.txt") << "the player's";
    // The family folder's root: a game's folder beside the launcher, with an aside-looking file of its own.
    fs::create_directories(c / "MechWarrior 3" / "install", ec);
    std::ofstream(c / "MechWarrior 3" / "rebuild-game-folder.txt") << "mw3";
    std::ofstream(c / "MechWarrior 3" / "install" / "SDL3.dll.update-old") << "the game's";
    return c;
  };
  auto write_zip = [](const std::string& to, const std::vector<std::pair<std::string, std::string>>& entries) {
    archive* a = archive_write_new();
    archive_write_set_format_zip(a);
    archive_write_open_filename(a, to.c_str());
    for (const auto& [path, bytes] : entries) {
      archive_entry* e = archive_entry_new();
      archive_entry_set_pathname(e, path.c_str());
      archive_entry_set_size(e, static_cast<la_int64_t>(bytes.size()));
      archive_entry_set_filetype(e, AE_IFREG);
      archive_entry_set_perm(e, 0755);
      archive_write_header(a, e);
      archive_write_data(a, bytes.data(), bytes.size());
      archive_entry_free(e);
    }
    archive_write_close(a);
    archive_write_free(a);
  };
  const std::string zip = (dir / "MW3-Rebuild-9.0.0-win64.zip").string();
  fs::create_directories(dir, ec);
  write_zip(zip, {{"BattleTech/" + exe, "new launcher"}, {"BattleTech/SDL3.dll", "new SDL3.dll"},
                  {"BattleTech/assets/launcher/font.ttf", "new font"}, {"BattleTech/assets/launcher/new.png", "new png"},
                  {"BattleTech/portable.txt", "the zip's mark"}});
  // Replaced: every file of the zip in place, the player's kept, nothing aside left (nothing here is running).
  const fs::path good = copy_at("good");
  const sdlfe::Installed in = sdlfe::install_portable(zip, good.string());
  std::printf("portable: %s (%s)\n", in.words.c_str(), in.restart.c_str());
  EXPECT(in.ok && in.restart == (good / exe).string() && read(good / exe) == "new launcher" && read(good / "SDL3.dll") == "new SDL3.dll");
  EXPECT(read(good / "assets/launcher/font.ttf") == "new font" && read(good / "assets/launcher/new.png") == "new png");
  EXPECT(read(good / "README.txt") == "old README.txt" && read(good / "my notes.txt") == "the player's");
  EXPECT(!fs::exists(good / ".launcher-update", ec) && !fs::exists(good / (exe + ".update-old"), ec) && !fs::exists(good / ".launcher-update-old.txt", ec));
  auto game_kept = [&](const fs::path& c) {
    return read(c / "MechWarrior 3" / "rebuild-game-folder.txt") == "mw3" && read(c / "MechWarrior 3" / "install" / "SDL3.dll.update-old") == "the game's";
  };
  EXPECT(game_kept(good));
  // The zip's portable.txt stays out: a copy without one isn't made portable, one with its own keeps it as it was.
  EXPECT(!fs::exists(good / "portable.txt", ec));
  const fs::path marked = copy_at("marked");
  std::ofstream(marked / "portable.txt") << "the player's mark";
  EXPECT(sdlfe::install_portable(zip, marked.string()).ok && read(marked / exe) == "new launcher");
  EXPECT(read(marked / "portable.txt") == "the player's mark" && !fs::exists(marked / "portable.txt.update-old", ec));
  // One file that cannot be put in place (a file where the zip has a folder): all undone, the copy as it was.
  const fs::path bad = copy_at("bad");
  fs::remove_all(bad / "assets", ec);
  std::ofstream(bad / "assets") << "a file in the way";
  const sdlfe::Installed no = sdlfe::install_portable(zip, bad.string());
  std::printf("portable, blocked: %s\n", no.words.c_str());
  EXPECT(!no.ok && no.restart.empty() && no.words.find("this copy is as it was") != std::string::npos);
  EXPECT(read(bad / exe) == "old launcher" && read(bad / "SDL3.dll") == "old SDL3.dll" && read(bad / "assets") == "a file in the way" && game_kept(bad));
  EXPECT(!fs::exists(bad / ".launcher-update", ec) && !fs::exists(bad / (exe + ".update-old"), ec) && !fs::exists(bad / "SDL3.dll.update-old", ec));
  // A zip without the launcher in it: refused before anything moves.
  const std::string other = (dir / "other.zip").string();
  write_zip(other, {{"Game/game.exe", "x"}});
  EXPECT(!sdlfe::install_portable(other, good.string()).ok && read(good / exe) == "new launcher");
  // The next start: the leftovers the update listed (files it could not remove while they ran) removed, and nothing
  // else: not an aside-named file it never listed (the game's), not a listed path outside the copy.
  std::ofstream(good / (exe + ".update-old")) << "held";
  std::ofstream(good / "assets/launcher/x.png.update-old") << "held";
  std::ofstream(dir / "outside.update-old") << "not the copy's";
  std::ofstream(good / ".launcher-update-old.txt") << exe << ".update-old\nassets/launcher/x.png.update-old\n../outside.update-old\nmy notes.txt\n";
  setenv("MW3_UPDATE_PORTABLE", good.string().c_str(), 1);
  sdlfe::clear_update_leftovers();
  EXPECT(!fs::exists(good / (exe + ".update-old"), ec) && !fs::exists(good / "assets/launcher/x.png.update-old", ec) && read(good / "my notes.txt") == "the player's");
  EXPECT(read(dir / "outside.update-old") == "not the copy's" && game_kept(good) && !fs::exists(good / ".launcher-update-old.txt", ec));
  // The file asked for: the zip for a portable copy, the platform's own otherwise.
  upgrades::update::Release r;
  r.tag = "v9.0.0";
  for (const char* n : {"MW3-Rebuild-Setup-9.0.0.exe", "MW3-Rebuild-9.0.0-win64.zip", "MW3-Rebuild-9.0.0-mac.dmg", "MW3-Rebuild-9.0.0-x86_64.AppImage", "MW3-alone-v1.8.3-win64.zip"}) {
    upgrades::update::Asset a;
    a.name = n, a.url = std::string("file:///") + n;
    r.assets.push_back(a);
  }
  const upgrades::update::Asset* portable = sdlfe::self_asset(r);
  unsetenv("MW3_UPDATE_PORTABLE");
  EXPECT(portable && portable->name == "MW3-Rebuild-9.0.0-win64.zip");
  // By the folder (the test's own has no unins*.exe, so on Windows it reads as portable): a Setup's install, Inno's
  // uninstaller beside the program, takes the Setup on Windows; a folder without one the zip. Elsewhere the platform's.
  const fs::path setup_copy = dir / "setup_copy", plain_copy = dir / "plain_copy";
  fs::create_directories(setup_copy, ec), fs::create_directories(plain_copy, ec);
  std::ofstream(setup_copy / "unins000.exe") << "x";
  std::ofstream(setup_copy / exe) << "x", std::ofstream(plain_copy / exe) << "x";
  const upgrades::update::Asset* by_setup = sdlfe::self_asset_in(r, setup_copy.string());
  const upgrades::update::Asset* by_plain = sdlfe::self_asset_in(r, plain_copy.string());
#if defined(_WIN32)
  const std::string want_setup = "MW3-Rebuild-Setup-9.0.0.exe", want_plain = "MW3-Rebuild-9.0.0-win64.zip";
#elif defined(__APPLE__)
  const std::string want_setup = "MW3-Rebuild-9.0.0-mac.dmg", want_plain = want_setup;
#else
  const std::string want_setup = "MW3-Rebuild-9.0.0-x86_64.AppImage", want_plain = want_setup;
#endif
  EXPECT(by_setup && by_setup->name == want_setup && by_plain && by_plain->name == want_plain);
  if (!by_setup || !by_plain) std::printf("  by folder: %s, %s\n", by_setup ? by_setup->name.c_str() : "none", by_plain ? by_plain->name.c_str() : "none");
  else if (by_setup->name != want_setup || by_plain->name != want_plain) std::printf("  by folder: %s, %s\n", by_setup->name.c_str(), by_plain->name.c_str());
  if (!check::failures) fs::remove_all(dir, ec);
}

#if defined(_WIN32)
// A file of the copy held for a moment while the portable update replaces it (2026-12-01, release gate case 19: a
// scanner reading what was just written): waited out, each try logged; held past about 10 s, everything undone and the
// copy as it was. A handle without FILE_SHARE_DELETE keeps the file from being renamed, as the scanner's did.
TEST(sdl_update_portable_waits_out_a_held_file) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path dir = fs::path(MW3_TEST_TMP) / "update_portable_held";
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  auto read = [](const fs::path& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  const std::string zip = (dir / "BattleTech-Launcher-9.0.0-win64.zip").string();
  archive* a = archive_write_new();
  archive_write_set_format_zip(a);
  archive_write_open_filename(a, zip.c_str());
  for (const auto& [path, bytes] : std::vector<std::pair<std::string, std::string>>{
           {"BattleTech/mw3launcher.exe", "new launcher"}, {"BattleTech/SDL3.dll", "new SDL3.dll"}, {"BattleTech/README.txt", "new readme"}}) {
    archive_entry* e = archive_entry_new();
    archive_entry_set_pathname(e, path.c_str());
    archive_entry_set_size(e, static_cast<la_int64_t>(bytes.size()));
    archive_entry_set_filetype(e, AE_IFREG);
    archive_entry_set_perm(e, 0644);
    archive_write_header(a, e);
    archive_write_data(a, bytes.data(), bytes.size());
    archive_entry_free(e);
  }
  archive_write_close(a);
  archive_write_free(a);
  for (const auto& [hold_ms, goes_in] : {std::pair<int, bool>{3000, true}, {20000, false}}) {
    const fs::path c = dir / (goes_in ? "short" : "long");
    fs::create_directories(c, ec);
    for (const char* f : {"mw3launcher.exe", "SDL3.dll", "README.txt"}) std::ofstream(c / f) << "old " << f;
    HANDLE held = CreateFileW((c / "SDL3.dll").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    EXPECT(held != INVALID_HANDLE_VALUE);
    std::thread let_go([held, ms = hold_ms] {
      std::this_thread::sleep_for(std::chrono::milliseconds(ms));
      CloseHandle(held);
    });
    const auto t0 = std::chrono::steady_clock::now();
    const sdlfe::Installed in = sdlfe::install_portable(zip, c.string());
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    let_go.join();
    std::printf("portable, SDL3.dll held %d ms: %.1f s, %s\n", hold_ms, secs, in.words.c_str());
    if (goes_in)
      EXPECT(in.ok && read(c / "SDL3.dll") == "new SDL3.dll" && read(c / "mw3launcher.exe") == "new launcher" && secs >= 2.5 && secs < 8);
    else
      EXPECT(!in.ok && in.words.find("this copy is as it was") != std::string::npos && read(c / "SDL3.dll") == "old SDL3.dll" &&
             read(c / "README.txt") == "old README.txt" && read(c / "mw3launcher.exe") == "old mw3launcher.exe" &&
             !fs::exists(c / "README.txt.update-old", ec) && !fs::exists(c / ".launcher-update", ec) && secs > 8 && secs < 15);
  }
  fs::remove_all(dir, ec);
}

// A program the launcher starts while it writes a file (2026-12-01, BT-37: a status query started while the portable
// update wrote a staged file held it, and its rename failed) holds none of it: once the launcher closes the file, it
// can be renamed while the program still runs; the program's pipe still reaches the launcher. std::ofstream's handle
// is inheritable, and SDL alone hands a child every inheritable handle: then the rename fails.
TEST(sdl_update_child_holds_none_of_the_launchers_files) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path dir = fs::path(MW3_TEST_TMP) / "update_child_no_inherit";
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  const fs::path file = dir / "SDL3.dll.new", renamed = dir / "SDL3.dll";
  auto out = std::make_unique<std::ofstream>(file, std::ios::binary);
  *out << "staged";
  out->flush();
  const char* args[] = {"C:\\Windows\\System32\\cmd.exe", "/d", "/c", "echo started& ping -n 6 127.0.0.1 >nul", nullptr};
  const SDL_PropertiesID props = SDL_CreateProperties();
  SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, const_cast<char**>(args));
  SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
  SDL_Process* p = sdlfe::create_process(props);
  SDL_DestroyProperties(props);
  EXPECT(p != nullptr);
  if (!p) return;
  std::string said;
  char buf[64];
  for (int i = 0; i < 500 && said.find("started") == std::string::npos; ++i) {
    const size_t n = SDL_ReadIO(SDL_GetProcessOutput(p), buf, sizeof buf);
    if (n) said.append(buf, n);
    else SDL_Delay(10);
  }
  out.reset();  // the launcher's own handle closed
  int code = -1;
  const bool running = !SDL_WaitProcess(p, false, &code);
  fs::rename(file, renamed, ec);
  EXPECT(said.find("started") != std::string::npos && running);
  EXPECT(!ec);
  if (ec) std::printf("  rename while the program runs: %s\n", ec.message().c_str());
  SDL_KillProcess(p, true);
  SDL_WaitProcess(p, true, &code);
  SDL_DestroyProcess(p);
}
#endif

TEST(sdl_update_fetch_by_curl) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path dir = fs::path(MW3_TEST_TMP) / "update_fetch";
  fs::create_directories(dir, ec);
  std::ofstream(dir / "releases.json") << "[{\"tag_name\":\"v9.9.9\",\"draft\":false,\"prerelease\":false,\"body\":\"New.\",\"assets\":[]}]";
  std::string out, error;
  const std::string url = "file://" + (dir / "releases.json").string();
  EXPECT(sdlfe::curl_get(url, 10, &out, &error, true) && out.find("v9.9.9") != std::string::npos);
  EXPECT(!sdlfe::curl_get(url, 10, &out, &error, false) && error == "not an https address");
  EXPECT(!sdlfe::curl_get("file://" + (dir / "gone.json").string(), 10, &out, &error, true) && !error.empty() && out.empty());
  std::printf("  a missing file: %s\n", error.c_str());
  EXPECT(!sdlfe::curl_get("http://localhost:9/x", 10, &out, &error, false) && !error.empty());  // https only
  std::printf("  http: %s\n", error.c_str());
  fs::remove_all(dir, ec);
}

// On Windows a program with no uninstaller beside it is a portable copy, and its update the zip (BT-262): a stand-in
// uninstaller while this lives, as a Setup leaves, so the Setup is taken. Nothing elsewhere.
struct InstalledCopy {
#if defined(_WIN32)
  std::filesystem::path at = std::filesystem::u8path(SDL_GetBasePath()) / "unins000.exe";
  InstalledCopy() { std::ofstream(at) << "a stand-in"; }
  ~InstalledCopy() {
    std::error_code ec;
    std::filesystem::remove(at, ec);
  }
#else
  InstalledCopy() {}
#endif
};

// The updater's download (sitting 3) on file:// fixtures: this platform's package and the release's SHA256SUMS
// fetched, the package checked against its line; a wrong sum, no sums, no line, no package and a cancel each
// install nothing, leave nothing behind, and say why.
TEST(sdl_update_download_and_its_check) {
  namespace fs = std::filesystem;
  namespace u = upgrades::update;
  std::error_code ec;
  const fs::path dir = fs::path(MW3_TEST_TMP) / "update_download";
  fs::remove_all(dir, ec);
  fs::create_directories(dir / "release", ec);
  const char* names[] = {"MW3-Rebuild-Setup-9.0.0.exe", "MW3-Rebuild-9.0.0-mac.dmg", "MW3-Rebuild-9.0.0-x86_64.AppImage"};
  const std::string ours = names[u::this_platform() == u::Platform::kWindows ? 0 : u::this_platform() == u::Platform::kMac ? 1 : 2];
  const std::string bytes(300000, 'p');
  std::ofstream(dir / "release" / ours, std::ios::binary) << bytes;
  const std::string sum = rekit::sha256_hex(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
  const auto sums = [&](const std::string& text) { std::ofstream(dir / "release" / "SHA256SUMS") << text; };
  const auto url = [&](const std::string& n) { return "file://" + (dir / "release" / n).string(); };
  u::Release r;
  r.tag = "v9.0.0";
  r.assets = {{"mw3-9.0.0-win64.zip", url("nothing"), 1}, {ours, url(ours), bytes.size()}, {"SHA256SUMS", url("SHA256SUMS"), 0}};
  r.unsigned_sums = true;  // a home whose unsigned SHA256SUMS are taken (GitHub's); sdl_update_download_takes_signed_sums
  setenv("MW3_UPDATE_API", "file:///fixture", 1);  // checks: file:// assets allowed
  const std::string to = (dir / "download").string();
#if defined(_WIN32)
  // This test's folder has no uninstaller, so it reads as a portable copy (BT-262): that takes the zip, and says so
  // when the release has none. Then a stand-in uninstaller beside the program, as a Setup leaves: it takes the Setup.
  const std::string zip = "MW3-Rebuild-9.0.0-win64.zip";
  std::ofstream(dir / "release" / zip, std::ios::binary) << bytes;
  sums(sum + "  " + zip + "\n");
  EXPECT(sdlfe::download_update(r, to, nullptr).words == "This release has no Windows zip to download.");
  u::Release both = r;
  both.assets.push_back({zip, url(zip), bytes.size()});
  const sdlfe::Downloaded portable = sdlfe::download_update(both, to, nullptr);
  std::printf("  portable: %s\n", portable.words.c_str());
  EXPECT(portable.ok && portable.path == (fs::path(to) / zip).string());
  fs::remove(portable.path, ec);
#endif
  const InstalledCopy installed;
  const auto leftovers = [&]() {
    int n = 0;
    for (const auto& e : fs::directory_iterator(to, ec)) ++n, (void)e;
    return n;
  };
  // Good.
  sums(sum + "  " + ours + "\n");
  int calls = 0;
  sdlfe::Downloaded d = sdlfe::download_update(r, to, [&](double, uint64_t, bool) { return ++calls, true; });
  std::printf("  good: %s (%d progress calls)\n", d.words.c_str(), calls);
  EXPECT(d.ok && d.path == (fs::path(to) / ours).string() && fs::file_size(d.path, ec) == bytes.size() && calls > 0 && leftovers() == 1);
  // A wrong sum: removed.
  sums(std::string(64, 'f') + "  " + ours + "\n");
  d = sdlfe::download_update(r, to, nullptr);
  EXPECT(!d.ok && d.words.find("arrived damaged") != std::string::npos && leftovers() == 0);
  // SHA256SUMS without its line; no SHA256SUMS on the release; no package for this platform.
  sums(sum + "  other.dmg\n");
  d = sdlfe::download_update(r, to, nullptr);
  EXPECT(!d.ok && d.words.find("can't be checked") != std::string::npos && leftovers() == 0);
  u::Release no_sums = r;
  no_sums.assets.pop_back();
  EXPECT(sdlfe::download_update(no_sums, to, nullptr).words == "This release can't be checked, so nothing was downloaded. Try again later.");
  u::Release no_package = r;
  no_package.assets.erase(no_package.assets.begin() + 1);
  EXPECT(sdlfe::download_update(no_package, to, nullptr).words.rfind("This release has no ", 0) == 0);
  // Cancelled at once: nothing kept, said so.
  sums(sum + "  " + ours + "\n");
  d = sdlfe::download_update(r, to, [](double, uint64_t, bool) { return false; });
  std::printf("  canceled: %s\n", d.words.c_str());
  EXPECT(!d.ok && d.cancelled && d.words.find("canceled") != std::string::npos && leftovers() == 0);
  // The package gone from the release's place: curl's reason.
  fs::remove(dir / "release" / ours, ec);
  d = sdlfe::download_update(r, to, nullptr);
  std::printf("  gone: %s\n", d.words.c_str());
  EXPECT(!d.ok && !d.detail.empty() && d.words.find("Nothing was installed.") != std::string::npos && d.words.find(d.detail) == std::string::npos && leftovers() == 0);
  unsetenv("MW3_UPDATE_API");
  fs::remove_all(dir, ec);
}

// BT-176: what a player reads when a download stops, by its cause: no room, a folder that can't be written, a damaged
// file (our own check's words alone) or the connection. curl says the same words for the first two.
TEST(sdl_update_failure_words_name_the_cause) {
  const std::string room = "There is no room for it on the disk", folder = "Its folder can't be written", damaged = "The file arrived damaged",
                    net = "It can't be downloaded right now (check the internet connection)";
  for (const auto& [said, want] : std::vector<std::pair<std::string, std::string>>{
           {"no space left on the disk for it (Failure writing output to destination, passed 16384 returned 0)", room}, {"No space left on device", room},
           {"its file could not be written (No such file or directory)", folder}, {"Permission denied", folder},
           {"SSL: no alternative certificate subject name matches target host name 'github.com'", net}, {"SSL certificate problem: certificate is not yet valid", net},
           {"Could not resolve host: github.com", net}, {"The requested URL returned error: 404", net},
           {"Recv failure: Connection reset by peer; it does not match its SHA-256", damaged}, {"it is 12 bytes, not 40", damaged}}) {
    const std::string got = sdlfe::failure_words(said);
    std::printf("  %s: %s\n", said.c_str(), got.c_str());
    EXPECT(got == want);
  }
  sdlfe::Fetched f;
  f.why = sdlfe::Fetched::kSumsFailed, f.error = "no space left on the disk for it (x)";
  EXPECT(sdlfe::fetched_words(f, "a.zip") == room + ". Nothing was installed.");
  f.error = "Operation timed out";
  EXPECT(sdlfe::fetched_words(f, "a.zip") == net + ". Nothing was installed.");
  // The real download into a folder that is not there.
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path dir = fs::path(MW3_TEST_TMP) / "failure_words";
  fs::create_directories(dir, ec);
  std::ofstream(dir / "a.bin", std::ios::binary) << std::string(100000, 'a');
  std::string error;
  bool cancelled = false;
  EXPECT(!sdlfe::curl_download("file://" + (dir / "a.bin").generic_string(), (dir / "none" / "a.bin").string(), 100000, nullptr, &error, &cancelled, true) && !cancelled);
  std::printf("  no folder: %s\n", error.c_str());
  EXPECT(sdlfe::failure_words(error) == folder);
  fs::remove_all(dir, ec);
}

#if defined(__APPLE__) || defined(_WIN32)
// BT-176: a real full disk: the download and a list's fetch say there is no room, and nothing is left on it. On the Mac
// a small disk image of the test's own, detached after; on Windows the folder MW3_TEST_FULL_DISK names, on a small
// virtual disk (under 8 MB free) the run made, else nothing is checked.
static void says_a_full_disk(const std::filesystem::path& mnt, const std::filesystem::path& root) {
  namespace fs = std::filesystem;
  std::error_code ec;
#if defined(_WIN32)
  const char *slashes = "file:///", *tmp = "TMP";
  const auto set = [](const char* k, const std::string& v) { _putenv_s(k, v.c_str()); };
#else
  const char *slashes = "file://", *tmp = "TMPDIR";
  const auto set = [](const char* k, const std::string& v) { v.empty() ? unsetenv(k) : setenv(k, v.c_str(), 1); };
#endif
  constexpr size_t kSize = 8u << 20;
  std::ofstream(root / "big.bin", std::ios::binary) << std::string(kSize, 'b');
  const std::string url = slashes + (root / "big.bin").generic_string(), room = "There is no room for it on the disk";
  std::string error, text;
  bool cancelled = false;
  EXPECT(!sdlfe::curl_download(url, (mnt / "big.bin").string(), kSize, nullptr, &error, &cancelled, true));
  std::printf("  the download: %s\n", error.c_str());
  EXPECT(sdlfe::failure_words(error) == room && !fs::exists(mnt / "big.bin", ec) && !fs::exists(mnt / "big.bin.part", ec));
  const char* was = std::getenv(tmp);
  const std::string keep = was ? was : "";
  set(tmp, mnt.string());
  EXPECT(!sdlfe::curl_get(url, 20, &text, &error, true) && text.empty());
  set(tmp, keep);
  std::printf("  a list: %s\n", error.c_str());
  EXPECT(sdlfe::failure_words(error) == room);
}

TEST(sdl_update_says_a_full_disk) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path root = fs::path(MW3_TEST_TMP) / "full_disk";
#if defined(_WIN32)
  const char* given = std::getenv("MW3_TEST_FULL_DISK");
  if (!given || !*given) return (void)std::printf("  no MW3_TEST_FULL_DISK: not checked\n");
  fs::create_directories(root, ec);
  EXPECT(fs::space(given, ec).available < (8u << 20) && !ec);
  if (!ec) says_a_full_disk(given, root);
#else
  fs::remove_all(root, ec), fs::create_directories(root, ec);
  const std::string dmg = (root / "small.dmg").string();
  if (std::system(("/usr/bin/hdiutil create -quiet -size 4m -fs HFS+ -volname 'MW3 Full' '" + dmg + "'").c_str()) != 0) {
    std::printf("  no hdiutil here: skipped\n");
    return;
  }
  const fs::path mnt = fs::temp_directory_path(ec) / ("mw3-full-" + std::to_string(getpid()));  // not on an external volume: macOS refuses it
  fs::create_directories(mnt, ec);
  const bool on = std::system(("/usr/bin/hdiutil attach -quiet -nobrowse -noautoopen -mountpoint '" + mnt.string() + "' '" + dmg + "'").c_str()) == 0;
  EXPECT(on);
  if (on) {
    says_a_full_disk(mnt, root);
    if (std::system(("/usr/bin/hdiutil detach -quiet -force '" + mnt.string() + "'").c_str()) != 0) std::printf("  FAILED: %s still attached\n", mnt.string().c_str()), ++check::failures;
  }
  fs::remove(mnt, ec);
#endif
  fs::remove_all(root, ec);
}
#endif

// The lists asked for a repo (2026-11-26: the catalog in use's homes, the built-in's GitHub then git.owenmorgan.com's
// Forgejo, the first downloaded from first); in checks MW3_UPDATE_API / MW3_GAMES_API name one list (a trusted first
// home) or two ("UNTRUSTED|TRUSTED").
TEST(sdl_release_lists_both_homes) {
  const auto l = sdlfe::release_lists(nullptr, "mech3-pm-re", 20);
  EXPECT(l.size() == 2 && l[0].url == "https://api.github.com/repos/telltaleatheist/mech3-pm-re/releases?per_page=20" && l[0].download_first &&
         l[0].unsigned_sums && l[1].url == "https://git.owenmorgan.com/api/v1/repos/telltaleatheist/mech3-pm-re/releases?limit=40" &&
         !l[1].download_first && !l[1].unsigned_sums);
  const auto one = sdlfe::release_lists("file:///t/{repo}.json", "mech1-re", 20);
  EXPECT(one.size() == 1 && one[0].url == "file:///t/mech1-re.json" && one[0].download_first && one[0].unsigned_sums);
  const auto two = sdlfe::release_lists("file:///b/{repo}.json|file:///g/{repo}.json", "mech1-re", 20);
  EXPECT(two.size() == 2 && two[0].url == "file:///b/mech1-re.json" && !two[0].download_first && !two[0].unsigned_sums &&
         two[1].url == "file:///g/mech1-re.json" && two[1].download_first && two[1].unsigned_sums);
}

// The lists and the catalog's addresses from a homes list (2026-11-26, docs/launcher.md, Two homes): each home by
// order, then GitHub; the catalog in use's (the built-in: git.owenmorgan.com) as before; none, GitHub alone.
TEST(sdl_homes_lists_and_catalog_addresses) {
  namespace u = upgrades::update;
  // Each home's address with {repo} and {count} filled, in order; the first downloaded from first; the unsigned
  // SHA256SUMS taken only from a list sources.json names (the built-in copy: GitHub's).
  const std::vector<u::CatalogHome> homes{{"a", "https://releases.reverse-engineered.com/{repo}/list.json?n={count}", 1},
                                          {"gh", "https://api.github.com/repos/telltaleatheist/{repo}/releases?per_page={count}", 2}};
  const auto l = sdlfe::home_lists(homes, "mech1-re", 20);
  EXPECT(l.size() == 2 && l[0].url == "https://releases.reverse-engineered.com/mech1-re/list.json?n=20" && l[0].download_first && !l[0].unsigned_sums);
  EXPECT(l[1].url == "https://api.github.com/repos/telltaleatheist/mech1-re/releases?per_page=20" && !l[1].download_first && l[1].unsigned_sums);
  EXPECT(sdlfe::home_lists({}, "mech1-re", 20).empty());
  const auto in_use = sdlfe::home_lists(u::active_homes(), "mech3-pm-re", 40);
  EXPECT(in_use.size() == 2 && in_use[0].url == "https://api.github.com/repos/telltaleatheist/mech3-pm-re/releases?per_page=40" && in_use[0].download_first &&
         in_use[1].url == "https://git.owenmorgan.com/api/v1/repos/telltaleatheist/mech3-pm-re/releases?limit=40" && !in_use[1].unsigned_sums);
  // The catalog's addresses: the catalog in use's own first, then sources.json's, each once.
  const auto c = sdlfe::catalog::addresses({"https://b.example.org/c.json", "https://a.example.org/c.json"},
                                           {"https://a.example.org/c.json", "https://s.example.org/c.json"});
  EXPECT(c.size() == 3 && c[0] == "https://b.example.org/c.json" && c[1] == "https://a.example.org/c.json" && c[2] == "https://s.example.org/c.json");
}

// Three homes (2026-11-26): the lists of two homes and GitHub judged, the release's other_homes in the homes' order;
// GitHub's file and the first home's gone, the second home's is downloaded; the second's gone too, nothing.
TEST(sdl_update_download_falls_back_to_the_second_home) {
  const InstalledCopy installed;
  namespace fs = std::filesystem;
  namespace u = upgrades::update;
  std::error_code ec;
  const fs::path dir = fs::path(MW3_TEST_TMP) / "update_download_second_home";
  fs::remove_all(dir, ec);
  const char* names[] = {"MW3-Rebuild-Setup-9.0.0.exe", "MW3-Rebuild-9.0.0-mac.dmg", "MW3-Rebuild-9.0.0-x86_64.AppImage"};
  const std::string ours = names[u::this_platform() == u::Platform::kWindows ? 0 : u::this_platform() == u::Platform::kMac ? 1 : 2];
  const std::string bytes(150000, 'h');
  const std::string sum = rekit::sha256_hex(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
  // Forward slashes: Windows' backslashes in the JSON list below would be bad escapes.
  const auto url = [&](const char* home, const std::string& n) { return "file://" + (dir / home / n).generic_string(); };
  const auto list = [&](const char* home) {
    return "[{\"tag_name\": \"v9.0.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"" + ours +
           "\", \"size\": " + std::to_string(bytes.size()) + ", \"browser_download_url\": \"" + url(home, ours) +
           "\"}, {\"name\": \"SHA256SUMS\", \"browser_download_url\": \"" + url(home, "SHA256SUMS") + "\"}]}]";
  };
  const auto lay = [&]() {
    fs::remove_all(dir, ec);
    for (const char* home : {"gh", "h1", "h2"}) {
      fs::create_directories(dir / home, ec);
      std::ofstream(dir / home / ours, std::ios::binary) << bytes;
      std::ofstream(dir / home / "SHA256SUMS") << sum << "  " << ours << "\n";
    }
  };
  // Each home's unsigned SHA256SUMS taken here (sdl_update_download_takes_signed_sums checks which are).
  const u::Verdict v = u::judge("v1.0.0", {{list("h1"), "", false, true}, {list("h2"), "", false, true}, {list("gh"), "", true, true}}, u::this_platform());
  EXPECT(v.kind == u::Verdict::kNewer && v.release.assets.size() == 2 && v.release.assets[0].url == url("gh", ours));
  EXPECT(v.release.other_homes.size() == 2 && v.release.other_homes[0][0].url == url("h1", ours) && v.release.other_homes[1][0].url == url("h2", ours));
  setenv("MW3_UPDATE_API", "file:///fixture", 1);  // checks: file:// assets allowed
  const std::string to = (dir / "download").string();
  lay();
  fs::remove(dir / "gh" / ours, ec), fs::remove(dir / "h1" / ours, ec);
  sdlfe::Downloaded d = sdlfe::download_update(v.release, to, nullptr);
  std::printf("  github's and the first home's gone: %s\n", d.ok ? "downloaded" : d.words.c_str());
  EXPECT(d.ok && fs::file_size(d.path, ec) == bytes.size() && rekit::sha256_path_hex(d.path) == sum);
  lay();
  for (const char* home : {"gh", "h1", "h2"}) fs::remove(dir / home / ours, ec);
  d = sdlfe::download_update(v.release, to, nullptr);
  EXPECT(!d.ok && !fs::exists(fs::path(to) / ours));
  unsetenv("MW3_UPDATE_API");
  if (!check::failures) fs::remove_all(dir, ec);
}

// Signed sums (2026-11-26, docs/launcher.md, Signed data): a home whose unsigned SHA256SUMS are not taken (not
// GitHub's) has its file downloaded only when its SHA256SUMS.sig checks against a key the launcher knows; unsigned or
// another key's: refused and said. GitHub's (unsigned_sums) taken unsigned.
TEST(sdl_update_download_takes_signed_sums) {
  const InstalledCopy installed;
  namespace fs = std::filesystem;
  namespace u = upgrades::update;
  std::error_code ec;
  const fs::path dir = fs::path(MW3_TEST_TMP) / "update_download_signed";
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  const char* names[] = {"MW3-Rebuild-Setup-9.0.0.exe", "MW3-Rebuild-9.0.0-mac.dmg", "MW3-Rebuild-9.0.0-x86_64.AppImage"};
  const std::string ours = names[u::this_platform() == u::Platform::kWindows ? 0 : u::this_platform() == u::Platform::kMac ? 1 : 2];
  const std::string bytes(120000, 's');
  const std::string sum = rekit::sha256_hex(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
  std::ofstream(dir / ours, std::ios::binary) << bytes;
  std::ofstream(dir / "SHA256SUMS") << sum << "  " << ours << "\n";
  const auto url = [&](const std::string& n) { return "file://" + (dir / n).string(); };
  const u::Sources keep = u::active_sources();
  u::Sources s = keep;
  s.keys = {test_keys::public_key(1)};
  u::use_sources(s);
  setenv("MW3_UPDATE_API", "file:///fixture", 1);
  const std::string to = (dir / "download").string();
  const auto get = [&](bool trusted, bool with_sig) {
    u::Release r;
    r.tag = "v9.0.0";
    r.assets = {{ours, url(ours), bytes.size()}, {"SHA256SUMS", url("SHA256SUMS"), 0}};
    if (with_sig) r.assets.push_back({"SHA256SUMS.sig", url("SHA256SUMS.sig"), 0});
    r.unsigned_sums = trusted;
    return sdlfe::download_update(r, to, nullptr);
  };
  sign_fixture((dir / "SHA256SUMS").string(), {1});
  sdlfe::Downloaded d = get(false, true);
  std::printf("  signed, untrusted home: %s\n", d.ok ? "downloaded" : d.words.c_str());
  EXPECT(d.ok && rekit::sha256_path_hex(d.path) == sum);
  d = get(false, false);
  std::printf("  unsigned, untrusted home: %s (%s)\n", d.words.c_str(), d.detail.c_str());
  EXPECT(!d.ok && d.words == "This release can't be checked, so nothing was downloaded. Try again later." && d.detail == "its SHA256SUMS is not signed" &&
         !fs::exists(fs::path(to) / ours));
  d = get(true, false);
  EXPECT(d.ok);
  sign_fixture((dir / "SHA256SUMS").string(), {9});
  d = get(false, true);
  std::printf("  another key's, untrusted home: %s\n", d.words.c_str());
  EXPECT(!d.ok && d.detail.find("its SHA256SUMS.sig does not check against the launcher's keys") != std::string::npos && !fs::exists(fs::path(to) / ours));
  EXPECT(get(true, true).ok);  // GitHub's: its unsigned sums taken whatever the .sig
  // Another home's signed sums vouch for GitHub's file when GitHub has none; unsigned ones from it do not.
  sign_fixture((dir / "SHA256SUMS").string(), {1});
  u::Release r;
  r.tag = "v9.0.0";
  r.assets = {{ours, url(ours), bytes.size()}};
  r.unsigned_sums = true;
  r.other_homes = {{{ours, url("gone"), bytes.size()}, {"SHA256SUMS", url("SHA256SUMS"), 0}, {"SHA256SUMS.sig", url("SHA256SUMS.sig"), 0}}};
  r.other_unsigned_sums = {false};
  EXPECT(sdlfe::download_update(r, to, nullptr).ok);
  r.other_homes[0].pop_back();
  d = sdlfe::download_update(r, to, nullptr);
  EXPECT(!d.ok && !fs::exists(fs::path(to) / ours));
  unsetenv("MW3_UPDATE_API");
  u::use_sources(keep);
  if (!check::failures) fs::remove_all(dir, ec);
}

// Both homes (2026-11-22): a release in both downloads from GitHub's copy (here gh/) and falls back to the
// backup's (bk/, git.owenmorgan.com) only when GitHub's fails: its file gone, or not its checksum; GitHub's
// SHA256SUMS missing, the backup's line used for GitHub's file; the homes' lines disagreeing, nothing taken; a cancel
// never tries the other home.
TEST(sdl_update_download_falls_back_to_the_backup) {
  const InstalledCopy installed;
  namespace fs = std::filesystem;
  namespace u = upgrades::update;
  std::error_code ec;
  const fs::path dir = fs::path(MW3_TEST_TMP) / "update_download_homes";
  fs::remove_all(dir, ec);
  const char* names[] = {"MW3-Rebuild-Setup-9.0.0.exe", "MW3-Rebuild-9.0.0-mac.dmg", "MW3-Rebuild-9.0.0-x86_64.AppImage"};
  const std::string ours = names[u::this_platform() == u::Platform::kWindows ? 0 : u::this_platform() == u::Platform::kMac ? 1 : 2];
  const std::string bytes(200000, 'q');
  const std::string sum = rekit::sha256_hex(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
  const auto put = [&](const char* home, const std::string& name, const std::string& text) {
    fs::create_directories(dir / home, ec);
    std::ofstream(dir / home / name, std::ios::binary) << text;
  };
  const auto url = [&](const char* home, const std::string& n) { return "file://" + (dir / home / n).string(); };
  const auto lay = [&]() {
    fs::remove_all(dir, ec);
    for (const char* home : {"gh", "bk"}) put(home, ours, bytes), put(home, "SHA256SUMS", sum + "  " + ours + "\n");
  };
  u::Release r;
  r.tag = "v9.0.0";
  r.assets = {{ours, url("gh", ours), bytes.size()}, {"SHA256SUMS", url("gh", "SHA256SUMS"), 0}};
  r.other_homes = {{{ours, url("bk", ours), bytes.size()}, {"SHA256SUMS", url("bk", "SHA256SUMS"), 0}}};
  r.unsigned_sums = true, r.other_unsigned_sums = {true};  // both homes' unsigned SHA256SUMS taken here
  setenv("MW3_UPDATE_API", "file:///fixture", 1);
  const std::string to = (dir / "download").string();
  // Both there: GitHub's (the backup's file removed afterwards would not matter; its copy is never read).
  lay();
  fs::remove(dir / "bk" / ours, ec);
  sdlfe::Downloaded d = sdlfe::download_update(r, to, nullptr);
  EXPECT(d.ok);
  // GitHub's file gone: the backup's.
  lay();
  fs::remove(dir / "gh" / ours, ec);
  d = sdlfe::download_update(r, to, nullptr);
  std::printf("  github's gone: %s\n", d.words.c_str());
  EXPECT(d.ok && fs::file_size(d.path, ec) == bytes.size());
  // GitHub's file damaged: not its checksum, the backup's taken.
  lay();
  put("gh", ours, std::string(200000, 'x'));
  d = sdlfe::download_update(r, to, nullptr);
  EXPECT(d.ok && rekit::sha256_path_hex(d.path) == sum);
  // GitHub without SHA256SUMS: its file checked against the backup's line (the backup's file gone, so GitHub's served).
  lay();
  fs::remove(dir / "gh" / "SHA256SUMS", ec), fs::remove(dir / "bk" / ours, ec);
  d = sdlfe::download_update(r, to, nullptr);
  EXPECT(d.ok);
  // No line for it anywhere (GitHub's SHA256SUMS listed but gone, the backup's without the file): nothing taken,
  // GitHub's reason said.
  lay();
  fs::remove(dir / "gh" / "SHA256SUMS", ec), put("bk", "SHA256SUMS", sum + "  other.dmg\n");
  d = sdlfe::download_update(r, to, nullptr);
  std::printf("  no line: %s\n", d.words.c_str());
  EXPECT(!d.ok && d.words.rfind("It can't be downloaded right now (check the internet connection)", 0) == 0 && !fs::exists(fs::path(to) / ours));
  // Neither home lists a SHA256SUMS: nothing downloaded.
  u::Release no_sums = r;
  no_sums.assets.pop_back(), no_sums.other_homes[0].pop_back();
  d = sdlfe::download_update(no_sums, to, nullptr);
  EXPECT(!d.ok && d.words.find("can't be checked") != std::string::npos && !fs::exists(fs::path(to) / ours));
  // Both files gone: GitHub's reason.
  lay();
  fs::remove(dir / "gh" / ours, ec), fs::remove(dir / "bk" / ours, ec);
  d = sdlfe::download_update(r, to, nullptr);
  EXPECT(!d.ok && !d.detail.empty() && d.words.find("Nothing was installed.") != std::string::npos && d.words.find(d.detail) == std::string::npos && !fs::exists(fs::path(to) / ours));
  // Cancelled on GitHub's: the backup is not tried.
  lay();
  int calls = 0;
  d = sdlfe::download_update(r, to, [&](double, uint64_t, bool) { return ++calls, false; });
  EXPECT(!d.ok && d.cancelled && calls == 1);
  unsetenv("MW3_UPDATE_API");
  fs::remove_all(dir, ec);
}

#if defined(_WIN32)
// BT-176: a copy its own Setup put in a folder the player picked, found by its uninstall entry: every game with a Setup,
// Revenge and MechCommander Gold too, for all users and for this one. The registry's two roots are this process's
// stand-ins (RegOverridePredefKey, a key of the test's own): no real entry is read or written.
TEST(sdl_games_finds_a_setups_copy_in_a_picked_folder) {
  namespace fs = std::filesystem;
  namespace u = upgrades::update;
  std::error_code ec;
  const fs::path root = fs::path(MW3_TEST_TMP) / "setup_copies";
  fs::remove_all(root, ec), fs::create_directories(root, ec);
  std::ifstream f(std::string(MW3_TEST_FIXTURES) + "/../../catalog/games.json", std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  u::Catalog live;
  std::vector<std::string> ignored;
  std::string why;
  EXPECT(u::read_fetched_catalog(text, "unknown", &live, &ignored, &why) && u::replace_catalog(u::merged_catalog(u::builtin_catalog(), live)));
  const std::string own = "Software\\MW3-Rebuild-launcher-test-" + std::to_string(GetCurrentProcessId());
  int found = 0;
  for (const bool all_users : {true, false}) {
    HKEY machine = nullptr, user = nullptr;
    const std::string m = own + "\\machine", c = own + "\\user";
    EXPECT(RegCreateKeyExA(HKEY_CURRENT_USER, m.c_str(), 0, nullptr, REG_OPTION_VOLATILE, KEY_ALL_ACCESS, nullptr, &machine, nullptr) == ERROR_SUCCESS);
    EXPECT(RegCreateKeyExA(HKEY_CURRENT_USER, c.c_str(), 0, nullptr, REG_OPTION_VOLATILE, KEY_ALL_ACCESS, nullptr, &user, nullptr) == ERROR_SUCCESS);
    if (!machine || !user) break;
    const bool over = RegOverridePredefKey(HKEY_LOCAL_MACHINE, machine) == ERROR_SUCCESS && RegOverridePredefKey(HKEY_CURRENT_USER, user) == ERROR_SUCCESS;
    EXPECT(over);
    for (int i = 0; over && i < u::game_count(); ++i) {
      const u::Game g = u::game_at(i);
      const std::vector<std::string> ids = sdlfe::games::setup_ids(g);
      if (ids.empty()) continue;
      const std::string id = ids.front();  // the newest Setup's (BT-223)
      const fs::path dir = root / (all_users ? "all" : "one") / ("Picked " + std::string(u::game_info(g).key)), prog = dir / (std::string(u::game_info(g).program) + ".exe");
      fs::create_directories(dir, ec);
      std::ofstream(prog, std::ios::binary) << "x" << std::string("MW3-PROGRAM") + "-VERSION:" + u::game_info(g).prefix + "9.9.0" << '\0';
      HKEY entry = nullptr;
      const std::string at = "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\" + id, where = dir.string() + "\\";
      EXPECT(RegCreateKeyExA(all_users ? machine : user, at.c_str(), 0, nullptr, REG_OPTION_VOLATILE, KEY_ALL_ACCESS, nullptr, &entry, nullptr) == ERROR_SUCCESS);
      EXPECT(entry && RegSetValueExA(entry, "InstallLocation", 0, REG_SZ, reinterpret_cast<const BYTE*>(where.c_str()), static_cast<DWORD>(where.size() + 1)) == ERROR_SUCCESS);
      if (entry) RegCloseKey(entry);
      bool here = false;
      for (const sdlfe::games::Found& got : sdlfe::games::found_elsewhere(g, "", true)) here = here || (fs::path(got.program) == prog && got.how == "its Setup");
      std::printf("  %s, %s: %s\n", u::game_info(g).key, all_users ? "all users" : "one user", here ? "found by its Setup" : "not found");
      EXPECT(here);
      found += here;
    }
    RegOverridePredefKey(HKEY_LOCAL_MACHINE, nullptr), RegOverridePredefKey(HKEY_CURRENT_USER, nullptr);
    RegCloseKey(machine), RegCloseKey(user);
    EXPECT(RegDeleteTreeA(HKEY_CURRENT_USER, own.c_str()) == ERROR_SUCCESS);
  }
  EXPECT(found >= 14);  // the seven released, both ways
  u::Game g{};
  EXPECT(u::game_of_key("chr", &g) && !sdlfe::games::setup_ids(g).empty() && u::game_of_key("mcg", &g) && !sdlfe::games::setup_ids(g).empty());
  EXPECT(u::replace_catalog(u::builtin_catalog()));
  fs::remove_all(root, ec);
}

// BT-176: mw3.cfg saved while a game holds it open (shared for reading and writing, as the C runtime opens a file, so it
// can't be moved over): written in place. Held against writing too: not saved, as it was, nothing left beside it.
TEST(launcher_config_saves_while_a_game_holds_it) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path d = fs::path(MW3_TEST_TMP) / "launcher_cfg_held", cfg = d / "mw3.cfg";
  fs::remove_all(d, ec), fs::create_directories(d, ec);
  const auto read = [&] {
    std::ifstream f(cfg, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  };
  std::ofstream(cfg, std::ios::binary) << "install=C:\\Games\\MW3\r\nvolume=80\r\n";
  std::string want = "install=C:\\Games\\MW3\r\nvolume=80\r\n";
  int level = 10;
  for (const auto& [name, share, saves] : {std::tuple<const char*, DWORD, bool>{"as a game holds it", FILE_SHARE_READ | FILE_SHARE_WRITE, true}, {"read only", FILE_SHARE_READ, false}, {"closed", 0, true}}) {
    const HANDLE held = share ? CreateFileW(cfg.c_str(), GENERIC_READ, share, nullptr, OPEN_EXISTING, 0, nullptr) : INVALID_HANDLE_VALUE;
    EXPECT(!share || held != INVALID_HANDLE_VALUE);
    if (held != INVALID_HANDLE_VALUE && saves) {
      std::ofstream(d / "other", std::ios::binary) << "x";
      EXPECT((fs::rename(d / "other", cfg, ec), ec));  // the case itself: it can't be moved over
      fs::remove(d / "other", ec);
    }
    const bool saved = sdlfe::own::save_config_value(d.string(), "volume", std::to_string(++level));
    if (held != INVALID_HANDLE_VALUE) CloseHandle(held);
    if (saves) want = "volume=" + std::to_string(level) + "\r\ninstall=C:\\Games\\MW3\r\n";
    std::printf("  %s: %s\n", name, saved ? "saved" : "not saved");
    EXPECT(saved == saves && read() == want && !fs::exists(d / "mw3.cfg.part", ec));
  }
  fs::remove_all(d, ec);
}

// BT-136 (docs/launcher.md, Updates on their own), a portable copy (MW3_UPDATE_PORTABLE): the release's zip unpacked
// inside the copy, its program asked --version (a stand-in answering with its version-says.txt), put in place file by file at
// the next start; thrown away: a program that answers another version, a stage changed after its sum, the setting off.
TEST(sdl_update_stages_a_portable_copy_and_puts_it_in_place_at_start) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path root = fs::path(MW3_TEST_TMP) / "update_stage_portable";
  fs::remove_all(root, ec);
  const auto put = [&](const fs::path& p, const std::string& t) {
    fs::create_directories(p.parent_path(), ec);
    std::ofstream(p, std::ios::binary) << t;
  };
  const auto text = [](const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  };
  const fs::path wd = root / "wd", pkg = root / "pkg", copy = root / "BattleTech", sys_tmp = root / "tmp";
  for (const fs::path& d : {wd, pkg, copy, sys_tmp}) fs::create_directories(d, ec);
  const std::string stub = text(MW3_VERSION_STUB), name = "MW3-Rebuild-98.1.0-win64.zip";
  const std::string setup = "MW3-Rebuild-Setup-98.1.0.exe", url = "file://" + pkg.generic_string();
  put(pkg / setup, "a Setup");  // the release's Setup: what the check judges a Windows release by
  const auto release = [&](const std::string& says) {  // v98.1.0's zip, its program answering --version with `says`
    archive* a = archive_write_new();
    archive_write_set_format_zip(a);
    archive_write_open_filename(a, (pkg / name).string().c_str());
    for (const auto& [path, bytes] : std::vector<std::pair<std::string, std::string>>{{"BattleTech/mw3launcher.exe", stub},
                                                                                      {"BattleTech/version-says.txt", says},
                                                                                      {"BattleTech/SDL3.dll", "new SDL3.dll"},
                                                                                      {"BattleTech/portable.txt", "the zip's mark"}}) {
      archive_entry* e = archive_entry_new();
      archive_entry_set_pathname(e, path.c_str());
      archive_entry_set_size(e, static_cast<la_int64_t>(bytes.size()));
      archive_entry_set_filetype(e, AE_IFREG);
      archive_entry_set_perm(e, 0755);
      archive_write_header(a, e);
      archive_write_data(a, bytes.data(), bytes.size());
      archive_entry_free(e);
    }
    archive_write_close(a);
    archive_write_free(a);
    const std::string bytes = text(pkg / name);
    put(pkg / "SHA256SUMS", rekit::sha256_hex(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()) + "  " + name + "\n" +
                                rekit::sha256_hex(reinterpret_cast<const uint8_t*>("a Setup"), 7) + "  " + setup + "\n");
    sign_fixture((pkg / "SHA256SUMS").string(), {1});
    put(root / "update.json", "[{\"tag_name\": \"v98.1.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"" + name +
                              "\", \"size\": " + std::to_string(bytes.size()) + ", \"browser_download_url\": \"" + url + "/" + name + "\"}, {\"name\": \"" +
                              setup + "\", \"size\": 7, \"browser_download_url\": \"" + url + "/" + setup + "\"}, {\"name\": \"SHA256SUMS\", "
                              "\"browser_download_url\": \"" + url + "/SHA256SUMS\"}, {\"name\": \"SHA256SUMS.sig\", \"browser_download_url\": \"" + url +
                              "/SHA256SUMS.sig\"}]}]");
  };
  write_sources((root / "sources.json").string(), {"file:///nowhere/catalog.json"}, {1});
  const auto old_copy = [&] {
    put(copy / "mw3launcher.exe", "old launcher");
    put(copy / "SDL3.dll", "old SDL3.dll");
    put(copy / "launcher-settings.json", "{\"format\": 1}\n");  // the player's: kept
    fs::remove(copy / "version-says.txt", ec);
  };
  old_copy();
  const char* tmp_was = std::getenv("TMP");
  const std::string tmp_keep = tmp_was ? tmp_was : "";
  const std::vector<std::pair<std::string, std::string>> env{
      {"MW3_UPDATE_API", "file://" + (root / "update.json").generic_string()}, {"MW3_SOURCES_FILE", (root / "sources.json").string()},
      {"MW3_UPDATE_PORTABLE", copy.string()}, {"MW3_STAGE_AS_VERSION", "98.0.0"}, {"MW3_UPDATE_NO_RESTART", "1"},
      {"TMP", sys_tmp.string()}};
  for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
  const auto stage = [&](std::string* words) {
    const upgrades::update::Verdict v = sdlfe::check_for_updates("98.0.0");
    return v.kind == upgrades::update::Verdict::kNewer && sdlfe::stage_update(wd.string(), v.release, [] { return true; }, words);
  };
  const auto apply = [&] {
    char a0[] = "mw3launcher";
    char* argv[] = {a0, nullptr};
    return sdlfe::apply_stage_at_start(wd.string(), 1, argv);
  };
  const fs::path note = wd / sdlfe::kStageNote, staged = copy / ".launcher-update";
  std::string words;
  sdlfe::Stage s;
  {  // its program answers another version: thrown away
    release("97.0.0");
    EXPECT(!stage(&words) && words.find("did not answer --version with 98.1.0") != std::string::npos && !fs::exists(note) && !fs::exists(staged));
    std::printf("  another version: %s\n", words.c_str());
    EXPECT(!stage(&words) && words.find("failed before: tried again in 1 day") != std::string::npos && fs::remove(wd / sdlfe::kStageFailed, ec));
    release("98.1.0");
  }
  {  // staged inside the copy, then put in place at the start
    EXPECT(stage(&words) && sdlfe::read_stage(wd.string(), &s) && s.tag == "v98.1.0" && s.way == "portable" && fs::exists(staged / "mw3launcher.exe"));
    std::printf("  staged: %s\n", words.c_str());
    EXPECT(text(copy / "mw3launcher.exe") == "old launcher");
    const auto t0 = std::chrono::steady_clock::now();
    EXPECT(apply());
    const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    std::printf("  put in place in %lld ms\n", ms);
    EXPECT(ms < 1000);
    EXPECT(text(copy / "mw3launcher.exe") == stub && text(copy / "SDL3.dll") == "new SDL3.dll" && !fs::exists(copy / "portable.txt") && text(copy / "version-says.txt") == "98.1.0" &&
           text(copy / "launcher-settings.json") == "{\"format\": 1}\n" && !fs::exists(note) && !fs::exists(staged));
    EXPECT(fs::exists(wd / sdlfe::kUpdateNote));
  }
  {  // a stage changed after its sum: thrown away at the start, the copy untouched
    old_copy();
    EXPECT(stage(&words) && fs::exists(note));
    put(staged / "mw3launcher.exe", "tampered");
    EXPECT(!apply() && !fs::exists(note) && !fs::exists(staged) && text(copy / "mw3launcher.exe") == "old launcher");
    EXPECT(fs::remove(wd / sdlfe::kStageFailed, ec));  // remembered; not for what follows
  }
  {  // the setting off: thrown away at the start
    EXPECT(stage(&words) && fs::exists(note));
    put(wd / "launcher-settings.json", "{\"format\": 1, \"update_launcher_automatically\": 0}\n");
    EXPECT(!apply() && !fs::exists(note) && !fs::exists(staged) && text(copy / "mw3launcher.exe") == "old launcher");
    fs::remove(wd / "launcher-settings.json", ec);
    sdlfe::settings::reset();
  }
  {  // BT-199: the launcher's own start puts it in place (its clean-up came first, and took the stage away); one cut short
     // before goes on, and the file it had set aside goes too
    old_copy();
    EXPECT(stage(&words) && fs::exists(note));
    fs::rename(copy / "SDL3.dll", copy / "SDL3.dll.update-old", ec), fs::rename(staged / "SDL3.dll", copy / "SDL3.dll", ec);  // cut short here
    put(copy / ".launcher-update-old.txt", "SDL3.dll.update-old\n");
    setenv("SDL_VIDEO_DRIVER", "dummy", 1), setenv("SDL_AUDIO_DRIVER", "dummy", 1), setenv("MW3_LAUNCHER_FRAMES", "2", 1);
    const std::string cmd = "\"\"" + std::string(MW3_LAUNCHER_BIN) + "\" --hidden --write-dir \"" + wd.string() + "\"\"";
    EXPECT(std::system(cmd.c_str()) == 0);
    EXPECT(text(copy / "mw3launcher.exe") == stub && text(copy / "SDL3.dll") == "new SDL3.dll" && !fs::exists(note) && !fs::exists(staged));
    // The next start: the files set aside, and a folder an unpacking left with no stage's note, cleared as before.
    put(staged / ".rebuild-staging", "x"), put(staged / "half.dll", "x");
    EXPECT(std::system(cmd.c_str()) == 0 && !fs::exists(staged));
    EXPECT(!fs::exists(copy / "SDL3.dll.update-old") && !fs::exists(copy / "mw3launcher.exe.update-old") && !fs::exists(copy / ".launcher-update-old.txt"));
    for (const char* k : {"SDL_VIDEO_DRIVER", "SDL_AUDIO_DRIVER", "MW3_LAUNCHER_FRAMES"}) unsetenv(k);
  }
  for (const auto& [k, v] : env) unsetenv(k.c_str());
  if (tmp_was) setenv("TMP", tmp_keep.c_str(), 1);
  if (!check::failures) fs::remove_all(root, ec);
}
#endif

#if !defined(_WIN32)  // the rest of the launcher's tests: posix_spawn, FIFOs
#if defined(__APPLE__)
// A disk image's detach behind an install (2.0.1, sdl_games.h detach_soon) and the leftovers cleared at a start
// (clear_old_mounts): detach_soon returns at once, then the image is detached and its mount folder removed; at a start, a
// mount folder of ours from long ago is detached when attached and removed when empty, and one made just now (an install
// under way), one with files in it, and anything not named as ours are left alone.
TEST(sdl_games_detaches_disk_images_behind_the_install) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path root = fs::path(MW3_TEST_TMP) / "detach_soon";
  fs::remove_all(root, ec);
  fs::create_directories(root / "dmg-src", ec);
  std::ofstream(root / "dmg-src" / "readme.txt") << "x";
  const std::string dmg = (root / "test.dmg").string();
  if (std::system(("/usr/bin/hdiutil create -quiet -fs HFS+ -volname 'MW3 Detach' -srcfolder '" + (root / "dmg-src").string() + "' -format UDZO '" + dmg + "'").c_str()) != 0) {
    std::printf("  no hdiutil here: skipped\n");
    return;
  }
  // The temp folder on the system's volume, as a player's: macOS refuses a mount on an external volume's folder.
  const fs::path tmp = fs::temp_directory_path(ec) / ("mw3-detach-" + std::to_string(getpid()));
  fs::remove_all(tmp, ec);
  fs::create_directories(tmp, ec);
  const auto attach = [&](const fs::path& mnt) {
    fs::create_directories(mnt, ec);
    return std::system(("/usr/bin/hdiutil attach -quiet -nobrowse -readonly -noautoopen -mountpoint '" + mnt.string() + "' '" + dmg + "'").c_str()) == 0;
  };
  const auto mounted = [](const fs::path& mnt) {
    std::string all;
    FILE* p = popen("/sbin/mount", "r");
    char buf[1024];
    while (p && std::fgets(buf, sizeof buf, p)) all += buf;
    if (p) pclose(p);
    return all.find(" on " + mnt.string() + " ") != std::string::npos || all.find(" on /private" + mnt.string() + " ") != std::string::npos;
  };
  const auto gone_soon = [&](const fs::path& mnt) {
    for (int i = 0; i < 300 && (mounted(mnt) || fs::exists(mnt, ec)); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    return !mounted(mnt) && !fs::exists(mnt, ec);
  };
  const std::string now = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
  // detach_soon: back at once, the image detached and its folder removed soon after.
  const fs::path a = tmp / ("MW3-Rebuild-game-mount-" + now + "-1");
  EXPECT(attach(a) && mounted(a) && fs::exists(a / "readme.txt", ec));
  const auto t0 = std::chrono::steady_clock::now();
  sdlfe::games::detach_soon(a.string());
  const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  std::printf("  detach_soon returned in %.2f s\n", took);
  EXPECT(took < 2.0);
  EXPECT(gone_soon(a));
  // clear_old_mounts, TMPDIR the test's folder.
  const fs::path old_attached = tmp / "MW3-Rebuild-update-mount-1-1", old_empty = tmp / "MW3-Rebuild-game-mount-2-1",
                 fresh = tmp / ("MW3-Rebuild-game-mount-" + now + "-2"), old_full = tmp / "MW3-Rebuild-game-mount-3-1",
                 unnumbered = tmp / "MW3-Rebuild-game-mount-mine", other = tmp / "Somebody-mount-1-1",
                 old_stage = tmp / "MW3-Rebuild-stage-mount-4-1";  // the launcher's own update's (BT-176)
  EXPECT(attach(old_attached));
  for (const fs::path& d : {old_empty, fresh, old_full, unnumbered, other, old_stage}) fs::create_directories(d, ec);
  std::ofstream(old_full / "keep.txt") << "mine";
  const char* tmp_was = std::getenv("TMPDIR");
  const std::string tmp_keep = tmp_was ? tmp_was : "";
  setenv("TMPDIR", tmp.c_str(), 1);
  const int cleared = sdlfe::games::clear_old_mounts();
  if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
  else unsetenv("TMPDIR");
  std::printf("  clear_old_mounts: %d cleared\n", cleared);
  EXPECT(cleared == 3 && !fs::exists(old_empty, ec) && !fs::exists(old_stage, ec));
  EXPECT(gone_soon(old_attached));
  EXPECT(fs::exists(fresh, ec) && fs::exists(old_full / "keep.txt", ec) && fs::exists(unnumbered, ec) && fs::exists(other, ec));
  for (const fs::path& m : {a, old_attached})
    if (mounted(m)) std::system(("/usr/bin/hdiutil detach -quiet -force '" + m.string() + "'").c_str());  // never left attached
  fs::remove_all(tmp, ec);
  if (!check::failures) fs::remove_all(root, ec);
}

// The Mac's install (sitting 4): a real DMG holding a new app, attached read-only, its app swapped in for the old
// one (MW3_UPDATE_TARGET in place of the running app), detached; a target that is not our app, or a DMG without one,
// changes nothing. The settings folder beside it untouched.
TEST(sdl_update_installs_the_mac_app) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path root = fs::path(MW3_TEST_TMP) / "update_mac";
  fs::remove_all(root, ec);
  const auto put = [&](const fs::path& p, const std::string& t) {
    fs::create_directories(p.parent_path(), ec);
    std::ofstream(p) << t;
  };
  const auto text = [](const fs::path& p) {
    std::ifstream f(p);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  };
  const fs::path old_app = root / "Applications" / "MW3 Rebuild.app";
  put(old_app / "Contents" / "MacOS" / "mw3launcher", "#!/bin/sh\necho old\n");
  put(root / "Library" / "MicroProse" / "MechWarrior 3" / "mw3.cfg", "mod=one\n");
  put(root / "dmg-src" / "MW3 Rebuild.app" / "Contents" / "MacOS" / "mw3launcher", "#!/bin/sh\necho new\n");
  put(root / "dmg-src" / "MW3 Rebuild.app" / "Contents" / "Info.plist", "<plist/>\n");
  const std::string dmg = (root / "MW3-Rebuild-9.0.0-mac.dmg").string();
  const std::string make = "/usr/bin/hdiutil create -quiet -fs HFS+ -volname 'MW3 Rebuild' -srcfolder '" + (root / "dmg-src").string() +
                           "' -format UDZO '" + dmg + "'";
  if (std::system(make.c_str()) != 0) {
    std::printf("  no hdiutil here: skipped\n");
    return;
  }
  // Not our app: refused, nothing changed.
  put(root / "Elsewhere" / "Other.app" / "Contents" / "MacOS" / "other", "theirs");
  setenv("MW3_UPDATE_TARGET", (root / "Elsewhere" / "Other.app").c_str(), 1);
  sdlfe::Installed in = sdlfe::install_update(dmg, true);
  EXPECT(!in.ok && in.words.find("cannot replace itself") != std::string::npos && text(root / "Elsewhere" / "Other.app" / "Contents" / "MacOS" / "other") == "theirs");
  // Ours: swapped, detached, the DMG gone, the settings untouched.
  setenv("MW3_UPDATE_TARGET", old_app.c_str(), 1);
  put(old_app / "Contents" / "Resources" / "my notes.txt", "mine");  // the player's, in the app: kept (BT-193)
  in = sdlfe::install_update(dmg, true, (root / "wd").string());
  EXPECT(text(root / "wd" / "kept files" / "MW3 Rebuild app" / "Contents" / "Resources" / "my notes.txt") == "mine" && !fs::exists(old_app / "Contents" / "Resources"));
  std::printf("  mac install: %s (restart %s)\n", in.words.c_str(), in.restart.c_str());
  EXPECT(in.ok && text(old_app / "Contents" / "MacOS" / "mw3launcher") == "#!/bin/sh\necho new\n" && fs::exists(old_app / "Contents" / "Info.plist"));
  EXPECT(in.restart == (old_app / "Contents" / "MacOS" / "mw3launcher").string() && !fs::exists(dmg) &&
         !fs::exists(root / "Applications" / "MW3 Rebuild.app.old") && !fs::exists(root / "Applications" / "MW3 Rebuild.app.new"));
  EXPECT(text(root / "Library" / "MicroProse" / "MechWarrior 3" / "mw3.cfg") == "mod=one\n");
  std::string mounted;
  for (int i = 0; i < 300; ++i) {  // detached behind the swap (2.0.1, detach_soon): soon, not before install_update returns
    mounted.clear();
    FILE* p = popen("/sbin/mount", "r");
    char buf[512];
    while (p && std::fgets(buf, sizeof buf, p)) mounted += buf;
    if (p) pclose(p);
    if (mounted.find("MW3-Rebuild-update-mount") == std::string::npos) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  EXPECT(mounted.find("MW3-Rebuild-update-mount") == std::string::npos);  // detached
  // A DMG without our app: nothing installed.
  fs::remove_all(root / "dmg-src" / "MW3 Rebuild.app", ec);
  put(root / "dmg-src" / "readme.txt", "no app");
  std::system(make.c_str());
  in = sdlfe::install_update(dmg, true);
  EXPECT(!in.ok && in.words.find("holds no MW3 Rebuild app") != std::string::npos && text(old_app / "Contents" / "MacOS" / "mw3launcher") == "#!/bin/sh\necho new\n");
  unsetenv("MW3_UPDATE_TARGET");
  fs::remove_all(root, ec);
}
#endif

#if defined(__APPLE__) || defined(__linux__)
// BT-136 (docs/launcher.md, Updates on their own): a newer release staged beside the running copy (MW3_UPDATE_TARGET;
// the Mac's app copied out of its DMG by ditto, its signature checked; Linux's AppImage beside it), its program asked
// --version, then put in place at the next start (MW3_UPDATE_NO_RESTART: nothing started). Refused or thrown away: a
// development build, offline, a program that answers another version, a stage changed after its sum, the setting off,
// a stage no newer than this copy, a folder the player can't write.
TEST(sdl_update_stages_and_puts_in_place_at_start) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path root = fs::path(MW3_TEST_TMP) / "update_stage";
  fs::remove_all(root, ec);
  const auto put = [&](const fs::path& p, const std::string& t, bool exec = false) {
    fs::create_directories(p.parent_path(), ec);
    std::ofstream(p, std::ios::binary) << t;
    if (exec) fs::permissions(p, fs::perms::owner_all, ec);
  };
  const auto text = [](const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  };
  const fs::path wd = root / "wd", pkg = root / "pkg";
  const std::string sys_tmp = (fs::temp_directory_path(ec) / ("mw3-stage-" + std::to_string(getpid()))).string();
  fs::create_directories(sys_tmp, ec);
  fs::create_directories(wd, ec);
  // A release v98.1.0 whose program answers --version with `says`.
  // `before`: shell lines first; `v`: the release's version.
  const auto release = [&](const std::string& says, const std::string& before = "", const std::string& v = "98.1.0") {
    fs::remove_all(pkg, ec);
    const std::string program = "#!/bin/sh\n" + before + "echo 'MechWarrior 3 Rebuild " + says + "'\n";
#if defined(__APPLE__)
    const std::string name = "MW3-Rebuild-" + v + "-mac.dmg";
    const fs::path src = root / "dmg-src" / "MW3 Rebuild.app";
    fs::remove_all(root / "dmg-src", ec);
    put(src / "Contents" / "MacOS" / "mw3launcher", program, true);
    put(src / "Contents" / "Info.plist", "<plist/>\n");
    std::system(("/usr/bin/codesign -s - --force --deep '" + src.string() + "' 2>/dev/null").c_str());  // ad hoc: a seal to keep
    fs::create_directories(pkg, ec);
    EXPECT(std::system(("/usr/bin/hdiutil create -quiet -fs HFS+ -volname 'MW3 Rebuild' -srcfolder '" + (root / "dmg-src").string() +
                        "' -format UDZO '" + (pkg / name).string() + "'").c_str()) == 0);
#else
    const std::string name = "MW3-Rebuild-" + v + "-x86_64.AppImage";
    put(pkg / name, program, true);
#endif
    const std::string bytes = text(pkg / name);
    put(pkg / "SHA256SUMS", rekit::sha256_hex(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()) + "  " + name + "\n");
    sign_fixture((pkg / "SHA256SUMS").string(), {1});
    put(root / "update.json", "[{\"tag_name\": \"v" + v + "\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"" + name +
                              "\", \"size\": " + std::to_string(bytes.size()) + ", \"browser_download_url\": \"file://" + (pkg / name).string() +
                              "\"}, {\"name\": \"SHA256SUMS\", \"browser_download_url\": \"file://" + (pkg / "SHA256SUMS").string() +
                              "\"}, {\"name\": \"SHA256SUMS.sig\", \"browser_download_url\": \"file://" + (pkg / "SHA256SUMS.sig").string() + "\"}]}]");
  };
  write_sources((root / "sources.json").string(), {"file:///nowhere/catalog.json"}, {1});
#if defined(__APPLE__)
  const fs::path target = root / "Applications" / "MW3 Rebuild.app", program = target / "Contents" / "MacOS" / "mw3launcher";
  put(program, "#!/bin/sh\necho old\n", true);
  const fs::path staged = target.string() + ".staged", old = target.string() + ".old";
#else
  const fs::path target = root / "MW3-Rebuild.AppImage", program = target;
  put(program, "#!/bin/sh\necho old\n", true);
  const fs::path staged = target.string() + ".staged", old = target.string() + ".old";
#endif
  const char* tmp_was = std::getenv("TMPDIR");
  const std::string tmp_keep = tmp_was ? tmp_was : "";
  const std::vector<std::pair<std::string, std::string>> env{{"MW3_UPDATE_API", "file://" + (root / "update.json").string()},
                                                            {"MW3_SOURCES_FILE", (root / "sources.json").string()}, {"MW3_UPDATE_TARGET", target.string()},
                                                            {"MW3_STAGE_AS_VERSION", "98.0.0"}, {"MW3_UPDATE_NO_RESTART", "1"}, {"TMPDIR", sys_tmp}};
  for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
  const auto stage = [&](std::string* words) {
    const upgrades::update::Verdict v = sdlfe::check_for_updates("98.0.0");
    return v.kind == upgrades::update::Verdict::kNewer && sdlfe::stage_update(wd.string(), v.release, [] { return true; }, words);
  };
  const auto apply = [&] {
    char a0[] = "mw3launcher";
    char* argv[] = {a0, nullptr};
    return sdlfe::apply_stage_at_start(wd.string(), 1, argv);
  };
  const fs::path note = wd / sdlfe::kStageNote;
  std::string words;
  sdlfe::Stage s;
  {  // a development build: never staged
    setenv("MW3_STAGE_AS_VERSION", "98.0.0-3-gabc123-dirty", 1);
    release("98.1.0");
    EXPECT(!stage(&words) && words.find("a development build") != std::string::npos && !fs::exists(note) && !fs::exists(staged));
    setenv("MW3_STAGE_AS_VERSION", "98.0.0", 1);
  }
  {  // offline: the download fails, nothing staged
    fs::rename(pkg, root / "pkg-away", ec);
    EXPECT(!stage(&words) && !fs::exists(note) && !fs::exists(staged));
    std::printf("  offline: %s\n", words.c_str());
    fs::rename(root / "pkg-away", pkg, ec);
  }
  {  // its program answers another version: thrown away
    release("97.0.0");
    const bool staged_it = stage(&words);
    std::printf("  another version: %s\n", words.c_str());
    EXPECT(!staged_it && words.find("did not answer --version with 98.1.0") != std::string::npos && !fs::exists(note) && !fs::exists(staged));
  }
  {  // BT-199: remembered, and not downloaded again at every start (its files away: a download would say so); again after a
     // while, longer each time; a newer release at once
    const fs::path failed = wd / sdlfe::kStageFailed;
    const auto days_ago = [&](int days) {  // the same note, its time moved back
      const std::string n = text(failed);
      const size_t at = n.find("at=");
      EXPECT(at != std::string::npos);
      put(failed, n.substr(0, at) + "at=" + std::to_string(static_cast<long long>(std::time(nullptr)) - days * 86400LL) + "\n");
    };
    fs::rename(pkg, root / "pkg-away", ec);
    EXPECT(!stage(&words) && words.find("v98.1.0 failed before: tried again in 1 day ") != std::string::npos);
    std::printf("  again: %s\n", words.c_str());
    fs::rename(root / "pkg-away", pkg, ec);
    days_ago(1);
    EXPECT(!stage(&words) && words.find("did not answer --version") != std::string::npos);
    EXPECT(!stage(&words) && words.find("tried again in 2 days") != std::string::npos);
    release("98.2.0", "", "98.2.0");
    EXPECT(stage(&words) && sdlfe::read_stage(wd.string(), &s) && s.tag == "v98.2.0" && !fs::exists(failed));
    sdlfe::drop_stage(wd.string(), "the test's");
  }
  {  // BT-199: a new program that takes over 10 s to answer (macOS reads a whole new app before its first start)
    release("98.1.0", "sleep 11\n");
    EXPECT(stage(&words) && fs::exists(note));
    std::printf("  slow to answer: %s\n", words.c_str());
    sdlfe::drop_stage(wd.string(), "the test's");
  }
#if defined(__APPLE__)
  {  // BT-199: a copying cut short before the program came: cleared by the next one
    release("98.1.0");
    put(staged / "Contents" / "Frameworks" / "half", "x");
    EXPECT(stage(&words) && fs::exists(staged) && !fs::exists(staged / "Contents" / "Frameworks"));
    sdlfe::drop_stage(wd.string(), "the test's");
  }
#endif
  {  // staged, then put in place at the start; the old copy aside until the new one's start clears it
    release("98.1.0");
    EXPECT(stage(&words) && sdlfe::read_stage(wd.string(), &s) && s.tag == "v98.1.0" && fs::exists(staged));
    std::printf("  staged: %s\n", words.c_str());
    EXPECT(text(program) == "#!/bin/sh\necho old\n");  // nothing replaced while it runs
#if defined(__APPLE__)
    put(target / "Contents" / "my notes.txt", "mine");  // the player's, in the app (BT-193)
#endif
#if defined(__APPLE__)
    // The app exactly as in its image: every file, its ad hoc seal checked strictly, Gatekeeper's verdict the same.
    EXPECT(std::system(("/usr/bin/diff -r '" + (root / "dmg-src" / "MW3 Rebuild.app").string() + "' '" + staged.string() + "' >/dev/null").c_str()) == 0);
    EXPECT(std::system(("/usr/bin/codesign --verify --deep --strict '" + staged.string() + "' 2>/dev/null").c_str()) == 0);
    const int gk_src = std::system(("/usr/sbin/spctl --assess --type execute '" + (root / "dmg-src" / "MW3 Rebuild.app").string() + "' 2>/dev/null").c_str());
    const int gk_staged = std::system(("/usr/sbin/spctl --assess --type execute '" + staged.string() + "' 2>/dev/null").c_str());
    EXPECT(gk_src == gk_staged);
#endif
    const auto t0 = std::chrono::steady_clock::now();
    EXPECT(apply());
    const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    std::printf("  put in place in %lld ms\n", ms);
    EXPECT(ms < 1000);
    EXPECT(text(program).find("98.1.0") != std::string::npos && !fs::exists(note) && !fs::exists(staged) && fs::exists(old));
    EXPECT(fs::exists(wd / sdlfe::kUpdateNote));  // the new copy reports the update (counts), as after a clicked one
#if defined(__APPLE__)
    EXPECT(std::system(("/usr/bin/codesign --verify --deep --strict '" + target.string() + "' 2>/dev/null").c_str()) == 0);
    EXPECT(text(old / "Contents" / "my notes.txt") == "mine");
    sdlfe::clear_update_leftovers(wd.string());  // the new copy's start
    EXPECT(!fs::exists(old) && text(wd / "kept files" / "MW3 Rebuild app" / "Contents" / "my notes.txt") == "mine");
#endif
  }
  {  // a stage changed after its sum: thrown away at the start, the copy untouched
    setenv("MW3_STAGE_AS_VERSION", "97.0.0", 1);
    put(program, "#!/bin/sh\necho old\n", true);
    EXPECT(stage(&words) && fs::exists(note));
    const fs::path staged_program = fs::path(sdlfe::read_stage(wd.string(), &s) ? s.staged : "") / s.program;
    put(s.program.empty() ? fs::path(s.staged) : staged_program, "#!/bin/sh\necho tampered 98.1.0\n", true);
    EXPECT(!apply() && !fs::exists(note) && !fs::exists(staged) && text(program) == "#!/bin/sh\necho old\n");
    EXPECT(fs::remove(wd / sdlfe::kStageFailed, ec));  // remembered; not for what follows
  }
  {  // the setting off: thrown away at the start
    EXPECT(stage(&words) && fs::exists(note));
    put(wd / "launcher-settings.json", "{\"format\": 1, \"update_launcher_automatically\": 0}\n");
    EXPECT(!apply() && !fs::exists(note) && text(program) == "#!/bin/sh\necho old\n");
    fs::remove(wd / "launcher-settings.json", ec);
    sdlfe::settings::reset();
  }
  {  // a stage no newer than this copy (it was updated by hand since): thrown away
    EXPECT(stage(&words) && fs::exists(note));
#if defined(__APPLE__)
    put(staged / "Contents" / "from the old.txt", "mine too");  // as after a stop with the two exchanged: the old app is there
#endif
    setenv("MW3_STAGE_AS_VERSION", "98.1.0", 1);
    EXPECT(!apply() && !fs::exists(note) && !fs::exists(staged));
#if defined(__APPLE__)
    EXPECT(text(wd / "kept files" / "MW3 Rebuild app" / "Contents" / "from the old.txt") == "mine too");
#endif
    setenv("MW3_STAGE_AS_VERSION", "97.0.0", 1);
  }
#if defined(__APPLE__)
  {  // the same, and the player's file can't be moved out: it stays, the next stage never goes over it, a later one goes on
    EXPECT(stage(&words) && fs::exists(note));
    put(staged / "Contents" / "held.txt", "mine as well");
    rekit::disk_step = [](const char* what, const std::string&) { return std::string(what) != "move"; };
    setenv("MW3_STAGE_AS_VERSION", "98.1.0", 1);
    EXPECT(!apply() && !fs::exists(note) && text(staged / "Contents" / "held.txt") == "mine as well");
    setenv("MW3_STAGE_AS_VERSION", "97.0.0", 1);
    EXPECT(!stage(&words) && words.find("could not be moved out") != std::string::npos && !fs::exists(note));
    EXPECT(text(staged / "Contents" / "held.txt") == "mine as well");
    rekit::disk_step = nullptr;
    fs::remove(wd / sdlfe::kStageFailed, ec);  // its days to wait
    EXPECT(stage(&words) && fs::exists(note) && !fs::exists(staged / "Contents" / "held.txt"));
    EXPECT(text(wd / "kept files" / "MW3 Rebuild app" / "Contents" / "held.txt") == "mine as well");
    sdlfe::drop_stage(wd.string(), "the check is done");
    EXPECT(!fs::exists(staged));
  }
#endif
  {  // a folder this user can't write: never staged (the UPDATE button stays)
    fs::permissions(target.parent_path(), fs::perms::owner_write, fs::perm_options::remove, ec);
    EXPECT(!stage(&words) && words.find("can't be written") != std::string::npos && !fs::exists(note));
    fs::permissions(target.parent_path(), fs::perms::owner_write, fs::perm_options::add, ec);
  }
  for (const auto& [k, v] : env) unsetenv(k.c_str());
  if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
  fs::remove_all(sys_tmp, ec);
  fs::remove_all(root, ec);
}

// BT-206: the catalog's next one (names of its own, its sums from the signed catalog) staged and put in place as any
// other; one that is another size or sum never, and not downloaded again at every start; one taken back while it
// downloads, or once staged, thrown away.
TEST(sdl_update_next_sums_and_taken_back) {
  namespace fs = std::filesystem;
  namespace u = upgrades::update;
  std::error_code ec;
  const fs::path root = fs::path(MW3_TEST_TMP) / "update_next";
  fs::remove_all(root, ec);
  const auto put = [&](const fs::path& p, const std::string& t, bool exec = false) {
    fs::create_directories(p.parent_path(), ec);
    std::ofstream(p, std::ios::binary) << t;
    if (exec) fs::permissions(p, fs::perms::owner_all, ec);
  };
  const auto text = [](const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  };
  const fs::path wd = root / "wd", pkg = root / "pkg", tmp = fs::temp_directory_path(ec) / ("mw3-next-" + std::to_string(getpid()));
  for (const fs::path& d : {wd, pkg, tmp}) fs::create_directories(d, ec);
  const std::string program_text = "#!/bin/sh\necho 'MechWarrior 3 Rebuild 98.1.0'\n";
#if defined(__APPLE__)
  const std::string name = "BattleTech-Launcher-v98.1.0-mac-arm64.dmg";
  put(root / "dmg-src" / "MW3 Rebuild.app" / "Contents" / "MacOS" / "mw3launcher", program_text, true);
  EXPECT(std::system(("/usr/bin/hdiutil create -quiet -fs HFS+ -volname 'MW3 Rebuild' -srcfolder '" + (root / "dmg-src").string() + "' -format UDZO '" +
                      (pkg / name).string() + "'").c_str()) == 0);
  const fs::path target = root / "Applications" / "MW3 Rebuild.app", program = target / "Contents" / "MacOS" / "mw3launcher";
#else
  const std::string name = "BattleTech-Launcher-v98.1.0-linux.AppImage";
  put(pkg / name, program_text, true);
  const fs::path target = root / "MW3-Rebuild.AppImage", program = target;
#endif
  put(program, "#!/bin/sh\necho old\n", true);
  const std::string bytes = text(pkg / name), sum = rekit::sha256_hex(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
  const fs::path staged = target.string() + ".staged", note = wd / sdlfe::kStageNote, failed = wd / sdlfe::kStageFailed;
  // The catalog as cached: its next one's file with `sha`; "" none.
  const auto cache = [&](const std::string& sha) {
    const std::string file = "{\"name\": \"" + name + "\", \"size\": " + std::to_string(bytes.size()) + ", \"sha256\": \"";
    put(wd / "catalog" / "games.json", "{\"catalog\": 1, \"revision\": 9, \"families\": [], \"games\": [], \"launcher\": {\"latest\": {\"tag\": \"v1.0.0\", \"files\": [" +
                                           file + sum + "\"}]}" + (sha.empty() ? "" : ", \"next\": {\"tag\": \"v98.1.0\", \"files\": [" + file + sha + "\"}]}") + "}}");
  };
  const auto release = [&](const std::string& sha, uint64_t size) {
    u::LauncherNext n;
    n.release.tag = "v98.1.0", n.release.files = {{name, sha, size}};
    u::Release r;
    r.tag = "v98.1.0", r.next = u::next_id(n);
    r.assets = {{name, "file://" + (pkg / name).string(), size, sha}};
    return r;
  };
  const char* tmp_was = std::getenv("TMPDIR");
  const std::string tmp_keep = tmp_was ? tmp_was : "";
  const std::vector<std::pair<std::string, std::string>> env{{"MW3_UPDATE_API", "file:///nowhere"}, {"MW3_UPDATE_TARGET", target.string()}, {"MW3_MAC_CPU", "arm64"},
                                                            {"MW3_STAGE_AS_VERSION", "98.0.0"}, {"MW3_UPDATE_NO_RESTART", "1"}, {"TMPDIR", tmp.string()}};
  for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
  const auto go = [] { return true; };
  const auto apply = [&] {
    char a0[] = "mw3launcher";
    char* argv[] = {a0, nullptr};
    return sdlfe::apply_stage_at_start(wd.string(), 1, argv);
  };
  const auto nothing = [&] { return !fs::exists(note) && !fs::exists(staged) && text(program) == "#!/bin/sh\necho old\n" && fs::is_empty(tmp / "MW3-Rebuild-update", ec); };
  std::string words;
  const std::string other = std::string(64, 'e');
  for (const u::Release& bad : {release(other, bytes.size()), release(sum, bytes.size() + 7), release(other, bytes.size() - 7)}) {
    fs::remove(failed, ec);
    const bool staged_it = sdlfe::stage_update(wd.string(), bad, go, &words);
    std::printf("  %s\n", words.c_str());
    EXPECT(!staged_it && nothing() && fs::exists(failed));
    fs::rename(pkg, root / "away", ec);  // gone: asked for again, it would say so
    EXPECT(!sdlfe::stage_update(wd.string(), bad, go, &words) && words.find("failed before: tried again in 1 day") != std::string::npos);
    fs::rename(root / "away", pkg, ec);
  }
  fs::remove(failed, ec);
  const u::Release good = release(sum, bytes.size());
  {  // taken back while it downloads: the catalog fetched meanwhile names none, then another
    for (const char* now : {"", "v98.2.0 abc"}) {
      sdlfe::note_next(good.next);
      EXPECT(!sdlfe::next_withdrawn(good));
      int asks = 0;
      EXPECT(!sdlfe::stage_update(wd.string(), good, [&] { return ++asks == 1 ? sdlfe::note_next(now), true : true; }, &words) && nothing() && !fs::exists(failed));
      std::printf("  %s\n", words.c_str());
      EXPECT(words.find("taken back") != std::string::npos && sdlfe::next_withdrawn(good));
    }
    const sdlfe::Downloaded d = sdlfe::download_update(good, (tmp / "MW3-Rebuild-update").string(), nullptr);  // UPDATE pressed on it
    EXPECT(!d.ok && !d.cancelled && d.words.find("taken back") != std::string::npos && nothing());
    u::Release latest = good;
    latest.next.clear();
    EXPECT(!sdlfe::next_withdrawn(latest));  // never another release
    sdlfe::note_next(good.next);
  }
  for (const std::string& now : {std::string(), other}) {  // staged, then gone from the catalog or another file: thrown away at the start
    cache(sum);
    EXPECT(sdlfe::stage_update(wd.string(), good, go, &words) && fs::exists(staged));
    cache(now);
    EXPECT(!apply() && nothing() && !fs::exists(failed));
  }
  for (const bool cached : {true, false}) {  // still in it, or no catalog to read: put in place
    put(program, "#!/bin/sh\necho old\n", true);
    fs::remove_all(target.string() + ".old", ec);
    cache(sum);
    if (!cached) fs::remove(wd / "catalog" / "games.json", ec);
    EXPECT(sdlfe::stage_update(wd.string(), good, go, &words) && apply() && text(program) == program_text);
  }
  for (const auto& [k, v] : env) unsetenv(k.c_str());
  if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
  fs::remove_all(tmp, ec);
  if (!check::failures) fs::remove_all(root, ec);
}

// BT-206, the launcher itself: a system too old for the next one is told once, and again when CHECK FOR UPDATES asks,
// with latest offered; the next one taken out of the catalog while its download comes (a FIFO: a slow server) stops it,
// and latest is offered in its place.
TEST(sdl_program_launcher_next_too_old_and_taken_back) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_next";
  fs::remove_all(dir, ec);
  for (const char* d : {"/api", "/games", "/tmp", "/rel/mw3-re/v99.0.0"}) fs::create_directories(dir + d, ec);
#if defined(__APPLE__)
  const std::string old_name = "BattleTech-Launcher-v98.0.0-mac.dmg", new_name = "BattleTech-Launcher-v99.0.0-mac-arm64.dmg";
  const fs::path target = dir + "/BattleTech.app";
  fs::create_directories(target / "Contents" / "MacOS", ec);
  std::ofstream(target / "Contents" / "MacOS" / "mw3launcher") << "#!/bin/sh\n";
#else
  const std::string old_name = "BattleTech-Launcher-v98.0.0-x86_64.AppImage", new_name = "BattleTech-Launcher-v99.0.0-linux.AppImage";
  const fs::path target = dir + "/BattleTech.AppImage";
  std::ofstream(target) << "#!/bin/sh\n";
#endif
  const std::string fifo = dir + "/rel/mw3-re/v99.0.0/" + new_name;
  EXPECT(mkfifo(fifo.c_str(), 0600) == 0);
  const auto catalog = [&](int revision, bool next, const std::string& latest = "v98.0.0") {
    const auto file = [](const std::string& n) { return "\"files\": [{\"name\": \"" + n + "\", \"size\": 50000000, \"sha256\": \"" + std::string(64, 'f') + "\"}]"; };
    std::ofstream(dir + "/catalog.json")
        << "{\"catalog\": 1, \"revision\": " << revision << ", \"homes\": [{\"key\": \"here\", \"releases\": \"file://" << dir << "/api/{repo}.json\", \"order\": 1, "
           "\"downloads\": \"file://" << dir << "/rel/{repo}/{tag}/{name}\"}], \"launcher\": {\"latest\": {\"tag\": \"" << latest << "\", " << file(old_name) << "}"
        << (next ? ", \"next\": {\"tag\": \"v99.0.0\", \"needs\": {\"mac\": \"13.0\", \"linux\": \"2.35\"}, " + file(new_name) + "}" : std::string())
        << "}, \"families\": [], \"games\": []}";
  };
  const auto run = [&](const std::string& name, const std::vector<std::pair<std::string, std::string>>& more) {
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
        {"MW3_UPDATE_API", "file://" + dir + "/api/launcher.json"}, {"MW3_LAUNCHER_FRAMES", "60"}, {"MW3_LAUNCHER_FRAMES_HOLD", "checks"}, {"MW3_NO_IMPORT", "1"}, {"MW3_VULKAN_CHECK", "ok"},
        {"TMPDIR", dir + "/tmp"}, {"MW3_MAC_CPU", "arm64"}, {"MW3_UPDATE_TARGET", target.string()}, {"MW3_STAGE_AS_VERSION", "97.0.0"}, {"MW3_UPDATE_NO_RESTART", "1"},
        {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    env.insert(env.end(), more.begin(), more.end());
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/" + name + ".log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    std::ifstream f(dir + "/" + name + ".log");
    const std::string log((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::printf("%s:\n", name.c_str());
    for (const char* what : {"launcher: update", "UPDATE AVAILABLE", "catalog: revision", "focus "})
      for (size_t a = 0; (a = log.find(what, a)) != std::string::npos; ++a) std::printf("    %s\n", log.substr(a, log.find('\n', a) - a).c_str());
    return log;
  };
  catalog(1000, true);
  const char* const kTooOld = "Version 99.0.0 of the BattleTech launcher needs ";
  const std::string first = run("too_old", {{"MW3_SYSTEM_VERSION", "1.0"}}), second = run("too_old_again", {{"MW3_SYSTEM_VERSION", "1.0"}}),
                    unread = run("not_read", {{"MW3_SYSTEM_VERSION", "Ventura"}});
  EXPECT(has(first, kTooOld) && !has(second, kTooOld) && !has(unread, kTooOld));
  for (const std::string* log : {&first, &second, &unread})
    EXPECT(has(*log, "UPDATE AVAILABLE 98.0.0") && !has(*log, "UPDATE AVAILABLE 99") && has(*log, "the next one not offered: v99.0.0 needs"));
  catalog(1001, true, "v0.0.1");  // nothing else is newer: the button asks
  std::ofstream(dir + "/api/launcher.json") << "[{\"tag_name\": \"v0.0.1\", \"assets\": [{\"name\": \"" << std::regex_replace(old_name, std::regex("98.0.0"), "0.0.1")
                                            << "\", \"size\": 1, \"browser_download_url\": \"file:///x\"}]}]";
  const std::string asked = run("too_old_asked", {{"MW3_SYSTEM_VERSION", "1.0"}, {"MW3_LAUNCHER_NAV", "next,prev,prev,press"}, {"MW3_LAUNCHER_FRAMES", "300"}});
  EXPECT(has(asked, (std::string("launcher: updates: Everything is up to date. ") + kTooOld).c_str()));
  catalog(1002, true);
  run("cached", {{"MW3_SYSTEM_VERSION", "1.0"}});

  std::atomic<bool> stop{false};
  std::atomic<long long> sent{0};
  const auto pipe_was = std::signal(SIGPIPE, SIG_IGN);
  std::thread feed([&] {  // 50 MB at 1 MB a second
    int fd = -1;
    while (!stop && (fd = ::open(fifo.c_str(), O_WRONLY | O_NONBLOCK)) < 0) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    if (fd < 0) return;
    ::fcntl(fd, F_SETFL, ::fcntl(fd, F_GETFL) & ~O_NONBLOCK);
    const std::string some(50000, 'x');
    while (!stop && sent < 50000000 && ::write(fd, some.data(), some.size()) > 0) sent += 50000, std::this_thread::sleep_for(std::chrono::milliseconds(50));
    ::close(fd);
  });
  catalog(1003, false);
  const std::string back = run("taken_back", {{"MW3_SYSTEM_VERSION", "20.0"}, {"MW3_UPDATE_STAGE", "1"}, {"MW3_CATALOG_START", "late"},
                                              {"MW3_CATALOG_FETCH_DELAY_MS", "2500"}, {"MW3_LAUNCHER_FRAMES", "600"}});
  stop = true;
  feed.join();
  std::signal(SIGPIPE, pipe_was);
  std::printf("  %lld bytes had come\n", sent.load());
  EXPECT(has(back, "UPDATE AVAILABLE 99.0.0") && has(back, "update: v99.0.0 was taken back") && has(back, "not staged: This version was taken back") && has(back, "UPDATE AVAILABLE 98.0.0"));
  EXPECT(sent > 0 && sent < 25000000 && !fs::exists(target.string() + ".staged") && fs::is_empty(dir + "/tmp/MW3-Rebuild-update", ec));
  if (!check::failures) fs::remove_all(dir, ec);
}

// BT-206, a stopped download's part. A stand-in server that goes on from a Range, `rate` bytes every 20 ms.
namespace {
std::string text_of(const std::string& f) {
  std::ifstream in(f, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}
class RangeServer {
 public:
  explicit RangeServer(std::string b) : body(std::move(b)) {
    sockaddr_in a{};
    a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    srv_ = socket(AF_INET, SOCK_STREAM, 0);
    EXPECT(srv_ >= 0 && bind(srv_, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0 && listen(srv_, 8) == 0);
    socklen_t al = sizeof a;
    getsockname(srv_, reinterpret_cast<sockaddr*>(&a), &al);
    url = "http://127.0.0.1:" + std::to_string(ntohs(a.sin_port)) + "/file";
    pipe_was_ = std::signal(SIGPIPE, SIG_IGN);
    th_ = std::thread([this] {
      for (int c; (c = accept(srv_, nullptr, nullptr)) >= 0;) served_.emplace_back([this, c] { serve(c); });
    });
  }
  ~RangeServer() {
    stop_ = true;
    shutdown(srv_, SHUT_RDWR), close(srv_);
    th_.join();
    for (std::thread& t : served_) t.join();
    std::signal(SIGPIPE, pipe_was_);
  }
  std::vector<size_t> asked() {  // where each request since the last call began
    std::lock_guard<std::mutex> l(mu_);
    return std::exchange(asked_, {});
  }
  std::string body, url;
  std::atomic<size_t> rate{200000};
  std::atomic<bool> gone{false}, whole_only{false};  // every connection closed at once; no Range taken

 private:
  void serve(int c) {
    std::string req;
    char buf[2048];
    while (req.find("\r\n\r\n") == std::string::npos) {
      const ssize_t got = recv(c, buf, sizeof buf, 0);
      if (got <= 0) return void(close(c));
      req.append(buf, static_cast<size_t>(got));
    }
    size_t from = 0;
    if (const size_t r = req.find("Range: bytes="); r != std::string::npos) from = std::strtoull(req.c_str() + r + 13, nullptr, 10);
    {
      std::lock_guard<std::mutex> l(mu_);
      asked_.push_back(from);
    }
    if (gone) return void(close(c));
    if (whole_only) from = 0;
    const std::string size = std::to_string(body.size());
    const std::string head = (from ? "HTTP/1.1 206 Partial Content\r\nContent-Range: bytes " + std::to_string(from) + "-" + std::to_string(body.size() - 1) + "/" + size : std::string("HTTP/1.1 200 OK")) +
                             "\r\nConnection: close\r\nContent-Length: " + std::to_string(body.size() - from) + "\r\n\r\n";
    send(c, head.data(), head.size(), 0);
    for (size_t at = from; at < body.size() && !stop_;) {
      const ssize_t sent = send(c, body.data() + at, std::min<size_t>(rate, body.size() - at), 0);
      if (sent <= 0) break;
      at += static_cast<size_t>(sent);
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    close(c);
  }
  int srv_ = -1;
  std::atomic<bool> stop_{false};
  std::mutex mu_;
  std::vector<size_t> asked_;
  std::thread th_;
  std::vector<std::thread> served_;
  void (*pipe_was_)(int) = nullptr;
};
std::string noise(size_t n) {
  std::string b(n, '\0');
  uint32_t x = 12345;
  for (char& c : b) x = x * 1103515245u + 12345u, c = static_cast<char>(x >> 24);
  return b;
}
}  // namespace

// What a stopped download leaves is gone on with only for the same file, and the whole file's sum decides, whatever was kept.
TEST(sdl_update_keeps_a_stopped_download) {
  namespace fs = std::filesystem;
  namespace u = upgrades::update;
  std::error_code ec;
  const fs::path root = fs::path(MW3_TEST_TMP) / "keeps_download", wd = root / "wd", keep = wd / "launcher-download", dir = root / "tmp";
  fs::remove_all(root, ec), fs::create_directories(wd, ec);
#if defined(__APPLE__)
  const std::string name = "BattleTech-Launcher-v98.1.0-mac.dmg";
#else
  const std::string name = "BattleTech-Launcher-v98.1.0-x86_64.AppImage";
#endif
  RangeServer web(noise(3000000));
  const fs::path part = keep / (name + ".part"), note = keep / (name + ".part.txt");
  const auto sum_of = [](const std::string& b) { return rekit::sha256_hex(reinterpret_cast<const uint8_t*>(b.data()), b.size()); };
  const std::string sum = sum_of(web.body);
  const auto release = [&](const std::string& s) {
    u::Release r;
    r.tag = "v98.1.0", r.assets = {{name, web.url, web.body.size(), s}};
    return r;
  };
  const std::vector<std::pair<const char*, std::string>> env{{"MW3_UPDATE_API", "file:///nowhere"}, {"MW3_DOWNLOAD_LOCAL_HTTP", "1"}, {"MW3_UPDATE_TARGET", (root / "BattleTech.AppImage").string()}};
  for (const auto& [k, v] : env) setenv(k, v.c_str(), 1), SDL_SetEnvironmentVariable(SDL_GetEnvironment(), k, v.c_str(), true);
  const auto get = [&](const u::Release& r, uint64_t stop_at = UINT64_MAX) {
    return sdlfe::download_update(r, dir.string(), [&](double, uint64_t got, bool) { return got < stop_at; }, wd.string());
  };
  const auto stopped = [&] {  // one stopped past its first MB: the bytes left
    fs::remove_all(keep, ec), web.asked();
    const sdlfe::Downloaded d = get(release(sum), 1000000);
    EXPECT(!d.ok && d.cancelled && fs::exists(note) && web.asked() == std::vector<size_t>{0});
    const size_t n = fs::exists(part) ? static_cast<size_t>(fs::file_size(part)) : 0;
    EXPECT(n >= 1000000 && n < web.body.size() && text_of(part.string()) == web.body.substr(0, n));
    return n;
  };
  const auto whole = [&](const sdlfe::Downloaded& d) {  // the file, checked, and nothing kept
    const bool ok = d.ok && text_of(d.path) == web.body && !fs::exists(keep);
    if (!ok) std::printf("  %s %s\n", d.words.c_str(), d.detail.c_str());
    fs::remove(d.path, ec);
    return ok;
  };
  using At = std::vector<size_t>;
  size_t n = stopped();
  EXPECT(whole(get(release(sum))) && web.asked() == At{n});  // gone on with
  n = stopped();
  web.whole_only = true;  // a server that starts over: so does the file
  EXPECT(whole(get(release(sum))) && web.asked() == (At{n, 0}));
  web.whole_only = false;
  n = stopped();
  {
    std::fstream f(part, std::ios::binary | std::ios::in | std::ios::out);
    f.seekp(500000), f.write("damaged", 7);
  }
  EXPECT(whole(get(release(sum))) && web.asked() == (At{n, 0}));  // its bytes were bad: once more, whole
  n = stopped();
  {
    const std::string other(64, 'e');  // another file under the name: never the kept bytes, and not twice
    const sdlfe::Downloaded d = get(release(other));
    EXPECT(!d.ok && d.damaged && web.asked() == At{0} && !fs::exists(keep) && fs::is_empty(dir, ec));
  }
  n = stopped();
  std::ofstream(part, std::ios::binary | std::ios::app) << web.body.substr(n);  // stopped before its check
  EXPECT(whole(get(release(sum))) && web.asked().empty());
  n = stopped();
  std::ofstream(part, std::ios::binary | std::ios::app) << web.body.substr(n) << "more";
  EXPECT(whole(get(release(sum))) && web.asked() == At{0});
  n = stopped();
  web.gone = true;  // the connection lost: kept, and gone on with later
  {
    const sdlfe::Downloaded d = get(release(sum));
    EXPECT(!d.ok && !d.cancelled && fs::file_size(part, ec) == n);
  }
  web.gone = false, web.asked();
  {
    std::thread other([&] {  // a crashed launcher's curl still at it: waited for
      std::ofstream f(part, std::ios::binary | std::ios::app);
      for (size_t at = n; at < web.body.size(); at += 250000) f << web.body.substr(at, 250000) << std::flush, std::this_thread::sleep_for(std::chrono::milliseconds(200));
    });
    EXPECT(whole(get(release(sum))) && web.asked().empty());
    other.join();
  }
  stopped();
  const auto old = fs::file_time_type::clock::now();
  for (const int days : {13, 15}) {  // one nothing went on with for two weeks goes at a start
    for (const fs::path& f : {part, note}) fs::last_write_time(f, old - std::chrono::hours(24 * days), ec);
    sdlfe::clear_update_leftovers(wd.string());
    EXPECT(fs::exists(part) == (days == 13) && fs::exists(keep) == (days == 13));
  }
  stopped();
  sdlfe::forget_download(wd.string());
  EXPECT(!fs::exists(keep));
  for (const auto& [k, v] : env) unsetenv(k), SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), k);
  if (!check::failures) fs::remove_all(root, ec);
}

// The free space, looked at before a byte is asked for: every folder on one disk together, with the kit's spare; an
// update's: its download (less what is kept) and what is installed, as the catalog says or three times the package.
TEST(sdl_update_looks_at_the_free_space_first) {
  namespace fs = std::filesystem;
  namespace u = upgrades::update;
  std::error_code ec;
  const fs::path root = fs::path(MW3_TEST_TMP) / "free_space", wd = root / "wd", keep = wd / "launcher-download", dir = root / "tmp";
  fs::remove_all(root, ec), fs::create_directories(wd, ec);
  const uint64_t mb = 1 << 20, spare = rekit::space_spare();
  const auto room = [&](uint64_t bytes) { setenv("MW3_FREE_SPACE", std::to_string(bytes).c_str(), 1); };
  room(300 * mb + spare);
  EXPECT(sdlfe::no_room({{root / "a" / "b", 100 * mb}, {root, 200 * mb}}).empty());
  room(300 * mb + spare - 1);
  EXPECT(sdlfe::no_room({{root / "a" / "b", 100 * mb}}).empty());
  const std::string at = root.string(), disk = at.rfind("/Volumes/", 0) == 0 ? "the disk " + at.substr(9, at.find('/', 9) - 9) : "your disk";
  const std::string words = sdlfe::no_room({{root / "a" / "b", 100 * mb}, {root, 200 * mb}});
  std::printf("  %s\n", words.c_str());
  EXPECT(words == "There isn't enough free space for this update. It needs " + u::size_words(300 * mb + spare) + " on " + disk + ", which has " + u::size_words(300 * mb + spare - 1) + " free.");
  unsetenv("MW3_FREE_SPACE");
  EXPECT(sdlfe::no_room({{root, 1}}).empty() && !sdlfe::no_room({{root, uint64_t{1} << 60}}).empty());  // the disk's own
#if defined(__APPLE__)
  const std::string name = "BattleTech-Launcher-v98.1.0-mac.dmg";
  const uint64_t grows = 3;
#else
  const std::string name = "BattleTech-Launcher-v98.1.0-x86_64.AppImage";
  const uint64_t grows = 1;
#endif
  const std::string body = noise(1000);
  std::ofstream(root / name, std::ios::binary) << body;
  const std::string target = (root / "BattleTech.app").string();
  setenv("MW3_UPDATE_API", "file:///nowhere", 1), setenv("MW3_UPDATE_TARGET", target.c_str(), 1);
  const auto got = [&](uint64_t size, uint64_t unpacked) {  // the file is far smaller than it says: one that is let begin is damaged
    u::Release r;
    r.tag = "v98.1.0", r.assets = {{name, "file://" + (root / name).string(), size, std::string(64, 'e'), unpacked}};
    const sdlfe::Downloaded d = sdlfe::download_update(r, dir.string(), nullptr, wd.string());
    EXPECT(!d.ok && !d.cancelled && d.damaged == (d.words.find("free space") == std::string::npos));
    return d.damaged;
  };
  room((1 + grows) * 100 * mb + spare);
  EXPECT(got(100 * mb, 0) && !got(100 * mb + 1, 0));
  room(350 * mb + spare);
  EXPECT(got(100 * mb, 250 * mb) && !got(100 * mb, 250 * mb + 1));  // the catalog's own
  fs::create_directories(keep, ec);
  std::ofstream(keep / (name + ".part"), std::ios::binary) << std::string(1000, 'x');
  room(350 * mb + spare - 1000);
  EXPECT(got(100 * mb, 250 * mb));  // less what is kept
  for (const char* k : {"MW3_FREE_SPACE", "MW3_UPDATE_API", "MW3_UPDATE_TARGET"}) unsetenv(k);
  if (!check::failures) fs::remove_all(root, ec);
}

// The launcher itself: a quit and a crash keep the part, the next one goes on with it, by itself or on UPDATE; CANCEL
// keeps nothing. No room: said on UPDATE, nothing asked for, not counted as an update that failed.
TEST(sdl_program_launcher_goes_on_with_a_stopped_update) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_kept";
  fs::remove_all(dir, ec);
  for (const char* d : {"/api", "/games", "/tmp", "/wd"}) fs::create_directories(dir + d, ec);
#if defined(__APPLE__)
  const std::string name = "BattleTech-Launcher-v98.1.0-mac.dmg", target = dir + "/BattleTech.app";
  fs::create_directories(target + "/Contents/MacOS", ec);
  std::ofstream(target + "/Contents/MacOS/mw3launcher") << "#!/bin/sh\n";
#else
  const std::string name = "BattleTech-Launcher-v98.1.0-x86_64.AppImage", target = dir + "/BattleTech.AppImage";
  std::ofstream(target) << "#!/bin/sh\n";
#endif
  RangeServer web(noise(8000000));
  web.rate = 40000;  // 2 MB a second
  std::ofstream(dir + "/api/SHA256SUMS") << rekit::sha256_hex(reinterpret_cast<const uint8_t*>(web.body.data()), web.body.size()) << "  " << name << "\n";
  std::ofstream(dir + "/api/launcher.json") << "[{\"tag_name\": \"v98.1.0\", \"assets\": [{\"name\": \"" << name << "\", \"size\": " << web.body.size() << ", \"browser_download_url\": \"" << web.url
                                            << "\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, \"browser_download_url\": \"file://" << dir << "/api/SHA256SUMS\"}]}]";
  const std::string keep = dir + "/wd/launcher-download", part = keep + "/" + name + ".part", failed = dir + "/wd/" + sdlfe::kStageFailed;
  const auto kept = [&] { return fs::exists(part, ec) ? static_cast<size_t>(fs::file_size(part, ec)) : size_t{0}; };
  const auto start = [&](const std::string& run, const std::vector<std::pair<std::string, std::string>>& more) {
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_START", "none"}, {"MW3_UPDATE_API", "file://" + dir + "/api/launcher.json"},
        {"MW3_LAUNCHER_FRAMES", "60"}, {"MW3_LAUNCHER_FRAMES_HOLD", "checks,background,work"}, {"MW3_NO_IMPORT", "1"}, {"MW3_VULKAN_CHECK", "ok"}, {"TMPDIR", dir + "/tmp"},
        {"MW3_UPDATE_TARGET", target}, {"MW3_STAGE_AS_VERSION", "97.0.0"}, {"MW3_UPDATE_NO_RESTART", "1"}, {"MW3_DOWNLOAD_LOCAL_HTTP", "1"},
        {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    env.insert(env.end(), more.begin(), more.end());
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/" + run + ".log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    return pid;
  };
  const auto ended = [&](const std::string& run, pid_t pid) {
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    const std::string log = text_of(dir + "/" + run + ".log");
    std::printf("%s: %zu kept\n", run.c_str(), kept());
    for (const char* what : {"launcher: update", "launcher: download", "update all: ", "CANCEL pressed"})
      for (size_t a = 0; (a = log.find(what, a)) != std::string::npos; ++a) std::printf("    %s\n", log.substr(a, log.find('\n', a) - a).c_str());
    return log;
  };
  const auto went_on = [](const std::string& log, size_t n) { return has(log, ("download: going on from the " + std::to_string(n) + " bytes kept").c_str()); };
  const std::pair<std::string, std::string> press{"MW3_LAUNCHER_UPDATE_ALL", "1"}, stage{"MW3_UPDATE_STAGE", "1"};

  const pid_t quit = start("quit", {press});
  for (int i = 0; i < 400 && kept() < 500000; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(20));
  ::kill(quit, SIGTERM);  // SDL's quit
  ended("quit", quit);
  const size_t n = kept();
  EXPECT(n > 0 && n < web.body.size() && web.asked() == std::vector<size_t>{0});
  const pid_t crash = start("crash", {stage});  // going on by itself, then killed
  for (int i = 0; i < 400 && kept() < n + 500000; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(20));
  ::kill(crash, SIGKILL);
  int status = 0;
  EXPECT(waited(crash, &status) && WIFSIGNALED(status) && web.asked() == std::vector<size_t>{n});
  EXPECT(went_on(text_of(dir + "/crash.log"), n) && kept() >= n + 500000);
  const std::string after = ended("after", start("after", {stage}));
  EXPECT(has(after, "download: going on from the ") && !has(after, "got again from its start") && !fs::exists(keep));
  EXPECT(has(after, "update: not staged: it") && fs::exists(failed));  // whole and right; no program is in it
  fs::remove(failed, ec), web.asked();
  const std::string cancel = ended("cancel", start("cancel", {press, {"MW3_LAUNCHER_CANCEL_AT", "launcher"}}));
  EXPECT(has(cancel, "CANCEL pressed during launcher") && web.asked() == std::vector<size_t>{0} && !fs::exists(keep));
  const std::string full = ended("full", start("full", {press, {"MW3_FREE_SPACE", "1000000"}})), full_stage = ended("full_stage", start("full_stage", {stage, {"MW3_FREE_SPACE", "1000000"}}));
  EXPECT(has(full, "98.1.0: failed: there isn't enough free space for this update. It needs ") && has(full_stage, "not staged: There isn't enough free space"));
  EXPECT(web.asked().empty() && !fs::exists(failed) && !fs::exists(keep));
  if (!check::failures) fs::remove_all(dir, ec);
}

// BT-199: started with stdout and stderr on a pipe whose reader has gone (as 2.5.4's and 2.6.0's restart leaves them),
// or closed, the launcher goes on, SIGPIPE at its default; with a reader its words come as before.
TEST(sdl_program_launcher_lives_without_its_output) {
  posix_spawnattr_t attr;
  posix_spawnattr_init(&attr);
  sigset_t pipe_only;
  sigemptyset(&pipe_only), sigaddset(&pipe_only, SIGPIPE);
  posix_spawnattr_setsigdefault(&attr, &pipe_only);
  posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGDEF);
  const auto version = [&](int how, std::string* said) {  // 0: a reader, 1: its reader gone, 2: closed
    int p[2];
    EXPECT(pipe(p) == 0);
    fcntl(p[0], F_SETFD, FD_CLOEXEC), fcntl(p[1], F_SETFD, FD_CLOEXEC);
    if (how == 1) close(p[0]);
    posix_spawn_file_actions_t io;
    posix_spawn_file_actions_init(&io);
    for (int fd : {1, 2}) how == 2 ? posix_spawn_file_actions_addclose(&io, fd) : posix_spawn_file_actions_adddup2(&io, p[1], fd);
    std::string bin = MW3_LAUNCHER_BIN;
    char a1[] = "--version";
    char* argv[] = {bin.data(), a1, nullptr};
    pid_t pid = -1;
    EXPECT(posix_spawn(&pid, bin.c_str(), &io, &attr, argv, environ) == 0);
    posix_spawn_file_actions_destroy(&io);
    close(p[1]);
    char buf[512];
    for (ssize_t n; how != 1 && (n = read(p[0], buf, sizeof buf)) > 0;) said->append(buf, static_cast<size_t>(n));
    if (how != 1) close(p[0]);
    int st = 0;
    waitpid(pid, &st, 0);
    std::printf("  %s: %s %d\n", how == 0 ? "a reader" : how == 1 ? "its reader gone" : "closed", WIFSIGNALED(st) ? "signal" : "exit",
                WIFSIGNALED(st) ? WTERMSIG(st) : WEXITSTATUS(st));
    return WIFEXITED(st) && WEXITSTATUS(st) == 0;
  };
  std::string said, none;
  EXPECT(version(0, &said) && !said.empty());
  EXPECT(version(1, &none));
  EXPECT(version(2, &none) && none.empty());
  posix_spawnattr_destroy(&attr);
}

// BT-199, the launcher's own start (nothing stood in for but the version it takes itself for): a staged update put in
// place and started in this process. The new copy's lines reach what the launcher was started with, the launcher's last
// ones are in its log, and none of its files come along. One that can't be started: this launcher goes on, its log too.
TEST(sdl_program_launcher_restart_hands_over_its_output) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path root = fs::path(MW3_TEST_TMP) / "restart_output", wd = root / "wd";
#if defined(__APPLE__)
  const fs::path target = root / "MW3 Rebuild.app", in_it = fs::path("Contents") / "MacOS" / "mw3launcher";
  const char* const way = "mac-app";
#else
  const fs::path target = root / "MW3-Rebuild.AppImage", in_it;
  const char* const way = "appimage";
#endif
  const auto text = [](const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  };
  for (const bool starts : {true, false}) {
    fs::remove_all(root, ec);
    fs::create_directories(wd, ec);
    const std::string fresh = "#!/bin/sh\necho 'the new copy speaks'\necho 'and on stderr' >&2\necho yes >'" + (root / "alive").string() +
                              "'\nif [ -d /proc/$$/fd ]; then ls -l /proc/$$/fd; else /usr/sbin/lsof -p $$; fi 2>/dev/null >'" + (root / "files").string() + "'\n";
    const fs::path staged = target.string() + ".staged";
    for (const auto& [at, words] : {std::pair<fs::path, std::string>{target, "#!/bin/sh\necho old\n"}, {staged, fresh}}) {
      const fs::path program = in_it.empty() ? at : at / in_it;
      fs::create_directories(program.parent_path(), ec);
      std::ofstream(program, std::ios::binary) << words;
      fs::permissions(program, starts || at == target ? fs::perms::owner_all : fs::perms::owner_read | fs::perms::owner_write, ec);
    }
    std::ofstream(wd / sdlfe::kStageNote) << "tag=v98.1.0\nway=" << way << "\nstaged=" << staged.string() << "\ntarget=" << target.string() << "\nprogram=" << in_it.string()
                                          << "\nsha256=" << rekit::sha256_hex(reinterpret_cast<const uint8_t*>(fresh.data()), fresh.size()) << "\nstarted=0\n";
    const std::string cmd = "cd '" + root.string() + "' && HOME='" + root.string() + "' XDG_DATA_HOME='" + root.string() + "/xdg' MW3_STAGE_AS_VERSION=98.0.0 MW3_UPDATE_TARGET='" +
                            target.string() + "' MW3_LAUNCHER_FRAMES=2 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy '" + MW3_LAUNCHER_BIN + "' --hidden --write-dir '" + wd.string() +
                            "' >out.txt 2>err.txt";
    const int code = std::system(cmd.c_str());
    const std::string out = text(root / "out.txt"), err = text(root / "err.txt"), log = text(wd / "mw3launcher.log"), files = text(root / "files");
    std::printf("  %s: code %d, the new copy ran: %s, our log came along: %s\n", starts ? "started" : "can't be started", code, fs::exists(root / "alive") ? "yes" : "no",
                files.find("mw3launcher.log") != std::string::npos ? "yes" : "no");
    EXPECT(code == 0 && log.find("v98.1.0 put in place in") != std::string::npos);
    const size_t placed = out.find("v98.1.0 put in place in");
    if (starts) {
      const size_t spoke = out.find("the new copy speaks");
      EXPECT(fs::exists(root / "alive") && placed != std::string::npos && spoke != std::string::npos && spoke > placed && err.find("and on stderr") != std::string::npos);
      EXPECT(!files.empty() && files.find("mw3launcher.log") == std::string::npos);
    } else {  // its lines after it too, in the log and on the console
      const char* const said = "the new copy could not be started";
      const size_t in_log = log.find(said), after = log.find('\n', in_log);
      EXPECT(!fs::exists(root / "alive") && in_log != std::string::npos && after != std::string::npos && after + 1 < log.size() && out.find(said) != std::string::npos);
    }
  }
  if (!check::failures) fs::remove_all(root, ec);
}

// BT-136: a program of this user's found running by its path (proc_pidpath, /proc), and no longer once it ends.
TEST(sdl_update_finds_a_program_running) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path dir = fs::path(MW3_TEST_TMP) / "program_running";
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  const fs::path prog = dir / "a game";
  fs::copy_file(MW3_VERSION_STUB, prog, ec);  // our own build: a copy of a system program can hang in its exit
  fs::permissions(prog, fs::perms::owner_all, ec);
  EXPECT(!sdlfe::program_running(prog.string()));
  pid_t pid = -1;
  std::string p = prog.string();
  char a1[] = "--sleep", a2[] = "30";
  char* argv[] = {p.data(), a1, a2, nullptr};
  EXPECT(posix_spawn(&pid, p.c_str(), nullptr, nullptr, argv, environ) == 0);
  bool seen = false;
  for (int i = 0; i < 50 && !(seen = sdlfe::program_running(prog.string())); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
  EXPECT(seen && !sdlfe::program_running((dir / "another").string()));
  ::kill(pid, SIGTERM);
  ::waitpid(pid, nullptr, 0);
  EXPECT(!sdlfe::program_running(prog.string()));
  fs::remove_all(dir, ec);
}

// BT-151: a stand-in game's --update notes "from-there" when the --from it was given is a file at that moment.
static const char* const kFromThere = "p=; for a in \"$@\"; do [ \"$p\" = --from ] && [ -f \"$a\" ] && echo from-there >> \"$R/asked\"; p=$a; done; ";
// BT-151: no file of that name left anywhere under `dir` (the launcher's download removed once the game had it).
static bool none_left(const std::string& dir, const std::string& name) {
  std::error_code ec;
  for (auto it = std::filesystem::recursive_directory_iterator(dir, ec); !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
    if (it->path().filename() == name) return false;
  return true;
}

// BT-136 (docs/launcher.md, Updates on their own): an installed game with 0.2.0 out downloads it in the background
// (MW3_GAMES_AUTO_UPDATE: a check run takes part), PLAY live the whole time. "closed": put in place at once. "running":
// its PLAY pressed first; the update waits, the game untouched while it runs, and goes in once it exits. "off":
// update_games_automatically 0, nothing downloaded. "asks" (BT-151): its status serves "update": 2, so it updates
// itself, given the launcher's checked download (--from), removed afterwards.
TEST(sdl_program_launcher_updates_games_in_the_background) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string base = std::string(MW3_TEST_TMP) + "/launcher_auto_games";
  fs::remove_all(base, ec);
  auto read = [](const std::string& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  for (const char* name : {"closed", "running", "off", "asks"}) {
    const std::string c = name, dir = base + "/" + c, k = "btx";
    for (const char* d : {"/api", "/games", "/wd/music", "/tmp", "/rel"}) fs::create_directories(dir + d, ec);
    std::ofstream(dir + "/wd/music/track02.wav") << "x";
    std::ofstream(dir + "/games/rebuild-games.txt") << "# the launcher's games folder\n";
    for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
      std::ofstream(dir + "/api/" + repo + ".json") << "[]";
    const auto program = [&](const std::string& v) {
      if (c == "asks")
        return "#!/bin/sh\nR='" + dir + "'\necho \"$*\" >> \"$R/asked\"\nif [ \"$1\" = --status ]; then echo '{\"kit\": 1, \"game\": \"btx\", \"version\": \"'$(cat \"$R/ver\" 2>/dev/null || echo " + v +
               ")'\", \"files\": {\"state\": \"ready\", \"where\": \"" + dir + "\"}, \"first_run\": {\"pending\": []}, \"needs\": [], \"update\": 2}'; exit 0; fi\n"
               "if [ \"$1\" = --update ]; then " + kFromThere + "echo 0.2.0 > \"$R/ver\"; printf 'game=btx\\ntag=btx-v0.2.0\\nfrom=github\\n' > '" + dir +
               "/games/Game X/rebuild-game.txt'; echo '{\"done\": true, \"ok\": true, \"version\": \"0.2.0\"}'; exit 0; fi\nexit 0\n";
      return "#!/bin/sh\nif [ \"$1\" = --status ]; then echo '{\"kit\": 1, \"game\": \"btx\", \"version\": \"" + v + "\", \"files\": "
             "{\"state\": \"ready\", \"where\": \"" + dir + "\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'; exit 0; fi\n"
             ": > '" + dir + "/btx-started'\nwhile [ ! -f '" + dir + "/stop' ]; do sleep 0.1; done\nexit 0\n";
    };
    const std::string L = dir + "/games/Game X";  // its folder, as this launcher installs it
    fs::create_directories(L, ec);
    std::ofstream(L + "/" + rekit::kGameFolderMark) << "game=btx\n";
    std::ofstream(L + "/rebuild-game.txt") << "game=btx\ntag=btx-v0.1.0\nfrom=github\n";
    std::ofstream(L + "/btx") << program("0.1.0");
    fs::permissions(L + "/btx", fs::perms::owner_all);
    const std::string zip = dir + "/rel/btx-v0.2.0-test.zip", sh = program("0.2.0");
    {
      archive* z = archive_write_new();
      archive_write_set_format_zip(z);
      archive_write_open_filename(z, zip.c_str());
      archive_entry* e = archive_entry_new();
      archive_entry_set_pathname(e, "btx");
      archive_entry_set_size(e, static_cast<la_int64_t>(sh.size()));
      archive_entry_set_filetype(e, AE_IFREG);
      archive_entry_set_perm(e, 0755);
      archive_write_header(z, e);
      archive_write_data(z, sh.data(), sh.size());
      archive_entry_free(e);
      archive_write_close(z);
      archive_write_free(z);
    }
    const std::string zbytes = read(zip);
    std::ofstream(dir + "/rel/SHA256SUMS") << rekit::sha256_hex(reinterpret_cast<const uint8_t*>(zbytes.data()), zbytes.size()) << "  btx-v0.2.0-test.zip\n";
    std::ofstream(dir + "/api/btx-re.json")
        << "[{\"tag_name\": \"btx-v0.2.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"btx-v0.2.0-test.zip\", "
        << "\"size\": " << zbytes.size() << ", \"browser_download_url\": \"file://" << zip << "\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, "
        << "\"browser_download_url\": \"file://" << dir << "/rel/SHA256SUMS\"}]}]";
    std::ofstream(dir + "/catalog.json")
        << "{\"catalog\": 1, \"revision\": 4, \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btx\", "
        << "\"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"Game X\", \"title\": \"GAME X\", \"heading\": \"H\", \"button\": \"GAME X\", "
        << "\"description\": \"A line.\", \"repo\": \"btx-re\", \"tag_prefix\": \"btx-v\", \"program\": \"btx\", \"assets\": {\"windows\": \"{tag}-test.zip\", "
        << "\"mac\": \"{tag}-test.zip\", \"linux\": \"{tag}-test.zip\"}, \"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}]}";
    std::ofstream(dir + "/api/launcher.json") << "[]";
    if (c == "off") std::ofstream(dir + "/wd/launcher-settings.json") << "{\"format\": 1, \"update_games_automatically\": 0}\n";
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
        {"MW3_UPDATE_API", "file://" + dir + "/api/launcher.json"}, {"MW3_LAUNCHER_FRAMES", "300"}, {"MW3_LAUNCHER_FRAMES_HOLD", "checks,running,background"},
        {"MW3_GAMES_AUTO_UPDATE", "1"}, {"MW3_NO_IMPORT", "1"}, {"TMPDIR", dir + "/tmp"}, {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""},
        {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    if (c == "running") env.push_back({"MW3_LAUNCHER_PRESS", "GAME X"});
    else std::ofstream(dir + "/stop") << "x";
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [kk, v] : env) setenv(kk.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/launcher.log");
    for (const auto& [kk, v] : env) unsetenv(kk.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    std::string under;  // "running": the copy's record while the game ran with the release downloaded
    if (c == "running") {
      for (int i = 0; i < 600 && !(fs::exists(dir + "/btx-started", ec) && has(read(dir + "/launcher.log"), "downloads in the background")); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
      std::this_thread::sleep_for(std::chrono::seconds(2));  // its download and unpack done long before
      under = read(L + "/rebuild-game.txt") + read(L + "/btx");
      std::ofstream(dir + "/stop") << "x";
    }
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    const std::string log = read(dir + "/launcher.log"), record = read(L + "/rebuild-game.txt");
    std::printf("auto games, %s:\n", name);
    EXPECT(read(dir + "/wd/updated.txt") == (c == "off" ? "" : "btx\t0.1.0\t0.2.0\n"));  // for the player to be told (BT-266)
    for (const char* what : {"btx: btx-v0.2.0 downloads", "background update:", "not put in place", "is updated to"})
      for (size_t a = 0; (a = log.find(what, a)) != std::string::npos; ++a) std::printf("    %s\n", log.substr(a, log.find('\n', a) - a).c_str());
    if (!has(log, "background update:"))
      for (size_t a = 0; (a = log.find("btx", a)) != std::string::npos; a = log.find('\n', a)) std::printf("    | %s\n", log.substr(log.rfind('\n', a) + 1, log.find('\n', a) - log.rfind('\n', a) - 1).c_str());
    if (c == "off") {
      EXPECT(!has(log, "downloads in the background") && has(record, "tag=btx-v0.1.0"));
      continue;
    }
    if (c == "asks") {
      const std::string asked = read(dir + "/asked");
      EXPECT(has(log, "games: btx: btx-v0.2.0 downloads in the background") && has(log, "games: btx: background update: Game X is updated to 0.2.0."));
      EXPECT(has(asked, "--update --to btx-v0.2.0") && has(asked, ("--from " + dir + "/tmp/").c_str()) && has(asked, "btx-v0.2.0-test.zip") && has(asked, "from-there"));
      EXPECT(has(record, "tag=btx-v0.2.0") && none_left(dir + "/tmp", "btx-v0.2.0-test.zip"));
      continue;
    }
    EXPECT(has(log, "games: btx: btx-v0.2.0 downloads in the background") && has(log, "games: btx: background update: Game X 0.2.0 is installed."));
    EXPECT(has(record, "tag=btx-v0.2.0") && has(read(L + "/btx"), "\"version\": \"0.2.0\""));
    if (c == "running") EXPECT(has(under, "tag=btx-v0.1.0") && has(under, "\"version\": \"0.1.0\""));  // untouched while it ran
  }
  if (!check::failures) fs::remove_all(base, ec);
}

// BT-174: a game whose update is downloading in the background (a stand-in server holds the second half back until the
// game has gone). "uninstalled": its page's UNINSTALL pressed: the download stops first and nothing comes back.
// "removed": its record gone by another hand: the finished download is put nowhere. "itself": the game is putting the
// update in, its helper (as on Windows) at it for 3 seconds more: waited for, then removed. The player's files stay.
TEST(sdl_program_launcher_uninstall_stops_a_background_update) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string base = std::string(MW3_TEST_TMP) + "/launcher_bg_uninstall";
  fs::remove_all(base, ec);
  auto read = [](const std::string& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  const auto pipe_was = std::signal(SIGPIPE, SIG_IGN);
  for (const char* name : {"uninstalled", "removed", "itself"}) {
    const std::string c = name, dir = base + "/" + c, L = dir + "/games/Game X";
    for (const char* d : {"/api", "/games/Game X/lib", "/wd/music", "/tmp", "/rel"}) fs::create_directories(dir + d, ec);
    std::ofstream(dir + "/wd/music/track02.wav") << "x";
    std::ofstream(dir + "/games/rebuild-games.txt") << "# the launcher's games folder\n";
    for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re", "mechcommander-re", "launcher"})
      std::ofstream(dir + "/api/" + repo + ".json") << "[]";
    const auto program = [&](const std::string& v) {
      return "#!/bin/sh\nR='" + dir + "'\nif [ \"$1\" = --update ]; then : > \"$R/helper\"; : > \"$R/half\"\n( sleep 3; mkdir -p '" + L + "'; echo back > '" + L + "/btx'; printf 'game=btx\\ntag=btx-v0.2.0\\nfrom=github\\n' > '" + L + "/rebuild-game.txt'; rm -f \"$R/helper\" ) >/dev/null 2>&1 &\n"
             "echo '{\"done\": true, \"ok\": true, \"pending\": \"folder\", \"helper\": \"" + dir + "/helper\"}'; exit 0; fi\n"
             "echo '{\"kit\": 1, \"game\": \"btx\", \"version\": \"" + v + "\", \"files\": {\"state\": \"ready\", \"where\": \"" + dir +
             "\"}, \"first_run\": {\"pending\": []}, \"needs\": []" + (c == "itself" ? ", \"update\": 2" : "") + "}'\nexit 0\n";
    };
    std::ofstream(L + "/btx") << program("0.1.0");
    std::ofstream(L + "/lib/a.so") << "a";
    fs::permissions(L + "/btx", fs::perms::owner_all);
    std::string why;
    EXPECT(rekit::write_manifest(L, {}, nullptr, &why));
    std::ofstream(L + "/" + rekit::kGameFolderMark) << "game=btx\n";
    std::ofstream(L + "/rebuild-game.txt") << "game=btx\ntag=btx-v0.1.0\nfrom=github\n";
    std::ofstream(L + "/notes.txt") << "my notes";
    std::ofstream(L + "/lib/mine.txt") << "mine";
    const std::string zip = dir + "/rel/btx-v0.2.0-test.zip", sh = program("0.2.0");
    {
      archive* z = archive_write_new();
      archive_write_set_format_zip(z);
      archive_write_open_filename(z, zip.c_str());
      std::string noise(400000, '\0');
      for (size_t i = 0; i < noise.size(); ++i) noise[i] = static_cast<char>((i * 7919 + i / 251) & 0xff);
      for (const auto& [n, bytes] : std::vector<std::pair<std::string, std::string>>{{"btx", sh}, {"data.bin", noise}}) {
        archive_entry* e = archive_entry_new();
        archive_entry_set_pathname(e, n.c_str());
        archive_entry_set_size(e, static_cast<la_int64_t>(bytes.size()));
        archive_entry_set_filetype(e, AE_IFREG);
        archive_entry_set_perm(e, 0755);
        archive_write_header(z, e);
        archive_write_data(z, bytes.data(), bytes.size());
        archive_entry_free(e);
      }
      archive_write_close(z);
      archive_write_free(z);
    }
    const std::string zbytes = read(zip);
    const int srv = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{};
    a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK), a.sin_port = 0;
    EXPECT(srv >= 0 && bind(srv, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0 && listen(srv, 4) == 0);
    socklen_t al = sizeof a;
    getsockname(srv, reinterpret_cast<sockaddr*>(&a), &al);
    std::atomic<bool> half{false}, go{c == "itself"};
    std::thread server([&] {
      for (;;) {
        const int k = accept(srv, nullptr, nullptr);
        if (k < 0) return;
        std::string req;
        char buf[2048];
        while (req.find("\r\n\r\n") == std::string::npos) {
          const ssize_t got = recv(k, buf, sizeof buf, 0);
          if (got <= 0) break;
          req.append(buf, static_cast<size_t>(got));
        }
        const std::string out = "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(zbytes.size()) + "\r\nConnection: close\r\n\r\n" + zbytes;
        const size_t first = out.size() / 2;
        for (size_t at = 0; at < out.size();) {
          if (at == first) {
            half = true;
            for (int i = 0; i < 1200 && !go; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
          }
          const ssize_t sent = send(k, out.data() + at, (at < first ? first : out.size()) - at, 0);
          if (sent <= 0) break;
          at += static_cast<size_t>(sent);
        }
        close(k);
      }
    });
    std::ofstream(dir + "/rel/SHA256SUMS") << rekit::sha256_hex(reinterpret_cast<const uint8_t*>(zbytes.data()), zbytes.size()) << "  btx-v0.2.0-test.zip\n";
    std::ofstream(dir + "/api/btx-re.json")
        << "[{\"tag_name\": \"btx-v0.2.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"btx-v0.2.0-test.zip\", "
        << "\"size\": " << zbytes.size() << ", \"browser_download_url\": \"http://127.0.0.1:" << ntohs(a.sin_port) << "/btx-v0.2.0-test.zip\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, "
        << "\"browser_download_url\": \"file://" << dir << "/rel/SHA256SUMS\"}]}]";
    std::ofstream(dir + "/catalog.json")
        << "{\"catalog\": 1, \"revision\": 99, \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btx\", "
        << "\"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"Game X\", \"title\": \"GAME X\", \"heading\": \"H\", \"button\": \"GAME X\", "
        << "\"description\": \"A line.\", \"repo\": \"btx-re\", \"tag_prefix\": \"btx-v\", \"program\": \"btx\", \"assets\": {\"windows\": \"{tag}-test.zip\", "
        << "\"mac\": \"{tag}-test.zip\", \"linux\": \"{tag}-test.zip\"}, \"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}]}";
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
        {"MW3_UPDATE_API", "file://" + dir + "/api/launcher.json"}, {"MW3_LAUNCHER_FRAMES", "300"}, {"MW3_LAUNCHER_FRAMES_HOLD", "checks,background"},
        {"MW3_GAMES_AUTO_UPDATE", "1"}, {"MW3_DOWNLOAD_LOCAL_HTTP", "1"}, {"MW3_NO_IMPORT", "1"}, {"TMPDIR", dir + "/tmp"}, {"MW3_PM_BIN", ""},
        {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    if (c != "removed")
      env.insert(env.end(), {{"MW3_LAUNCHER_PRESS", "GAME X SETTINGS"}, {"MW3_LAUNCHER_PRESS_WHEN", dir + "/half"}, {"MW3_LAUNCHER_PRESS_THEN", "UNINSTALL|UNINSTALL"}});
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [kk, v] : env) setenv(kk.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/launcher.log");
    for (const auto& [kk, v] : env) unsetenv(kk.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    for (int i = 0; i < 600 && !half; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT(half);
    if (c != "itself") std::ofstream(dir + "/half") << "x";  // UNINSTALL is pressed now ("itself": its --update says when)
    if (c == "removed") fs::remove(L + "/rebuild-game.txt", ec);
    for (int i = 0; i < 400 && fs::exists(L + "/rebuild-game.txt", ec); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    go = true;  // the rest of the download comes
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    shutdown(srv, SHUT_RDWR), close(srv);
    server.join();
    for (int i = 0; i < 200 && fs::exists(dir + "/helper", ec); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    const std::string log = read(dir + "/launcher.log");
    std::printf("background update, %s:\n", name);
    for (const char* what : {"games: btx: ", "was uninstalled", "is updated to"})
      for (size_t at = 0; (at = log.find(what, at)) != std::string::npos; ++at) std::printf("    %s\n", log.substr(at, log.find('\n', at) - at).c_str());
    EXPECT(has(log, "btx: btx-v0.2.0 downloads in the background") && !has(log, "0.2.0 is installed") && !has(log, "is updated to"));
    if (c != "removed") EXPECT(has(log, "btx: its background update stopped") && !fs::exists(L + "/btx", ec) && !fs::exists(L + "/lib/a.so", ec));
    else EXPECT(has(log, "background update: the game has gone, so nothing was put in place") && has(read(L + "/btx"), "0.1.0"));
    EXPECT(!fs::exists(L + "/rebuild-game.txt", ec) && !fs::exists(L + "/data.bin", ec) && !fs::exists(L + "/.rebuild-part", ec));
    EXPECT(read(L + "/notes.txt") == "my notes" && read(L + "/lib/mine.txt") == "mine");
  }
  std::signal(SIGPIPE, pipe_was);
  if (!check::failures) fs::remove_all(base, ec);
}

// BT-100 (docs/launcher.md, The report), with BT-143's mark: a stand-in report server (MW3_REPORT_TO), one installed
// game, its PLAY pressed. "first": the start's report and the play's, every flag 1; the dates kept. "again", the same
// UTC day: all 0. "new_year", 2027-01-01 after 2026-12-31: d and m, not w (the same ISO week). "own": REKIT_OWN_TRAFFIC=1
// adds own=1 and the user agent's " own". "off": send_update_counts 0, nothing asked. "slip" (BT-176): the same in a
// file that does not read (a comma too many), nothing asked. "no_date" (BT-176): a new day whose date can't be kept (a
// folder where the note is written): still sent, every flag 0. "offline": nobody answers; the
// launcher closes as ever and keeps no date.
TEST(sdl_program_launcher_sends_its_report) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_report";
  fs::remove_all(dir, ec);
  auto read = [](const std::string& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  const int srv = socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in a{};
  a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK), a.sin_port = 0;
  EXPECT(srv >= 0 && bind(srv, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0 && listen(srv, 8) == 0);
  socklen_t al = sizeof a;
  getsockname(srv, reinterpret_cast<sockaddr*>(&a), &al);
  const int port = ntohs(a.sin_port);
  std::mutex mu;
  std::vector<std::string> asked, agents;
  std::thread server([&] {
    for (;;) {
      const int c = accept(srv, nullptr, nullptr);
      if (c < 0) return;
      std::string req;
      char buf[2048];
      while (req.find("\r\n\r\n") == std::string::npos) {
        const ssize_t got = recv(c, buf, sizeof buf, 0);
        if (got <= 0) break;
        req.append(buf, static_cast<size_t>(got));
      }
      {
        std::lock_guard<std::mutex> l(mu);
        asked.push_back(req.substr(0, req.find("\r\n")));
        const size_t ua = req.find("User-Agent: ");
        agents.push_back(ua == std::string::npos ? "" : req.substr(ua + 12, req.find("\r\n", ua) - ua - 12));
      }
      const char* reply = "HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n";
      send(c, reply, std::strlen(reply), 0);
      close(c);
    }
  });
  const auto pipe_was = std::signal(SIGPIPE, SIG_IGN);
  for (const char* d : {"/api", "/games", "/wd", "/tmp"}) fs::create_directories(dir + d, ec);
  std::ofstream(dir + "/games/rebuild-games.txt") << "# the launcher's games folder\n";
  for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re", "btx-re"})
    std::ofstream(dir + "/api/" + repo + ".json") << "[]";
  const std::string L = dir + "/games/Game X";
  fs::create_directories(L, ec);
  std::ofstream(L + "/" + rekit::kGameFolderMark) << "game=btx\n";
  std::ofstream(L + "/rebuild-game.txt") << "game=btx\ntag=btx-v0.1.0\nfrom=github\n";
  std::ofstream(L + "/btx") << "#!/bin/sh\nif [ \"$1\" = --status ]; then echo '{\"kit\": 1, \"game\": \"btx\", \"version\": \"0.1.0\", \"files\": "
                               "{\"state\": \"ready\", \"where\": \"" << dir << "\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'; exit 0; fi\nexit 0\n";
  fs::permissions(L + "/btx", fs::perms::owner_all);
  std::ofstream(dir + "/catalog.json")
      << "{\"catalog\": 1, \"revision\": 4, \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btx\", "
      << "\"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"Game X\", \"title\": \"GAME X\", \"heading\": \"H\", \"button\": \"GAME X\", "
      << "\"description\": \"A line.\", \"repo\": \"btx-re\", \"tag_prefix\": \"btx-v\", \"program\": \"btx\", \"assets\": {\"windows\": \"{tag}-test.zip\", "
      << "\"mac\": \"{tag}-test.zip\", \"linux\": \"{tag}-test.zip\"}, \"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}]}";
  std::ofstream(dir + "/api/launcher.json") << "[]";
  const std::string state = dir + "/wd/" + sdlfe::report::kStateFile, os = sdlfe::report::os_name();
  struct Case {
    const char* name;
    const char* today;
    bool own = false, off = false, offline = false, slip = false, no_date = false;
  };
  for (const Case& c : {Case{"first", "2026-12-31"}, Case{"again", "2026-12-31"}, Case{"new_year", "2027-01-01"}, Case{"own", "2027-01-01", true},
                        Case{"off", "2027-01-02", false, true}, Case{"slip", "2027-01-02", false, true, false, true},
                        Case{"no_date", "2027-02-02", false, false, false, false, true}, Case{"offline", "2027-01-02", false, false, true}}) {
    const std::string name = c.name, state_before = read(state);
    if (c.off) std::ofstream(dir + "/wd/launcher-settings.json") << "{\"format\": 1, \"send_update_counts\": 0" << (c.slip ? ",}\n" : "}\n");
    else fs::remove(dir + "/wd/launcher-settings.json", ec);
    if (c.no_date) fs::create_directories(state + ".part/x", ec);
    else fs::remove_all(state + ".part", ec);
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
        {"MW3_UPDATE_API", "file://" + dir + "/api/launcher.json"}, {"MW3_LAUNCHER_FRAMES", "120"}, {"MW3_LAUNCHER_FRAMES_HOLD", "checks"},
        {"MW3_NO_IMPORT", "1"}, {"TMPDIR", dir + "/tmp"}, {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""},
        {"MW3_CHIRM_BIN", ""}, {"MW3_LAUNCHER_PRESS", "GAME X"}, {"MW3_REPORT_TODAY", c.today}, {"MW3_TODAY", "2031-05-06"}, {"MW3_DOWNLOAD_LOCAL_HTTP", "1"},
        {"MW3_REPORT_TO", "http://127.0.0.1:" + std::to_string(c.offline ? 9 : port) + "/launcher/report"}, {"MW3_COUNTS_TO", "http://127.0.0.1:9/hit"}};
    if (c.own) env.push_back({"REKIT_OWN_TRAFFIC", "1"});
    size_t before;
    {
      std::lock_guard<std::mutex> l(mu);
      before = asked.size();
    }
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const auto t0 = std::chrono::steady_clock::now();
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/launcher-" + name + ".log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    const long long secs = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - t0).count();
    const std::string log = read(dir + "/launcher-" + name + ".log");
    std::vector<std::string> got, ua;
    {
      std::lock_guard<std::mutex> l(mu);
      got.assign(asked.begin() + static_cast<long>(before), asked.end());
      ua.assign(agents.begin() + static_cast<long>(before), agents.end());
    }
    std::printf("report, %s (%lld s):\n", c.name, secs);
    for (size_t i = 0; i < got.size(); ++i) std::printf("    %s  [%s]\n", got[i].c_str(), ua[i].c_str());
    for (size_t at = 0; (at = log.find("report: ", at)) != std::string::npos; ++at) std::printf("    | %s\n", log.substr(at, log.find('\n', at) - at).c_str());
    const auto asked_for = [&](const std::string& e, const std::string& tail) {
      for (const std::string& g : got)
        if (g.rfind("GET /launcher/report?r=2&f=battletech&e=" + e + "&launcher=", 0) == 0 && g.find("&os=" + os + tail + " HTTP/1.1") != std::string::npos) return true;
      return false;
    };
    const std::string own = c.own ? "&own=1" : "";
    // The player's own day of each play (BT-214) is kept, sent or not, and is in no address.
    EXPECT(read(dir + "/wd/last-played.txt") == "btx\t2031-05-06\n");
    for (const std::string& g : got) EXPECT(!has(g, "2031"));
    if (name == "first") {
      EXPECT(got.size() == 2 && asked_for("start", "&d=1&w=1&m=1&g=btx.0.1.0.000") && asked_for("play", "&d=1&w=1&m=1&g=btx.0.1.0.000"));
      EXPECT(has(read(state), "launcher=2026-12-31\n") && has(read(state), "game.btx=2026-12-31\n"));
      for (const std::string& u : ua) EXPECT(u.rfind("MW3-Rebuild-launcher/", 0) == 0 && !has(u, " own"));
    } else if (name == "again") {
      EXPECT(got.size() == 2 && asked_for("start", "&d=0&w=0&m=0&g=btx.0.1.0.000") && asked_for("play", "&d=0&w=0&m=0&g=btx.0.1.0.000"));
    } else if (name == "new_year") {
      EXPECT(got.size() == 2 && asked_for("start", "&d=1&w=0&m=1&g=btx.0.1.0.000") && asked_for("play", "&d=1&w=0&m=1&g=btx.0.1.0.000"));
      EXPECT(has(read(state), "launcher=2027-01-01\n") && has(read(state), "game.btx=2027-01-01\n"));
    } else if (name == "own") {
      EXPECT(got.size() == 2 && asked_for("start", "&d=0&w=0&m=0&g=btx.0.1.0.000&own=1") && asked_for("play", "&d=0&w=0&m=0&g=btx.0.1.0.000&own=1"));
      for (const std::string& u : ua) EXPECT(u.rfind("MW3-Rebuild-launcher/", 0) == 0 && u.size() > 4 && u.compare(u.size() - 4, 4, " own") == 0);
    } else if (name == "no_date") {
      EXPECT(got.size() == 2 && asked_for("start", "&d=0&w=0&m=0&g=btx.0.1.0.000") && asked_for("play", "&d=0&w=0&m=0&g=btx.0.1.0.000") && read(state) == state_before);
    } else if (c.off) {
      EXPECT(got.empty() && has(log, "report: the start's not sent (send_update_counts is off)") && has(log, "report: btx's play not sent (send_update_counts is off)"));
      EXPECT(read(state) == state_before);
    } else {
      EXPECT(got.empty() && has(log, "report: not sent (") && read(state) == state_before && secs < 30);
    }
  }
  std::signal(SIGPIPE, pipe_was);
  shutdown(srv, SHUT_RDWR), close(srv);
  server.join();
  if (!check::failures) fs::remove_all(dir, ec);
}

// BT-171: the report's address as a player's launcher gets it, from a signed catalog it fetched (no MW3_REPORT_TO,
// which skips the catalog: sdl_program_launcher_sends_its_report could not see it dropped). "named": the start's report
// and PLAY's both have an address, held back only because this is a check run. "late": the same for a catalog fetched
// while the launcher is open (the start's; no PLAY). "unnamed": both say the catalog names none. Nothing is sent.
TEST(sdl_program_launcher_reports_to_the_fetched_catalogs_address) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_report_address";
  fs::remove_all(dir, ec);
  for (const char* d : {"/api", "/games", "/tmp"}) fs::create_directories(dir + d, ec);
  std::ofstream(dir + "/games/rebuild-games.txt") << "# the launcher's games folder\n";
  for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re", "btx-re", "launcher"})
    std::ofstream(dir + "/api/" + repo + ".json") << "[]";
  const std::string L = dir + "/games/Game X";
  fs::create_directories(L, ec);
  std::ofstream(L + "/" + rekit::kGameFolderMark) << "game=btx\n";
  std::ofstream(L + "/rebuild-game.txt") << "game=btx\ntag=btx-v0.1.0\nfrom=github\n";
  std::ofstream(L + "/btx") << "#!/bin/sh\nif [ \"$1\" = --status ]; then echo '{\"kit\": 1, \"game\": \"btx\", \"version\": \"0.1.0\", \"files\": "
                               "{\"state\": \"ready\", \"where\": \"" << dir << "\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'; exit 0; fi\nexit 0\n";
  fs::permissions(L + "/btx", fs::perms::owner_all);
  for (const char* name : {"named", "late", "unnamed"}) {
    const std::string n = name, cat = dir + "/" + n + ".json", sources = dir + "/" + n + "-sources.json";
    const bool named = n != "unnamed", late = n == "late";
    std::ofstream(cat)
        << "{\"catalog\": 1, \"revision\": 4, " << (named ? "\"report\": \"https://example.invalid/launcher/report\", " : "")
        << "\"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btx\", "
        << "\"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"Game X\", \"title\": \"GAME X\", \"heading\": \"H\", \"button\": \"GAME X\", "
        << "\"description\": \"A line.\", \"repo\": \"btx-re\", \"tag_prefix\": \"btx-v\", \"program\": \"btx\", \"assets\": {\"windows\": \"{tag}-test.zip\", "
        << "\"mac\": \"{tag}-test.zip\", \"linux\": \"{tag}-test.zip\"}, \"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}]}";
    sign_fixture(cat, {1});
    write_sources(sources, {"file://" + cat}, {1});
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_SOURCES_FILE", sources},
        {"MW3_UPDATE_API", "file://" + dir + "/api/launcher.json"}, {"MW3_LAUNCHER_FRAMES", "120"}, {"MW3_LAUNCHER_FRAMES_HOLD", "checks"},
        {"MW3_NO_IMPORT", "1"}, {"TMPDIR", dir + "/tmp"}, {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""},
        {"MW3_CHIRM_BIN", ""}, {"MW3_COUNTS_TO", "http://127.0.0.1:9/hit"}, {"REKIT_OWN_TRAFFIC", "1"}};
    env.push_back(late ? std::pair<std::string, std::string>{"MW3_CATALOG_START", "late"} : std::pair<std::string, std::string>{"MW3_LAUNCHER_PRESS", "GAME X"});
    const std::string wd = dir + "/wd-" + n;
    fs::create_directories(wd, ec);
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", wd, "--window", "640x480", "--nosound", "--hidden"}, dir + "/" + n + ".log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    std::ifstream in(dir + "/" + n + ".log", std::ios::binary);
    const std::string log((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::printf("report's address, %s:\n", name);
    for (const char* what : {"catalog: revision", "report: "})
      for (size_t at = 0; (at = log.find(what, at)) != std::string::npos; ++at) std::printf("    | %s\n", log.substr(at, log.find('\n', at) - at).c_str());
    EXPECT(has(log, late ? "catalog: revision 4 in use (fetched while open" : "catalog: revision 4, fetched"));
    const std::string why = named ? "(a check run)" : "(the catalog names no report address)";
    EXPECT(has(log, ("report: the start's not sent " + why + "\n").c_str()));
    if (!late) EXPECT(has(log, ("report: btx's play not sent " + why + "\n").c_str()));
    EXPECT(has(log, "names no report address") == !named && !has(log, "report: sent") && !fs::exists(wd + "/" + sdlfe::report::kStateFile));
  }
  if (!check::failures) fs::remove_all(dir, ec);
}

// BT-136: the staged program's --version probe, as the release launcher answers it, writes nothing: no data folder,
// no log, nothing in its home.
TEST(sdl_program_launcher_version_writes_nothing) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path home = fs::path(MW3_TEST_TMP) / "launcher_version_home";
  fs::remove_all(home, ec);
  fs::create_directories(home, ec);
  const std::string cmd = "cd '" + home.string() + "' && HOME='" + home.string() + "' XDG_DATA_HOME='" + home.string() + "/xdg' TMPDIR='" +
                          home.string() + "' '" + std::string(MW3_LAUNCHER_BIN) + "' --version 2>&1";
  std::string said;
  FILE* p = popen(cmd.c_str(), "r");
  char buf[512];
  while (p && std::fgets(buf, sizeof buf, p)) said += buf;
  const int code = p ? pclose(p) : -1;
  size_t n = 0;
  for (fs::recursive_directory_iterator it(home, ec), end; !ec && it != end; it.increment(ec)) ++n;
  std::printf("  --version: %s  files made: %zu\n", said.c_str(), n);
  EXPECT(code == 0 && !said.empty() && n == 0);
  fs::remove_all(home, ec);
}
#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
// CHECK FOR UPDATES on the main screen (sitting 1; in place since 2026-11-24): the releases list asked
// (MW3_UPDATE_API, a fixture), its verdict in a box when newer, else on the status line: a newer package release, none newer, an answer that isn't one; PM's releases and drafts left out.
TEST(sdl_program_launcher_checks_for_updates) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path dir = fs::path(MW3_TEST_TMP) / "launcher_updates";
  fs::remove_all(dir, ec);
  fs::create_directories(dir / "wd", ec);
  std::ofstream(dir / "wd" / "mw3.cfg") << "install=" << (dir / "install").string() << "\n";
  const auto rel = [](const char* tag, bool draft) {
    return std::string("{\"tag_name\":\"") + tag + "\",\"draft\":" + (draft ? "true" : "false") +
           ",\"prerelease\":false,\"body\":\"## Fixes\\r\\n- **Lasers** hit again\\n- The `c1m2` crash\",\"assets\":[]}";
  };
  // The newer release with this platform's package and its SHA256SUMS (sitting 3: DOWNLOAD AND UPDATE pressed).
  namespace u = upgrades::update;
  const char* names[] = {"MW3-Rebuild-Setup-98.1.0.exe", "MW3-Rebuild-98.1.0-mac.dmg", "MW3-Rebuild-98.1.0-x86_64.AppImage"};
  const std::string ours = names[u::this_platform() == u::Platform::kWindows ? 0 : u::this_platform() == u::Platform::kMac ? 1 : 2];
  const std::string bytes(5000, 'n');
  std::ofstream(dir / ours, std::ios::binary) << bytes;
  std::ofstream(dir / "SHA256SUMS") << rekit::sha256_hex(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()) << "  " << ours << "\n";
  // Its SHA256SUMS signed by test key 1 (the sources file's), so a home whose unsigned sums are not taken (the
  // first of two lists) has it downloaded too; newer-unsigned's carries no .sig.
  sign_fixture((dir / "SHA256SUMS").string(), {1});
  write_sources((dir / "sources.json").string(), {"file:///nowhere/catalog.json"}, {1});
  std::string plain = rel("v98.1.0", false);
  plain.replace(plain.find("\"assets\":[]"), 11, "\"assets\":[{\"name\":\"" + ours + "\",\"size\":5000,\"browser_download_url\":\"file://" +
                                                 (dir / ours).string() + "\"},{\"name\":\"SHA256SUMS\",\"browser_download_url\":\"file://" +
                                                 (dir / "SHA256SUMS").string() + "\"}]");
  std::string newest = plain;
  newest.replace(newest.rfind("}]"), 2, "},{\"name\":\"SHA256SUMS.sig\",\"browser_download_url\":\"file://" + (dir / "SHA256SUMS.sig").string() + "\"}]");
  std::ofstream(dir / "newer.json") << "[" << rel("pm-v99.0.0", false) << "," << rel("v99.0.0", true) << "," << newest << "]";
  std::ofstream(dir / "newer-unsigned.json") << "[" << plain << "]";
  setenv("MW3_SOURCES_FILE", (dir / "sources.json").c_str(), 1);
  std::string older = newest;  // an older release with its bundle (one without is never the update)
  older.replace(older.find("v98.1.0"), 7, "v0.0.1");
  std::ofstream(dir / "older.json") << "[" << older << "]";
  std::ofstream(dir / "broken.json") << "<html>API rate limit exceeded</html>";
  setenv("MW3_LAUNCHER_FRAMES", "240", 1);
  setenv("MW3_LAUNCHER_FRAMES_HOLD", "checks", 1);  // each run() reads the check's answer: not quit before it lands
  setenv("MW3_LAUNCHER_NAV", "next,prev,prev,press", 1);  // MECHWARRIOR 3, then back round: QUIT, UPDATES (CHECK FOR UPDATES)
  unsetenv("MW3_PM_BIN");
  // `name`: one list, or two as the backup's and GitHub's ("older|newer"; "missing" answers nothing).
  auto run = [&](const char* spec) {
    std::string api, name = spec;
    for (size_t at = 0, bar; at <= name.size(); at = bar + 1) {
      bar = name.find('|', at);
      if (bar == std::string::npos) bar = name.size();
      api += (at ? "|" : "") + ("file://" + (dir / (name.substr(at, bar - at) + ".json")).string());
    }
    std::replace(name.begin(), name.end(), '|', '_');
    const bool is_newer = name.find("newer") != std::string::npos;  // 98.1.0 on either home
    const bool refused = name.find("unsigned") != std::string::npos;  // its download refused: unsigned on the untrusted home
    setenv("MW3_UPDATE_API", api.c_str(), 1);
    if (is_newer) setenv("MW3_LAUNCHER_UPDATE_GO", "1", 1);
    else unsetenv("MW3_LAUNCHER_UPDATE_GO");
    const std::string tmp_was = std::getenv("TMPDIR") ? std::getenv("TMPDIR") : "";
    fs::create_directories(dir / "tmp", ec);
    setenv("TMPDIR", (dir / "tmp").c_str(), 1);  // the download's folder in the test's own place
    const std::string log = (dir / (std::string(name) + ".log")).string();
    const pid_t pid = spawn_launcher({"--write-dir", (dir / "wd").string(), "--window", "640x480", "--hidden", "--nosound"}, log);
    int status = 0;
    EXPECT(pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    if (tmp_was.empty()) unsetenv("TMPDIR");
    else setenv("TMPDIR", tmp_was.c_str(), 1);
    if (is_newer) {
      EXPECT(fs::exists(dir / "tmp" / "MW3-Rebuild-update" / ours, ec) != refused);
      fs::remove(dir / "tmp" / "MW3-Rebuild-update" / ours, ec);
    }
    std::ifstream f(log);
    const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (text.find("launcher: update: ") == std::string::npos)  // where the steps went
      for (size_t a = text.find("focus "); a != std::string::npos; a = text.find("focus ", a + 1))
        std::printf("    %s\n", text.substr(a, text.find('\n', a) - a).c_str());
    const size_t at = text.find("launcher: update: ");
    const std::string said = at == std::string::npos ? "(none)" : text.substr(at + 18, text.find('\n', at) - at - 18);
    std::printf("  %s: %s\n", spec, said.c_str());
    // MW3_LAUNCHER_UPDATE_GO: UPDATE ALL (1)'s box with the launcher ticked, its UPDATE ALL pressed (2026-11-30).
    const char* box = "UPDATE ALL (1), QUIT, [x] BattleTech launcher, UPDATE ALL, CANCEL\n";
    if (refused)
      EXPECT(text.find(box) != std::string::npos &&
             text.find("its SHA256SUMS is not signed") != std::string::npos && text.find("Downloaded and checked") == std::string::npos);
    else if (is_newer)  // sitting 2: the notes and the question
      EXPECT(text.find(box) != std::string::npos &&  // the box over the games
             text.find("update notes: Fixes\n") != std::string::npos && text.find("update notes: \xe2\x80\xa2 Lasers hit again\n") != std::string::npos &&
             text.find("update notes: \xe2\x80\xa2 The c1m2 crash\n") != std::string::npos &&
             text.find("launcher: update: Downloaded and checked: " + ours + ".\n") != std::string::npos &&
             text.find("cannot replace itself") != std::string::npos);  // run from the build, not an app or an AppImage: refused
    else
      EXPECT(text.find("UPDATE ALL (") == std::string::npos && text.find("screen update:") == std::string::npos);
    return said;
  };
  EXPECT(run("newer").rfind("MechWarrior 3 Rebuild 98.1.0 is out (this is ", 0) == 0);
  EXPECT(run("older").rfind("This is the newest MechWarrior 3 Rebuild (", 0) == 0);
  EXPECT(run("broken").find("Could not check for updates: the releases list is not JSON (") != std::string::npos);
  // Both homes (2026-11-22), the backup's list then GitHub's: the newest on either; one home down is fine.
  EXPECT(run("older|newer").rfind("MechWarrior 3 Rebuild 98.1.0 is out (this is ", 0) == 0);  // newest on GitHub only
  EXPECT(run("newer|older").rfind("MechWarrior 3 Rebuild 98.1.0 is out (this is ", 0) == 0);  // on the backup only
  EXPECT(run("newer|missing").rfind("MechWarrior 3 Rebuild 98.1.0 is out (this is ", 0) == 0);  // GitHub down
  EXPECT(run("missing|older").rfind("This is the newest MechWarrior 3 Rebuild (", 0) == 0);  // the backup down
  EXPECT(run("missing|broken").find("Could not check for updates") == 0);
  // Signed data (2026-11-26): the newest only on the first list, its SHA256SUMS unsigned: shown, not downloaded.
  EXPECT(run("newer-unsigned|older").rfind("MechWarrior 3 Rebuild 98.1.0 is out (this is ", 0) == 0);  // and run() finds it refused
  for (const char* k : {"MW3_LAUNCHER_FRAMES", "MW3_LAUNCHER_FRAMES_HOLD", "MW3_LAUNCHER_NAV", "MW3_UPDATE_API", "MW3_LAUNCHER_UPDATE_GO", "MW3_SOURCES_FILE"})
    unsetenv(k);
  fs::remove_all(dir, ec);
}

// The launcher's own update on the bottom-left button (2026-11-29, the owner: the header's pill moved there and
// pulses while an update waits). Its label, whether it can be pressed and what pressing does, by state; a failed check
// reads as none (the status line says it). The pulse: a 2 s cycle by the clock alone, readable at its low point.
TEST(launcher_updates_button_by_state) {
  using sdlfe::updates_button;
  const sdlfe::UpdatesButton none = updates_button(false, 0, false), checking = updates_button(true, 0, false);
  const sdlfe::UpdatesButton one = updates_button(false, 1, false), twelve = updates_button(false, 12, false), busy = updates_button(false, 3, true);
  const sdlfe::UpdatesButton found_checking = updates_button(true, 3, false);
  auto pulses = [](const sdlfe::UpdatesButton& b) { return std::string(b.kind).find("pulse") != std::string::npos; };
  EXPECT(none.label == "CHECK FOR UPDATES" && none.on && !none.opens_update && !pulses(none));
  EXPECT(checking.label == "CHECKING..." && !checking.on && !checking.opens_update && !pulses(checking));
  EXPECT(one.label == "UPDATE ALL (1)" && one.on && one.opens_update && pulses(one) && twelve.label == "UPDATE ALL (12)");
  EXPECT(std::string(one.kind).find("amber") != std::string::npos && std::string(none.kind).find("updates") != std::string::npos);
  EXPECT(!busy.on && busy.opens_update && pulses(busy));  // something running: shown, not pressable
  EXPECT(found_checking.label == "CHECKING..." && !pulses(found_checking));
  // One width for every state (140 dp in the header since 2.5.0, launcher.rcss: QUIT never moves), and "UPDATE ALL (12)"
  // fits it at the row's 13 dp labels, the title font (its padding 7 dp a side and its 1 dp border off: 124 dp).
  const std::string rcss = [] {
    std::ifstream f(std::string(MW3_ASSETS_FOR_TESTS) + "/launcher/ui/launcher.rcss");
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  }();
  EXPECT(has(rcss, "#row btn.updates { width: 140dp; }") && has(rcss, "#row btn .label { font-size: 13dp; }") && !has(rcss, "btn.updates.pulse { width"));
  if (TTF_Init()) {
    TTF_Font* f = TTF_OpenFont((std::string(MW3_ASSETS_FOR_TESTS) + "/launcher/font.ttf").c_str(), 52.0f);  // 13 dp, 4 px a dp
    EXPECT(f != nullptr);
    for (const char* label : {"CHECK FOR UPDATES", "UPDATE ALL (9)", "UPDATE ALL (12)"}) {
      int w = 0, h = 0;
      EXPECT(f && TTF_GetStringSize(f, label, 0, &w, &h));
      std::printf("  %s: %.1f dp of 124 at 13 dp\n", label, w / 4.0);
      EXPECT(w > 0 && w / 4.0 <= 124);
    }
    if (f) TTF_CloseFont(f);
  }

  using sdlfe::update_pulse;
  EXPECT(update_pulse(0) == 0.0f && update_pulse(1000) == 1.0f && std::fabs(update_pulse(500) - 0.5f) < 1e-4f);
  for (uint64_t ms : {0ull, 137ull, 999ull, 1500ull, 1999ull})  // the clock's, not the frames': the same a cycle later
    EXPECT(update_pulse(ms) == update_pulse(ms + 2000) && update_pulse(ms) == update_pulse(ms + 2000ull * 1000003ull));
  float most_step = 0;  // soft: at 30 fps no frame moves it more than a sixth of its range
  for (uint64_t ms = 0; ms < 2000; ms += 33) most_step = std::max(most_step, std::fabs(update_pulse(ms + 33) - update_pulse(ms)));
  EXPECT(most_step < 1.0f / 6);
  EXPECT(sdlfe::update_pulse_rgb(0) == 0xb07414 && sdlfe::update_pulse_rgb(1) == 0xffb84d && sdlfe::update_pulse_rgb(-1) == 0xb07414);
  // Its label's dark text (#14100a) on the low point: at least 4.5 to 1 (WCAG AA).
  auto lum = [](uint32_t rgb) {
    double l = 0;
    for (int sh : {16, 8, 0}) {
      const double c = (rgb >> sh & 0xff) / 255.0, v = c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
      l += v * (sh == 16 ? 0.2126 : sh == 8 ? 0.7152 : 0.0722);
    }
    return l;
  };
  const double contrast = (lum(sdlfe::update_pulse_rgb(0)) + 0.05) / (lum(0x14100a) + 0.05);
  std::printf("  low point's contrast %.2f to 1\n", contrast);
  EXPECT(contrast >= 4.5);
}

#if !defined(_WIN32)  // posix_spawn
// Drawn: shots of the home screen with a newer launcher known, at the pulse's low point and its top, and with none.
// The header's updates button (top right since 2.5.0) alone takes the pulse's colours: found, it changes with the
// clock; none, it never has them.
TEST(sdl_program_launcher_update_button_pulses) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/update_pulse";
  fs::create_directories(dir + "/api");
#if defined(__APPLE__)
  const std::string tail = "-mac.dmg";
#else
  const std::string tail = "-x86_64.AppImage";
#endif
  auto rel = [&](const std::string& tag, const std::string& stem) {
    return "[{\"tag_name\": \"" + tag + "\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"" + stem + tail +
           "\", \"size\": 1000, \"browser_download_url\": \"file:///nowhere/x\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, \"browser_download_url\": \"file:///nowhere/s\"}]}]";
  };
  std::ofstream(dir + "/api/newer.json") << rel("v98.1.0", "BattleTech-Launcher-98.1.0");
  std::ofstream(dir + "/api/older.json") << rel("v0.0.1", "BattleTech-Launcher-0.0.1");
  struct Counted { bool ok; int low, high; std::string log; };
  auto shot = [&](const char* name, const char* api, const char* ms) {
    setenv("MW3_UPDATE_API", ("file://" + dir + "/api/" + api).c_str(), 1);
    setenv("MW3_LAUNCHER_PULSE_MS", ms, 1);
    setenv("MW3_GAMES_DIR", (dir + "/games").c_str(), 1);  // never this machine's family folder (its record, a write probe)
    const std::string bmp = dir + "/" + name + ".bmp", log = dir + "/" + name + ".log";
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--launcher-shot", bmp, "--launcher-screen", "main"}, log);
    unsetenv("MW3_UPDATE_API"), unsetenv("MW3_LAUNCHER_PULSE_MS"), unsetenv("MW3_GAMES_DIR");
    int status = 0;
    Counted c{waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0, 0, 0, ""};
    std::ifstream f(log);
    c.log.assign((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    SDL_Surface* img = SDL_LoadBMP(bmp.c_str());
    SDL_Surface* s = img ? SDL_ConvertSurface(img, SDL_PIXELFORMAT_ARGB8888) : nullptr;
    for (int y = 0; s && y < s->h * 12 / 100; ++y)  // the header's right: the button and QUIT, nothing else of it
      for (int x = s->w * 55 / 100; x < s->w; ++x) {
        const uint32_t p = static_cast<const uint32_t*>(s->pixels)[y * (s->pitch / 4) + x] & 0xffffff;
        c.low += p == 0xb07414, c.high += p == 0xffb84d;
      }
    std::printf("  %s: %d at the low point's colour, %d at the top's\n", name, c.low, c.high);
    if (s) SDL_DestroySurface(s);
    if (img) SDL_DestroySurface(img);
    return c;
  };
  const Counted low = shot("found_low", "newer.json", "0"), high = shot("found_high", "newer.json", "1000");
  const Counted none = shot("none", "older.json", "0");
  EXPECT(low.ok && high.ok && none.ok);
  EXPECT(has(low.log, ", UPDATE ALL (1), QUIT\n") && has(none.log, "CHECK FOR UPDATES, QUIT\n"));
  EXPECT(!has(low.log, "UPDATE ALL (1), UPDATE ALL (1)") && !has(low.log, "[x] "));  // one button, no header pill; nothing opened
  EXPECT(low.low > 500 && low.high == 0 && high.high > 500 && high.low == 0);
  EXPECT(none.low == 0 && none.high == 0);
}

// UPDATE ALL's box (2026-11-29, the owner: centered lines of different lengths looked bad; 2026-11-30 its rows ticked):
// a list flush left, each name and its versions apart, the versions in one amber column, each row ticked. Drawn with
// the launcher and two games to update (names of different lengths); each line of the list read from the shot: its
// light text's left edge, its amber's right of the name (the tick, amber too, is left of it).
TEST(sdl_program_launcher_update_box_lists_flush_left) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/update_box_left";
  fs::remove_all(dir, ec);
  for (const char* d : {"/api", "/wd/music", "/games/pm", "/games/mw1"}) fs::create_directories(dir + d, ec);
  std::ofstream(dir + "/wd/music/track02.wav") << "x";  // music there: no notes screen
#if defined(__APPLE__)
  const std::string tail = "-mac.dmg";
#else
  const std::string tail = "-x86_64.AppImage";
#endif
  auto rel = [&](const std::string& tag, const std::string& stem) {
    return "[{\"tag_name\": \"" + tag + "\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"" + stem + tail +
           "\", \"size\": 1000, \"browser_download_url\": \"file:///nowhere/x\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, \"browser_download_url\": \"file:///nowhere/s\"}]}]";
  };
  for (const auto& [key, prog, tag] : {std::tuple<std::string, std::string, std::string>{"pm", "mw3pm", "pm-v1.2.3"}, {"mw1", "mw1", "mw1-v1.0.7"}}) {
    std::ofstream(dir + "/games/" + key + "/" + prog) << "#!/bin/sh\nexit 0\n";
    fs::permissions(dir + "/games/" + key + "/" + prog, fs::perms::owner_all);
    std::ofstream(dir + "/games/" + key + "/rebuild-game.txt") << "# x\ngame=" << key << "\ntag=" << tag << "\nfile=x\nsha256=x\nfrom=github\n";
  }
  std::ofstream(dir + "/api/mech3-pm-re.json") << rel("pm-v1.2.5", "PM-Rebuild-pm-v1.2.5");
  std::ofstream(dir + "/api/mech1-remake-re.json") << rel("mw1-v1.0.9", "MW1-Remake-mw1-v1.0.9");
  for (const char* repo : {"mech3-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"}) std::ofstream(dir + "/api/" + repo + ".json") << "[]";
  std::ofstream(dir + "/api/launcher.json") << rel("v98.1.0", "BattleTech-Launcher-98.1.0");
  const std::vector<std::pair<std::string, std::string>> env{{"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"},
                                                             {"MW3_UPDATE_API", "file://" + dir + "/api/launcher.json"}, {"MW3_LAUNCHER_SHOT_SIZE", "854x480"},
                                                             {"MW3_NO_IMPORT", "1"}, {"MW3_MW1_BIN", ""}};
  for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
  const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--launcher-shot", dir + "/box.bmp", "--launcher-screen", "updatebox"}, dir + "/shot.log");
  for (const auto& [k, v] : env) unsetenv(k.c_str());
  int status = 0;
  EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
  std::ifstream f(dir + "/shot.log");
  const std::string log((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  EXPECT(has(log, "launcher: updates: Ready to update: MechWarrior 3: Pirate's Moon 1.2.5, MechWarrior 1 Remake 1.0.9, the BattleTech launcher 98.1.0.\n"));
  EXPECT(has(log, ", UPDATE ALL (3), QUIT, [x] MechWarrior 3: Pirate's Moon, [x] MechWarrior 1 Remake, [x] BattleTech launcher, UPDATE ALL, CANCEL\n"));
  // The cover dims all else: what is bright is the box's. A line: a band of rows under 25 pixels high with light text
  // (the title is amber alone; a button is taller).
  struct Line { int top, bottom, light_left = 9999, light_right = -1, amber_left = 9999; };
  std::vector<Line> lines;
  SDL_Surface* img = SDL_LoadBMP((dir + "/box.bmp").c_str());
  SDL_Surface* s = img ? SDL_ConvertSurface(img, SDL_PIXELFORMAT_ARGB8888) : nullptr;
  auto px = [&](int x, int y) { return static_cast<const uint32_t*>(s->pixels)[y * (s->pitch / 4) + x]; };
  auto light = [](uint32_t p) { return std::min({p >> 16 & 0xff, p >> 8 & 0xff, p & 0xff}) > 190; };
  auto amber = [](uint32_t p) { const uint32_t r = p >> 16 & 0xff, g = p >> 8 & 0xff, b = p & 0xff; return r > 220 && g > 140 && g < 200 && b < 120; };
  // Inside the box's amber border alone: its top edge the first row that is mostly amber.
  int box_top = -1, box_left = 0, box_right = 0;
  for (int y = 0; s && y < s->h && box_top < 0; ++y) {
    int n = 0, first = -1, last = -1;
    for (int x = 0; x < s->w; ++x)
      if (amber(px(x, y))) ++n, last = x, first = first < 0 ? x : first;
    if (n > s->w / 3) box_top = y, box_left = first + 4, box_right = last - 4;
  }
  EXPECT(box_top >= 0);
  for (int y = box_top + 4, top = -1; s && box_top >= 0 && y <= s->h; ++y) {
    bool any = false;
    for (int x = box_left; y < s->h && x < box_right && !any; ++x) any = light(px(x, y)) || amber(px(x, y));
    if (any && top < 0) top = y;
    if (any || top < 0) continue;
    Line l{top, y};
    int name_right = -1;  // the name: the first run of light text, up to a gap wider than a space
    for (int yy = top; yy < y; ++yy)
      for (int x = box_left; x < box_right; ++x)
        if (light(px(x, yy))) l.light_left = std::min(l.light_left, x);
    for (int x = l.light_left, gap = 0; x < box_right && gap < 24; ++x) {
      bool ink = false;
      for (int yy = top; yy < y && !ink; ++yy) ink = light(px(x, yy));
      gap = ink ? 0 : gap + 1;
      if (ink) name_right = x;
    }
    l.light_right = name_right;
    for (int yy = top; yy < y; ++yy)
      for (int x = name_right + 1; name_right >= 0 && x < box_right; ++x)
        if (amber(px(x, yy))) l.amber_left = std::min(l.amber_left, x);
    if (y - top < 25 && l.light_right >= 0) lines.push_back(l);
    top = -1;
  }
  if (s) SDL_DestroySurface(s);
  if (img) SDL_DestroySurface(img);
  for (const Line& l : lines) std::printf("  line at y %d-%d: light %d-%d, amber from %d\n", l.top, l.bottom, l.light_left, l.light_right, l.amber_left);
  EXPECT(lines.size() == 3);  // the launcher, Pirate's Moon, MechWarrior 1 Remake
  for (const Line& l : lines) {
    EXPECT(std::abs(l.light_left - lines[0].light_left) <= 3);  // the names in one column (a glyph's own edge apart)
    EXPECT(l.amber_left < 9999 && std::abs(l.amber_left - lines[0].amber_left) <= 3);  // each with its version, in one column
    for (const Line& o : lines) EXPECT(l.amber_left > o.light_right);  // to the right of every name
  }
  fs::remove_all(dir, ec);
}

#if defined(__APPLE__)
// A game's Mac disk image, either layout (hotfix 2.3.2): the app at its root (the releases up to 1.8.2) or in a game's
// folder with what goes beside it ("MechWarrior 3/MechWarrior 3.app", 1.8.3 on), each beside "Applications ->" and a
// "Read me.txt". Installed fresh from both, updated from the root layout to the folder one; an image with no app
// refused, nothing installed. Real images (hdiutil), the stand-in game btech of a test catalog.
TEST(sdl_program_launcher_installs_either_disk_image_layout) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string base = std::string(MW3_TEST_TMP) + "/launcher_dmg_layout";
  fs::remove_all(base, ec);
  // An image of `layout` (root, folder, none) for btech `tag` in dir/rel, its SHA256SUMS beside; its list entry.
  auto image = [&](const std::string& dir, const std::string& tag, const std::string& layout) {
    const std::string src = dir + "/src-" + tag, name = "BT-" + tag + "-mac.dmg";
    fs::remove_all(src, ec);
    fs::create_directories(src, ec), fs::create_directories(dir + "/rel", ec);
    std::ofstream(src + "/Read me.txt") << "Drag the game to Applications.\n";
    fs::create_directory_symlink("/Applications", src + "/Applications", ec);
    const std::string in = layout == "folder" ? src + "/BattleTech" : src;
    if (layout != "none") {
      const std::string macos = in + "/BattleTech.app/Contents/MacOS";
      fs::create_directories(macos, ec);
      std::ofstream(in + "/BattleTech.app/Contents/Info.plist") << "<plist/>\n";
      std::ofstream(macos + "/btech") << "#!/bin/sh\nif [ \"$1\" = --status ]; then echo '{\"kit\": 1, \"game\": \"btech\", \"version\": \""
                                       << tag.substr(7) << "\", \"files\": {\"state\": \"ready\"}, \"first_run\": {\"pending\": []}, \"needs\": [], \"setup\": 1}'; fi\nexit 0\n"
                                       << "# MW3-PROGRAM" << "-VERSION:" << tag << std::string(1, '\0') << "\n";  // INSTALL FROM A FILE reads it
      fs::permissions(macos + "/btech", fs::perms::owner_all);
      if (layout == "folder") std::ofstream(in + "/Beside the app.txt") << "goes with it\n";
    }
    const std::string dmg = dir + "/rel/" + name;
    fs::remove(dmg, ec);
    const std::string make = "/usr/bin/hdiutil create -quiet -fs HFS+ -volname BattleTech -srcfolder '" + src + "' -format UDZO '" + dmg + "'";
    EXPECT(std::system(make.c_str()) == 0);
    std::ifstream f(dmg, std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::ofstream(dir + "/rel/SHA256SUMS-" + tag) << rekit::sha256_hex(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()) << "  " << name << "\n";
    return "{\"tag_name\": \"" + tag + "\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"" + name + "\", \"size\": " +
           std::to_string(bytes.size()) + ", \"browser_download_url\": \"file://" + dmg + "\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, " +
           "\"browser_download_url\": \"file://" + dir + "/rel/SHA256SUMS-" + tag + "\"}]}";
  };
  // One hidden run pressing btech's INSTALL or UPDATE with `releases` listed; its log.
  auto run = [&](const std::string& dir, const std::string& releases, const char* log_name, const std::string& picked = "") {
    for (const char* d : {"/api", "/games", "/wd/music"}) fs::create_directories(dir + d, ec);
    // Its temp on the system's volume, as a player's: macOS refuses a DMG mounted on an external volume's folder.
    const std::string sys_tmp = (fs::temp_directory_path(ec) / ("mw3-dmg-layout-" + std::to_string(getpid()))).string();
    fs::create_directories(sys_tmp, ec);
    std::ofstream(dir + "/wd/music/track02.wav") << "x";
    for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
      std::ofstream(dir + "/api/" + repo + ".json") << "[]";
    std::ofstream(dir + "/api/battletech-re.json") << "[" << releases << "]";
    std::ofstream(dir + "/catalog.json")
        << "{\"catalog\": 1, \"revision\": 4, \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btech\", "
           "\"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"BattleTech Rebuild\", \"title\": \"BATTLETECH\", \"heading\": "
           "\"BATTLETECH\", \"button\": \"BATTLETECH\", \"description\": \"A line.\", \"repo\": \"battletech-re\", \"tag_prefix\": \"btech-v\", "
           "\"program\": \"btech\", \"assets\": {\"windows\": \"BT-{tag}-win64.zip\", \"mac\": \"BT-{tag}-mac.dmg\", \"linux\": \"BT-{tag}-x86_64.AppImage\"}, "
           "\"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}]}";
    const std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
        {"MW3_LAUNCHER_FRAMES", "600"}, {"MW3_NO_IMPORT", "1"}, {"TMPDIR", sys_tmp}, {"MW3_PM_BIN", ""},
        {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    std::vector<std::pair<std::string, std::string>> how{{"MW3_LAUNCHER_GAME_INSTALL", "btech"}};  // INSTALL, or a picked file
    if (!picked.empty()) how = {{"MW3_LAUNCHER_INSTALL_FILE", "1"}, {"MW3_LAUNCHER_PICKER", "path:" + picked}};
    for (const auto& [k, v] : how) setenv(k.c_str(), v.c_str(), 1);
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/" + log_name);
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    for (const auto& [k, v] : how) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    fs::remove_all(sys_tmp, ec);
    std::ifstream lf(dir + "/" + log_name);
    return std::string((std::istreambuf_iterator<char>(lf)), std::istreambuf_iterator<char>());
  };
  // What the games folder holds: each installed copy's folder (its program's), the files beside its app.
  auto copies = [&](const std::string& dir) {
    std::vector<fs::path> out;
    for (auto it = fs::recursive_directory_iterator(dir + "/games", ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
      if (it->path().filename() == "btech" && it->path().parent_path().filename() == "MacOS") out.push_back(it->path().parent_path().parent_path().parent_path().parent_path());
    return out;
  };
  auto said = [](const std::string& log, const char* what) {
    const size_t at = log.find(what);
    return at == std::string::npos ? std::string("(not said)") : log.substr(at, log.find('\n', at) - at);
  };
  for (const char* layout : {"root", "folder"}) {
    const std::string dir = base + "/" + layout;
    const std::string log = run(dir, image(dir, "btech-v0.1.0", layout), "install.log");
    const std::vector<fs::path> got = copies(dir);
    std::printf("  %s: %s; %zu copies\n", layout, said(log, "games: btech now").c_str(), got.size());
    EXPECT(has(log, "games: btech now btech-v0.1.0 at ") && !has(log, "Nothing was installed"));
    EXPECT(has(log, "games: BT-btech-v0.1.0-mac.dmg attached without hdiutil's own check (its SHA-256 checked)\n"));  // BT-98
    EXPECT(got.size() == 1);
    if (got.size() == 1) {  // the app and what goes beside it, never the image's own Read me or its Applications link
      EXPECT(fs::exists(got[0] / "Beside the app.txt", ec) == (std::string(layout) == "folder"));
      EXPECT(!fs::exists(got[0] / "Read me.txt", ec) && !fs::exists(fs::symlink_status(got[0] / "Applications", ec)));
      EXPECT(!fs::exists(got[0] / "BattleTech", ec));  // the folder's contents, not the folder
    }
  }
  {  // update: the root layout's 0.1.0 installed (above), 0.1.1 in the folder layout
    const std::string dir = base + "/root";
    const std::string log = run(dir, image(dir, "btech-v0.1.1", "folder") + ", " + image(dir, "btech-v0.1.0", "root"), "update.log");
    const std::vector<fs::path> got = copies(dir);
    std::printf("  update: %s; %zu copies\n", said(log, "games: btech now").c_str(), got.size());
    EXPECT(has(log, "games: btech now btech-v0.1.1 at ") && got.size() == 1);
    std::ifstream rf(got.empty() ? fs::path() : got[0] / "rebuild-game.txt");
    const std::string record((std::istreambuf_iterator<char>(rf)), std::istreambuf_iterator<char>());
    if (got.size() == 1) EXPECT(has(record, "tag=btech-v0.1.1\n") && fs::exists(got[0] / "Beside the app.txt", ec));
  }
  {  // a picked image (INSTALL FROM A DOWNLOADED FILE) matching the unsigned SHA256SUMS beside it: hdiutil checks it (BT-98)
    const std::string dir = base + "/picked";
    image(dir, "btech-v0.1.0", "root");
    fs::copy_file(dir + "/rel/SHA256SUMS-btech-v0.1.0", dir + "/rel/SHA256SUMS", ec);  // beside it, as the screen asks: unsigned
    const std::string log = run(dir, "", "install.log", dir + "/rel/BT-btech-v0.1.0-mac.dmg");
    std::printf("  picked: %s; %s\n", said(log, "games: BT-btech").c_str(), said(log, "games: btech now").c_str());
    EXPECT(has(log, "games: BT-btech-v0.1.0-mac.dmg attached with hdiutil's own check (a file not checked against trusted sums)\n"));
    EXPECT(!has(log, "attached without") && has(log, "games: btech now btech-v0.1.0 at ") && copies(dir).size() == 1);
    if (!has(log, "games: btech now"))
      for (size_t at = 0; at < log.size();) {
        const size_t nl = std::min(log.find('\n', at), log.size());
        const std::string line = log.substr(at, nl - at);
        if (has(line, "pick") || has(line, "file") || has(line, "games:") || has(line, "work")) std::printf("    %s\n", line.c_str());
        at = nl + 1;
      }
  }
  {  // no app on it: refused, said, nothing installed
    const std::string dir = base + "/none";
    const std::string log = run(dir, image(dir, "btech-v0.1.0", "none"), "install.log");
    std::printf("  none: %s\n", said(log, "Nothing was installed").c_str());
    EXPECT(has(log, "Nothing was installed: the disk image holds no app.") && copies(dir).empty() && !has(log, "games: btech now"));
  }
  if (!check::failures) fs::remove_all(base, ec);
}
#endif
#endif


// A quit never waits on the network (lead 2026-11-23): with both start checks stuck on a list that never answers
// (a FIFO nobody writes, so curl waits in its open for good), the launcher quits in moments, not after the curl
// timeouts (20 s for its own check, 15 s for each game's), the stuck curls stopped (stop_asking).
TEST(sdl_program_launcher_quits_without_waiting_on_the_network) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path dir = fs::path(MW3_TEST_TMP) / "launcher_quit_stalled";
  fs::remove_all(dir, ec);
  fs::create_directories(dir / "wd", ec);
  std::ofstream(dir / "wd" / "mw3.cfg") << "install=" << (dir / "install").string() << "\n";
  const fs::path fifo = dir / "never.json";
  EXPECT(::mkfifo(fifo.c_str(), 0600) == 0);
  setenv("MW3_UPDATE_API", ("file://" + fifo.string()).c_str(), 1);
  setenv("MW3_GAMES_API", ("file://" + fifo.string()).c_str(), 1);
  setenv("MW3_GAMES_DIR", (dir / "games").c_str(), 1);
  setenv("MW3_LAUNCHER_FRAMES", "30", 1);  // quit about half a second in, both checks still waiting
  unsetenv("MW3_PM_BIN");
  const std::string log = (dir / "quit.log").string();
  const auto t0 = std::chrono::steady_clock::now();
  const pid_t pid = spawn_launcher({"--write-dir", (dir / "wd").string(), "--window", "640x480", "--hidden", "--nosound"}, log);
  int status = 0;
  const bool ended = pid > 0 && waited(pid, &status, 60);
  const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  for (const char* k : {"MW3_UPDATE_API", "MW3_GAMES_API", "MW3_GAMES_DIR", "MW3_LAUNCHER_FRAMES"}) unsetenv(k);
  std::ifstream f(log);
  const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  std::printf("  quit after %.1f s; stopped: %d\n", s, has(text, "the launcher is closing"));
  EXPECT(ended && WIFEXITED(status) && WEXITSTATUS(status) == 0);
  EXPECT(s < 5.0);
  EXPECT(has(text, "update check at file://") && has(text, "the launcher is closing"));  // its own check: stopped
  fs::remove_all(dir, ec);
}
#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
// The movies on a wide screen (W1, docs/fmv.md section 8): INTRO, C4WIN and
// a 4:3 briefing imported (mw3import, FFmpeg), their shapes measured from the
// pictures (INTRO letterboxed throughout; C4WIN letterboxed, then its 4:3
// ending; C1M1 4:3), then hidden 1920x1080 shots on a 16:9 screen mode:
// INTRO across the whole width with bars above and below, C1M1 at the
// screen's height with black sides. Skipped without FFmpeg in the importer.
namespace {
}  // namespace


#endif
#endif

#if !defined(_WIN32)  // posix_spawn
#endif

#if !defined(_WIN32)  // posix_spawn's std::system
#endif



#if !defined(_WIN32) && !defined(MW3_PM_SUITE)  // posix_spawn, waitpid; MechWarrior 3's c1 pages (not Pirate's Moon's suite)
#endif

#if !defined(_WIN32)  // posix_spawn (ours, not on Windows)
#endif

// One bar for a press (2026-11-27, docs/launcher.md, One bar for a press), on a fake clock: two parts of known sizes
// give one rising total; the speed settles after "starting..."; the time left; a part dropped (its game has its files)
// leaves the total and says why; a stall says "waiting for the server..."; no size known, MB only; a setup's share of
// the bar after the bytes.
TEST(launcher_job_one_bar_for_a_press) {
  using sdlfe::job::Job;
  const std::string dot = " \xc2\xb7 ";
  {  // two files, 300,000 and 200,000 bytes: one total, rising across the part's change
    Job j("BattleTech", {{"game:btech", "the game", 300000}, {"original:btech", "the original game files from file", 200000}});
    double last = -1;
    bool rising = true;
    for (int s = 0; s <= 30; ++s) {
      const double t = s * 0.5;
      if (s <= 15) j.bytes("game:btech", 20000ull * s, t);
      else j.bytes("original:btech", 13333ull * (s - 15) + (s == 30 ? 5 : 0), t);
      const sdlfe::job::View v = j.view(t);
      rising = rising && v.fraction >= last, last = v.fraction;
      if (s == 1 || s == 10 || s == 16 || s == 30) std::printf("  t %.1f: %.3f %s | %s\n", t, v.fraction, v.line.c_str(), v.part.c_str());
      if (s == 1) EXPECT(v.line == "BattleTech: 0.0 of 0.5 MB" + dot + "starting..." && v.part == "the game (0.3 MB)");
      if (s == 10) EXPECT(v.line == "BattleTech: 0.2 of 0.5 MB" + dot + "40 KB/s" + dot + "less than a minute left");
      if (s == 16) EXPECT(v.line == "BattleTech: 0.3 of 0.5 MB" + dot + "starting..." && v.part == "the original game files from file (0.2 MB)");
    }
    EXPECT(rising && j.total() == 500000 && j.got() == 500000 && std::fabs(last - 1.0) < 1e-9);
  }
  {  // the lead's example: 287 of 668 MB at 4.1 MB/s, about 2 min left
    Job k("MechWarrior 3", {{"game:mw3", "the game", 43000000}, {"original:mw3", "the original game files from the Internet Archive", 625000000},
                            {"setup:mw3", "setting up", 0, true}});
    k.bytes("game:mw3", 43000000, 0);
    for (int s = 0; s <= 6; ++s) k.bytes("original:mw3", 219400000ull + 4100000ull * s, 1 + s);
    const sdlfe::job::View w = k.view(7);
    std::printf("  %s | %s (%.3f)\n", w.line.c_str(), w.part.c_str(), w.fraction);
    EXPECT(w.line == "MechWarrior 3: 287 of 668 MB" + dot + "4.1 MB/s" + dot + "about 2 min left");
    EXPECT(w.part == "the original game files from the Internet Archive (625 MB)");
    EXPECT(w.bytes_done == 287000000 && w.bytes_all == 668000000 && std::fabs(w.rate - 4100000) < 1 && std::fabs(w.seconds_left - 381.0 / 4.1) < 0.01);
    EXPECT(std::fabs(w.fraction - 0.85 * 287.0 / 668.0) < 0.002);
    // Its check, then the setup's share by its own fractions.
    k.stage("original:mw3", "Checking the original game files", 0, 8);
    EXPECT(k.view(8).line == "MechWarrior 3: Checking the original game files" && std::fabs(k.view(8).fraction - 0.85) < 1e-9);
    EXPECT(k.view(8).bytes_done == 668000000 && k.view(8).bytes_all == 668000000 && k.view(8).rate == 0);
    k.stage("setup:mw3", "Copying the game files", 0.5, 9);
    std::printf("  %s | %s (%.3f)\n", k.view(9).line.c_str(), k.view(9).part.c_str(), k.view(9).fraction);
    EXPECT(k.view(9).line == "MechWarrior 3: Copying the game files" && k.view(9).part == "setting up" && std::fabs(k.view(9).fraction - 0.925) < 1e-9);
  }
  {  // the game's status says it has its files: the original and its setup dropped, said; the bar jumps forward
    Job j("MechWarrior 3", {{"game:mw3", "the game", 43000000}, {"original:mw3", "the original game files from the Internet Archive", 625000000},
                            {"setup:mw3", "setting up", 0, true}});
    j.bytes("game:mw3", 21500000, 0);
    EXPECT(j.total() == 668000000 && j.view(0).line.rfind("MechWarrior 3: 22 of 668 MB", 0) == 0);
    j.stage("game:mw3", "Unpacking", 0, 1);
    j.drop("original:mw3", "MechWarrior 3 has its game files already: nothing more to download");
    j.drop("setup:mw3", "MechWarrior 3 has its game files already: nothing more to download");
    const sdlfe::job::View v = j.view(2);
    std::printf("  dropped: %s | %s (%.3f)\n", v.line.c_str(), v.part.c_str(), v.fraction);
    EXPECT(j.total() == 43000000 && !j.has("original:mw3") && v.fraction == 1.0 && v.bytes_all == 43000000 && v.part == "MechWarrior 3 has its game files already: nothing more to download");
  }
  {  // a stall: waiting for the server before curl's minute ends it
    Job j("PM", {{"game:pm", "the game", 10000000}});
    j.bytes("game:pm", 0, 0);
    j.bytes("game:pm", 1000000, 1);
    j.bytes("game:pm", 2000000, 3);
    j.bytes("game:pm", 2000000, 12);
    EXPECT(j.view(12).line.find("waiting") == std::string::npos);
    j.bytes("game:pm", 2000000, 13.5);
    std::printf("  stalled: %s\n", j.view(13.5).line.c_str());
    EXPECT(j.view(13.5).line == "PM: 2.0 of 10 MB" + dot + "waiting for the server..." && j.view(13.5).rate == 0 && j.view(13.5).bytes_done == 2000000);
    j.bytes("game:pm", 2100000, 14);
    EXPECT(j.view(14).line.find("waiting") == std::string::npos);
  }
  {  // no size known: MB done only
    Job j("Revenge", {{"game:rev", "the game", 0}});
    j.bytes("game:rev", 0, 0);
    j.bytes("game:rev", 1500000, 3);
    EXPECT(j.view(3).line == "Revenge: 1.5 MB" && j.view(3).part == "the game" && j.view(3).bytes_all == 0 && j.view(3).bytes_done == 0);
  }
  EXPECT(sdlfe::job::left_words(30) == "less than a minute left" && sdlfe::job::left_words(4800) == "about 1 h 20 min left" &&
         sdlfe::job::speed_words(850000) == "850 KB/s" && sdlfe::job::mb(624970304) == "625 MB");
}

#if !defined(_WIN32)
// A dropped download continues where it stopped (2026-11-27): a stand-in server on this computer sends half of a
// 3 MB file and closes the connection; the download asks again 5 s later with a Range from the part's end, gets the
// rest (206), and the whole file arrives byte for byte, in two requests.
TEST(launcher_download_resumes_after_a_dropped_connection) {
  std::string body(3 * 1000 * 1000, '\0');
  for (size_t i = 0; i < body.size(); ++i) body[i] = static_cast<char>((i * 131 + i / 7) & 0xff);
  const int srv = socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in a{};
  a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK), a.sin_port = 0;
  EXPECT(srv >= 0 && bind(srv, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0 && listen(srv, 4) == 0);
  socklen_t al = sizeof a;
  getsockname(srv, reinterpret_cast<sockaddr*>(&a), &al);
  const int port = ntohs(a.sin_port);
  std::vector<std::string> asked;
  std::thread server([&] {
    for (int n = 0; n < 2; ++n) {
      const int c = accept(srv, nullptr, nullptr);
      if (c < 0) return;
      std::string req;
      char buf[2048];
      while (req.find("\r\n\r\n") == std::string::npos) {
        const ssize_t got = recv(c, buf, sizeof buf, 0);
        if (got <= 0) break;
        req.append(buf, static_cast<size_t>(got));
      }
      asked.push_back(req);
      size_t from = 0;
      if (const size_t r = req.find("Range: bytes="); r != std::string::npos) from = std::strtoull(req.c_str() + r + 13, nullptr, 10);
      std::string head, data;
      if (from == 0) {  // the first: all promised, half sent, then closed
        head = "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(body.size()) + "\r\nAccept-Ranges: bytes\r\n\r\n";
        data = body.substr(0, body.size() / 2);
      } else {
        head = "HTTP/1.1 206 Partial Content\r\nContent-Length: " + std::to_string(body.size() - from) + "\r\nContent-Range: bytes " +
               std::to_string(from) + "-" + std::to_string(body.size() - 1) + "/" + std::to_string(body.size()) + "\r\n\r\n";
        data = body.substr(from);
      }
      const std::string out = head + data;
      for (size_t at = 0; at < out.size();) {
        const ssize_t sent = send(c, out.data() + at, out.size() - at, 0);
        if (sent <= 0) break;
        at += static_cast<size_t>(sent);
      }
      close(c);
    }
  });
  const std::string dir = std::string(MW3_TEST_TMP) + "/resume";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  std::filesystem::create_directories(dir, ec);
  // SDL_getenv reads SDL's own copy of the environment once one exists (an earlier test in this process made it).
  setenv("MW3_DOWNLOAD_LOCAL_HTTP", "1", 1), SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "MW3_DOWNLOAD_LOCAL_HTTP", "1", true);
  std::string error;
  bool cancelled = false;
  const bool ok = sdlfe::curl_download("http://127.0.0.1:" + std::to_string(port) + "/game.zip", dir + "/game.zip", body.size(),
                                       [](double, uint64_t, bool) { return true; }, &error, &cancelled);
  unsetenv("MW3_DOWNLOAD_LOCAL_HTTP"), SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "MW3_DOWNLOAD_LOCAL_HTTP");
  shutdown(srv, SHUT_RDWR), close(srv);
  server.join();
  std::ifstream f(dir + "/game.zip", std::ios::binary);
  const std::string got((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  std::printf("resume: %s, %zu requests, %zu bytes%s%s\n", ok ? "whole" : "failed", asked.size(), got.size(), error.empty() ? "" : ": ", error.c_str());
  EXPECT(ok && !cancelled && got == body);
  EXPECT(asked.size() == 2 && asked[1].find("Range: bytes=" + std::to_string(body.size() / 2) + "-") != std::string::npos);
  EXPECT(!std::filesystem::exists(dir + "/game.zip.part"));
}
#endif

#if !defined(_WIN32)
// A game's original files from the next source when this one is too slow or would take too long (2.3.1, re-kit's
// rekit/slow_watch.h, the launcher's download_switch_* settings): a stand-in server on this computer sends /slow at
// about 20 KB/s and /fast at once. Slow first then fast: left after the grace, its part removed, the fast one taken;
// the same by the time rule alone; a slow source that is the last one is never left (it ends whole).
TEST(launcher_original_leaves_a_slow_source_for_the_next) {
  namespace fs = std::filesystem;
  namespace g = sdlfe::games;
  namespace u = upgrades::update;
#if defined(MSG_NOSIGNAL)
  constexpr int kNoSig = MSG_NOSIGNAL;
#else
  constexpr int kNoSig = 0;  // the Mac: SO_NOSIGPIPE on each socket
#endif
  std::string body(1000 * 1000, '\0');
  for (size_t i = 0; i < body.size(); ++i) body[i] = static_cast<char>((i * 31 + i / 11) & 0xff);
  const std::string small = body.substr(0, 40 * 1000);  // the last-source case: about 2 s at 20 KB/s
  const int srv = socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in a{};
  a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK), a.sin_port = 0;
  EXPECT(srv >= 0 && bind(srv, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0 && listen(srv, 8) == 0);
  socklen_t al = sizeof a;
  getsockname(srv, reinterpret_cast<sockaddr*>(&a), &al);
  const std::string base = "http://127.0.0.1:" + std::to_string(ntohs(a.sin_port));
  std::atomic<bool> stop{false};
  std::vector<std::thread> conns;
  std::mutex mu;
  std::vector<std::string> asked;
  std::thread server([&] {
    while (!stop) {
      const int c = accept(srv, nullptr, nullptr);
      if (c < 0) return;
#if defined(SO_NOSIGPIPE)
      const int one = 1;
      setsockopt(c, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
      conns.emplace_back([&, c] {
        std::string req;
        char buf[2048];
        while (req.find("\r\n\r\n") == std::string::npos) {
          const ssize_t got = recv(c, buf, sizeof buf, 0);
          if (got <= 0) break;
          req.append(buf, static_cast<size_t>(got));
        }
        const std::string path = req.substr(4, req.find(' ', 4) - 4);
        {
          std::lock_guard<std::mutex> l(mu);
          asked.push_back(path);
        }
        const std::string& data = path.find("small") != std::string::npos ? small : body;
        const std::string head = "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(data.size()) + "\r\nConnection: close\r\n\r\n";
        bool ok = send(c, head.data(), head.size(), kNoSig) == static_cast<ssize_t>(head.size());
        const bool slow = path.find("slow") != std::string::npos;
        for (size_t at = 0; ok && at < data.size() && !stop;) {
          const size_t n = slow ? std::min<size_t>(2000, data.size() - at) : data.size() - at;
          const ssize_t sent = send(c, data.data() + at, n, kNoSig);
          if (sent <= 0) break;
          at += static_cast<size_t>(sent);
          if (slow) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        close(c);
      });
    }
  });
  const std::string sum = rekit::sha256_hex(reinterpret_cast<const uint8_t*>(body.data()), body.size());
  const std::string small_sum = rekit::sha256_hex(reinterpret_cast<const uint8_t*>(small.data()), small.size());
  auto src = [&](const std::string& path, const std::string& name, const std::string& s, size_t size) {
    u::CatalogGame::Original o;
    o.url = base + path, o.name = name, o.sha256 = s, o.size = size;
    return o;
  };
  setenv("MW3_DOWNLOAD_LOCAL_HTTP", "1", 1), SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "MW3_DOWNLOAD_LOCAL_HTTP", "1", true);
  struct Case {
    const char* name;
    rekit::SlowRule rule;
    std::vector<u::CatalogGame::Original> sources;
    std::string want;  // the file taken
    const char* why;   // in the reason it was left ("" none left)
  };
  rekit::SlowRule speed{1500, 1000, 200 * 1024, 0}, time{1500, 1000, 0, 4000};
  const std::vector<Case> cases = {
      {"speed", speed, {src("/slow.zip", "a.zip", sum, body.size()), src("/fast.zip", "b.zip", sum, body.size())}, "b.zip", "too slow ("},
      {"time", time, {src("/slow.zip", "a.zip", sum, body.size()), src("/fast.zip", "b.zip", sum, body.size())}, "b.zip", "min more ("},
      {"last", speed, {src("/slow-small.zip", "c.zip", small_sum, small.size())}, "c.zip", ""},
  };
  for (const Case& c : cases) {
    const std::string dir = std::string(MW3_TEST_TMP) + "/leave_" + c.name;
    std::error_code ec;
    fs::remove_all(dir, ec), fs::create_directories(dir, ec);
    std::string got, left;
    bool cancelled = false;
    int ended = 0;
    bool part_gone = true;  // the left source's part removed before the next one started
    const std::string why = g::fetch_sources(c.sources, dir, c.rule,
                                             [&](double, uint64_t, const char* words) {
                                               if (!words) ++ended;
                                               else if (ended == 1 && c.sources.size() > 1) part_gone = part_gone && !fs::exists(dir + "/a.zip.part");
                                               return true;
                                             },
                                             &got, &cancelled, &left);
    std::printf("  %s: took %s; left: %s%s%s\n", c.name, fs::path(got).filename().string().c_str(), left.empty() ? "none" : left.c_str(),
                why.empty() ? "" : "; failed: ", why.c_str());
    EXPECT(why.empty() && !cancelled && fs::path(got).filename() == c.want);
    EXPECT(*c.why ? left.find(c.why) != std::string::npos && left.find("a.zip from 127.0.0.1:") == 0 &&
                        left.find("trying b.zip from 127.0.0.1:") != std::string::npos
                  : left.empty());
    EXPECT(ended == static_cast<int>(c.sources.size()) && part_gone && !fs::exists(dir + "/a.zip") && !fs::exists(dir + "/a.zip.part"));
  }
  unsetenv("MW3_DOWNLOAD_LOCAL_HTTP"), SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "MW3_DOWNLOAD_LOCAL_HTTP");
  stop = true;
  shutdown(srv, SHUT_RDWR), close(srv);
  server.join();
  for (std::thread& th : conns) th.join();
  // The settings' rule: the kit's defaults, in milliseconds.
  const rekit::SlowRule r = g::slow_rule();
  EXPECT(r.after_ms == 60000 && r.window_ms == 30000 && r.min_bytes_per_second == 262144 && r.max_ms == 1200000);
}
#endif

#if !defined(_WIN32)
// Counts (2.1.0; installs 2.4.0; docs/launcher.md, Counts), against a stand-in server: a game's UPDATE or DOWNLOAD,
// installed and checked, sends one GET to the catalog's "counts" (MW3_COUNTS_TO here) with the game, both versions
// (an install's from= empty), the launcher's, via=launcher and where the package came from (github; mirror when
// GitHub's copy fails; none for INSTALL FROM A FILE); send_update_counts false or a catalog without the field send
// nothing. The launcher's own update is sent by the new launcher from the old one's note (taken once; one to another
// version is dropped); its own install (no version record, no launcher here before) and an update by hand (an older
// record, no note) from launcher-version.txt, which keeps the highest version (an older launcher records nothing). A
// check run without MW3_COUNTS_TO never sends to the catalog's address. Every curl_get says MW3-Rebuild-launcher/<version>.
// Each count begins with the launcher's name, f=battletech (BT-218).
TEST(sdl_program_launcher_counts_updates) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string base = std::string(MW3_TEST_TMP) + "/launcher_counts";
  fs::remove_all(base, ec);
  fs::create_directories(base, ec);
  auto read = [](const std::string& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  std::string version;  // this build's, as --version says it, without its "v"
  if (FILE* p = popen((std::string("'") + MW3_LAUNCHER_BIN + "' --version").c_str(), "r")) {
    char buf[256];
    if (std::fgets(buf, sizeof buf, p)) version = buf;
    pclose(p);
  }
  version = version.substr(version.rfind(' ') + 1);
  while (!version.empty() && (version.back() == '\n' || version.back() == '\r')) version.pop_back();
  if (!version.empty() && version[0] == 'v') version.erase(0, 1);
  EXPECT(!version.empty());
  // The stand-in counts server: every request kept, 204 for each.
  const int srv = socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in a{};
  a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK), a.sin_port = 0;
  EXPECT(srv >= 0 && bind(srv, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0 && listen(srv, 8) == 0);
  socklen_t al = sizeof a;
  getsockname(srv, reinterpret_cast<sockaddr*>(&a), &al);
  const int port = ntohs(a.sin_port);
  std::mutex mu;
  std::vector<std::string> asked;
  std::thread server([&] {
    for (;;) {
      const int c = accept(srv, nullptr, nullptr);
      if (c < 0) return;
      std::string req;
      char buf[2048];
      while (req.find("\r\n\r\n") == std::string::npos) {
        const ssize_t got = recv(c, buf, sizeof buf, 0);
        if (got <= 0) break;
        req.append(buf, static_cast<size_t>(got));
      }
      {
        std::lock_guard<std::mutex> l(mu);
        asked.push_back(req);
      }
      const char* reply = "HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n";
      send(c, reply, std::strlen(reply), 0);
      close(c);
    }
  });
  struct Case {
    const char* name;
    bool installed;     // btech 0.1.0 installed: DOWNLOAD is an UPDATE to 0.2.0
    bool field;         // the catalog names counts
    bool off;           // send_update_counts false in the player's settings
    bool mirror;        // GitHub's copy missing: the download from the other home
    const char* note;   // the old launcher's note, its to= ("" none; "SELF" this build's version)
    const char* want;   // the request's line, "" none
    const char* record = "SELF";  // launcher-version.txt's version ("" none; "SELF" this build's)
    bool seen = false;            // a launcher ran here before: its mw3launcher.log there
    int work = -1;                // 1 the btech DOWNLOAD/UPDATE pressed, 2 INSTALL FROM A FILE, 0 none (-1: 1 unless a note)
    bool site = false;            // no MW3_COUNTS_TO: the catalog's counts (the stand-in) used as a player's would be
    const char* left = "";        // launcher-version.txt's version after ("" not checked; "SELF" this build's)
  };
  const std::string self = "f=battletech&kind=self&game=launcher&from=1.9.9&to=" + version + "&launcher=" + version + "&via=launcher&src=github";
  const std::string upd = "f=battletech&kind=update&game=btech&from=0.1.0&to=0.2.0&launcher=" + version + "&via=launcher";
  const std::string want_github = upd + "&src=github", want_mirror = upd + "&src=mirror";
  const std::string inst = "f=battletech&kind=install&game=btech&from=&to=0.2.0&launcher=" + version + "&via=launcher&src=github";
  const std::string file = "f=battletech&kind=install&game=btech&from=&to=0.2.0&launcher=" + version + "&via=launcher&src=none";
  const std::string own = "f=battletech&kind=install&game=launcher&from=&to=" + version + "&launcher=" + version + "&via=launcher&src=none";
  const std::string hand = "f=battletech&kind=update&game=launcher&from=1.0.0&to=" + version + "&launcher=" + version + "&via=hand&src=none";
  const Case cases[] = {
      {"update", true, true, false, false, "", want_github.c_str()},
      {"mirror", true, true, false, true, "", want_mirror.c_str()},
      {"install", false, true, false, false, "", inst.c_str()},
      {"off", true, true, true, false, "", ""},
      {"no_field", true, false, false, false, "", ""},
      {"self", false, true, false, false, "SELF", self.c_str(), "1.9.9", false, -1, false, "SELF"},  // the old one's record: the note, not a hand update
      {"self_other", false, true, false, false, "0.0.1", ""},
      {"file", false, true, false, false, "", file.c_str(), "SELF", false, 2},
      {"launcher_install", false, true, false, false, "", own.c_str(), "", false, 0, false, "SELF"},
      {"launcher_seen", false, true, false, false, "", "", "", true, 0, false, "SELF"},
      {"launcher_hand", false, true, false, false, "", hand.c_str(), "1.0.0", false, 0, false, "SELF"},
      {"launcher_older", false, true, false, false, "", "", "99.0.0", false, 0, false, "99.0.0"},
      {"launcher_hand_off", false, true, true, false, "", "", "1.0.0", false, 0, false, "SELF"},
      {"check_run", true, true, false, false, "", "", "SELF", false, 1, true},
  };
  for (const Case& c : cases) {
    const std::string dir = base + "/" + c.name;
    for (const char* d : {"/api", "/backup", "/games", "/wd/music", "/tmp", "/rel"}) fs::create_directories(dir + d, ec);
    std::ofstream(dir + "/wd/music/track02.wav") << "x";
    if (c.off) std::ofstream(dir + "/wd/launcher-settings.json") << "{\"send_update_counts\": false}";
    const auto self_or = [&](const char* v) { return std::strcmp(v, "SELF") == 0 ? version : std::string(v); };
    if (*c.record) std::ofstream(dir + "/wd/launcher-version.txt") << "version=" << self_or(c.record) << "\n";
    if (c.seen) std::ofstream(dir + "/wd/mw3launcher.log") << "an earlier start\n";
    const int work = c.work >= 0 ? c.work : *c.note ? 0 : 1;
    if (*c.note)
      std::ofstream(dir + "/wd/launcher-updated.txt") << "from=1.9.9\nto=" << (std::strcmp(c.note, "SELF") == 0 ? version : std::string(c.note)) << "\nsrc=github\n";
    for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
      std::ofstream(dir + "/api/" + repo + ".json") << "[]", std::ofstream(dir + "/backup/" + repo + ".json") << "[]";
    const std::string sh = "#!/bin/sh\nif [ \"$1\" = --status ]; then echo '{\"kit\": 1, \"game\": \"btech\", \"version\": \"0.1.0\", \"files\": "
                           "{\"state\": \"ready\", \"where\": \"" + dir + "\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'; exit 0; fi\n"
                           ": > '" + dir + "/played'\nexit 0\n";
    if (c.installed) {
      fs::create_directories(dir + "/games/btech", ec);
      std::ofstream(dir + "/games/rebuild-games.txt") << "# the launcher's games folder\n";  // as an install leaves it
      std::ofstream(dir + "/games/btech/rebuild-game.txt") << "game=btech\ntag=btech-v0.1.0\nfrom=github\n";
      std::ofstream(dir + "/games/btech/btech") << sh;
      fs::permissions(dir + "/games/btech/btech", fs::perms::owner_all);
    }
    const std::string zip = dir + "/rel/btech-v0.2.0-test.zip";
    // The package's program names its version (INSTALL FROM A FILE reads it), after its exit, never run.
    const std::string sh2 = sh + "# MW3-PROGRAM" + "-VERSION:btech-v0.2.0" + std::string(1, '\0') + "\n";
    {
      archive* z = archive_write_new();
      archive_write_set_format_zip(z);
      archive_write_open_filename(z, zip.c_str());
      archive_entry* e = archive_entry_new();
      archive_entry_set_pathname(e, "btech");
      archive_entry_set_size(e, static_cast<la_int64_t>(sh2.size()));
      archive_entry_set_filetype(e, AE_IFREG);
      archive_entry_set_perm(e, 0755);
      archive_write_header(z, e);
      archive_write_data(z, sh2.data(), sh2.size());
      archive_entry_free(e);
      archive_write_close(z);
      archive_write_free(z);
    }
    const std::string zbytes = read(zip);
    std::ofstream(dir + "/rel/SHA256SUMS") << rekit::sha256_hex(reinterpret_cast<const uint8_t*>(zbytes.data()), zbytes.size()) << "  btech-v0.2.0-test.zip\n";
    auto list = [&](const std::string& file_url) {
      return "[{\"tag_name\": \"btech-v0.2.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"btech-v0.2.0-test.zip\", "
             "\"size\": " + std::to_string(zbytes.size()) + ", \"browser_download_url\": \"" + file_url + "\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, "
             "\"browser_download_url\": \"file://" + dir + "/rel/SHA256SUMS\"}]}]";
    };
    std::ofstream(dir + "/api/battletech-re.json") << list(c.mirror ? "file://" + dir + "/rel/gone.zip" : "file://" + zip);  // GitHub's
    std::ofstream(dir + "/backup/battletech-re.json") << list("file://" + zip);
    std::ofstream(dir + "/catalog.json")
        << "{\"catalog\": 1, \"revision\": 4, "
        // site: a name that never resolves (.invalid, RFC 2606): a check run that sent would log its address
        << (!c.field ? "" : c.site ? "\"counts\": \"https://counts.invalid/hit\", " : "\"counts\": \"https://reverse-engineered.com/launcher/hit\", ")
        << "\"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btech\", \"family\": \"bt\", "
           "\"order\": 7, \"state\": \"released\", \"name\": \"BattleTech Rebuild\", \"title\": \"T\", \"heading\": \"H\", \"button\": \"B\", "
           "\"description\": \"A line.\", \"repo\": \"battletech-re\", \"tag_prefix\": \"btech-v\", \"program\": \"btech\", \"assets\": {\"windows\": "
           "\"{tag}-test.zip\", \"mac\": \"{tag}-test.zip\", \"linux\": \"{tag}-test.zip\"}, \"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}]}";
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", c.mirror ? "file://" + dir + "/backup/{repo}.json|file://" + dir + "/api/{repo}.json" : "file://" + dir + "/api/{repo}.json"},
        {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"}, {"MW3_LAUNCHER_FRAMES", "300"},
        {"MW3_NO_IMPORT", "1"}, {"TMPDIR", dir + "/tmp"}, {"MW3_COUNTS_TO", c.site ? "" : "http://127.0.0.1:" + std::to_string(port) + "/hit"},
        {"MW3_DOWNLOAD_LOCAL_HTTP", "1"}, {"MW3_CURL_ARGS_TO", dir + "/curl-args"}, {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""},
        {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    if (work == 1) env.push_back({"MW3_LAUNCHER_GAME_INSTALL", "btech"});
    if (work == 2) env.push_back({"MW3_LAUNCHER_INSTALL_FILE", "1"}), env.push_back({"MW3_LAUNCHER_PICKER", "path:" + zip});
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    size_t before;
    {
      std::lock_guard<std::mutex> l(mu);
      before = asked.size();
    }
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/launcher.log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    std::vector<std::string> mine;
    {
      std::lock_guard<std::mutex> l(mu);
      mine.assign(asked.begin() + static_cast<long>(before), asked.end());
    }
    const std::string log = read(dir + "/launcher.log"), args = read(dir + "/curl-args");
    std::printf("counts, %s: %zu request(s)\n", c.name, mine.size());
    for (const std::string& r : mine) std::printf("    %s\n", r.substr(0, r.find("\r\n")).c_str());
    for (const char* what : {"counts: ", "games: btech now", "Nothing was installed"})
      for (size_t at = 0; (at = log.find(what, at)) != std::string::npos; ++at) std::printf("    %s\n", log.substr(at, log.find('\n', at) - at).c_str());
    if (*c.want) {
      EXPECT(mine.size() == 1);
      if (!mine.empty()) {
        EXPECT(mine[0].rfind(std::string("GET /hit?") + c.want + " HTTP/1.1\r\n", 0) == 0);
        EXPECT(has(mine[0], ("\r\nUser-Agent: MW3-Rebuild-launcher/" + version + "\r\n").c_str()));
      }
      EXPECT(has(log, "counts: sent http://127.0.0.1:"));
    } else {
      EXPECT(mine.empty());
    }
    if ((c.installed && work == 1) || work == 2) EXPECT(has(log, "games: btech now btech-v0.2.0 at "));
    if (*c.left) EXPECT(read(dir + "/wd/launcher-version.txt").find("\nversion=" + self_or(c.left) + "\n") != std::string::npos ||
                        read(dir + "/wd/launcher-version.txt").rfind("version=" + self_or(c.left) + "\n", 0) == 0);
    if (c.site) EXPECT(has(log, "not sent (a check run)") && !has(log, "counts.invalid/hit?"));
    if (c.off) EXPECT(has(log, "not sent (send_update_counts is off)"));
    if (!c.field) EXPECT(has(log, "not sent (the catalog names no counts address)"));
    if (std::strcmp(c.name, "self_other") == 0) EXPECT(has(log, ("counts: an update note to 0.0.1, but this is " + version + ": not sent").c_str()));
    if (*c.note) EXPECT(!fs::exists(dir + "/wd/launcher-updated.txt", ec));  // taken: never twice
    // The catalog fetch's User-Agent: exactly MW3-Rebuild-launcher/<version>.
    EXPECT(has(args, ("\n--user-agent\nMW3-Rebuild-launcher/" + version + "\n").c_str()) && !has(args, "\n--user-agent\nMW3-Rebuild-launcher\n"));
    EXPECT(!fs::exists(dir + "/played", ec));
  }
  shutdown(srv, SHUT_RDWR), close(srv);
  server.join();
  if (!check::failures) fs::remove_all(base, ec);
}
#endif

#if !defined(_WIN32)
// UPDATE ALL (2026-11-30, the owner; docs/launcher.md, Update all), with three stand-in games of a test catalog
// installed at 0.1.0 and 0.2.0 out for each, and a newer launcher: A's download fails its check, B's goes in, C runs
// (its PLAY pressed first: its row can't be ticked). A failure doesn't stop the rest; each update is counted as its own
// UPDATE would be (one request, via=launcher); after a failure the launcher waits for UPDATE LAUNCHER (its download
// then fails here: file:///nowhere). With nothing failed it goes straight on, last. A game unticked is left; CANCEL
// stops the one at work and the rest with it. A game the player started outside the launcher is one it can't see: its
// row is ticked and its update goes in under it (here; Windows: docs/launcher.md, Update all), the game running on.
TEST(sdl_program_launcher_updates_all) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string base = std::string(MW3_TEST_TMP) + "/launcher_update_all";
  fs::remove_all(base, ec);
  fs::create_directories(base, ec);
  auto read = [](const std::string& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  // The stand-in counts server: every request kept, 204 for each.
  const int srv = socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in a{};
  a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK), a.sin_port = 0;
  EXPECT(srv >= 0 && bind(srv, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0 && listen(srv, 8) == 0);
  socklen_t al = sizeof a;
  getsockname(srv, reinterpret_cast<sockaddr*>(&a), &al);
  const int port = ntohs(a.sin_port);
  std::mutex mu;
  std::vector<std::string> asked;
  std::thread server([&] {
    for (;;) {
      const int c = accept(srv, nullptr, nullptr);
      if (c < 0) return;
      std::string req;
      char buf[2048];
      while (req.find("\r\n\r\n") == std::string::npos) {
        const ssize_t got = recv(c, buf, sizeof buf, 0);
        if (got <= 0) break;
        req.append(buf, static_cast<size_t>(got));
      }
      {
        std::lock_guard<std::mutex> l(mu);
        asked.push_back(req.substr(0, req.find("\r\n")));
      }
      const char* reply = "HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n";
      send(c, reply, std::strlen(reply), 0);
      close(c);
    }
  });
  std::atomic<bool> stop{false};
  const auto pipe_was = std::signal(SIGPIPE, SIG_IGN);
  auto at = [](const std::string& log, const std::string& s) { return log.find(s); };
#if defined(__APPLE__)
  const std::string tail = "-mac.dmg";
#else
  const std::string tail = "-x86_64.AppImage";
#endif
  struct Case {
    const char* name;
    bool running;        // C's PLAY pressed first, UPDATE ALL once it runs
    bool go_launcher;    // the end's UPDATE LAUNCHER pressed
    const char* untick;  // MW3_LAUNCHER_UPDATE_UNTICK ("" none)
    bool cancel;         // B served slowly, CANCEL while it comes
    bool outside;        // C started by the player, not the launcher, before UPDATE ALL
  };
  const Case cases[] = {
      {"fail", true, false, "", false, false},
      {"launcher_go", true, true, "", false, false},
      {"no_fail", false, false, "bta", false, false},
      {"cancel", false, false, "", true, false},
      {"outside", false, false, "", false, true},
  };
  for (const Case& c : cases) {
    const std::string dir = base + "/" + c.name;
    for (const char* d : {"/api", "/games", "/wd/music", "/tmp", "/rel"}) fs::create_directories(dir + d, ec);
    std::ofstream(dir + "/wd/music/track02.wav") << "x";
    std::ofstream(dir + "/games/rebuild-games.txt") << "# the launcher's games folder\n";
    for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
      std::ofstream(dir + "/api/" + repo + ".json") << "[]";
    std::string games;
    std::thread feeder;
    for (const char* key : {"bta", "btb", "btc"}) {
      const std::string k = key, up = std::string("GAME ") + static_cast<char>(std::toupper(key[2]));
      // Its program: its status; C, started, runs until the test stops it.
      const std::string sh = "#!/bin/sh\nif [ \"$1\" = --status ]; then echo '{\"kit\": 1, \"game\": \"" + k + "\", \"version\": \"0.1.0\", \"files\": "
                             "{\"state\": \"ready\", \"where\": \"" + dir + "\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'; exit 0; fi\n"
                             ": > '" + dir + "/" + k + "-started'\nwhile [ ! -f '" + dir + "/stop' ]; do sleep 0.1; done\nexit 0\n";
      fs::create_directories(dir + "/games/" + k, ec);
      std::ofstream(dir + "/games/" + k + "/rebuild-game.txt") << "game=" << k << "\ntag=" << k << "-v0.1.0\nfrom=github\n";
      std::ofstream(dir + "/games/" + k + "/" + k) << sh;
      fs::permissions(dir + "/games/" + k + "/" + k, fs::perms::owner_all);
      const std::string zip = dir + "/rel/" + k + "-v0.2.0-test.zip";
      {
        archive* z = archive_write_new();
        archive_write_set_format_zip(z);
        archive_write_open_filename(z, zip.c_str());
        archive_entry* e = archive_entry_new();
        archive_entry_set_pathname(e, key);
        std::string big = sh + "# ";  // B's slow one takes a while: 400 KB the zip can't shrink, after its exit
        for (uint32_t x = 12345, n = 0; n < (c.cancel && k == "btb" ? 400000u : 10u); ++n) x = x * 1103515245u + 12345u, big += static_cast<char>(x >> 24);
        big += "\n";
        archive_entry_set_size(e, static_cast<la_int64_t>(big.size()));
        archive_entry_set_filetype(e, AE_IFREG);
        archive_entry_set_perm(e, 0755);
        archive_write_header(z, e);
        archive_write_data(z, big.data(), big.size());
        archive_entry_free(e);
        archive_write_close(z);
        archive_write_free(z);
      }
      const std::string zbytes = read(zip);
      // A's sum is wrong: its download fails its check.
      const std::string sum = k == "bta" ? std::string(64, '0') : rekit::sha256_hex(reinterpret_cast<const uint8_t*>(zbytes.data()), zbytes.size());
      std::ofstream(dir + "/rel/" + k + "-SHA256SUMS") << sum << "  " << k << "-v0.2.0-test.zip\n";
      std::string url = "file://" + zip;
      if (c.cancel && k == "btb") {  // served slowly through a FIFO
        const std::string fifo = dir + "/rel/btb-slow.zip";
        EXPECT(::mkfifo(fifo.c_str(), 0600) == 0);
        url = "file://" + fifo;
        feeder = std::thread([&stop, fifo, zbytes] {
          int fd = -1;
          while (!stop && (fd = ::open(fifo.c_str(), O_WRONLY | O_NONBLOCK)) < 0) std::this_thread::sleep_for(std::chrono::milliseconds(20));
          if (fd < 0) return;
          ::fcntl(fd, F_SETFL, ::fcntl(fd, F_GETFL) & ~O_NONBLOCK);
          for (size_t at = 0; at < zbytes.size() && !stop; at += 4096) {
            if (::write(fd, zbytes.data() + at, std::min<size_t>(4096, zbytes.size() - at)) < 0) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
          }
          ::close(fd);
        });
      }
      std::ofstream(dir + "/api/" + k + "-re.json")
          << "[{\"tag_name\": \"" << k << "-v0.2.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"" << k
          << "-v0.2.0-test.zip\", \"size\": " << zbytes.size() << ", \"browser_download_url\": \"" << url << "\"}, {\"name\": \"SHA256SUMS\", "
          << "\"size\": 10, \"browser_download_url\": \"file://" << dir << "/rel/" << k << "-SHA256SUMS\"}]}]";
      games += std::string(games.empty() ? "" : ", ") + "{\"key\": \"" + k + "\", \"family\": \"bt\", \"order\": " + std::to_string(7 + (key[2] - 'a')) +
               ", \"state\": \"released\", \"name\": \"Game " + static_cast<char>(std::toupper(key[2])) + "\", \"title\": \"" + up + "\", \"heading\": \"H\", " +
               "\"button\": \"" + up + "\", \"description\": \"A line.\", \"repo\": \"" + k + "-re\", \"tag_prefix\": \"" + k + "-v\", \"program\": \"" + k +
               "\", \"assets\": {\"windows\": \"{tag}-test.zip\", \"mac\": \"{tag}-test.zip\", \"linux\": \"{tag}-test.zip\"}, \"badge\": \"badge_mw3.png\", "
               "\"min_launcher\": \"1.5.2\"}";
    }
    std::ofstream(dir + "/catalog.json") << "{\"catalog\": 1, \"revision\": 4, \"counts\": \"https://reverse-engineered.com/launcher/hit\", "
                                         << "\"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [" << games << "]}";
    std::ofstream(dir + "/api/launcher.json")
        << "[{\"tag_name\": \"v98.1.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"BattleTech-Launcher-98.1.0"
        << tail << "\", \"size\": 1000, \"browser_download_url\": \"file:///nowhere/x\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, "
        << "\"browser_download_url\": \"file:///nowhere/s\"}]}]";
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
        {"MW3_UPDATE_API", "file://" + dir + "/api/launcher.json"}, {"MW3_LAUNCHER_FRAMES", "300"}, {"MW3_LAUNCHER_FRAMES_HOLD", "checks,running"},
        {"MW3_LAUNCHER_UPDATE_ALL", "1"}, {"MW3_NO_IMPORT", "1"}, {"TMPDIR", dir + "/tmp"}, {"MW3_COUNTS_TO", "http://127.0.0.1:" + std::to_string(port) + "/hit"},
        {"MW3_DOWNLOAD_LOCAL_HTTP", "1"}, {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    if (c.running) env.push_back({"MW3_LAUNCHER_PRESS", "GAME C"}), env.push_back({"MW3_LAUNCHER_UPDATE_WHEN", dir + "/btc-started"});
    if (c.go_launcher) env.push_back({"MW3_LAUNCHER_UPDATE_LAUNCHER", "1"});
    if (*c.untick) env.push_back({"MW3_LAUNCHER_UPDATE_UNTICK", c.untick});
    if (c.cancel) env.push_back({"MW3_LAUNCHER_CANCEL_AT", "game:btb"});
    pid_t outside = -1;  // C as the player started it: its own program, run from its folder
    if (c.outside) {
      const std::string prog = dir + "/games/btc/btc";
      char* argv[] = {const_cast<char*>(prog.c_str()), nullptr};
      EXPECT(posix_spawn(&outside, prog.c_str(), nullptr, nullptr, argv, environ) == 0);
      env.push_back({"MW3_LAUNCHER_UPDATE_WHEN", dir + "/btc-started"});
    }
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    size_t before;
    {
      std::lock_guard<std::mutex> l(mu);
      before = asked.size();
    }
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/launcher.log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    bool outside_ran_on = false;  // the player's C still running when the run ended
    std::thread ender([&] {  // C stopped once the run has ended (or after a minute): FRAMES_HOLD=running then lets it go
      for (int i = 0; i < 1200 && !has(read(dir + "/launcher.log"), c.go_launcher ? "BattleTech launcher 98.1.0: failed" : "update all: ended: "); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
      outside_ran_on = outside > 0 && ::kill(outside, 0) == 0 && ::waitpid(outside, nullptr, WNOHANG) == 0;
      std::ofstream(dir + "/stop") << "x";
    });
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    ender.join();
    int outside_status = -1;
    if (outside > 0) EXPECT(waited(outside, &outside_status) && WIFEXITED(outside_status) && WEXITSTATUS(outside_status) == 0);
    stop = true;
    if (feeder.joinable()) feeder.join();
    stop = false;
    std::vector<std::string> mine;
    {
      std::lock_guard<std::mutex> l(mu);
      for (size_t k = before; k < asked.size(); ++k)  // the games' (the launcher's own first start counts itself too)
        if (has(asked[k], "&game=bt")) mine.push_back(asked[k]);
    }
    const std::string log = read(dir + "/launcher.log");
    std::printf("update all, %s: %zu count(s)\n", c.name, mine.size());
    for (const std::string& r : mine) std::printf("    %s\n", r.c_str());
    for (const char* what : {"update all: ", "pressed ", "job: Updates", "games: bt"})
      for (size_t at = 0; (at = log.find(what, at)) != std::string::npos; ++at) std::printf("    %s\n", log.substr(at, log.find('\n', at) - at).c_str());
    const std::string ended = [&] {
      const size_t at = log.find("update all: ended: ");
      return at == std::string::npos ? std::string() : log.substr(at + 19, log.find('\n', at) - at - 19);
    }();
    // The box asked first: each row ticked but a running game's, the launcher last.
    if (c.running)
      EXPECT(has(log, "update all: Game C 0.2.0 (running: can't be ticked)\n") &&
             has(log, ", UPDATE ALL (4), QUIT, [x] Game A, [x] Game B, [ ] Game C, [x] BattleTech launcher, UPDATE ALL, CANCEL\n"));
    EXPECT(has(log, "pressed UPDATE ALL (4)\n") && !has(log, "screen work"));  // the box shows the work, over the games
    const std::string a_fail = "Game A 0.2.0: failed: ";
    if (std::strcmp(c.name, "fail") == 0 || std::strcmp(c.name, "launcher_go") == 0) {
      // A failed and B still went in after it; C was left as it runs; the launcher waits.
      EXPECT(ended.rfind(a_fail, 0) == 0 && has(ended, "; Game B 0.2.0: done; Game C 0.2.0: skipped: it's running; BattleTech launcher 98.1.0: not yet: it restarts"));
      EXPECT(at(log, "update all: Game A 0.2.0: failed") < at(log, "games: btb now btb-v0.2.0 at ") && !has(log, "games: bta now") && !has(log, "games: btc now"));
      EXPECT(has(log, ", UPDATE LAUNCHER, CLOSE\n"));
      EXPECT(mine.size() == 1 && !mine.empty() && mine[0].rfind("GET /hit?f=battletech&kind=update&game=btb&from=0.1.0&to=0.2.0&launcher=", 0) == 0 &&
             has(mine[0], "&via=launcher&src=github HTTP/1.1"));  // one count, as B's own UPDATE's
      EXPECT(has(log, "job: Updates: game:bta ") && has(log, ", game:btb ") && !has(log, "game:btc ") && has(log, ", launcher 0.0 MB ("));  // one bar
      if (c.go_launcher)  // pressed: the launcher's own download (nowhere): its row failed, CLOSE alone
        EXPECT(has(log, "pressed UPDATE LAUNCHER\n") && has(log, "update all: BattleTech launcher 98.1.0: at work") &&
               has(log, "update all: BattleTech launcher 98.1.0: failed: ") && has(log, "QUIT, CLOSE\n"));
      else
        EXPECT(!has(log, "BattleTech launcher 98.1.0: at work"));
    } else if (std::strcmp(c.name, "no_fail") == 0) {  // A unticked; B in; nothing failed: the launcher straight after, last
      EXPECT(has(log, ", UPDATE ALL (4), QUIT, [ ] Game A, [x] Game B, [x] Game C, [x] BattleTech launcher, UPDATE ALL, CANCEL\n") && ended.rfind("Game A 0.2.0: left for now; Game B 0.2.0: done; Game C 0.2.0: done; ", 0) == 0);
      EXPECT(at(log, "games: btc now btc-v0.2.0 at ") < at(log, "update all: BattleTech launcher 98.1.0: at work") && !has(log, "games: bta now"));
      EXPECT(has(ended, "BattleTech launcher 98.1.0: failed: ") && !has(log, "UPDATE LAUNCHER"));
      EXPECT(mine.size() == 2);
    } else if (c.outside) {  // C running, started by the player: ticked like the rest, updated under it, still running after
      EXPECT(has(log, ", UPDATE ALL (4), QUIT, [x] Game A, [x] Game B, [x] Game C, [x] BattleTech launcher, UPDATE ALL, CANCEL\n"));
      EXPECT(ended.rfind(a_fail, 0) == 0 && has(ended, "; Game B 0.2.0: done; Game C 0.2.0: done; BattleTech launcher 98.1.0: not yet: it restarts"));
      EXPECT(has(log, "games: btc now btc-v0.2.0 at ") && mine.size() == 2 && outside_ran_on);
      const std::string now_c = "games: btc now btc-v0.2.0 at ";
      const size_t at_c = log.find(now_c);
      const std::string c_dir = at_c == std::string::npos ? std::string() : log.substr(at_c + now_c.size(), log.find('\n', at_c) - at_c - now_c.size());
      bool left = false;  // the old copy's aside gone, not left beside the new one
      for (const auto& e : fs::directory_iterator(fs::path(c_dir).parent_path(), ec)) left = left || e.path().filename().string().rfind(".rebuild-", 0) == 0;
      std::printf("    C's folder %s: %s\n", fs::path(c_dir).parent_path().string().c_str(), left ? "an aside left" : "clean");
      EXPECT(!c_dir.empty() && !left && has(read(c_dir), "\n# "));  // the new program in place
    } else {  // CANCEL during B: B and everything after it canceled, nothing counted
      EXPECT(has(log, "CANCEL pressed during game:btb") && ended.rfind(a_fail, 0) == 0);
      EXPECT(has(ended, "; Game B 0.2.0: skipped: canceled; Game C 0.2.0: skipped: canceled; BattleTech launcher 98.1.0: skipped: canceled"));
      EXPECT(mine.empty() && !has(log, "games: btb now") && !has(log, "games: btc now"));
    }
  }
  std::signal(SIGPIPE, pipe_was);
  shutdown(srv, SHUT_RDWR), close(srv);
  server.join();
  if (!check::failures) fs::remove_all(base, ec);
}
#endif

#if !defined(_WIN32)
// The launcher's copies move into the game's folder L at their next UPDATE (2026-11-28, the family folder; docs/launcher.md,
// The game's folder): its program directly in L, the older copy removed once the new one answers --status ready, its data
// (install/, music/, anything the game wrote there) copied into L and checked first, never only moved. MW3_GAMES_DIR
// stands in for the family root (L = <it>/BattleTech Rebuild) as for the old games folder (<it>/btech).
//   default: 2.2.0's games/btech, with game files, a player's music rip and a file the game wrote, into L.
//   picked: 2.x INSTALL TO's <P>/btech/ into <P> itself; the program, named as the key, takes its place (Linux's mw3).
//   stranger: L holds a file not ours: the update stays in games/btech, L untouched.
//   differs: L's music/ already holds another rip: the new copy goes in, the older copy stays whole.
//   stopped: a move a stop left (the new copy in L, the older still there) finished at the next start.
//   not_ready: the same, the new copy's files not ready: the older copy stays.
//   swap: a swap a stop left part way (L's record out, the old copy aside) put back at the start.
//   in_l: an update of the copy in L: a file the game wrote there (not in its file list) and a music rip stay.
TEST(sdl_program_launcher_moves_its_copies_into_the_game_folder) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string base = std::string(MW3_TEST_TMP) + "/launcher_moves";
  fs::remove_all(base, ec);
  auto read = [](const fs::path& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  auto put = [](const fs::path& f, const std::string& text) {
    std::error_code e;
    fs::create_directories(f.parent_path(), e);
    std::ofstream(f, std::ios::binary) << text;
  };
  auto program = [](const std::string& version, const char* state) {
    return "#!/bin/sh\nif [ \"$1\" = --status ]; then echo '{\"kit\": 1, \"game\": \"btech\", \"version\": \"" + version +
           "\", \"files\": {\"state\": \"" + state + "\", \"where\": \"/x\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'; exit 0; fi\nexit 0\n";
  };
  auto copy_at = [&](const fs::path& dir, const std::string& tag, const std::string& sh) {  // a launcher's copy, as it leaves one
    put(dir / "btech", sh);
    fs::permissions(dir / "btech", fs::perms::owner_all, ec);
    put(dir / "rebuild-game.txt", "game=btech\ntag=" + tag + "\nfrom=github\n");
  };
  struct Case {
    const char* name;
    bool press;  // UPDATE pressed (MW3_LAUNCHER_GAME_INSTALL)
  };
  for (const Case& c : {Case{"default", true}, Case{"picked", true}, Case{"stranger", true}, Case{"differs", true}, Case{"stopped", false},
                        Case{"not_ready", false}, Case{"swap", false}, Case{"in_l", true}}) {
    const std::string n = c.name;
    const fs::path dir = fs::path(base) / n, games = dir / "games", L = games / "BattleTech Rebuild", old = games / "btech", P = dir / "Picked" / "BattleTech Rebuild";
    for (const char* d : {"api", "wd/music", "tmp", "rel"}) fs::create_directories(dir / d, ec);
    put(dir / "wd" / "music" / "track02.wav", "x");
    for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"}) put(dir / "api" / (std::string(repo) + ".json"), "[]");
    put(games / "rebuild-games.txt", "# the launcher's games folder\n");
    const std::string old_sh = program("0.1.0", "ready"), new_sh = program("0.2.0", "ready");
    if (n == "picked") {
      put(P / "rebuild-games.txt", "# x\n"), put(P / "rebuild-game-folder.txt", "game=btech\n");
      copy_at(P / "btech", "btech-v0.1.0", old_sh);
      put(P / "install" / "mw3-install.txt", "ours\n"), put(P / "install" / "data.bin", "files");
      put(dir / "wd" / "mw3.cfg", "games_btech=" + P.string() + "\n");
    } else if (n == "in_l") {  // 2.3.0's own copy in L, its file list written at the install
      put(L / "rebuild-game-folder.txt", "game=btech\n");
      copy_at(L, "btech-v0.1.0", old_sh);
      std::string why;
      EXPECT(rekit::write_manifest(L.string(), {{"rebuild-game.txt", ""}, {"rebuild-game-folder.txt", ""}}, nullptr, &why));
      put(L / "notes.txt", "the game wrote this"), put(L / "music" / "rip.ogg", "rip");
    } else if (n == "swap") {  // L's own copy mid-swap: its record and program aside, a new entry half in
      put(L / "rebuild-game-folder.txt", "game=btech\n");
      put(L / ".rebuild-old" / ".rebuild-staging", ""), copy_at(L / ".rebuild-old", "btech-v0.1.0", old_sh);
      put(L / "half-new.txt", "new"), put(L / "music" / "rip.ogg", "rip");  // no list names it: not known to be ours (BT-174)
    } else {
      copy_at(old, "btech-v0.1.0", old_sh);
      put(old / "install" / "mw3-install.txt", "ours\n"), put(old / "install" / "zbd" / "data.bin", std::string(4000, 'z'));
      put(old / "music" / "track03.ogg", "the player's rip"), put(old / "notes.txt", "the game wrote this");
    }
    if (n == "stranger") put(L / "someone.txt", "not ours");
    if (n == "default") {  // the launcher's own downloaded updates: one done with (two hours old) and one just fetched
      put(dir / "tmp" / "MW3-Rebuild-update" / "old.dmg", "x"), put(dir / "tmp" / "MW3-Rebuild-update" / "fresh.dmg", "x");
      fs::last_write_time(dir / "tmp" / "MW3-Rebuild-update" / "old.dmg", fs::file_time_type::clock::now() - std::chrono::hours(2), ec);
      // a game's package and an original's that a crash left (two hours old), in their folders (the originals' marked)
      put(dir / "tmp" / "MW3-Rebuild-games" / "stale.zip", "x"), put(dir / "tmp" / "MW3-Rebuild-originals" / sdlfe::games::kOriginalMark, "");
      put(dir / "tmp" / "MW3-Rebuild-originals" / "stale.iso", "x");
      for (const char* f : {"MW3-Rebuild-games/stale.zip", "MW3-Rebuild-originals/stale.iso"})
        fs::last_write_time(dir / "tmp" / f, fs::file_time_type::clock::now() - std::chrono::hours(2), ec);
    }
    if (n == "picked") {  // an unmarked MW3-Rebuild-originals is not the launcher's: kept
      put(dir / "tmp" / "MW3-Rebuild-originals" / "theirs.iso", "x");
      fs::last_write_time(dir / "tmp" / "MW3-Rebuild-originals" / "theirs.iso", fs::file_time_type::clock::now() - std::chrono::hours(2), ec);
    }
    if (n == "differs") put(L / "rebuild-game-folder.txt", "game=btech\n"), put(L / "music" / "track03.ogg", "another rip");
    if (n == "stopped" || n == "not_ready") {
      put(L / "rebuild-game-folder.txt", "game=btech\n");
      copy_at(L, "btech-v0.2.0", program("0.2.0", n == "stopped" ? "ready" : "missing"));
    }
    // The release: a zip holding the program, its sums, both lists.
    const std::string zip = (dir / "rel" / "btech-v0.2.0-test.zip").string();
    {
      archive* z = archive_write_new();
      archive_write_set_format_zip(z);
      archive_write_open_filename(z, zip.c_str());
      archive_entry* e = archive_entry_new();
      archive_entry_set_pathname(e, "btech");
      archive_entry_set_size(e, static_cast<la_int64_t>(new_sh.size()));
      archive_entry_set_filetype(e, AE_IFREG);
      archive_entry_set_perm(e, 0755);
      archive_write_header(z, e);
      archive_write_data(z, new_sh.data(), new_sh.size());
      archive_entry_free(e);
      archive_write_close(z);
      archive_write_free(z);
    }
    const std::string zbytes = read(zip);
    put(dir / "rel" / "SHA256SUMS", rekit::sha256_hex(reinterpret_cast<const uint8_t*>(zbytes.data()), zbytes.size()) + "  btech-v0.2.0-test.zip\n");
    put(dir / "api" / "battletech-re.json",
        "[{\"tag_name\": \"btech-v0.2.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"btech-v0.2.0-test.zip\", \"size\": " +
            std::to_string(zbytes.size()) + ", \"browser_download_url\": \"file://" + zip + "\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, \"browser_download_url\": \"file://" +
            (dir / "rel" / "SHA256SUMS").string() + "\"}]}]");
    put(dir / "catalog.json",
        "{\"catalog\": 1, \"revision\": 4, \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btech\", \"family\": \"bt\", "
        "\"order\": 7, \"state\": \"released\", \"name\": \"BattleTech Rebuild\", \"title\": \"T\", \"heading\": \"H\", \"button\": \"B\", "
        "\"description\": \"A line.\", \"repo\": \"battletech-re\", \"tag_prefix\": \"btech-v\", \"program\": \"btech\", \"assets\": {\"windows\": "
        "\"{tag}-test.zip\", \"mac\": \"{tag}-test.zip\", \"linux\": \"{tag}-test.zip\"}, \"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}]}");
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir.string() + "/api/{repo}.json"}, {"MW3_GAMES_DIR", games.string()}, {"MW3_CATALOG_URL", "file://" + dir.string() + "/catalog.json"},
        {"MW3_LAUNCHER_FRAMES", "120"}, {"MW3_NO_IMPORT", "1"}, {"TMPDIR", (dir / "tmp").string()}, {"MW3_DOWNLOAD_LOCAL_HTTP", "1"},
        {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    if (c.press) env.push_back({"MW3_LAUNCHER_GAME_INSTALL", "btech"});
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", (dir / "wd").string(), "--window", "640x480", "--nosound", "--hidden"}, (dir / "launcher.log").string());
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    const std::string log = read(dir / "launcher.log");
    std::printf("moves, %s:\n", c.name);
    for (const char* what : {"games: btech: ", "games: btech now", "Nothing was installed", "stopped swap"})
      for (size_t at = 0; (at = log.find(what, at)) != std::string::npos; ++at) std::printf("    %s\n", log.substr(at, log.find('\n', at) - at).c_str());
    auto tag_in = [&](const fs::path& d) { return read(d / "rebuild-game.txt").find("tag=btech-v0.2.0\n") != std::string::npos; };
    auto none_of_ours = [&](const fs::path& d) {  // no working folders of ours left behind
      for (const char* w : {".rebuild-part", ".rebuild-old", ".rebuild-gone", ".rebuild-older"})
        if (fs::exists(d / w, ec)) return false;
      return true;
    };
    if (n == "default") {
      EXPECT(tag_in(L) && read(L / "btech") == new_sh && read(L / "rebuild-game-folder.txt").find("game=btech\n") != std::string::npos);
      EXPECT(read(L / "install" / "zbd" / "data.bin") == std::string(4000, 'z') && read(L / "install" / "mw3-install.txt") == "ours\n");
      EXPECT(read(L / "music" / "track03.ogg") == "the player's rip" && read(L / "notes.txt") == "the game wrote this");
      EXPECT(!fs::exists(old, ec) && none_of_ours(L) && has(log, "carried over and checked first: "));
      EXPECT(!fs::exists(dir / "tmp" / "MW3-Rebuild-update" / "old.dmg", ec) && fs::exists(dir / "tmp" / "MW3-Rebuild-update" / "fresh.dmg", ec));
      EXPECT(!fs::exists(dir / "tmp" / "MW3-Rebuild-games", ec) && !fs::exists(dir / "tmp" / "MW3-Rebuild-originals", ec));
    } else if (n == "picked") {
      EXPECT(fs::exists(dir / "tmp" / "MW3-Rebuild-originals" / "theirs.iso", ec) && !fs::exists(dir / "tmp" / "MW3-Rebuild-games", ec));
      EXPECT(tag_in(P) && fs::is_regular_file(P / "btech", ec) && read(P / "btech") == new_sh && read(P / "install" / "data.bin") == "files");
      EXPECT(none_of_ours(P) && !fs::exists(L, ec) && has(log, "removed (the new one in "));
    } else if (n == "stranger") {
      EXPECT(tag_in(old) && read(L / "someone.txt") == "not ours" && !fs::exists(L / "btech", ec) && has(log, "so the update stays in"));
      EXPECT(read(old / "music" / "track03.ogg") == "the player's rip" && read(old / "notes.txt") == "the game wrote this");
    } else if (n == "differs") {
      EXPECT(tag_in(L) && read(L / "music" / "track03.ogg") == "another rip" && has(log, "is there already and differs"));
      EXPECT(read(old / "rebuild-game.txt").find("tag=btech-v0.1.0\n") != std::string::npos && read(old / "music" / "track03.ogg") == "the player's rip" && read(old / "install" / "zbd" / "data.bin") == std::string(4000, 'z'));
    } else if (n == "stopped") {
      EXPECT(!fs::exists(old, ec) && read(L / "notes.txt") == "the game wrote this" && read(L / "install" / "zbd" / "data.bin") == std::string(4000, 'z'));
    } else if (n == "not_ready") {
      EXPECT(fs::exists(old / "rebuild-game.txt", ec) && read(old / "notes.txt") == "the game wrote this" && has(log, "the new copy's files are missing"));
    } else if (n == "in_l") {
      EXPECT(tag_in(L) && read(L / "btech") == new_sh && read(L / "notes.txt") == "the game wrote this" && read(L / "music" / "rip.ogg") == "rip");
      EXPECT(none_of_ours(L) && fs::exists(L / "rebuild-files.sha256", ec));
    } else if (n == "swap") {
      EXPECT(read(L / "rebuild-game.txt") == "game=btech\ntag=btech-v0.1.0\nfrom=github\n" && read(L / "btech") == old_sh);
      EXPECT(read(L / "half-new.txt") == "new" && read(L / "music" / "rip.ogg") == "rip" && none_of_ours(L) && has(log, "stopped swap"));
    }
  }
  if (!check::failures) fs::remove_all(base, ec);
}
#endif

#if !defined(_WIN32)
// UNINSTALL takes the launcher's program and nothing the player put there (2026-11-28): in the game's folder L its
// record, program and file list go, while what the game wrote beside it, music rips and the game files stay (and L
// with them; a bare L goes, marks and all). An older launcher's games/<key> with a rip in its music/ keeps that folder.
#if !defined(_WIN32)
// A removed copy (L/.rebuild-gone) that can't all go at once (on Windows a running program can't be deleted,
// 2026-11-30; here a folder that refuses its deletes) keeps its staging mark, and the next mend (each start, install
// and uninstall) finishes it. One an older launcher left without its mark goes by its name in a folder marked as the
// game's; an unmarked folder's is never touched.
TEST(sdl_games_mend_finishes_a_removal_stopped_part_way) {
  namespace fs = std::filesystem;
  using upgrades::update::Game;
  std::error_code ec;
  const fs::path base = fs::path(MW3_TEST_TMP) / "mend_gone", L = base / "L", U = base / "U";
  fs::remove_all(base, ec);
  fs::create_directories(L, ec), fs::create_directories(U, ec);
  std::string error;
  EXPECT(sdlfe::games::claim_game_folder(L.string(), upgrades::update::game_at(sdlfe::kMw3At), &error));
  auto put = [](const fs::path& f) {
    std::error_code e;
    fs::create_directories(f.parent_path(), e);
    std::ofstream(f, std::ios::binary) << "x";
  };
  const fs::path gone = L / ".rebuild-gone", held = gone / "held";
  put(gone / "mw3"), put(gone / "lib" / "a.so"), put(held / "SDL3.dll");
  std::string why;
  EXPECT(rekit::write_manifest(gone.string(), {}, nullptr, &why));  // its files' names: only those are deleted (BT-174)
  put(gone / ".rebuild-staging");
  fs::permissions(held, fs::perms::owner_read | fs::perms::owner_exec, ec);  // its file can't be deleted
  sdlfe::games::mend(L.string(), upgrades::update::game_at(sdlfe::kMw3At));
  const bool part = fs::exists(gone / ".rebuild-staging") && fs::exists(held / "SDL3.dll") && !fs::exists(gone / "mw3") && !fs::exists(gone / "lib");
  std::printf("  stopped part way: %s\n", part ? "the rest gone, the mark kept" : "not as expected");
  EXPECT(part);
  fs::permissions(held, fs::perms::owner_all, ec);  // the program closed
  sdlfe::games::mend(L.string(), upgrades::update::game_at(sdlfe::kMw3At));
  EXPECT(!fs::exists(gone) && fs::exists(L));
  // An older launcher's leftover, its mark taken first: by its name, in the game's marked folder only.
  put(gone / "mw3"), put(U / ".rebuild-gone" / "mw3");
  sdlfe::games::mend(L.string(), upgrades::update::game_at(sdlfe::kMw3At));
  sdlfe::games::mend(U.string(), upgrades::update::game_at(sdlfe::kMw3At));
  EXPECT(!fs::exists(gone) && fs::exists(U / ".rebuild-gone" / "mw3"));
  if (!check::failures) fs::remove_all(base, ec);
}
#endif

TEST(sdl_games_uninstall_keeps_the_players_files) {
  namespace fs = std::filesystem;
  using upgrades::update::Game;
  std::error_code ec;
  const fs::path base = fs::path(MW3_TEST_TMP) / "uninstall_keeps";
  fs::remove_all(base, ec);
  auto put = [](const fs::path& f, const std::string& text) {
    std::error_code e;
    fs::create_directories(f.parent_path(), e);
    std::ofstream(f, std::ios::binary) << text;
  };
  auto copy_in = [&](const fs::path& d) {
    put(d / "mw3", "#!/bin/sh\n"), put(d / "lib" / "a.so", "lib"), put(d / "rebuild-game.txt", "game=mw3\ntag=v1.8.3\nfrom=github\n");
  };
  std::string why, error;
  // L with the player's things in it.
  const fs::path L = base / "L" / "MechWarrior 3";
  put(L / "rebuild-game-folder.txt", "game=mw3\n"), copy_in(L);
  EXPECT(rekit::write_manifest(L.string(), {{"rebuild-game.txt", ""}, {"rebuild-game-folder.txt", ""}}, nullptr, &why));
  put(L / "notes.txt", "the game wrote this"), put(L / "music" / "track02.ogg", "rip"), put(L / "install" / "Mech3.exe", "x");
  EXPECT(sdlfe::games::uninstall(L.string(), upgrades::update::game_at(sdlfe::kMw3At), &error));
  EXPECT(!fs::exists(L / "mw3", ec) && !fs::exists(L / "lib", ec) && !fs::exists(L / "rebuild-game.txt", ec) && !fs::exists(L / "rebuild-files.sha256", ec));
  EXPECT(fs::exists(L / "notes.txt", ec) && fs::exists(L / "music" / "track02.ogg", ec) && fs::exists(L / "install" / "Mech3.exe", ec) &&
         fs::exists(L / "rebuild-game-folder.txt", ec));
  for (const char* w : {".rebuild-old", ".rebuild-gone"}) EXPECT(!fs::exists(L / w, ec));
  // A bare L: gone.
  const fs::path bare = base / "bare" / "MechWarrior 3";
  put(bare / "rebuild-game-folder.txt", "game=mw3\n"), put(bare / "rebuild-games.txt", "# x\n"), copy_in(bare);
  EXPECT(rekit::write_manifest(bare.string(), {{"rebuild-game.txt", ""}, {"rebuild-game-folder.txt", ""}, {"rebuild-games.txt", ""}}, nullptr, &why));
  EXPECT(sdlfe::games::uninstall(bare.string(), upgrades::update::game_at(sdlfe::kMw3At), &error) && !fs::exists(bare, ec));
  // An older launcher's games/mw3: a rip in its music/ keeps it; without one, it all goes.
  const fs::path games = base / "games", kept = base / "games2";
  copy_in(games / "mw3");
  EXPECT(rekit::write_manifest((games / "mw3").string(), {{"rebuild-game.txt", ""}}, nullptr, &why));
  put(games / "mw3" / "music" / "track03.ogg", "rip");
  EXPECT(sdlfe::games::uninstall(games.string(), upgrades::update::game_at(sdlfe::kMw3At), &error));
  EXPECT(fs::exists(games / "mw3" / "music" / "track03.ogg", ec) && !fs::exists(games / "mw3" / "mw3", ec) && !fs::exists(games / "mw3" / "rebuild-game.txt", ec));
  copy_in(kept / "mw3");
  EXPECT(rekit::write_manifest((kept / "mw3").string(), {{"rebuild-game.txt", ""}}, nullptr, &why));
  EXPECT(sdlfe::games::uninstall(kept.string(), upgrades::update::game_at(sdlfe::kMw3At), &error) && !fs::exists(kept / "mw3", ec));
  // Each of the three alone (the original game files the player gave, a rip, the converted movies): kept, in both layouts.
  for (const char* d : {"install", "music", "video"}) {
    const fs::path one = base / (std::string("one_") + d), inL = base / (std::string("L_") + d) / "MechWarrior 3";
    copy_in(one / "mw3"), put(one / "mw3" / d / "f.bin", d);
    EXPECT(sdlfe::games::uninstall(one.string(), upgrades::update::game_at(sdlfe::kMw3At), &error) && fs::exists(one / "mw3" / d / "f.bin", ec) && !fs::exists(one / "mw3" / "mw3", ec));
    put(inL / "rebuild-game-folder.txt", "game=mw3\n"), copy_in(inL);
    EXPECT(rekit::write_manifest(inL.string(), {{"rebuild-game.txt", ""}, {"rebuild-game-folder.txt", ""}}, nullptr, &why));
    put(inL / d / "f.bin", d);
    EXPECT(sdlfe::games::uninstall(inL.string(), upgrades::update::game_at(sdlfe::kMw3At), &error) && fs::exists(inL / d / "f.bin", ec) && !fs::exists(inL / "mw3", ec));
  }
  if (!check::failures) fs::remove_all(base, ec);
}
#endif

#if !defined(_WIN32)
// An older launcher's games folder (rebuild-games.txt) left with nothing once its copy moved into L goes too
// (2026-11-28, no clutter); one still holding anything else stays, and so does the older copy's data's new home.
TEST(sdl_games_move_leaves_no_bare_games_folder) {
  namespace fs = std::filesystem;
  using upgrades::update::Game;
  std::error_code ec;
  const fs::path base = fs::path(MW3_TEST_TMP) / "move_bare";
  fs::remove_all(base, ec);
  auto put = [](const fs::path& f, const std::string& text) {
    std::error_code e;
    fs::create_directories(f.parent_path(), e);
    std::ofstream(f, std::ios::binary) << text;
  };
  for (const bool other : {false, true}) {
    const fs::path dir = base / (other ? "other" : "bare"), games = dir / "games", old = games / "mw3", L = dir / "family" / "MechWarrior 3";
    put(games / "rebuild-games.txt", "# x\n");
    if (other) put(games / "someone.txt", "not ours");
    put(old / "rebuild-game.txt", "game=mw3\ntag=v1.8.2\nfrom=github\n"), put(old / "mw3", "old"), put(old / "install" / "Mech3.exe", "x");
    put(L / "rebuild-game-folder.txt", "game=mw3\n"), put(L / "rebuild-game.txt", "game=mw3\ntag=v1.8.3\nfrom=github\n");
    put(L / "mw3", "#!/bin/sh\necho '{\"kit\": 1, \"game\": \"mech3\", \"version\": \"1.8.3\", \"files\": {\"state\": \"ready\", \"where\": \"/x\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'\n");
    fs::permissions(L / "mw3", fs::perms::owner_all, ec);
    // One of the player's in the older copy's own lib/ goes into L's; where L has another by that name, to "kept files" (BT-174).
    put(old / "lib" / "a.so", "old a"), put(L / "lib" / "a.so", "new a"), put(L / "lib" / "taken.txt", "L's");
    std::string why;
    EXPECT(rekit::write_manifest(old.string(), {{"rebuild-game.txt", ""}, {"Mech3.exe", ""}}, nullptr, &why));
    put(old / "lib" / "mine.txt", "mine"), put(old / "lib" / "taken.txt", "the older copy's");
    const sdlfe::games::Moved m = sdlfe::games::finish_move(L.string(), upgrades::update::game_at(sdlfe::kMw3At), old.string());
    std::printf("bare, %s: %s\n", other ? "other" : "bare", m.words.c_str());
    EXPECT(m.removed && !fs::exists(old, ec) && fs::exists(L / "install" / "Mech3.exe", ec));
    auto text = [](const fs::path& f) {
      std::ifstream in(f, std::ios::binary);
      return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    };
    EXPECT(text(L / "lib" / "mine.txt") == "mine" && text(L / "lib" / "a.so") == "new a" && text(L / "lib" / "taken.txt") == "L's" &&
           text(L / "kept files" / "lib" / "taken.txt") == "the older copy's" && !fs::exists(games / ".mw3.old", ec));
    EXPECT(other ? fs::exists(games / "someone.txt", ec) && fs::exists(games / "rebuild-games.txt", ec) : !fs::exists(games, ec));
  }
  if (!check::failures) fs::remove_all(base, ec);
}

// A game's setup asked and then given up (BT-214): told to stop, and ended when it takes no notice within the time it has.
// One that heeds it ends at once, with its own words.
TEST(sdl_games_a_setup_given_up_is_ended) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/setup_given_up", bin = dir + "/game";
  std::error_code ec;
  fs::remove_all(dir, ec), fs::create_directories(dir, ec);
  for (const bool heeds : {false, true}) {
    fs::remove(dir + "/pid", ec);
    std::ofstream(bin) << "#!/bin/sh\necho $$ > '" << dir << "/pid.new'; mv '" << dir << "/pid.new' '" << dir << "/pid'\n"
                       << (heeds ? "read -r l; echo '{\"done\": true, \"ok\": false, \"cancelled\": true, \"summary\": \"Told '$l'.\"}'\n" : "exec sleep 60\n");
    fs::permissions(bin, fs::perms::owner_all);
    rekit::SetupMessage said;
    const auto t = std::chrono::steady_clock::now();
    const bool answered = sdlfe::games::kit_setup(bin, {"--describe"}, 30, [&](const rekit::SetupMessage&) { return !fs::exists(dir + "/pid"); }, &said, nullptr, 1);
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
    const pid_t pid = static_cast<pid_t>(std::atoi(text_of(dir + "/pid").c_str()));
    EXPECT(answered == heeds && said.cancelled && said.summary == (heeds ? "Told cancel." : "Stopped."));
    EXPECT(heeds ? secs < 1 : secs >= 1 && secs < 10);
    EXPECT(pid > 0 && kill(pid, 0) != 0);
  }
  // One nobody gave up, out of its time: a setup's ask, a status, a controller's recipe.
  std::ofstream(bin) << "#!/bin/sh\necho $$ >> '" << dir << "/pids'\nexec sleep 60\n";
  rekit::SetupMessage said;
  rekit::Status status;
  rekit::Controls controls;
  std::string file, why;
  EXPECT(!sdlfe::games::kit_setup(bin, {"--describe"}, 1, [](const rekit::SetupMessage&) { return true; }, &said) && said.summary == "Its setup did not answer.");
  EXPECT(!sdlfe::games::kit_status(bin, &status, {}, 1, &why) && !sdlfe::games::kit_controls(bin, &controls, &file, 1, &why));
  std::istringstream pids(text_of(dir + "/pids"));
  int asked = 0;
  for (pid_t p = 0; pids >> p; ++asked) EXPECT(kill(p, 0) != 0);
  EXPECT(asked == 3);
  fs::remove_all(dir, ec);
}

// A game's --status read whatever else it prints (2.1.1, mech1-remake-re #2): its errors share the stream, so a line
// holding a '{' before the status (here {"x": "y"}, on stdout and on stderr) or text with a '}' after it must not
// shift the object; the status is found from its own {"kit": to its matching '}'. A plain answer reads as before.
TEST(sdl_games_reads_a_status_among_other_text) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/status_slice";
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  const std::string status =
      "{\"kit\": 1, \"game\": \"btech\", \"version\": \"0.1.0\", \"files\": {\"state\": \"ready\", \"where\": \"C:\\\\Games\\\\{x}\"}, "
      "\"first_run\": {\"pending\": []}, \"needs\": []}";
  struct Case {
    const char* name;
    std::string before, after, err;  // printed before and after the status, and on stderr first
  };
  const Case cases[] = {
      {"plain", "", "", ""},
      {"before", "log: {\"x\": \"y\"}\nsome text\n", "", ""},
      {"after", "", "\ndone {\"x\": \"y\"} }\n", ""},
      {"stderr", "", "", "warning: {\"x\": \"y\"}\n"},
      {"both", "{\"x\": \"y\"}\n", "\n}\n", "{oops\n"},
  };
  for (const Case& c : cases) {
    const std::string bin = dir + "/" + c.name;
    {
      std::ofstream sh(bin);
      sh << "#!/bin/sh\n";
      if (!c.err.empty()) sh << "printf '%s' '" << c.err << "' >&2\n";
      sh << "printf '%s' '" << c.before << status << c.after << "'\nexit 0\n";
    }
    fs::permissions(bin, fs::perms::owner_all);
    rekit::Status s;
    std::string why;
    const bool ok = sdlfe::games::kit_status(bin, &s, {}, 10, &why);
    std::printf("status, %s: %s%s\n", c.name, ok ? "read" : "not read: ", why.c_str());
    EXPECT(ok && s.game == "btech" && s.version == "0.1.0" && s.state == rekit::Status::kReady && s.where == "C:\\Games\\{x}");
  }
  if (!check::failures) fs::remove_all(dir, ec);
}
#endif

#if !defined(_WIN32)
// BT-223: a copy its game's own Setup installed. It counts only when that Setup's own AppId names the very folder the
// program is in (another name of it too); its new Setup is told that folder and for whom. A stand-in Setup, run: the
// copy counts as updated only when it then says the new version; a cancel or a quit once it has started never ends it.
TEST(sdl_games_runs_a_games_own_setup_over_its_copy) {
  namespace fs = std::filesystem;
  namespace u = upgrades::update;
  using namespace sdlfe::games;
  std::error_code ec;
  const fs::path dir = fs::weakly_canonical(fs::path(MW3_TEST_TMP), ec) / "own_setup", copy = dir / "BattleTech" / "MechWarrior 3";
  fs::remove_all(dir, ec);
  fs::create_directories(copy, ec), fs::create_directories(dir / "elsewhere", ec);
  fs::create_directory_symlink(copy, dir / "same", ec);
  const std::string prog = (copy / "mw3").string();
  auto has_version = [&](const char* v) { std::ofstream(prog, std::ios::binary) << "x" << std::string("MW3-PROGRAM") + "-VERSION:v" + v << '\0'; };
  has_version("1.2.0");
  const u::Game g = u::game_at(sdlfe::kMw3At);
  const std::string own = "{8C7000EA-0732-4C93-ACD2-A39F84FC8CCD}_is1", shared = "{920C98A6-550D-41A3-839E-540B93B8F40D}_is1";
  std::map<std::string, std::vector<SetupCopy>> listed;
  const Registered look = [&](const std::string& id) { return listed[id]; };
  auto found = [&](bool system = true) { return setup_copy(g, prog, system, look); };
  EXPECT(!found());
  listed[own] = {{(dir / "elsewhere").string(), false}, {(dir / "gone").string(), true}};
  EXPECT(!found());  // its Setup's install is another folder
  listed[own] = {{copy.parent_path().string(), false}};
  EXPECT(!found());  // the folder above it
  listed.clear(), listed[shared] = {{copy.string(), true}};
  EXPECT(!found());  // another Setup's
  listed[own] = {{(dir / "elsewhere").string(), false}, {(dir / "same").string(), true}};
  const SetupCopy all = found();
  EXPECT(all && all.all_users && all.dir == (dir / "same").string() && !found(false));
  const std::vector<std::string> args = setup_args(all);
  auto with = [](const std::vector<std::string>& a, const std::string& s) { return std::find(a.begin(), a.end(), s) != a.end(); };
  EXPECT(with(args, "/ALLUSERS") && !with(args, "/CURRENTUSER") && with(args, "/DIR=" + all.dir) && with(args, "/SUPPRESSMSGBOXES"));
  listed[own] = {{copy.string(), false}};
  const SetupCopy one = found();
  EXPECT(one && !one.all_users && with(setup_args(one), "/CURRENTUSER") && with(setup_args(one), "/DIR=" + copy.string()));

  struct Case {
    const char *what, *does;  // the stand-in Setup's body; $D the scratch folder, $P the program
    const SetupCopy* copy;
    bool ok, cancelled;
    const char* words;
  };
  const std::string put = "printf 'xMW3-PROGRAM-''VERSION:v1.4.0\\0' > \"$P\"\n";
  const std::string slow = "sleep 1\n" + put + "echo done > \"$D/finished\"\n";
  const Case cases[] = {
      {"new", put.c_str(), &one, true, false, "MechWarrior 3 is updated to 1.4.0."},
      {"ended well, still old", "exit 0\n", &one, false, false, "MechWarrior 3 was not updated: its Setup did not finish. You have version 1.2.0."},
      {"failed", "exit 4\n", &one, false, false, "MechWarrior 3 was not updated: its Setup did not finish. You have version 1.2.0."},
      {"permission refused", "exit 2\n", &all, false, false,
       "MechWarrior 3 was not updated: its Setup ended before it began. If Windows asks for permission, answer Yes. You have version 1.2.0."},
      {"canceled once started", slow.c_str(), &one, false, true, "MechWarrior 3's Setup goes on by itself; look again in a moment."},
  };
  for (const Case& c : cases) {
    has_version("1.2.0");
    fs::remove(dir / "args", ec), fs::remove(dir / "finished", ec);
    UpdateFile file;
    file.path = (dir / "Mech3-Setup-v1.4.0.exe").string();
    std::ofstream(file.path) << "#!/bin/sh\nD='" << dir.string() << "'\nP='" << prog << "'\nprintf '%s\\n' \"$@\" > \"$D/args\"\n" << c.does;
    fs::permissions(file.path, fs::perms::owner_all, ec);
    std::atomic<bool> by_itself{false};
    std::string said;
    const Done d = run_setup(&file, g, "v1.4.0", prog, *c.copy, [&](double, const std::string& w) { return said = w, !(c.cancelled && by_itself); }, &by_itself);
    std::printf("own Setup, %s: %s \"%s\"; \"%s\"\n", c.what, d.ok ? "ok" : d.cancelled ? "canceled" : "not ok", d.words.c_str(), said.c_str());
    EXPECT(d.ok == c.ok && d.cancelled == c.cancelled && d.words == c.words && by_itself);
    EXPECT(said.find("MechWarrior 3's own Setup is updating it") == 0 && (said.find("Windows asks") != std::string::npos) == c.copy->all_users);
    if (c.cancelled) {
      EXPECT(file.path.empty());  // its file is left for it
      for (int k = 0; k < 100 && !fs::exists(dir / "finished", ec); ++k) SDL_Delay(50);
      EXPECT(fs::exists(dir / "finished", ec) && identify(prog, g, false) == "v1.4.0");  // it went on to its end
    }
    std::ifstream f(dir / "args");
    const std::string got((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    EXPECT(got.find("\n/DIR=" + c.copy->dir + "\n") != std::string::npos);
  }
  if (!check::failures) fs::remove_all(dir, ec);
}

// A linked copy updated by the game itself (re-kit's --update, G3, 2026-11-28): the launcher passes the tag and
// follows the lines (a log line among them passed over); done in place, refused (the game's words), cancelled (a
// "cancel" line on its stdin); handed over: the helper's script waited for, never the program started meanwhile,
// then its --status once (the tag's version, or update_failed's words); a script whose folder is gone counts as
// finished at once; one still there at the limit says the update did not finish; a line without a helper (an older
// game) has its --status asked every 2 s.
TEST(sdl_games_asks_a_linked_copy_to_update_itself) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/ask_update", bin = dir + "/demo";
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  {
    std::ofstream sh(bin);
    sh << "#!/bin/sh\nD='" << dir << "'\n"
       << "if [ \"$1\" = --status ]; then\n"
          "  echo started >> \"$D/statuses\"; [ -f \"$D/helper.cmd\" ] && echo 'during the hand-over' >> \"$D/statuses\"\n"
          "  v=$(cat \"$D/ver\"); f=$(cat \"$D/failed\" 2>/dev/null)\n"
          "  printf '{\"kit\": 1, \"game\": \"demo\", \"version\": \"%s\", \"files\": {\"state\": \"ready\", \"where\": \"/x\"}, "
          "\"first_run\": {\"pending\": []}, \"needs\": [], \"update\": 1%s}\\n' \"$v\" \"${f:+, \\\"update_failed\\\": \\\"$f\\\"}\"\n"
          "  exit 0\nfi\n"
          "printf '%s\\n' \"$@\" > \"$D/args\"\n"
          "echo 'rekit: update: a log line on stdout'\n"
          "printf '{\"done\": false, \"step\": \"download\", \"fraction\": 0.500000, \"got\": 10, \"words\": \"Downloading the update\"}\\n'\n"
          "H=\"$D/helper.cmd\"\n"
          "case $(cat \"$D/mode\") in\n"
          "  inplace) echo 1.4.0 > \"$D/ver\"; printf '{\"done\": true, \"ok\": true, \"version\": \"1.4.0\"}\\n';;\n"
          "  refused) printf '{\"done\": true, \"ok\": false, \"why\": \"This copy is up to date: there is no newer version to install.\"}\\n'; exit 2;;\n"
          "  cancel) read line; [ \"$line\" = cancel ] && printf '{\"done\": true, \"ok\": false, \"cancelled\": true}\\n'; exit 1;;\n"
          "  helper) : > \"$H\"; ( sleep 2; echo 1.4.0 > \"$D/ver\"; rm -f \"$H\" ) >/dev/null 2>&1 &\n"
          "          printf '{\"done\": true, \"ok\": true, \"pending\": \"folder\", \"helper\": \"%s\"}\\n' \"$H\";;\n"
          "  failed) : > \"$H\"; ( sleep 2; echo 'The update did not finish: the old copy could not be replaced.' > \"$D/failed\"; rm -f \"$H\" ) >/dev/null 2>&1 &\n"
          "          printf '{\"done\": true, \"ok\": true, \"pending\": \"setup\", \"helper\": \"%s\"}\\n' \"$H\";;\n"
          "  gone) echo 1.4.0 > \"$D/ver\"; printf '{\"done\": true, \"ok\": true, \"pending\": \"setup\", \"helper\": \"%s\"}\\n' \"$D/no folder/rekit-update.cmd\";;\n"
          "  stuck) : > \"$H\"; printf '{\"done\": true, \"ok\": true, \"pending\": \"setup\", \"helper\": \"%s\"}\\n' \"$H\";;\n"
          "  poll) ( sleep 1; echo 1.4.0 > \"$D/ver\" ) >/dev/null 2>&1 & printf '{\"done\": true, \"ok\": true, \"pending\": \"setup\"}\\n';;\n"
          "esac\nexit 0\n";
  }
  fs::permissions(bin, fs::perms::owner_all);
  auto put = [&](const char* name, const std::string& text) { std::ofstream(dir + "/" + name) << text << "\n"; };
  auto read = [&](const char* name) {
    std::ifstream f(dir + "/" + name);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  };
  struct Case {
    const char* mode;
    bool ok, cancelled;
    const char* words;
    double at_least;  // seconds
    int wait;         // ask_update's limit: only "stuck" may reach it (a loaded machine is slow to start a script)
  };
  const Case cases[] = {
      {"inplace", true, false, "MechWarrior 3 is updated to 1.4.0.", 0, 120},
      {"refused", false, false, "This copy is up to date: there is no newer version to install.", 0, 120},
      {"cancel", false, true, "Canceled.", 0, 120},
      {"helper", true, false, "MechWarrior 3 is updated to 1.4.0.", 1.5, 120},
      {"failed", false, false, "The update did not finish: the old copy could not be replaced.", 1.5, 120},
      {"gone", true, false, "MechWarrior 3 is updated to 1.4.0.", 0, 120},
      {"stuck", false, false, "The update did not finish.", 3, 3},
      {"poll", true, false, "MechWarrior 3 is updated to 1.4.0.", 1, 120},
  };
  for (const Case& c : cases) {
    put("mode", c.mode), put("ver", "1.2.0");
    fs::remove(dir + "/failed", ec), fs::remove(dir + "/helper.cmd", ec), fs::remove(dir + "/statuses", ec);
    std::string last;
    int steps = 0;
    const auto t0 = std::chrono::steady_clock::now();
    const sdlfe::games::Done d = sdlfe::games::ask_update(bin, upgrades::update::game_at(sdlfe::kMw3At), "v1.4.0", {"--write-dir", "/wd"},
                                                         [&](double, const std::string& w) {
                                                           last = w, ++steps;
                                                           return std::string(c.mode) != "cancel";
                                                         },
                                                         c.wait);
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const std::string statuses = read("statuses");
    std::printf("ask_update, %s: %s \"%s\" in %.1f s; last step \"%s\"; --status asked %d times%s\n", c.mode, d.ok ? "ok" : d.cancelled ? "cancelled" : "not ok",
                d.words.c_str(), secs, last.c_str(), static_cast<int>(std::count(statuses.begin(), statuses.end(), '\n')),
                statuses.find("during") != std::string::npos ? ", during the hand-over" : "");
    EXPECT(d.ok == c.ok && d.cancelled == c.cancelled && d.words == c.words && secs >= c.at_least);
    EXPECT(c.wait == 3 || secs < c.wait);  // never the whole limit
    EXPECT(read("args") == "--update\n--to\nv1.4.0\n--write-dir\n/wd\n" && steps >= 1);
    EXPECT(!d.ok || d.program == bin);
    EXPECT(statuses.find("during") == std::string::npos);  // the program is never started while its helper runs
  }
  if (!check::failures) fs::remove_all(dir, ec);
}
#endif

#if !defined(_WIN32)
// BT-99: a game asked to remove itself (sdlfe::games::ask_uninstall): done at once, refused, an answer of done with
// the program still there, and a helper's hand-over (Windows) waited out, or not finished in time.
TEST(sdl_games_asks_a_game_to_uninstall_itself) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/ask_uninstall", bin = dir + "/demo";
  struct Case {
    const char* mode;
    bool ok;
    const char* words;
    double at_least, at_most;
  };
  for (const Case& c : {Case{"gone", true, "MechWarrior 3 was uninstalled.", 0, 2}, Case{"refused", false, "It is running: close it first.", 0, 2},
                        Case{"stays", false, "The game was not removed.", 0, 2}, Case{"helper", true, "MechWarrior 3 was uninstalled.", 1, 5},
                        Case{"stuck", false, "The game was not removed.", 2.5, 6}}) {
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    {
      std::ofstream sh(bin);
      sh << "#!/bin/sh\nD='" << dir << "'\nprintf '%s\\n' \"$@\" > \"$D/args\"\nH=\"$D/helper.cmd\"\n"
         << "echo '{\"done\": false, \"step\": \"remove\", \"words\": \"Removing the game\"}'\ncase " << c.mode << " in\n"
         << "  gone) rm -f \"$0\"; echo '{\"done\": true, \"ok\": true}';;\n"
            "  refused) echo '{\"done\": true, \"ok\": false, \"why\": \"It is running: close it first.\"}'; exit 2;;\n"
            "  stays) echo '{\"done\": true, \"ok\": true}';;\n"
            "  helper) : > \"$H\"; ( sleep 1; rm -f \"$0\" \"$H\" ) >/dev/null 2>&1 & printf '{\"done\": true, \"ok\": true, \"pending\": \"folder\", \"helper\": \"%s\"}\\n' \"$H\";;\n"
            "  stuck) : > \"$H\"; printf '{\"done\": true, \"ok\": true, \"pending\": \"setup\", \"helper\": \"%s\"}\\n' \"$H\";;\n"
            "esac\nexit 0\n";
    }
    fs::permissions(bin, fs::perms::owner_all);
    int steps = 0;
    const auto t0 = std::chrono::steady_clock::now();
    const sdlfe::games::Done d = sdlfe::games::ask_uninstall(bin, upgrades::update::game_at(sdlfe::kMw3At), {"--write-dir", "/wd"},
                                                            [&](double, const std::string&) { return ++steps, true; }, 3);
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::ifstream af(dir + "/args");
    const std::string args((std::istreambuf_iterator<char>(af)), std::istreambuf_iterator<char>());
    std::printf("ask_uninstall, %s: %s \"%s\" in %.1f s\n", c.mode, d.ok ? "ok" : "not ok", d.words.c_str(), secs);
    EXPECT(d.ok == c.ok && d.words == c.words && secs >= c.at_least && secs <= c.at_most && steps >= 1);
    EXPECT(args == "--uninstall\n--write-dir\n/wd\n");
  }
  if (!check::failures) fs::remove_all(dir, ec);
}
#endif

#if !defined(_WIN32)
// The card's UPDATE on a linked copy (G3): one whose status says it serves --update is asked to update itself (the
// tag passed, nothing downloaded or installed by the launcher, no count of its own), then read again at its new
// version; one whose status does not is updated as before, the release into the launcher's folder. BT-151: the game
// is given the launcher's checked download (--from), removed afterwards; "badsum": the download fails its check, so the
// game is asked without one (it downloads the release itself).
TEST(sdl_program_launcher_asks_a_linked_copy_to_update_itself) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string base = std::string(MW3_TEST_TMP) + "/launcher_asks_update";
  fs::remove_all(base, ec);
  for (const int pass : {0, 1, 2}) {
    const bool serves = pass != 1, badsum = pass == 2;
    const std::string dir = base + (badsum ? "/badsum" : serves ? "/serves" : "/older");
    for (const char* d : {"/api", "/games", "/wd", "/tmp", "/rel", "/linked"}) fs::create_directories(dir + d, ec);
    for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
      std::ofstream(dir + "/api/" + repo + ".json") << "[]";
    std::ofstream(dir + "/ver") << "0.1.0";
    const std::string bin = dir + "/linked/btech";
    {
      std::ofstream sh(bin);
      sh << "#!/bin/sh\nR='" << dir << "'\necho \"$*\" >> \"$R/asked\"\ncase \"$1\" in\n"
         << "--status) echo '{\"kit\": 1, \"game\": \"btech\", \"version\": \"'$(cat \"$R/ver\")'\", \"files\": {\"state\": \"ready\", \"where\": \"'\"$R\"'\"}, "
            "\"first_run\": {\"pending\": []}, \"needs\": [], \"setup\": 1" << (serves ? ", \"update\": 1" : "") << "}';;\n"
         << "--update) " << kFromThere << "echo 0.2.0 > \"$R/ver\"; echo '{\"done\": false, \"step\": \"download\", \"fraction\": 0.500000, \"words\": \"Downloading the update\"}'\n"
            "  echo '{\"done\": true, \"ok\": true, \"version\": \"0.2.0\"}';;\n"
         << "*) : > \"$R/played\";;\nesac\nexit 0\n";
    }
    fs::permissions(bin, fs::perms::owner_all);
    std::ofstream(dir + "/wd/mw3.cfg") << "link_btech=" << bin << "\n";
    const std::string pkg = dir + "/rel/BT-btech-v0.2.0-test.zip", body = "not unpacked by this test";
    std::ofstream(pkg, std::ios::binary) << body;
    std::ofstream(dir + "/rel/SHA256SUMS") << (badsum ? std::string(64, '0') : rekit::sha256_hex(reinterpret_cast<const uint8_t*>(body.data()), body.size()))
                                           << "  BT-btech-v0.2.0-test.zip\n";
    std::ofstream(dir + "/api/battletech-re.json")
        << "[{\"tag_name\": \"btech-v0.2.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"BT-btech-v0.2.0-test.zip\", "
           "\"size\": " << body.size() << ", \"browser_download_url\": \"file://" << pkg << "\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, "
           "\"browser_download_url\": \"file://" << dir << "/rel/SHA256SUMS\"}]}]";
    std::ofstream(dir + "/catalog.json")
        << "{\"catalog\": 1, \"revision\": 4, \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btech\", "
           "\"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"BattleTech Rebuild\", \"title\": \"BATTLETECH\", \"heading\": "
           "\"BATTLETECH\", \"button\": \"BATTLETECH\", \"description\": \"A line.\", \"repo\": \"battletech-re\", \"tag_prefix\": \"btech-v\", "
           "\"program\": \"btech\", \"assets\": {\"windows\": \"BT-{tag}-test.zip\", \"mac\": \"BT-{tag}-test.zip\", \"linux\": \"BT-{tag}-test.zip\"}, "
           "\"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}]}";
    const std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
        {"MW3_LAUNCHER_FRAMES", "600"}, {"MW3_LAUNCHER_GAME_INSTALL", "btech"}, {"MW3_NO_IMPORT", "1"}, {"TMPDIR", dir + "/tmp"}, {"MW3_PM_BIN", ""},
        {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/launcher.log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    std::ifstream lf(dir + "/launcher.log");
    const std::string log((std::istreambuf_iterator<char>(lf)), std::istreambuf_iterator<char>());
    std::ifstream af(dir + "/asked");
    const std::string asked((std::istreambuf_iterator<char>(af)), std::istreambuf_iterator<char>());
    std::printf("asks update, %s:\n", badsum ? "the launcher's download fails its check" : serves ? "serves --update" : "an older game");
    for (const char* what : {"games: btech", "updates itself", "updated itself", "is updated to", "count"})
      for (size_t a = 0; (a = log.find(what, a)) != std::string::npos; ++a) std::printf("    %s\n", log.substr(a, log.find('\n', a) - a).c_str());
    if (serves) {
      EXPECT(has(asked, "--update --to btech-v0.2.0") && has(log, "btech: the linked copy updates itself (its status serves --update)"));
      EXPECT(has(log, ("games: btech: linked 0.2.0 at " + bin).c_str()) || has(log, ("games: btech: linked btech-v0.2.0 at " + bin).c_str()));
      EXPECT(!has(log, "games: btech now ") && !fs::exists(dir + "/games/BattleTech Rebuild", ec));  // nothing installed by the launcher
      EXPECT(!has(log, "kind=update"));  // the game counts it, not the launcher
      if (badsum) EXPECT(!has(asked, "--from") && has(log, "btech btech-v0.2.0: no download of the launcher's, the game downloads it"));
      else EXPECT(has(asked, ("--from " + dir + "/tmp/").c_str()) && has(asked, "BT-btech-v0.2.0-test.zip") && has(asked, "from-there"));
      EXPECT(none_left(dir + "/tmp", "BT-btech-v0.2.0-test.zip"));
    } else {
      EXPECT(!has(asked, "--update") && !has(log, "updates itself"));
    }
  }
  if (!check::failures) fs::remove_all(base, ec);
}
#endif

#include "frontend/sdl/launcher_folder.h"
#include "frontend/sdl/launcher_pins.h"
// BT-135: the test main's guard (tests/main.cpp, docs/testing.md, Real folders): SDL's pref path, the taskbar pins and
// the Setup AppId point into the run's folder, for this program and for a launcher it starts.
TEST(launcher_tests_keep_the_real_places_away) {
  namespace fs = std::filesystem;
  const std::string root = fs::path(MW3_TEST_TMP).lexically_normal().generic_string();
  const auto inside = [&](const std::string& p) { return !p.empty() && fs::u8path(p).lexically_normal().generic_string().rfind(root, 0) == 0; };
  const char* pins = std::getenv("MW3_PINS_DIR");
  const char* id = std::getenv("MW3_LAUNCHER_APP_ID");
  const char* pref = std::getenv("MW3_PREF_ROOT");
  const std::string usual = sdlfe::own::usual_folder(), pm = sdlfe::own::usual_folder("Pirate's Moon");
  std::printf("  pins %s, app id %s, pref %s\n  usual %s\n  pm %s\n", pins ? pins : "-", id ? id : "-", pref ? pref : "-", usual.c_str(), pm.c_str());
  EXPECT(pins && inside(pins) && pref && inside(pref) && id && std::string(id).find("B135") != std::string::npos);
  EXPECT(inside(usual) && inside(pm) && fs::path(usual).filename() == "MechWarrior 3");
#if defined(_WIN32)
  EXPECT(inside(sdlfe::pins::start_dir()));
#endif
}

#if !defined(_WIN32)
// BT-99: the card's UPDATE on the launcher's own copy of a game whose status says "update": 2 asks the game (it
// rewrites the launcher's record and counts the update itself: the launcher counts nothing); at "update": 1 the
// launcher's own install, as before; a linked copy at 2 is asked as at 1; a game that refuses is not then updated
// by the launcher (no fallback: its words shown).
TEST(sdl_program_launcher_asks_its_own_copy_to_update_itself) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string base = std::string(MW3_TEST_TMP) + "/launcher_asks_own_update";
  fs::remove_all(base, ec);
  struct Case {
    const char* name;
    bool own;
    int update;
    bool refuses, asked;
  };
  for (const Case& c : {Case{"own2", true, 2, false, true}, Case{"own1", true, 1, false, false}, Case{"linked2", false, 2, false, true},
                        Case{"refuses", true, 2, true, true}}) {
    const std::string dir = base + "/" + c.name;
    for (const char* d : {"/api", "/games/btech", "/wd", "/tmp", "/rel", "/linked"}) fs::create_directories(dir + d, ec);
    for (const char* repo : {"mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re"})
      std::ofstream(dir + "/api/" + repo + ".json") << "[]";
    std::ofstream(dir + "/ver") << "0.1.0";
    const std::string bin = c.own ? dir + "/games/btech/btech" : dir + "/linked/btech";
    {
      std::ofstream sh(bin);
      sh << "#!/bin/sh\nR='" << dir << "'\necho \"$*\" >> \"$R/asked\"\ncase \"$1\" in\n"
         << "--status) echo '{\"kit\": 1, \"game\": \"btech\", \"version\": \"'$(cat \"$R/ver\")'\", \"files\": {\"state\": \"ready\", \"where\": \"'\"$R\"'\"}, "
            "\"first_run\": {\"pending\": []}, \"needs\": [], \"setup\": 1, \"update\": " << c.update << "}';;\n"
         << (c.refuses ? "--update) echo '{\"done\": true, \"ok\": false, \"why\": \"The game said no.\"}'; exit 2;;\n"
                       : std::string("--update) ") + kFromThere + "echo 0.2.0 > \"$R/ver\"; [ -f \"$R/games/btech/rebuild-game.txt\" ] && printf 'game=btech\\ntag=btech-v0.2.0\\nfile=f\\nsha256=s\\nfrom=github\\n' > \"$R/games/btech/rebuild-game.txt\"\n"
                         "  echo '{\"done\": true, \"ok\": true, \"version\": \"0.2.0\"}';;\n")
         << "*) : > \"$R/played\";;\nesac\nexit 0\n";
    }
    fs::permissions(bin, fs::perms::owner_all);
    if (c.own) std::ofstream(dir + "/games/btech/rebuild-game.txt") << "game=btech\ntag=btech-v0.1.0\nfile=x\nsha256=x\nfrom=github\n";
    else std::ofstream(dir + "/wd/mw3.cfg") << "link_btech=" << bin << "\n";
    const std::string pkg = dir + "/rel/BT-btech-v0.2.0-test.zip", body = "not unpacked by this test";
    std::ofstream(pkg, std::ios::binary) << body;
    std::ofstream(dir + "/rel/SHA256SUMS") << rekit::sha256_hex(reinterpret_cast<const uint8_t*>(body.data()), body.size()) << "  BT-btech-v0.2.0-test.zip\n";
    std::ofstream(dir + "/api/battletech-re.json")
        << "[{\"tag_name\": \"btech-v0.2.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"BT-btech-v0.2.0-test.zip\", "
           "\"size\": " << body.size() << ", \"browser_download_url\": \"file://" << pkg << "\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, "
           "\"browser_download_url\": \"file://" << dir << "/rel/SHA256SUMS\"}]}]";
    std::ofstream(dir + "/catalog.json")
        << "{\"catalog\": 1, \"revision\": 4, \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btech\", "
           "\"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"BattleTech Rebuild\", \"title\": \"BATTLETECH\", \"heading\": "
           "\"BATTLETECH\", \"button\": \"BATTLETECH\", \"description\": \"A line.\", \"repo\": \"battletech-re\", \"tag_prefix\": \"btech-v\", "
           "\"program\": \"btech\", \"assets\": {\"windows\": \"BT-{tag}-test.zip\", \"mac\": \"BT-{tag}-test.zip\", \"linux\": \"BT-{tag}-test.zip\"}, "
           "\"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\", \"counts\": \"file://" << dir << "/counts\"}]}";
    const std::vector<std::pair<std::string, std::string>> env{
        {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
        {"MW3_LAUNCHER_FRAMES", "600"}, {"MW3_LAUNCHER_GAME_INSTALL", "btech"}, {"MW3_NO_IMPORT", "1"}, {"TMPDIR", dir + "/tmp"}, {"MW3_PM_BIN", ""},
        {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound", "--hidden"}, dir + "/launcher.log");
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    std::ifstream lf(dir + "/launcher.log");
    const std::string log((std::istreambuf_iterator<char>(lf)), std::istreambuf_iterator<char>());
    std::ifstream af(dir + "/asked");
    const std::string asked((std::istreambuf_iterator<char>(af)), std::istreambuf_iterator<char>());
    std::printf("asks its own copy, %s:\n", c.name);
    for (const char* what : {"games: btech", "updates itself", "--update --to", "counts: ", "said no"})
      for (size_t a = 0; (a = log.find(what, a)) != std::string::npos; ++a) std::printf("    %s\n", log.substr(a, log.find('\n', a) - a).c_str());
    EXPECT(has(asked, "--update --to btech-v0.2.0") == c.asked);
    if (c.asked) {
      EXPECT(has(log, c.own ? "btech: the launcher's copy updates itself (its status serves --update)" : "btech: the linked copy updates itself (its status serves --update)"));
      EXPECT(!has(log, "counts: update btech") && !has(log, "games: btech now "));  // the game counts it; nothing installed by the launcher
      EXPECT(asked.find("--update") == asked.rfind("--update"));  // asked once, no retry
      EXPECT(has(asked, ("--from " + dir + "/tmp/").c_str()) && none_left(dir + "/tmp", "BT-btech-v0.2.0-test.zip"));  // BT-151
      if (!c.refuses) EXPECT(has(asked, "from-there"));
      if (c.own && !c.refuses) EXPECT(has(log, "games: btech: installed btech-v0.2.0 (github) at "));  // the record the game rewrote, read again
    }
    if (c.refuses) EXPECT(has(log, "The game said no.") && std::string(std::istreambuf_iterator<char>(std::ifstream(dir + "/ver").rdbuf()), {}) == "0.1.0");
    if (!c.asked) EXPECT(!has(log, "updates itself"));
  }
  if (!check::failures) fs::remove_all(base, ec);
}
#endif

// A picked folder for every game of the catalog, its seventh too (2026-11-28: a fixed table of six was read past its
// end for Revenge Rebuild): an empty one is the game's, one marked for it is the game's, any other gets the game's
// own folder inside it, named as the kit's family folder names it (its catalog "folder", "Pirate's Moon" with its ', or
// its catalog name). BT-204: a name Windows can hold as a folder, for every game of the shipped list too, whichever
// system the check runs on.
TEST(sdl_games_names_every_games_folder) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const auto windows_folder = [](const std::string& n) {
    return !n.empty() && n.find_first_of("<>:\"/\\|?*") == std::string::npos && n.back() != '.' && n.back() != ' ' &&
           std::none_of(n.begin(), n.end(), [](unsigned char c) { return c < 32; });
  };
  {
    upgrades::update::Catalog c;
    std::string why, names;
    EXPECT(upgrades::update::parse_catalog(upgrades::update::shipped_catalog_text(), &c, &why) && c.games.size() >= 8);
    for (const upgrades::update::CatalogGame& g : c.games) {
      const std::string n = g.folder.empty() ? g.name : g.folder;  // a name no folder can have needs its "folder"
      names += (names.empty() ? "" : ", ") + g.key + "=" + n;
      if (!windows_folder(n)) std::printf("  shipped: %s: \"%s\" is no folder's name on Windows: give the game a \"folder\"\n", g.key.c_str(), n.c_str());
      EXPECT(windows_folder(n));
      if (g.key == "pm") EXPECT(n == "Pirate's Moon");  // its own Setup's and dmg's folder
    }
    std::printf("shipped: %s\n", names.c_str());
  }
  // Without a "folder", what Windows refuses is replaced, the same on every system.
  EXPECT(sdlfe::games::folder_safe("MechWarrior 3: Pirate's Moon") == "MechWarrior 3 - Pirate's Moon");
  EXPECT(sdlfe::games::folder_safe("A/B\\C*?\"<>|\t. .") == "A-B-C-------" && sdlfe::games::folder_safe("Revenge Rebuild") == "Revenge Rebuild");
  EXPECT(sdlfe::games::folder_safe(" . ").empty());
  const fs::path dir = fs::path(MW3_TEST_TMP) / "game_folder_names";
  fs::remove_all(dir, ec);
  fs::create_directories(dir / "empty", ec);
  std::ofstream(dir / "theirs.txt") << "someone's";
  std::string all;
  for (int i = 0; i < upgrades::update::game_count(); ++i) {
    const upgrades::update::Game g = upgrades::update::game_at(i);
    const std::string name = sdlfe::games::game_folder_name(g), key = upgrades::update::game_info(g).key;
    all += (all.empty() ? "" : ", ") + key + "=" + name;
    EXPECT(windows_folder(name) && name == (key == "pm" ? "Pirate's Moon" : upgrades::update::game_info(g).name));
    EXPECT(sdlfe::games::game_folder_in(dir.string(), g) == (dir / name).string());
    EXPECT(sdlfe::games::game_folder_in((dir / "empty").string(), g) == (dir / "empty").string());
    const fs::path marked = dir / ("marked-" + key);
    std::ofstream((fs::create_directories(marked, ec), marked / rekit::kGameFolderMark), std::ios::binary) << "game=" << key << "\n";
    EXPECT(sdlfe::games::game_folder_in(marked.string(), g) == marked.string());
  }
  std::printf("%d games: %s\n", upgrades::update::game_count(), all.c_str());
  EXPECT(all.find("pm=Pirate's Moon") != std::string::npos);
#if !defined(_WIN32)
  // A fetched catalog's seventh game (the repo's own catalog, Revenge Rebuild in it), in a child: a catalog put in use
  // is never taken back, so this process's later tests keep the built-in six.
  std::ifstream in(std::string(MW3_ASSETS_FOR_TESTS) + "/../catalog/games.json", std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  std::fflush(stdout);
  const pid_t kid = fork();
  if (kid == 0) {
    upgrades::update::Catalog c;
    std::string why;
    int code = upgrades::update::parse_catalog(text, &c, &why) && upgrades::update::replace_catalog(c) ? 0 : 2;
    upgrades::update::Game chr{};
    if (!code) code = upgrades::update::game_of_key("chr", &chr) ? 0 : 3;
    if (!code) {
      std::printf("  child: %d games; chr's folder: %s\n", upgrades::update::game_count(), sdlfe::games::game_folder_in(dir.string(), chr).c_str());
      code = static_cast<int>(chr) >= 6 && sdlfe::games::game_folder_name(chr) == "Revenge Rebuild" &&
                     sdlfe::games::game_folder_in(dir.string(), chr) == (dir / "Revenge Rebuild").string() ? 0 : 4;
    }
    std::fflush(stdout);
    _exit(code);
  }
  int status = -1;
  EXPECT(kid > 0 && waitpid(kid, &status, 0) == kid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
#endif
  if (!check::failures) fs::remove_all(dir, ec);
}

// A game renamed in the catalog (BT-204; "Pirate's Moon" became "MechWarrior 3: Pirate's Moon" in 2.5.0): its copy is
// found by the mark in its folder, whatever the folder's name, and updated there; of two the newer one; neither touched.
TEST(sdl_games_finds_a_renamed_games_copy) {
  namespace fs = std::filesystem;
  namespace u = upgrades::update;
  std::error_code ec;
  const fs::path dir = fs::path(MW3_TEST_TMP) / "game_renamed";
  fs::remove_all(dir, ec);
  const u::Game pm = u::game_at(sdlfe::kPmAt), mw3 = u::game_at(sdlfe::kMw3At);
#if defined(_WIN32)
  const char* const program = "mw3pm.exe";
  const std::string renamed = "MechWarrior 3 - Pirate's Moon";  // a colon can't be in a folder's name there
#else
  const char* const program = "mw3pm";
  const std::string renamed = "MechWarrior 3: Pirate's Moon";
#endif
  const auto put = [&](const fs::path& L, const std::string& tag, const std::string& key = "pm") {
    fs::create_directories(L, ec);
    std::ofstream(L / rekit::kGameFolderMark, std::ios::binary) << "# x\ngame=" << key << "\n";  // as the launcher writes it
    if (tag.empty()) return;
    std::ofstream(L / u::kInstalledName, std::ios::binary) << "# x\ngame=" << key << "\ntag=" << tag << "\nfile=x\nsha256=x\nfrom=github\n";
    std::ofstream(L / program) << "x";
  };
  const auto place = [&](const fs::path& root) { return fs::path(sdlfe::games::place_in(root.string(), pm)).filename().string(); };
  const auto is = [&](const char* what, const std::string& got, const std::string& want) {
    std::printf("%s: %s\n", what, got.c_str());
    EXPECT(got == want);
  };
  is("nothing there", place(dir / "none"), "Pirate's Moon");
  put(dir / "a" / "Pirate's Moon", "pm-v1.3.4"), put(dir / "a" / "MechWarrior 3", "v1.8.3", "mw3");
  is("2.3.0 to 2.4.3's folder", place(dir / "a"), "Pirate's Moon");
  put(dir / "b" / renamed, "pm-v1.9.0"), fs::create_directories(dir / "b" / "someone's", ec);
  is("2.5.0's folder", place(dir / "b"), renamed);
  EXPECT(sdlfe::games::installed((dir / "b" / renamed).string(), pm, nullptr, nullptr));
  put(dir / "c" / "Pirate's Moon", "pm-v1.3.4"), put(dir / "c" / renamed, "pm-v1.10.0");
  is("both, the renamed newer", place(dir / "c"), renamed);
  put(dir / "d" / "Pirate's Moon", "pm-v1.9.0"), put(dir / "d" / renamed, "pm-v1.9.0"), put(dir / "d" / "A copy", "pm-v1.9.0");
  is("the same version in each", place(dir / "d"), "Pirate's Moon");
  for (const fs::path& L : {dir / "c" / "Pirate's Moon", dir / "c" / renamed, dir / "d" / "Pirate's Moon", dir / "d" / renamed})
    EXPECT(fs::exists(L / program) && fs::exists(L / u::kInstalledName));
  put(dir / "e" / renamed, "");
  std::ofstream((fs::create_directories(dir / "e" / renamed / "install", ec), dir / "e" / renamed / "install" / "Mech3.exe")) << "x";
  is("no copy, the player's game files", place(dir / "e"), renamed);
  put(dir / "f" / renamed, "pm-v1.9.0", "mw3");
  is("another game's mark", place(dir / "f"), "Pirate's Moon");
  put(dir / "g" / renamed, "");
  std::ofstream(dir / "g" / renamed / program) << "x";  // a Setup's copy: linked, never written into
  is("a copy the launcher did not install", place(dir / "g"), "Pirate's Moon");
  // A picked folder that holds one the same; the record beside the family's folders by its line, not its folder's name.
  EXPECT(sdlfe::games::game_folder_in((dir / "b").string(), pm) == (dir / "b" / renamed).string());
  EXPECT(sdlfe::games::game_folder_in((dir / "b").string(), mw3) == (dir / "b" / "MechWarrior 3").string());
  fs::create_directories(dir / "user" / "An old name", ec), fs::create_directories(dir / "user" / "Other", ec);
  std::ofstream(dir / "user" / "An old name" / sdlfe::games::kProgramRecord, std::ios::binary) << "game=pm\r\nprogram=/x/mw3pm\r\n";
  std::ofstream(dir / "user" / "Other" / sdlfe::games::kProgramRecord, std::ios::binary) << "game=pmx\nprogram=/x/y\n";
  const std::vector<std::string> kept = sdlfe::games::folders_with((dir / "user").string(), sdlfe::games::kProgramRecord, pm);
  EXPECT(kept.size() == 1 && kept[0] == (dir / "user" / "An old name").string());
  if (!check::failures) fs::remove_all(dir, ec);
}

// The mark a game's Windows Setup writes ends its lines with a carriage return too: its folder is the game's all the
// same, to the launcher and to the kit (BT-204; "another game's folder" before). Another game's stays another's.
TEST(sdl_games_takes_the_folder_a_setup_marked) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path root = fs::path(MW3_TEST_TMP) / "setup_marked", L = root / "Pirate's Moon", theirs = root / "MechWarrior 3";
  fs::remove_all(root, ec);
  const upgrades::update::Game pm = upgrades::update::game_at(sdlfe::kPmAt), mw3 = upgrades::update::game_at(sdlfe::kMw3At);
  for (const auto& [dir, key] : {std::pair<fs::path, const char*>{L, "pm"}, {theirs, "mw3"}}) {
    fs::create_directories(dir / "install", ec);
    std::ofstream(dir / "install" / "mine.txt") << "x";  // left after an uninstall
    std::ofstream(dir / rekit::kGameFolderMark, std::ios::binary) << "# A game's folder\r\ngame=" << key << "\r\n";
  }
  std::string why, error;
  const bool can = sdlfe::games::can_place(L.string(), pm, &why), claimed = sdlfe::games::claim_game_folder(L.string(), pm, &error);
  std::printf("can_place %d (%s), claim %d (%s), in %s\n", can, why.c_str(), claimed, error.c_str(), sdlfe::games::place_in(root.string(), pm).c_str());
  EXPECT(can && claimed && sdlfe::games::game_folder_in(L.string(), pm) == L.string());
  EXPECT(sdlfe::games::folders_with(root.string(), rekit::kGameFolderMark, pm) == std::vector<std::string>{L.string()});
  EXPECT(rekit::claim_game_folder(L.string(), "pm", &error) && rekit::game_folder_in(L.string(), "pm", "Pirate's Moon") == L.string());
  EXPECT(!sdlfe::games::can_place(theirs.string(), pm, &why) && !sdlfe::games::claim_game_folder(theirs.string(), pm, &error));
  EXPECT(sdlfe::games::can_place(theirs.string(), mw3, &why) && !rekit::claim_game_folder(theirs.string(), "pm", &error));
  EXPECT(rekit::mark_names("game=pm", "pm") && !rekit::mark_names("game=pmx\r\n#game=pm\n", "pm") && !rekit::mark_names("", "pm"));
  if (!check::failures) fs::remove_all(root, ec);
}

#if !defined(_WIN32)
// The same through the launcher itself: an earlier name's copy is used, and a game's record is read from a user folder
// of an earlier name (every game but the family's first two, whose user folders have fixed names).
TEST(sdl_program_launcher_finds_a_renamed_game) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path dir = fs::path(MW3_TEST_TMP) / "launcher_renamed", L = dir / "games" / "MechWarrior 3: Pirate's Moon", U = dir / "usual";
  fs::remove_all(dir, ec);
  for (const fs::path& p : {L, dir / "wd", dir / "pmwd", dir / "bin", U / "MechWarrior 3", U / "An old name"}) fs::create_directories(p, ec);
  const auto program = [&](const fs::path& at, const char* id, const char* version) {
    std::ofstream(at) << "#!/bin/sh\necho '{\"kit\": 1, \"game\": \"" << id << "\", \"version\": \"" << version
                      << "\", \"files\": {\"state\": \"missing\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'\nexit 0\n"
                      << "MW3-PROGRAM" << "-VERSION:" << version << '\0' << "\n";
    fs::permissions(at, fs::perms::owner_all);
  };
  std::ofstream(L / rekit::kGameFolderMark) << "game=pm\n";
  std::ofstream(L / upgrades::update::kInstalledName) << "# x\ngame=pm\ntag=pm-v1.9.0\nfile=x\nsha256=x\nfrom=github\n";
  program(L / "mw3pm", "mech3-pm", "pm-v1.9.0"), program(dir / "bin" / "chi", "inception", "chi-v1.0.0");
  std::ofstream(U / "An old name" / sdlfe::games::kProgramRecord) << "game=chi\nprogram=" << (dir / "bin" / "chi").string() << "\nversion=chi-v1.0.0\n";
  const std::pair<const char*, std::string> env[] = {{"MW3_GAMES_DIR", (dir / "games").string()}, {"MW3_USUAL_FOLDER", (U / "MechWarrior 3").string()},
                                                     {"MW3_PM_WRITE_DIR", (dir / "pmwd").string()}, {"MW3_LAUNCHER_FRAMES", "20"}};
  for (const auto& [n, v] : env) setenv(n, v.c_str(), 1);
  const pid_t pid = spawn_launcher({"--hidden", "--write-dir", (dir / "wd").string()}, (dir / "log").string());
  for (const auto& [n, v] : env) unsetenv(n);
  int status = 0;
  EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
  std::ifstream f(dir / "log");
  const std::string log((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  for (const char* key : {"games: pm: ", "games: chi: "})
    if (const size_t at = log.find(key); at != std::string::npos) std::printf("%s\n", log.substr(at, log.find('\n', at) - at).c_str());
  EXPECT(has(log, ("games: pm: installed pm-v1.9.0 (github) at " + (L / "mw3pm").string() + "\n").c_str()));
  EXPECT(has(log, ("games: chi: linked chi-v1.0.0 at " + (dir / "bin" / "chi").string() + "\n").c_str()));
  if (!check::failures) fs::remove_all(dir, ec);
}
#endif

#if !defined(_WIN32)
// A copy in the family folder found and linked (2026-11-28, re-kit's family root): <root>/<Game>, marked as the
// game's, its program directly in it; in the recorded root (battletech-root.txt) as well as the default one; a folder by
// that name without the game's mark is not taken. Only when the computer's own places are read (system).
TEST(sdl_games_finds_a_copy_in_the_family_folder) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path home = fs::path(MW3_TEST_TMP) / "family_find";
  fs::remove_all(home, ec);
  OWN_HOME(own, home);
  std::vector<std::pair<std::string, std::string>> was;
  for (const char* n : {"HOME", "XDG_DATA_HOME", "REKIT_APPLICATIONS", "RE_KIT_TEST"}) was.push_back({n, std::getenv(n) ? std::getenv(n) : "\x01"});
  setenv("HOME", home.c_str(), 1), setenv("XDG_DATA_HOME", (home / "share").c_str(), 1);
  setenv("REKIT_APPLICATIONS", (home / "Applications").c_str(), 1), setenv("RE_KIT_TEST", "1", 1);
  fs::create_directories(home / "Applications", ec);
  const upgrades::update::Game g = upgrades::update::game_at(sdlfe::kMw3At);
  auto place = [&](const fs::path& dir, bool mark) {
    fs::create_directories(dir, ec);
    const std::string stamp = std::string("MW3-PROGRAM") + "-VERSION:v1.8.3";
    std::ofstream(dir / "mw3", std::ios::binary) << "a program " << stamp << '\0' << " more";
    if (mark) std::ofstream(dir / rekit::kGameFolderMark) << "game=mw3\n";
    return (dir / "mw3").string();
  };
  auto found = [&](const std::string& prog) {
    for (const sdlfe::games::Found& f : sdlfe::games::found_elsewhere(g, "", true))
      if (f.program == prog) return f.how + " " + f.version;
    return std::string();
  };
  const fs::path def = rekit::default_family_root(false);
  const std::string in_default = place(def / "MechWarrior 3", true);
  // The search only reads (2026-11-30): no write probe in either family folder, so neither folder's time moves.
  fs::create_directories(home / "Applications" / "BattleTech", ec);
  auto when = [&](const fs::path& p) { std::error_code e; return fs::last_write_time(p, e); };
  const auto apps0 = when(home / "Applications"), shared0 = when(home / "Applications" / "BattleTech"), def0 = when(def);
  const std::string got = found(in_default);
  std::printf("default root %s: %s\n", def.string().c_str(), got.c_str());
  EXPECT(def.string().rfind(home.string(), 0) == 0 && got == "the family folder v1.8.3");
  EXPECT(when(home / "Applications") == apps0 && when(home / "Applications" / "BattleTech") == shared0 && when(def) == def0);
  bool none = true;
  for (const sdlfe::games::Found& f : sdlfe::games::found_elsewhere(g, "", false)) none = none && f.program != in_default;
  EXPECT(none);  // a check run reads no family folder
  // The recorded root, elsewhere: found there too.
  const fs::path other = home / "Games" / "BattleTech";
  const std::string in_other = place(other / "MechWarrior 3", true);
  rekit::FamilyRoot r;
  r.root = other.string(), r.scope = "user", r.by = "test";
  std::string why;
  EXPECT(rekit::write_family_root(r, &why));
  std::printf("recorded root %s: %s\n", other.string().c_str(), found(in_other).c_str());
  EXPECT(found(in_other) == "the family folder v1.8.3" && found(in_default) == "the family folder v1.8.3");
  // Without the game's mark: someone's folder by that name, not taken.
  fs::remove(other / "MechWarrior 3" / rekit::kGameFolderMark, ec);
  std::ofstream(other / "MechWarrior 3" / rekit::kGameFolderMark) << "game=pm\n";
  EXPECT(found(in_other).empty());
  fs::remove(other / "MechWarrior 3" / rekit::kGameFolderMark, ec);
  EXPECT(found(in_other).empty());
  for (const auto& [n, v] : was) v == "\x01" ? unsetenv(n.c_str()) : setenv(n.c_str(), v.c_str(), 1);
  if (!check::failures) fs::remove_all(home, ec);
}
#endif

// BT-100 (docs/launcher.md, The report): the flags across UTC day, ISO week and calendar month edges, the ISO weeks of
// a year's edges, and the URLs exactly as the site takes them (its fields in order; a game that fails the value rule
// left out; the games list cut at 1,500 characters; own=1 only when set).
TEST(launcher_report_flags_and_addresses) {
  namespace r = sdlfe::report;
  const auto d = [](int y, int m, int dd) { return r::Date{y, m, dd}; };
  EXPECT(r::flags("", d(2026, 12, 18)) == "111" && r::flags("not a date", d(2026, 12, 18)) == "111");
  EXPECT(r::flags("2026-12-18", d(2026, 12, 18)) == "000");
  EXPECT(r::flags("2026-12-14", d(2026, 12, 18)) == "100");  // Monday to Friday
  EXPECT(r::flags("2026-12-13", d(2026, 12, 14)) == "110");  // Sunday to Monday
  EXPECT(r::flags("2026-12-31", d(2027, 1, 1)) == "101");    // Thursday to Friday: ISO week 2026-W53 still
  EXPECT(r::flags("2027-01-03", d(2027, 1, 4)) == "110");    // Sunday 2026-W53 to Monday 2027-W01
  EXPECT(r::flags("2026-03-31", d(2026, 4, 1)) == "101");    // Tuesday to Wednesday, a new month
  EXPECT(r::flags("2025-12-18", d(2026, 12, 18)) == "111");  // a year later, the same date
  int y = 0, w = 0;
  r::iso_week(d(2021, 1, 3), &y, &w);
  EXPECT(y == 2020 && w == 53);
  r::iso_week(d(2024, 12, 30), &y, &w);
  EXPECT(y == 2025 && w == 1);
  r::iso_week(d(2026, 12, 31), &y, &w);
  EXPECT(y == 2026 && w == 53);
  r::iso_week(d(2026, 12, 18), &y, &w);
  EXPECT(y == 2026 && w == 51);
  r::Date pd;
  EXPECT(r::parse_date("2026-02-28", &pd) && pd == d(2026, 2, 28) && !r::parse_date("2026-13-01", &pd) && !r::parse_date("2026-1-01", &pd));
  EXPECT(r::value_ok("mw3") && r::value_ok("1.12.0-rc_1") && !r::value_ok("") && !r::value_ok("a b") && !r::value_ok("ä") &&
         !r::value_ok(std::string(41, 'a')) && r::value_ok(std::string(40, 'a')));
  const std::string os = r::os_name(), base = "https://example.invalid/launcher/report";
  EXPECT(r::start_url(base, "battletech", "2.5.4", "101", {{"mw3", "1.12.0"}, {"bad key", "1.0"}, {"pm", "1.4.0"}}, false) ==
         base + "?r=2&f=battletech&e=start&launcher=2.5.4&os=" + os + "&d=1&w=0&m=1&g=mw3.1.12.0.000,pm.1.4.0.000");
  EXPECT(r::start_url(base, "battletech", "2.5.4", "000", {}, true) == base + "?r=2&f=battletech&e=start&launcher=2.5.4&os=" + os + "&d=0&w=0&m=0&own=1");
  EXPECT(r::play_url(base, "battletech", "2.5.4", "110", {"chr", "1.10.0"}, true) == base + "?r=2&f=battletech&e=play&launcher=2.5.4&os=" + os + "&d=1&w=1&m=0&g=chr.1.10.0.000&own=1");
  EXPECT(r::play_url(base, "battletech", "2.5.4", "110", {"chr", "1.10 beta"}, false).empty() && r::start_url(base, "battletech", "2.5.4 dev", "111", {}, false).empty());
  // BT-190: the family's own name, from its family.json; all after it is what 2.6.0 sent after r=1. A name that is not
  // a value: nothing sent.
  EXPECT(sdlfe::family::get().report_name == "battletech");
  const std::string sent_260 = "&e=start&launcher=2.6.0&os=" + os + "&d=1&w=0&m=1&g=mw3.1.12.0.000&own=1";
  EXPECT(r::start_url(base, "battletech", "2.6.0", "101", {{"mw3", "1.12.0"}}, true) == base + "?r=2&f=battletech" + sent_260);
  EXPECT(r::start_url(base, "retro-re", "2.6.0", "101", {{"mw3", "1.12.0"}}, true) == base + "?r=2&f=retro-re" + sent_260);
  EXPECT(r::start_url(base, "a b", "2.6.0", "101", {}, false).empty() && r::play_url(base, "", "2.6.0", "101", {"mw3", "1.12.0"}, false).empty());
  std::vector<r::Game> many;
  for (int i = 0; i < 200; ++i) many.push_back({"k" + std::to_string(i), "1.0.0"});
  const std::string u = r::start_url(base, "battletech", "2.5.4", "111", many, false);
  const std::string g = u.substr(u.find("&g=") + 3);
  EXPECT(g.size() <= r::kMaxGamesList && g.size() > r::kMaxGamesList - 20 && g.back() == '0' && g.find(",k0.") == std::string::npos && g.rfind("k0.", 0) == 0);
  // The catalog's "report": an https address taken; another refused by a strict read, left out (said) by a fetched one's.
  const std::string cat = "{\"catalog\": 1, \"revision\": 3, \"report\": \"%s\", \"families\": [], \"games\": []}";
  const auto with = [&](const char* addr) {
    std::string s = cat;
    return s.replace(s.find("%s"), 2, addr);
  };
  rekit::Catalog c;
  std::string why;
  std::vector<std::string> ignored;
  EXPECT(rekit::read_catalog(with("https://example.invalid/launcher/report"), &c, &why, nullptr) && c.report == "https://example.invalid/launcher/report");
  c = {};
  EXPECT(!rekit::read_catalog(with("http://example.invalid/r"), &c, &why, nullptr) && why.find("report: http://example.invalid/r is not an https:// address") != std::string::npos);
  c = {};
  EXPECT(rekit::read_catalog(with("http://example.invalid/r"), &c, &why, &ignored) && c.report.empty() && ignored.size() == 1 && ignored[0].find("(left out)") != std::string::npos);
  // BT-143: REKIT_OWN_TRAFFIC=1 marks both senders' counts and user agents; anything else marks nothing.
  const auto ends = [](const std::string& s, const std::string& e) { return s.size() >= e.size() && s.compare(s.size() - e.size(), e.size(), e) == 0; };
  for (const char* v : {"1", "0", ""}) {
    setenv("REKIT_OWN_TRAFFIC", v, 1);
    const bool own = std::string(v) == "1";
    const std::string lc = sdlfe::count_url(base, "battletech", "update", "mw3", "1.0.0", "1.1.0", "launcher", "github");
    const std::string kc = rekit::count_url(base, "update", "mw3", "1.0.0", "1.1.0", "game", "game", "github");
    EXPECT(ends(lc, "&src=github&own=1") == own && ends(kc, "&src=github&own=1") == own && ends(lc, "&src=github") != own);
    // BT-218: the launcher's name, then what 2.6.2 sent, unchanged; the kit's (a game's) has no name.
    const std::string sent_262 = "kind=update&game=mw3&from=1.0.0&to=1.1.0&launcher=" + sdlfe::own_version() + "&via=launcher&src=github" + (own ? "&own=1" : "");
    EXPECT(lc == base + "?f=battletech&" + sent_262 && kc.rfind(base + "?kind=update&", 0) == 0);
    EXPECT(sdlfe::count_url(base, "", "update", "mw3", "1.0.0", "1.1.0", "launcher", "github") == base + "?" + sent_262);
    EXPECT(ends(sdlfe::user_agent(), " own") == own && ends(rekit::kit_user_agent(), " own") == own);
    EXPECT(rekit::kit_user_agent().rfind("re-setup-kit/", 0) == 0 && rekit::kit_user_agent().find("unknown") == std::string::npos);
  }
  unsetenv("REKIT_OWN_TRAFFIC");
}

// The launcher's settings file (2026-11-27, docs/launcher-config.md): the shipped file is the table's text (every key at
// its default; MW3_WRITE_SETTINGS=1 writes it); a player's values clamped to their ranges, wrong types and unknown keys
// falling back with a line each, a broken file changing nothing, and nothing of trust read from it.
TEST(launcher_settings_shipped_file_is_the_table) {
  namespace st = sdlfe::settings;
  const std::string path = std::string(MW3_ASSETS_FOR_TESTS) + "/launcher/" + st::kFileName;
  if (std::getenv("MW3_WRITE_SETTINGS")) std::ofstream(path, std::ios::binary) << st::shipped_text();
  std::ifstream f(path);  // as text: a Windows checkout ends its lines with CR LF
  const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  EXPECT(text == st::shipped_text());
  st::reset();
  std::vector<std::string> lines;
  st::apply(text, "shipped", &lines);
  EXPECT(lines.size() == 1 && lines[0] == "settings: shipped: " + std::to_string(st::keys().size()) + " read");
  for (const st::Key& k : st::keys()) EXPECT(st::get(k.id) == k.def && k.def >= k.min && k.def <= k.max);
  EXPECT(static_cast<int>(st::keys().size()) == st::kCount);
  for (int i = 0; i < st::kCount; ++i) EXPECT(st::keys()[i].id == i);
  // Today's values, as launcher-config.md lists them.
  EXPECT(st::get(st::kCatalogEveryHours) == 4 && st::get(st::kReleasesCount) == 20 && st::get(st::kUpdateCount) == 40 &&
         st::get(st::kSlowBytesPerSecond) == 1024 && st::get(st::kWindowWidth) == 1280 && st::get(st::kWindowHeight) == 720 &&
         st::get(st::kSetupShare) == 0.15 && sdlfe::job::Job::stall() == 10);
  // The slow-source switch: re-kit's names and defaults (rekit/settings.h), so a game's download and ours agree.
  EXPECT(st::get(st::kSwitchAfterSeconds) == 60 && st::get(st::kSwitchWindowSeconds) == 30 && st::get(st::kSwitchBytesPerSecond) == 262144 &&
         st::get(st::kSwitchMaxSeconds) == 1200);
}

TEST(launcher_settings_clamp_and_fall_back) {
  namespace st = sdlfe::settings;
  const auto said = [](const std::vector<std::string>& lines, const std::string& what) {
    for (const std::string& l : lines)
      if (l.find(what) != std::string::npos) return true;
    return false;
  };
  st::reset();
  std::vector<std::string> l;
  st::apply(R"({"version": 1, "_note": "skipped", "catalog_every_hours": 1, "releases_count": 500, "bar_setup_share": -2,
                "download_connect_seconds": 30.6, "vsync": false, "hidden_wake_ms": "fast", "sound_hover_volume": 0.5, "catalog_url": "https://x.example",
                "signing_keys": ["k"], "https_only": false, "window_width": 1e9})",
            "mine", &l);
  for (const std::string& s : l) std::printf("  %s\n", s.c_str());
  EXPECT(st::get(st::kCatalogEveryHours) == 4 && said(l, "catalog_every_hours 1 is outside 4 to 168 (or 0): 4 used"));
  EXPECT(st::get(st::kReleasesCount) == 40 && said(l, "releases_count 500 is outside 10 to 40: 40 used"));
  EXPECT(st::get(st::kSetupShare) == 0 && said(l, "bar_setup_share -2 is outside 0 to 0.5: 0 used"));
  EXPECT(st::get(st::kConnectSeconds) == 31 && said(l, "download_connect_seconds 30.6 is a whole number: 31 used"));
  EXPECT(st::get(st::kVsync) == 0);
  EXPECT(st::get(st::kHiddenWakeMs) == 100 && said(l, "hidden_wake_ms is not a number: 100 used"));
  EXPECT(said(l, "sound_hover_volume is not a setting: ignored"));  // a 2.4 file's sound volume (2.5.0 has no sounds)
  EXPECT(st::get(st::kWindowWidth) == 7680);
  EXPECT(said(l, "catalog_url is not a setting: ignored") && said(l, "signing_keys is not a setting: ignored") &&
         said(l, "https_only is not a setting: ignored") && !said(l, "_note") && said(l, "mine: 6 read"));
  // 0 turns the catalog's refetch off; 2 does not go under the servers' 4 h floor.
  l.clear(), st::apply(R"({"catalog_every_hours": 0})", "mine", &l);
  EXPECT(st::get(st::kCatalogEveryHours) == 0 && l.size() == 1);
  // A file that does not read changes nothing; a newer version is read for the keys this launcher knows.
  st::reset(), l.clear();
  st::apply(R"({"vsync": 0,)", "broken", &l);
  EXPECT(st::get(st::kVsync) == 1 && l.size() == 1 && said(l, "broken does not read") && said(l, "nothing in it used"));
  l.clear(), st::apply(R"([1, 2])", "list", &l);
  EXPECT(said(l, "list does not read (not an object)"));
  l.clear(), st::apply(R"({"version": 2, "vsync": 0})", "newer", &l);
  EXPECT(st::get(st::kVsync) == 0 && said(l, "version 2 is newer than this launcher's 1"));
  // load: the shipped then the player's, a missing file silent; what differs from the defaults listed.
  const std::string d = std::string(MW3_TEST_TMP) + "/launcher_settings";
  std::filesystem::remove_all(d), std::filesystem::create_directories(d + "/shipped"), std::filesystem::create_directories(d + "/mine");
  std::ofstream(d + "/shipped/" + st::kFileName) << st::shipped_text();
  std::ofstream(d + "/mine/" + st::kFileName) << R"({"frames_without_vsync": 30})";
  l = st::load(d + "/shipped", d + "/mine");
  for (const std::string& s : l) std::printf("  %s\n", s.c_str());
  EXPECT(l.size() == 3 && said(l, "frames_without_vsync 30 (default 60)") && st::get(st::kFramesWithoutVsync) == 30);
  EXPECT(st::load(d + "/none", "").empty() && st::get(st::kFramesWithoutVsync) == 60);
  // BT-176: a player's file whose choice can't be read sends no usage counts; the other settings fall back as before. A
  // byte-order mark alone is not such a file. The shipped file's "on" does not win over it.
  const std::string mine = d + "/mine/" + st::kFileName;
  for (const auto& [name, text, on] : std::vector<std::tuple<const char*, std::string, bool>>{
           {"a comma too many", R"({"send_update_counts": 0,})", false}, {"a comment", "{// mine\n\"send_update_counts\": 0}", false},
           {"in quotes", R"({"send_update_counts": "0"})", false}, {"UTF-16", std::string("\xff\xfe{\0}\0", 6), false}, {"empty", "", false},
           {"over 1 MB", "{\"send_update_counts\": 0, \"_\": \"" + std::string(1 << 20, 'x') + "\"}", false},
           {"a mark, off", "\xef\xbb\xbf{\"send_update_counts\": 0, \"vsync\": 0}", false}, {"a mark, on", "\xef\xbb\xbf{\"send_update_counts\": 1, \"vsync\": 0}", true},
           {"not named", R"({"vsync": 0})", true}}) {
    std::ofstream(mine, std::ios::binary | std::ios::trunc) << text;
    l = st::load(d + "/shipped", d + "/mine");
    std::printf("  %s: counts %s\n", name, st::on(st::kSendUpdateCounts) ? "sent" : "off");
    EXPECT(st::on(st::kSendUpdateCounts) == on && (text.find("vsync") == std::string::npos || st::get(st::kVsync) == 0));
  }
#if !defined(_WIN32)
  std::filesystem::permissions(mine, std::filesystem::perms::none);  // there, but not to be opened
  l = st::load(d + "/shipped", d + "/mine");
  EXPECT(!st::on(st::kSendUpdateCounts) && said(l, "could not be opened, no usage counts sent"));
  std::filesystem::permissions(mine, std::filesystem::perms::owner_all);
#endif
  st::reset();
}

#if !defined(_WIN32)
// BT-176: mw3.cfg is written beside itself and moved over: a write that fails part way (here a file-size limit, as a full
// disk) leaves every line it had. A link stays a link; a read-only or unreadable file is left alone; its mode is kept.
TEST(launcher_config_survives_a_failed_write) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path d = fs::path(MW3_TEST_TMP) / "launcher_cfg", cfg = d / "mw3.cfg";
  fs::remove_all(d, ec), fs::create_directories(d / "real", ec);
  const auto read = [](const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  };
  std::string text = "install=/Games/MechWarrior 3\r\nvolume=80\r\n";
  for (int i = 0; i < 2000; ++i) text += "line" + std::to_string(i) + "=some value\r\n";
  std::ofstream(cfg, std::ios::binary) << text;
  fs::permissions(cfg, fs::perms::owner_read | fs::perms::owner_write);
  std::fflush(stdout);
  const pid_t kid = fork();  // the limit is the process's
  if (kid == 0) {
    std::signal(SIGXFSZ, SIG_IGN);
    const rlimit small{16384, 16384};
    const bool limited = setrlimit(RLIMIT_FSIZE, &small) == 0;
    _exit(!limited ? 3 : sdlfe::own::save_config_value(d.string(), "volume", "10") ? 2 : 0);
  }
  int status = -1;
  EXPECT(waitpid(kid, &status, 0) == kid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
  std::printf("  after a write stopped at 16 KB: %zu bytes of %zu\n", read(cfg).size(), text.size());
  EXPECT(read(cfg) == text && !fs::exists(d / "mw3.cfg.part", ec));
  // With room: the key first, the rest as it was, nothing left beside it, only its owner's still.
  EXPECT(sdlfe::own::save_config_value(d.string(), "volume", "10") && read(cfg).rfind("volume=10\r\ninstall=/Games/MechWarrior 3\r\nline0=", 0) == 0);
  EXPECT(!fs::exists(d / "mw3.cfg.part", ec) && fs::status(cfg).permissions() == (fs::perms::owner_read | fs::perms::owner_write));
  // A link: the file it names written, the link kept.
  fs::rename(cfg, d / "real" / "mine.cfg", ec), fs::create_symlink(d / "real" / "mine.cfg", cfg, ec);
  EXPECT(sdlfe::own::save_config_value(d.string(), "volume", "20") && fs::is_symlink(cfg) && read(d / "real" / "mine.cfg").rfind("volume=20\r\n", 0) == 0);
  // Read-only, then not to be read: as they were.
  for (const fs::perms p : {fs::perms::owner_read, fs::perms::owner_write}) {
    const std::string was = read(d / "real" / "mine.cfg");
    fs::permissions(d / "real" / "mine.cfg", p);
    EXPECT(!sdlfe::own::save_config_value(d.string(), "volume", "30"));
    fs::permissions(d / "real" / "mine.cfg", fs::perms::owner_read | fs::perms::owner_write);
    EXPECT(read(d / "real" / "mine.cfg") == was);
  }
  if (!check::failures) fs::remove_all(d, ec);
}

// BT-176: every game of the live catalog, not only the family's first ones: a check's file for this computer (the
// DOWNLOAD's size, UPDATE ALL's percent) and its Setup's uninstall key. In a child: the catalog in use is the process's.
TEST(games_past_the_first_ones_have_their_sizes_and_setups) {
  namespace u = upgrades::update;
  std::fflush(stdout);
  const pid_t kid = fork();
  if (kid == 0) {
    check::failures = 0;
    std::ifstream f(std::string(MW3_TEST_FIXTURES) + "/../../catalog/games.json", std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    u::Catalog live;
    std::vector<std::string> ignored;
    std::string why;
    EXPECT(u::read_fetched_catalog(text, "unknown", &live, &ignored, &why) && u::replace_catalog(u::merged_catalog(u::builtin_catalog(), live)));
    std::vector<u::CatalogHome> homes = u::active_homes();
    for (u::CatalogHome& h : homes) h.downloads = "https://a.example.invalid/{repo}/{tag}/{name}";  // the live one names none yet
    int with = 0;
    for (int i = 0; i < u::game_count(); ++i) {
      const u::Game g = u::game_at(i);
      const u::CatalogGame& e = u::catalog_game(g);
      if (e.state != u::CatalogGame::kReleased || e.latest.tag.empty()) continue;
      ++with;
      u::GameCheck c;
      c.platform = u::Platform::kWindows, c.release = u::latest_release(e.latest, homes, e.repo);
      const u::Asset* a = c.asset();
      const std::vector<std::string> ids = sdlfe::games::setup_ids(g);
      const std::string setup = ids.empty() ? "none" : ids.front();
      std::printf("  %s: %s, %lld bytes; Setup %s\n", e.key.c_str(), a ? a->name.c_str() : "none", a ? static_cast<long long>(a->size) : 0LL, setup.c_str());
      EXPECT(a && a->size > 0 && a == u::game_asset(g, c.release, c.platform) && setup[0] == '{' && setup.size() > 5 && setup.rfind("}_is1") == setup.size() - 5);
    }
    u::Game g{};
    EXPECT(with >= 7 && u::game_of_key("mcg", &g) && sdlfe::games::setup_ids(g).front() == "{1E7506F5-407B-4D1C-BB84-5DD7E52AB2EB}_is1");
    EXPECT(u::game_of_key("mw3", &g) && sdlfe::games::setup_ids(g).front() == "{8C7000EA-0732-4C93-ACD2-A39F84FC8CCD}_is1");  // its own, not the older shared one
    EXPECT(u::game_of_key("chr", &g) && sdlfe::games::setup_ids(g).front() == "{332207BE-F98B-4055-A1AF-5DCD78F47FEB}_is1");
    std::fflush(stdout);
    _exit(check::failures ? 1 : 0);
  }
  int status = -1;
  EXPECT(waitpid(kid, &status, 0) == kid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

// BT-176: a signed catalog at the built-in's own revision (the built-in is the live one less its newest releases): its
// newest releases in use at a start from the cache, and once when it is fetched while open. Each in a fresh copy of this
// program (MW3_SAME_REVISION: the case): a start takes a catalog only before any game is looked up, as other tests do.
TEST(sdl_catalog_of_the_built_ins_revision_gives_its_newest_releases) {
  namespace fs = std::filesystem;
  namespace u = upgrades::update;
  namespace c = sdlfe::catalog;
  std::error_code ec;
  const fs::path d = fs::path(MW3_TEST_TMP) / "catalog_same";
  fs::remove_all(d, ec), fs::create_directories(d, ec);
  const char* which = std::getenv("MW3_SAME_REVISION");
  for (const bool open : {false, true}) {
    const std::string name = open ? "open" : "start";
    if (which && which == name) {
      const std::string dir = (d / name).string(), sum(64, 'a');
      fs::create_directories(dir + "/wd", ec);
      const u::Catalog& builtin = u::builtin_catalog();
      const u::CatalogGame& mw3 = builtin.games.front();
      EXPECT(mw3.key == "mw3" && mw3.latest.tag.empty());
      std::ofstream(dir + "/cat.json")
          << "{\"catalog\": 1, \"revision\": " << builtin.revision << ", \"families\": [{\"key\": \"mw3\", \"name\": \"MechWarrior 3\", \"order\": 1}], \"games\": [{\"key\": "
             "\"mw3\", \"family\": \"mw3\", \"order\": 1, \"state\": \"released\", \"name\": \"MechWarrior 3\", \"title\": \"M\", \"heading\": \"M\", \"button\": \"M\", "
             "\"description\": \"D\", \"repo\": \"" << mw3.repo << "\", \"tag_prefix\": \"" << mw3.tag_prefix << "\", \"program\": \"mw3\", \"assets\": {\"windows\": \"a-{tag}.zip\", "
             "\"mac\": \"a-{tag}.zip\", \"linux\": \"a-{tag}.zip\"}, \"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\", \"latest\": {\"tag\": \"v99.0.0\", \"notes\": \"N\", "
             "\"files\": [{\"name\": \"a-v99.0.0.zip\", \"size\": 5, \"sha256\": \"" << sum << "\"}]}}]}";
      sign_fixture(dir + "/cat.json", {1});
      write_sources(dir + "/sources.json", {"file://" + dir + "/cat.json"}, {1});
      setenv("MW3_SOURCES_FILE", (dir + "/sources.json").c_str(), 1);
      if (open) setenv("MW3_CATALOG_START", "none", 1);
      const c::Here h{dir + "/wd", "unknown", "", [](const std::string&) { return std::string(); }};
      c::at_start(h, true);
      const auto latest = [] { return u::catalog_game(u::game_at(0)).latest.tag; };
      if (open) {
        EXPECT(latest().empty() && c::fetch(h, true) && c::apply_newer(h));
      }
      std::printf("  %s: revision %d in use, MechWarrior 3's newest %s\n", open ? "fetched while open" : "at a start", c::in_use_revision(), latest().c_str());
      EXPECT(latest() == "v99.0.0" && c::in_use_revision() == builtin.revision);
      EXPECT(!c::apply_newer(h));  // once: nothing newer in the cache
    }
    if (which) continue;
    const std::string log = (d / (name + ".log")).string();
    EXPECT(std::system(("MW3_SAME_REVISION=" + name + " MW3_TEST=sdl_catalog_of_the_built_ins_revision_gives_its_newest_releases '" + sdlfe::games::self_path() +
                        "' > '" + log + "' 2>&1").c_str()) == 0);
    std::ifstream f(log);
    for (std::string l; std::getline(f, l);) std::printf("  | %s\n", l.c_str());
  }
  if (!check::failures) fs::remove_all(d, ec);
}
#endif

// BT-152: a value set from the launcher is in use at once and written to the player's file: a new file holds the
// version and that key; a player's file keeps its other keys, notes, unknown keys and order, true/false stays so; a
// file that does not read is kept as .bad and a new one started; what is saved reads back the same.
TEST(launcher_settings_save_keeps_the_players_file) {
  namespace st = sdlfe::settings;
  namespace fs = std::filesystem;
  const std::string d = std::string(MW3_TEST_TMP) + "/launcher_settings_save", file = d + "/" + st::kFileName;
  fs::remove_all(d);
  const auto read = [&](const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  };
  std::vector<std::string> l;
  st::reset();
  EXPECT(st::save(st::kSendUpdateCounts, 0, d, &l) && st::get(st::kSendUpdateCounts) == 0 && !st::on(st::kSendUpdateCounts));
  EXPECT(read(file) == "{\n  \"version\": 1,\n  \"send_update_counts\": 0\n}\n");
  // A player's file: its notes and other keys kept in order, a key it wrote as true/false written so again.
  std::ofstream(file, std::ios::binary) << R"({"_note": "mine \"too\"", "vsync": 0, "update_games_automatically": true,
    "catalog_url": "https://x.example", "list": [1, "a", {"b": null}], "frames_without_vsync": 30.0})";
  l.clear();
  EXPECT(st::save(st::kAutoUpdateGames, 0, d, &l) && st::get(st::kAutoUpdateGames) == 0);
  EXPECT(st::save(st::kAutoUpdateLauncher, 7, d, &l) && st::get(st::kAutoUpdateLauncher) == 1);  // clamped as apply does
  for (const std::string& s : l) std::printf("  %s\n", s.c_str());
  EXPECT(read(file) == "{\n  \"_note\": \"mine \\\"too\\\"\",\n  \"vsync\": 0,\n  \"update_games_automatically\": false,\n"
                       "  \"catalog_url\": \"https://x.example\",\n  \"list\": [1, \"a\", {\"b\": null}],\n  \"frames_without_vsync\": 30.0,\n"
                       "  \"update_launcher_automatically\": 1\n}\n");
  EXPECT(!fs::exists(file + ".part"));
  // It reads back: the shipped defaults, then the player's.
  st::reset();
  fs::create_directories(d + "/shipped");
  std::ofstream(d + "/shipped/" + st::kFileName) << st::shipped_text();
  st::load(d + "/shipped", d);
  EXPECT(st::get(st::kAutoUpdateGames) == 0 && st::get(st::kAutoUpdateLauncher) == 1 && st::get(st::kVsync) == 0 &&
         st::get(st::kFramesWithoutVsync) == 30 && st::get(st::kSendUpdateCounts) == 1);
  // A file that does not read: kept beside it, a new one started; the line says so.
  std::ofstream(file, std::ios::binary | std::ios::trunc) << R"({"vsync": 0,)";
  l.clear();
  EXPECT(st::save(st::kSendUpdateCounts, 0, d, &l) && read(file + ".bad") == R"({"vsync": 0,)");
  EXPECT(read(file) == "{\n  \"version\": 1,\n  \"send_update_counts\": 0\n}\n");
  EXPECT(l.size() == 2 && l[0].find("does not read: kept as launcher-settings.json.bad") != std::string::npos);
  // BT-176: another setting saved over a file that does not read: its unread choice stays "send nothing" in the new one.
  std::ofstream(file, std::ios::binary | std::ios::trunc) << R"({"send_update_counts": 0,})";
  st::load("", d), l.clear();
  EXPECT(st::save(st::kAutoUpdateGames, 0, d, &l));
  EXPECT(read(file) == "{\n  \"version\": 1,\n  \"send_update_counts\": 0,\n  \"update_games_automatically\": 0\n}\n");
  st::load("", d);
  EXPECT(!st::on(st::kSendUpdateCounts) && !st::on(st::kAutoUpdateGames));
  // No data folder: in use, not saved.
  l.clear();
  EXPECT(!st::save(st::kSendUpdateCounts, 1, "", &l) && st::get(st::kSendUpdateCounts) == 1 && l.size() == 1);
  st::reset();
  fs::remove_all(d);
}

// BT-152: the settings list: three switch rows in the mock-up's order and words (Q695), each showing the value in use;
// a row flipped is in use and saved, and a file without the key shows the default (on).
TEST(launcher_settings_list_rows_flip_and_save) {
  namespace st = sdlfe::settings;
  namespace sl = sdlfe::settings_list;
  namespace fs = std::filesystem;
  const std::string d = std::string(MW3_TEST_TMP) + "/launcher_settings_list", file = d + "/" + st::kFileName;
  fs::remove_all(d), fs::create_directories(d + "/shipped");
  std::ofstream(d + "/shipped/" + st::kFileName) << st::shipped_text();
  st::reset();
  st::load(d + "/shipped", d);  // no player's file: the defaults
  // The counts switch is there only when the catalog in use names an address its counts or its report go to (BT-177).
  const upgrades::update::Catalog was = upgrades::update::active_catalog();
  upgrades::update::Catalog c = was;
  c.counts.clear(), c.report.clear();
  EXPECT(upgrades::update::replace_catalog(c) && sl::rows().size() == 2 && sl::buttons(40).size() == 2);
  c.report = "https://example.invalid/report";
  EXPECT(upgrades::update::replace_catalog(c) && sl::rows().size() == 3);
  c.report.clear(), c.counts = "https://example.invalid/hit";
  EXPECT(upgrades::update::replace_catalog(c));
  std::vector<sdlfe::UiButton> b = sl::buttons(40);
  EXPECT(b.size() == 3 && sl::rows().size() == 3);
  EXPECT(b[0].i == 40 && b[1].i == 41 && b[2].i == 42);
  EXPECT(b[0].label == "Update the launcher automatically" && b[1].label == "Update games automatically" && b[2].label == "Send anonymous usage counts");
  EXPECT(b[0].sub == "New versions download in the background and install the next time you open the launcher.");
  EXPECT(sl::buttons(0, true)[2].sub == "Versions and how many played. Nothing about you.");
  for (const sdlfe::UiButton& x : b) EXPECT(x.kind == "switch set" && x.right == "ON" && x.on);
  // The player's file says games off: that row shows OFF.
  std::ofstream(file) << R"({"update_games_automatically": false})";
  st::reset(), st::load(d + "/shipped", d);
  b = sl::buttons(0);
  EXPECT(b[0].kind == "switch set" && b[1].kind == "switch" && b[1].right == "OFF" && b[2].kind == "switch set");
  // Flip the counts off and games back on: in use, and in the file.
  std::vector<std::string> l;
  EXPECT(sl::flip(2, d, &l) && !st::on(st::kSendUpdateCounts) && sl::buttons(0)[2].kind == "switch");
  EXPECT(sl::flip(1, d, &l) && st::on(st::kAutoUpdateGames) && sl::buttons(0)[1].kind == "switch set");
  EXPECT(!sl::flip(3, d, &l) && l.size() == 2);
  st::reset(), st::load(d + "/shipped", d);
  EXPECT(!st::on(st::kSendUpdateCounts) && st::on(st::kAutoUpdateGames) && st::on(st::kAutoUpdateLauncher));
  st::reset();
  EXPECT(upgrades::update::replace_catalog(was));
  fs::remove_all(d);
}

#if !defined(_WIN32)  // the program runner (posix_spawn)
// BT-152 (Owen's layout B, decision 881): the top bar's gear, left of CHECK FOR UPDATES in its flat style, drops the
// launcher's three switches over the games. Drawn: the gear in the top bar, the box under it at QUIT's right edge, a
// row each with its name and line whole. Keys (a pad's d-pad, A and B are the same steps): the gear reached from the
// top bar's end, pressed open on the first row, a row flipped, Back puts it away on the gear. The mouse: the gear
// opens it, a switch flips, a click in the box's margin keeps it, a click outside or on the gear puts it away. Each
// flip is in the player's file.
TEST(sdl_program_launcher_settings_gear_panel) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_settings_gear";
  std::error_code ec;
  fs::remove_all(dir, ec);
  for (const char* d : {"/wd", "/games", "/shot"}) fs::create_directories(dir + d, ec);
  // The tests' built-in catalog with an address for its counts, so their switch is there (BT-177); a check run sends none.
  const std::string kept = std::getenv("MW3_BUILTIN_CATALOG_FILE"), counted = dir + "/counted.json";
  {
    std::ifstream in(kept, std::ios::binary);
    const std::string c((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::ofstream(counted, std::ios::binary) << "{\"counts\": \"https://example.invalid/hit\"," << c.substr(c.find('{') + 1);
  }
  const std::vector<std::pair<std::string, std::string>> env{
      {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_START", "none"}, {"MW3_NO_IMPORT", "1"}, {"MW3_MW1_BIN", ""},
      {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
  auto run = [&](const std::vector<std::string>& args, const std::vector<std::pair<std::string, std::string>>& more, const std::string& log) {
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    for (const auto& [k, v] : more) setenv(k.c_str(), v.c_str(), 1);
    setenv("MW3_BUILTIN_CATALOG_FILE", counted.c_str(), 1);
    const pid_t pid = spawn_launcher(args, log);
    setenv("MW3_BUILTIN_CATALOG_FILE", kept.c_str(), 1);
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    for (const auto& [k, v] : more) unsetenv(k.c_str());
    int status = 0;
    const bool ok = waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    std::ifstream f(log);
    return std::make_pair(ok, std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()));
  };
  // "<class> x,y,w,h" of a box line, the words after " | " with the doubled spaces taken out.
  struct Box {
    int x = -1, y = -1, w = 0, h = 0;
    std::string words;
  };
  auto boxes = [](const std::string& log, const std::string& sel) {
    std::vector<Box> out;
    const std::string key = "box " + sel + ": ";
    for (size_t at = 0; (at = log.find(key, at)) != std::string::npos; ++at) {
      const std::string l = log.substr(at + key.size(), log.find('\n', at) - at - key.size());
      Box b;
      const size_t sp = l.rfind(' ', l.find(" | "));
      std::sscanf(l.c_str() + (sp == std::string::npos ? 0 : sp + 1), "%d,%d,%d,%d", &b.x, &b.y, &b.w, &b.h);
      if (const size_t bar = l.find(" | "); bar != std::string::npos)  // a small font's spaces are drawn as two (a no-break one first)
        for (std::string w = l.substr(bar + 3); !w.empty();) {
          const size_t nb = w.find("\xc2\xa0");
          b.words += w.substr(0, nb), w = nb == std::string::npos ? std::string() : w.substr(nb + 2);
        }
      out.push_back(b);
    }
    return out;
  };
  // Drawn: the shot of the panel open.
  const auto [shot_ok, shot] = run({"--write-dir", dir + "/shot", "--launcher-shot", dir + "/settings.bmp", "--launcher-screen", "settings"}, {}, dir + "/shot.log");
  for (size_t at = 0; (at = shot.find("launcher: box ", at)) != std::string::npos; ++at) std::printf("  %s\n", shot.substr(at, shot.find('\n', at) - at).c_str());
  EXPECT(shot_ok && has(shot, " COVER, LAUNCHER SETTINGS, CHECK FOR UPDATES, QUIT, Update the launcher automatically [on], "
                              "Update games automatically [on], Send anonymous usage counts [on]\n"));
  const std::vector<Box> row = boxes(shot, "#row btn"), box = boxes(shot, "#drop .box"), sw = boxes(shot, "#drop btn.switch");
  const std::vector<Box> label = boxes(shot, "#drop btn.switch fit.label"), sub = boxes(shot, "#drop btn.switch fit.sub");
  EXPECT(row.size() == 3 && box.size() == 1 && sw.size() == 3 && label.size() == 3 && sub.size() == 3);
  if (row.size() == 3 && box.size() == 1 && sw.size() == 3 && label.size() == 3 && sub.size() == 3) {
    EXPECT(row[0].x + row[0].w < row[1].x && row[0].h == row[1].h && row[0].y == row[1].y && row[0].w < 40);  // the gear: left of it, its height
    EXPECT(box[0].y >= row[0].y + row[0].h && box[0].x + box[0].w == row[2].x + row[2].w);  // under the bar, at QUIT's right edge
    for (size_t i = 0; i < 3; ++i) {
      EXPECT(sw[i].x > box[0].x && sw[i].x + sw[i].w < box[0].x + box[0].w && sw[i].y > box[0].y && sw[i].y + sw[i].h < box[0].y + box[0].h);
      EXPECT(i == 0 || sw[i].y >= sw[i - 1].y + sw[i - 1].h);
    }
    EXPECT(label[0].words == "Update the launcher automatically" && label[1].words == "Update games automatically" && label[2].words == "Send anonymous usage counts");
    EXPECT(sub[0].words == "Installs new versions the next time you open it." && sub[1].words == "Installs game updates when the game isn't running." &&
           sub[2].words == "Versions and how many played. Nothing about you.");
  }
  // Keys, then the mouse (at the layout's 854x480: the gear at 585-617 x 10-39, the third switch's ON/OFF at 727-805 x 173-195).
  const auto [ok, log] = run({"--write-dir", dir + "/wd", "--window", "854x480", "--nosound", "--hidden"},
                             {{"MW3_LAUNCHER_FRAMES", "120"}, {"MW3_LAUNCHER_NAV", "prev,prev,prev,press,next,press,back"},
                              {"MW3_LAUNCHER_MOUSE", "click 600,24;click 766,184;click 433,100;click 600,300;click 600,24;click 600,24"}},
                             dir + "/launcher.log");
  for (const char* what : {"focus ", "settings ", "setting ", "mouse: "})
    for (size_t at = 0; (at = log.find(what, at)) != std::string::npos; ++at) std::printf("  %s\n", log.substr(at, log.find('\n', at) - at).c_str());
  auto in_order = [&](const std::vector<std::string>& lines) {
    size_t at = 0;
    for (const std::string& l : lines)
      if ((at = log.find("mw3: launcher: " + l + (l.back() == ' ' ? "" : "\n"), at)) == std::string::npos) return false;  // a space: its start
    return true;
  };
  EXPECT(ok);
  EXPECT(in_order({"focus QUIT", "focus CHECK FOR UPDATES", "focus LAUNCHER SETTINGS", "settings open", "focus Update games automatically [on]",
                   "setting Update games automatically: off, saved", "settings closed"}));
  EXPECT(in_order({"settings closed", "mouse: click 600,24, over ", "settings open", "setting Send anonymous usage counts: off, saved",
                   "mouse: click 433,100, over ", "mouse: click 600,300, over ", "settings closed", "settings open", "settings closed"}));
  EXPECT(log.find("settings open", log.find("mouse: click 433,100")) > log.find("mouse: click 600,300") &&
         log.find("settings closed", log.find("mouse: click 433,100")) > log.find("mouse: click 600,300"));  // the margin's click kept it
  std::ifstream f(dir + "/wd/launcher-settings.json");
  const std::string file((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  std::printf("  the file: %s", file.c_str());
  EXPECT(file == "{\n  \"version\": 1,\n  \"update_games_automatically\": 0,\n  \"send_update_counts\": 0\n}\n");
  fs::remove_all(dir, ec);
}

// The program reads the player's file from its data folder at the start: vsync off and 30 frames a second, a value
// clamped, an address ignored; the log says each.
TEST(sdl_program_launcher_reads_its_settings) {
  const LauncherRun r = run_launcher_with("launcher_settings_run", "READY", nullptr, {{"MW3_LAUNCHER_FRAMES", "20"}},
                                          [](const std::string& dir) {
                                            std::filesystem::create_directories(dir + "/wd");
                                            std::ofstream(dir + "/wd/launcher-settings.json")
                                                << R"({"vsync": 0, "frames_without_vsync": 30, "game_first_frame_seconds": 9999, "catalog_url": "https://x.example"})";
                                          },
                                          false);
  EXPECT(r.exited);
  EXPECT(has(r.log, "settings: ") && has(r.log, "launcher-settings.json: 3 read") && has(r.log, "catalog_url is not a setting: ignored"));
  EXPECT(has(r.log, "game_first_frame_seconds 9999 is outside 5 to 300: 300 used"));
  EXPECT(has(r.log, "paced by a timed sleep to 30 a second"));
  if (!r.exited) std::printf("%s\n", r.log.c_str());
}
#endif

// WHAT'S NEW (2.2.0, docs/launcher.md, A game's page): the versions the page shows. One a tag over both homes (the
// first with words), a game's own tags only, no drafts or prereleases, newest first; with an update waiting, every
// version after the installed one up to the newest; else the installed one's, or the newest's when none is.
TEST(whats_new_picks_the_versions_between) {
  namespace u = upgrades::update;
  auto rel = [](const char* tag, const char* notes, bool draft = false, bool pre = false) {
    u::Release r;
    r.tag = tag, r.notes = notes, r.draft = draft, r.prerelease = pre;
    return r;
  };
  const std::vector<u::Release> homes = {
      rel("pm-v1.2.0", ""),  // the mirror's copy without words: GitHub's below has them
      rel("pm-v1.3.0", "three"), rel("pm-v1.2.10", "two ten"), rel("pm-v1.2.9", "two nine"),
      rel("pm-v1.4.0", "draft", true), rel("pm-v1.4.0-rc1", "rc", false, true), rel("v9.0.0", "the launcher's"),
      rel("pm-v1.2.0", "two"), rel("pm-v1.2.10", "the second home's")};
  const std::vector<u::Notes> all = u::collect_notes(homes, [](const u::Release& r) { return u::game_tag(u::game_at(sdlfe::kPmAt), r.tag); });
  std::string tags;
  for (const u::Notes& n : all) tags += n.tag + "=" + n.text + " ";
  std::printf("  collected: %s\n", tags.c_str());
  EXPECT(tags == "pm-v1.3.0=three pm-v1.2.10=two ten pm-v1.2.9=two nine pm-v1.2.0=two ");
  auto show = [&](const char* installed, const char* newest) {
    std::string s;
    for (const u::Notes& n : u::notes_to_show(all, installed, newest)) s += n.tag + " ";
    return s;
  };
  EXPECT(show("pm-v1.2.0", "pm-v1.3.0") == "pm-v1.3.0 pm-v1.2.10 pm-v1.2.9 ");  // three behind: all three
  EXPECT(show("pm-v1.2.9", "pm-v1.2.10") == "pm-v1.2.10 ");
  EXPECT(show("pm-v1.3.0", "pm-v1.3.0") == "pm-v1.3.0 ");  // up to date: its own
  EXPECT(show("pm-v1.2.10", "") == "pm-v1.2.10 ");           // offline: its own
  EXPECT(show("", "pm-v1.3.0") == "pm-v1.3.0 ");             // not installed: the newest
  EXPECT(show("pm-v1.1.0", "") == "" && show("", "") == "");  // not known
  EXPECT(show("pm-v1.3.0-12-gabc-dirty", "pm-v1.3.0") == "pm-v1.3.0 ");  // a build after a release counts as it
}

// WHAT'S NEW's lines from a release's Markdown, as the repos write it (no repo's own rules): headings, items (a
// nested one indented), a wrapped paragraph or item joined, marks dropped, links as their text; the Download and
// Before you install sections, the SHA256SUMS paragraph and the bug-report one left out; no blank under a heading.
TEST(whats_new_reads_release_markdown) {
  namespace u = upgrades::update;
  const std::string md =
      "MechWarrior 3 on its own.\r\n\r\n"
      "## Download\n\n- **Windows:** `MW3-alone-Setup-v1.7.0.exe`\n\n### For Macs\n\nthe dmg\n\n"
      "## What's new\n\n"
      "- **A dropped download picks up** where it\n  stopped, see [the notes](https://x.example/n.md).\n"
      "  - a nested one\n"
      "* A star item with a_name kept\n\n"
      "A paragraph wrapped\nover two lines.\n\n"
      "## Before you install\n\n- **Upgrading:** press UPDATE.\n\n"
      "## Fixes\n\nNothing in play changes.\n\n"
      "Full notes: [release-notes-1.7.0.md](https://x.example). `SHA256SUMS` and `SHA256SUMS.sig` are under Assets.\n\n"
      "**Reporting a bug:** attach `mw3launcher.log`.\n\n";
  const std::vector<u::NoteLine> lines = u::whats_new_lines(md);
  static const char* const kinds = "THIB";
  std::string got;
  for (const u::NoteLine& l : lines) got += std::string(1, kinds[l.kind]) + "|" + l.text + "\n";
  std::printf("%s", got.c_str());
  EXPECT(got ==
         "T|MechWarrior 3 on its own.\n"
         "B|\n"
         "H|What's new\n"
         "I|\xe2\x80\xa2 A dropped download picks up where it stopped, see the notes.\n"
         "I|    \xe2\x80\xa2 a nested one\n"
         "I|\xe2\x80\xa2 A star item with a_name kept\n"
         "B|\n"
         "T|A paragraph wrapped over two lines.\n"
         "B|\n"
         "H|Fixes\n"
         "T|Nothing in play changes.\n");
  EXPECT(u::whats_new_lines("").empty() && u::whats_new_lines("\n\n## Download\n\n- x\n").empty());
}

// The notes cached for an offline start read back as they were written: quotes, backslashes, new lines, tabs, a
// control character and UTF-8 alike.
TEST(whats_new_cache_reads_back) {
  namespace u = upgrades::update;
  const std::vector<u::Notes> in = {{"mw1-v1.1.5", "## A \"quoted\" C:\\path\n\n- tab\there\r\n\x01 end \xe2\x80\xa2"}, {"mw1-v1.1.4", ""}};
  std::vector<u::Notes> out;
  EXPECT(u::read_notes_cache(u::notes_cache(in), &out));
  EXPECT(out.size() == 2 && out[0].tag == in[0].tag && out[0].text == in[0].text && out[1].tag == in[1].tag && out[1].text.empty());
  EXPECT(!u::read_notes_cache("{not a list", &out));
}

// The page lands on WHAT'S NEW once after an update: only from a version it knew to a newer one.
TEST(whats_new_lands_once_after_an_update) {
  namespace u = upgrades::update;
  EXPECT(u::land_on_whats_new("pm-v1.2.0", "pm-v1.3.0"));
  EXPECT(!u::land_on_whats_new("pm-v1.3.0", "pm-v1.3.0"));  // seen: once
  EXPECT(!u::land_on_whats_new("", "pm-v1.3.0"));           // first known (a first install, or the first 2.2.0 start)
  EXPECT(!u::land_on_whats_new("pm-v1.3.0", ""));           // uninstalled
  EXPECT(!u::land_on_whats_new("pm-v1.3.0", "pm-v1.2.0"));  // an older copy linked
}

#if !defined(_WIN32)  // a shell-script game, posix helpers (has, the program runner)
// Through the launcher: Inception installed at chi-v1.0.0, its page last seen at chi-v0.9.0, a release list with
// chi-v1.1.0 newer. The gear lands on WHAT'S NEW (the update to 1.0.0), showing 1.1.0's notes over nothing else
// (an update waiting: the versions after the installed one), and seen.txt now says 1.0.0. Opened again, it does
// not land; the notes are cached for an offline start.
TEST(sdl_program_launcher_whats_new_after_an_update) {
  namespace fs = std::filesystem;
  const std::string list =
      R"([{"tag_name": "chi-v1.1.0", "body": "## What's new\n\n- **Faster maps.**\n\n## Download\n\n- chi.zip", "assets": [)"
      R"({"name": "CHI-Rebuild-chi-v1.1.0-mac.dmg", "browser_download_url": "https://x.example/a", "size": 1},)"
      R"({"name": "CHI-Rebuild-chi-v1.1.0-x86_64.AppImage", "browser_download_url": "https://x.example/b", "size": 1},)"
      R"({"name": "CHI-Rebuild-chi-v1.1.0-win64.zip", "browser_download_url": "https://x.example/c", "size": 1}]},)"
      R"( {"tag_name": "chi-v1.0.0", "body": "The first release.", "assets": []},)"
      R"( {"tag_name": "chi-v0.9.0", "body": "A test release.", "assets": []}])";
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_whats_new";
  auto read = [](const std::string& f) {
    std::ifstream in(f);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir + "/api"), fs::create_directories(dir + "/games/chi"), fs::create_directories(dir + "/wd/whats-new");
  for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-remake-re"}) std::ofstream(dir + "/api/" + repo + ".json") << "[]";
  std::ofstream(dir + "/api/inception-re.json") << list;
  {
    std::ofstream sh(dir + "/games/chi/chi");
    sh << "#!/bin/sh\ncase \"$1\" in --status) echo '{\"kit\": 1, \"game\": \"inception\", \"version\": \"1.0.0\", \"files\": {\"state\": \"ready\"}, "
          "\"first_run\": {\"pending\": []}, \"needs\": [], \"setup\": 1}';; esac\nexit 0\n";
  }
  fs::permissions(dir + "/games/chi/chi", fs::perms::owner_all);
  std::ofstream(dir + "/games/chi/rebuild-game.txt") << "# x\ngame=chi\ntag=chi-v1.0.0\nfile=x\nsha256=x\nfrom=github\n";
  std::ofstream(dir + "/games/rebuild-games.txt") << "# x\n";
  std::ofstream(dir + "/wd/whats-new/seen.txt") << "chi\tchi-v0.9.0\nmw3\tv1.0.0\n";
  setenv("MW3_GAMES_API", ("file://" + dir + "/api/{repo}.json").c_str(), 1);
  setenv("MW3_GAMES_DIR", (dir + "/games").c_str(), 1);
  for (const char* other : {"MW3_GAME_BIN", "MW3_MW1_BIN", "MW3_MW1R_BIN", "MW3_CHI_BIN", "MW3_CHIRM_BIN"}) setenv(other, "", 1);
  auto shot = [&](const char* name) {  // the gear's page drawn once, the checks answered first (a shot's way)
    const std::string log = dir + "/" + name + ".log";
    int status = 0;
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--launcher-shot", dir + "/" + name + ".bmp", "--launcher-screen", "game:chi"}, log);
    const bool ok = waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    return std::make_pair(ok, read(log));
  };
  const auto [a_ok, a] = shot("first");
  const std::string seen = read(dir + "/wd/whats-new/seen.txt"), cache = read(dir + "/wd/whats-new/chi.json");
  std::printf("  seen after: %s", seen.c_str());
  EXPECT(a_ok && has(a, "page chi: WHAT'S NEW, updated from chi-v0.9.0 to chi-v1.0.0\n"));
  EXPECT(has(a, "screen game: SETTINGS, WHAT'S NEW, BACK\n"));
  EXPECT(has(a, "whats new: version: VERSION 1.1.0\n") && has(a, "whats new: item: \xe2\x80\xa2 Faster maps.\n"));
  EXPECT(!has(a, "VERSION 1.0.0") && !has(a, "chi.zip"));
  EXPECT(seen == "chi\tchi-v1.0.0\nmw3\tv1.0.0\n" && has(cache, "\"tag_name\": \"chi-v1.1.0\""));
  if (!a_ok || !has(a, "VERSION 1.1.0"))  // what the page and the checks said
    for (size_t at = 0; at < a.size();) {
      const size_t nl = std::min(a.find('\n', at), a.size());
      const std::string line = a.substr(at, nl - at);
      if (has(line, "whats new") || has(line, "games:") || has(line, "page chi")) std::printf("    %s\n", line.c_str());
      at = nl + 1;
    }
  const auto [b_ok, b] = shot("again");
  for (const char* k : {"MW3_GAMES_API", "MW3_GAMES_DIR", "MW3_GAME_BIN", "MW3_MW1_BIN", "MW3_MW1R_BIN", "MW3_CHI_BIN", "MW3_CHIRM_BIN"}) unsetenv(k);
  EXPECT(b_ok && !has(b, "WHAT'S NEW, updated") && has(b, "screen game: SETTINGS, WHAT'S NEW, ") && has(b, ", GAME FILES, BACK\n"));
}
#endif

#if !defined(_WIN32)
// WHAT'S NEW with the catalog's newest release (BT-97): Inception installed at chi-v1.0.0, the signed catalog naming
// chi-v1.2.0 (its notes, its files at the home's downloads address), the releases list holding 1.1.0 and 1.0.0. The
// start asks no list; the page, opened with an update waiting, asks it once for the versions between, and shows 1.2.0
// (the catalog's notes) over 1.1.0 (the list's). The first start only fetches and caches the catalog.
TEST(sdl_program_launcher_whats_new_asks_the_lists_on_opening) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_whats_new_latest";
  auto read = [](const std::string& f) {
    std::ifstream in(f);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir + "/api"), fs::create_directories(dir + "/games/chi"), fs::create_directories(dir + "/wd/whats-new");
  for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-remake-re"}) std::ofstream(dir + "/api/" + repo + ".json") << "[]";
  std::ofstream(dir + "/api/inception-re.json") << R"([{"tag_name": "chi-v1.1.0", "body": "- **Faster maps.**", "assets": []},)"
                                                    R"( {"tag_name": "chi-v1.0.0", "body": "The first release.", "assets": []}])";
  {
    std::ofstream sh(dir + "/games/chi/chi");
    sh << "#!/bin/sh\ncase \"$1\" in --status) echo '{\"kit\": 1, \"game\": \"inception\", \"version\": \"1.0.0\", \"files\": {\"state\": \"ready\"}, "
          "\"first_run\": {\"pending\": []}, \"needs\": [], \"setup\": 1}';; esac\nexit 0\n";
  }
  fs::permissions(dir + "/games/chi/chi", fs::perms::owner_all);
  std::ofstream(dir + "/games/chi/rebuild-game.txt") << "# x\ngame=chi\ntag=chi-v1.0.0\nfile=x\nsha256=x\nfrom=github\n";
  std::ofstream(dir + "/games/rebuild-games.txt") << "# x\n";
  std::string files;
  for (const char* n : {"CHI-Rebuild-chi-v1.2.0-mac.dmg", "CHI-Rebuild-chi-v1.2.0-x86_64.AppImage", "CHI-Rebuild-chi-v1.2.0-win64.zip"})
    files += std::string(files.empty() ? "" : ", ") + "{\"name\": \"" + n + "\", \"size\": 5, \"sha256\": \"" + std::string(64, 'a') + "\"}";
  std::ofstream(dir + "/catalog.json")
      << "{\"catalog\": 1, \"revision\": 4, \"homes\": [{\"key\": \"here\", \"releases\": \"file://" << dir << "/api/{repo}.json\", \"order\": 1, "
         "\"downloads\": \"file://" << dir << "/rel/{repo}/{tag}/{name}\"}], \"families\": [{\"key\": \"inception\", \"name\": \"Inception\", \"order\": 3}], "
         "\"games\": [{\"key\": \"chi\", \"family\": \"inception\", \"order\": 5, \"state\": \"released\", \"name\": \"Inception Rebuild\", \"title\": \"INCEPTION\", "
         "\"heading\": \"INCEPTION\", \"button\": \"INCEPTION\", \"description\": \"A line.\", \"repo\": \"inception-re\", \"tag_prefix\": \"chi-v\", "
         "\"program\": \"chi\", \"assets\": {\"windows\": \"CHI-Rebuild-{tag}-win64.zip\", \"mac\": \"CHI-Rebuild-{tag}-mac.dmg\", \"linux\": "
         "\"CHI-Rebuild-{tag}-x86_64.AppImage\"}, \"badge\": \"badge_inception.png\", \"min_launcher\": \"1.5.2\", \"latest\": {\"tag\": \"chi-v1.2.0\", "
         "\"notes\": \"- **Bigger maps.**\", \"files\": [" << files << "]}}]}";
  const std::vector<std::pair<std::string, std::string>> env{
      {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
      {"MW3_GAME_BIN", ""}, {"MW3_MW1_BIN", ""}, {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
  auto run = [&](const char* name, const char* screen) {
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const std::string log = dir + "/" + name + ".log";
    int status = 0;
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--launcher-shot", dir + "/" + name + ".bmp", "--launcher-screen", screen}, log);
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    const bool ok = waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    return std::make_pair(ok, read(log));
  };
  const auto [a_ok, a] = run("cache", "main");
  EXPECT(a_ok && has(a, "catalog: revision 4 cached"));
  std::ofstream(dir + "/wd/whats-new/seen.txt") << "chi\tchi-v0.9.0\n";  // the page lands on WHAT'S NEW
  const auto [b_ok, b] = run("page", "game:chi");
  for (size_t at = 0; at < b.size();) {
    const size_t nl = std::min(b.find('\n', at), b.size());
    const std::string line = b.substr(at, nl - at);
    if (has(line, "whats new: version") || has(line, "games: chi") || has(line, "page chi") || has(line, "notes: chi")) std::printf("    %s\n", line.c_str());
    at = nl + 1;
  }
  EXPECT(b_ok && has(b, "games: chi: chi-v1.2.0 from the catalog, nothing asked") && !has(b, "games: chi at "));
  EXPECT(has(b, "page chi: the notes since chi-v1.0.0 asked of its releases lists\n") && has(b, "notes: chi at file://"));
  EXPECT(has(b, "whats new: version: VERSION 1.2.0\n") && has(b, "whats new: version: VERSION 1.1.0\n") && !has(b, "VERSION 1.0.0"));
  EXPECT(b.find("VERSION 1.2.0") < b.find("VERSION 1.1.0") && has(b, "Bigger maps.") && has(b, "Faster maps."));
  const std::string cache = read(dir + "/wd/whats-new/chi.json");
  EXPECT(has(cache, "chi-v1.2.0") && has(cache, "chi-v1.1.0") && has(cache, "chi-v1.0.0"));  // all three kept
  if (!check::failures) fs::remove_all(dir, ec);
}
#endif

#if !defined(_WIN32)
#include "frontend/sdl/launcher_folder.h"
#include "rekit/portable.h"
// Portable (rekit/portable.h, 2026-11-30): a launcher with portable.txt beside it shares MW3's portable folder as it
// shares the usual one. Its write dir is <its folder>/MechWarrior 3/user-data, the folder the MW3 it installs there from
// the zip (portable.txt kept) finds for itself, so the two read and write one mw3.cfg, mw3.log and install/. Its own
// user-data holds the family record and the catalog cache. A launcher without it installs the same zip without
// portable.txt (the game keeps the user folder, as its launcher does), except into a folder that had one. The Mac reads the mark here through the kit's
// test build (REKIT_PORTABLE_ANY_SYSTEM).
TEST(launcher_portable_shares_mw3s_portable_folder) {
  namespace fs = std::filesystem;
  namespace u = upgrades::update;
  std::error_code ec;
  const fs::path top = fs::path(MW3_TEST_TMP) / "portable_launcher", L = top / "BattleTech", mw3 = L / "MechWarrior 3";
  fs::remove_all(top, ec);
  OWN_HOME(own, top / "own home");  // top / "home" stays unmade: nothing written there
  fs::create_directories(L, ec);
  std::vector<std::pair<std::string, std::string>> was;
  for (const char* n : {"REKIT_PORTABLE_ANY_SYSTEM", "MW3_USUAL_FOLDER", "MW3_GAMES_DIR", "HOME", "XDG_DATA_HOME"})
    was.push_back({n, std::getenv(n) ? std::getenv(n) : "\x01"});
  setenv("REKIT_PORTABLE_ANY_SYSTEM", "1", 1), setenv("HOME", (top / "home").c_str(), 1), setenv("XDG_DATA_HOME", (top / "home" / "share").c_str(), 1);
  unsetenv("MW3_USUAL_FOLDER"), unsetenv("MW3_GAMES_DIR");
  std::ofstream(L / rekit::kPortableMark) << "Keeps this copy's files in its folder.\n";
  const rekit::Portable p = rekit::portable_mode(L.string());
  rekit::use_portable(p);
  EXPECT(p.on && fs::path(p.data) == L / rekit::kPortableData);
  std::string wd;
  EXPECT(sdlfe::own::data_folder_at_start(&wd, false));
  std::printf("write dir %s\n", wd.c_str());
  EXPECT(fs::path(wd) == mw3 / rekit::kPortableData);
  // Nothing written past here outside the test's folder: with the portable branch broken the write dir is the real
  // user folder (SDL's pref path ignores HOME), which a break once wrote mw3.cfg into (2026-11-30).
  if (wd.rfind(top.string(), 0) != 0) {
    rekit::use_portable(rekit::Portable{});
    for (const auto& [n, v] : was) v == "\x01" ? unsetenv(n.c_str()) : setenv(n.c_str(), v.c_str(), 1);
    return;
  }
  EXPECT(fs::path(sdlfe::own::usual_folder("Pirate's Moon")) == L / "Pirate's Moon" / rekit::kPortableData);
  EXPECT(fs::path(sdlfe::games::family_place(u::game_at(sdlfe::kMw3At), false, nullptr)) == mw3);
  EXPECT(fs::path(sdlfe::catalog::cache_dir(wd)) == L / rekit::kPortableData / "catalog");
  EXPECT(fs::path(rekit::family_root_record_path()) == L / rekit::kPortableData / rekit::kFamilyRootRecord);
  // The launcher's start makes its write dir and writes there first: the game's folder holds only user-data.
  fs::create_directories(wd, ec);
  std::ofstream(fs::path(wd) / "mw3.cfg") << "install=" << (fs::path(wd) / "install").string() << "\n";
  std::ofstream(fs::path(wd) / "mw3launcher.log") << "the launcher's log\n";
  fs::create_directories(fs::path(wd) / "install", ec);
  std::ofstream(fs::path(wd) / "install" / "mw3-install.txt") << "the launcher's copy of the original files\n";
  // MW3 from its zip into its folder: the user-data there doesn't stop it, and stays.
  const std::string zip = (top / "MW3-alone-v1.8.3-win64.zip").string();
  {
    archive* a = archive_write_new();
    archive_write_set_format_zip(a);
    archive_write_open_filename(a, zip.c_str());
    const std::vector<std::pair<std::string, std::string>> entries = {
        {"MechWarrior 3/mw3", std::string("a program MW3-PROGRAM-") + "VERSION:v1.8.3" + '\0' + " more"},
        {"MechWarrior 3/portable.txt", "Keeps this copy's files in its folder.\n"}};
    for (const auto& [path, bytes] : entries) {
      archive_entry* e = archive_entry_new();
      archive_entry_set_pathname(e, path.c_str());
      archive_entry_set_size(e, static_cast<la_int64_t>(bytes.size()));
      archive_entry_set_filetype(e, AE_IFREG);
      archive_entry_set_perm(e, 0755);
      archive_write_header(a, e);
      archive_write_data(a, bytes.data(), bytes.size());
      archive_entry_free(e);
    }
    archive_write_close(a);
    archive_write_free(a);
  }
  const sdlfe::games::Done d = sdlfe::games::install_file((top / "games").string(), [&](u::Game) { return mw3.string(); }, zip, "", nullptr);
  std::printf("portable launcher's install: %s\n", d.words.c_str());
  EXPECT(d.ok && d.game == u::game_at(sdlfe::kMw3At) && fs::is_regular_file(mw3 / "mw3", ec) && fs::is_regular_file(mw3 / rekit::kPortableMark, ec));
  // MW3's own folder as its start finds it (portable_mode beside its program, plan-portable.md): the launcher's.
  const rekit::Portable g = rekit::portable_mode(mw3.string());
  EXPECT(g.on && fs::path(g.data) == fs::path(wd));
  std::ifstream cfg(fs::path(g.data) / "mw3.cfg");
  std::string line;
  std::getline(cfg, line);
  EXPECT(line == "install=" + (fs::path(wd) / "install").string());
  EXPECT(fs::is_regular_file(fs::path(g.data) / "mw3launcher.log", ec) && fs::is_regular_file(fs::path(g.data) / "install" / "mw3-install.txt", ec));
  // The same zip by a launcher without portable.txt: the game without it.
  rekit::use_portable(rekit::Portable{});
  const fs::path other = top / "setup" / "MechWarrior 3";
  const sdlfe::games::Done d2 = sdlfe::games::install_file((top / "games2").string(), [&](u::Game) { return other.string(); }, zip, "", nullptr);
  std::printf("usual launcher's install: %s\n", d2.words.c_str());
  EXPECT(d2.ok && fs::is_regular_file(other / "mw3", ec) && !fs::exists(other / rekit::kPortableMark, ec));
  // An update keeps what the folder had (the lead, 2026-11-30): a copy the player made portable stays portable.
  std::ofstream(other / rekit::kPortableMark) << "the player's\n";
  const sdlfe::games::Done d3 = sdlfe::games::install_file((top / "games2").string(), [&](u::Game) { return other.string(); }, zip, "", nullptr);
  std::printf("usual launcher's update of a portable copy: %s\n", d3.words.c_str());
  EXPECT(d3.ok && fs::is_regular_file(other / rekit::kPortableMark, ec));
  // And the copy the portable launcher installed (its portable.txt in the copy's file list), updated by a usual one: still
  // portable, its user-data as it was.
  const sdlfe::games::Done d4 = sdlfe::games::install_file((top / "games").string(), [&](u::Game) { return mw3.string(); }, zip, "", nullptr);
  std::printf("usual launcher's update of the portable launcher's copy: %s\n", d4.words.c_str());
  EXPECT(d4.ok && fs::is_regular_file(mw3 / rekit::kPortableMark, ec) && rekit::portable_mode(mw3.string()).on &&
         fs::is_regular_file(fs::path(wd) / "mw3launcher.log", ec));
  bool own_empty = true;  // the helper's folders hold no file either
  for (fs::recursive_directory_iterator it(own.home(), ec), end; !ec && it != end; it.increment(ec)) own_empty &= !it->is_regular_file(ec);
  EXPECT(!fs::exists(top / "home", ec) && own_empty);  // nothing in the user folders
  for (const auto& [n, v] : was) v == "\x01" ? unsetenv(n.c_str()) : setenv(n.c_str(), v.c_str(), 1);
  fs::remove_all(top, ec);
}
#endif

// BT-177: every name of the launcher's on a player's disk is the family's (family.json). BattleTech's are the ones its
// installed copies already use, and the kit's, which the games use. A second family's launcher looks only in its own
// folders, with BattleTech's beside them.
#include "frontend/sdl/launcher_pick_start.h"
#include "rekit/family.h"
TEST(launcher_family_names_its_own_folders) {
  namespace fs = std::filesystem;
  namespace ps = sdlfe::pick_start;
  const sdlfe::family::Family& f = sdlfe::family::get();
  EXPECT(f.name == "BattleTech" && f.own_folder == "MechWarrior 3" && f.settings_file == "mw3.cfg");
  EXPECT(f.program == "mw3launcher" && f.env_prefix == "MW3_" && f.setup_app_id == "5C4ADD42-A118-4624-8CE2-61B0AEDE2BB3");
  struct Back {
    ~Back() { rekit::use_family(rekit::kBattleTechFamily); }
  } back;
  sdlfe::family::tell_kit();
  const rekit::Family &told = rekit::family(), &kit = rekit::kBattleTechFamily;
  EXPECT(&told != &kit && std::string(told.folder) == kit.folder && told.old_folder && std::string(told.old_folder) == kit.old_folder);
  EXPECT(std::string(told.root_record) == kit.root_record && std::string(told.launcher) == kit.launcher);
  EXPECT(std::string(told.example_root) == kit.example_root && told.theme == kit.theme);
  EXPECT(fs::path(sdlfe::own::usual_folder()).filename() == "MechWarrior 3" && sdlfe::own::data_game().title == "MechWarrior 3" &&
         sdlfe::own::data_game().configs == std::vector<std::string>{"mw3.cfg"});

  std::error_code ec;
  const fs::path root = fs::u8path(MW3_TEST_TMP_ROOT) / "launcher-second-family";
  fs::remove_all(root, ec);
#if !defined(_WIN32)
  // A start with no folder named makes the launcher's and Pirate's Moon's, as installed copies have them, and no other.
  {
    fs::create_directories(root / "pref", ec);
    OWN_HOME(own, root / "home");
    const std::string was = std::getenv("MW3_PREF_ROOT");
    setenv("MW3_PREF_ROOT", (root / "pref").c_str(), 1), setenv("MW3_LAUNCHER_FRAMES", "3", 1);
    int status = 0;
    const pid_t pid = spawn_launcher({"--hidden", "--nosound", "--window", "640x480"}, (root / "start.log").string());
    EXPECT(waited(pid, &status, 60) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    setenv("MW3_PREF_ROOT", was.c_str(), 1), unsetenv("MW3_LAUNCHER_FRAMES");
    std::string made;
    std::set<std::string> names;
    for (const auto& e : fs::directory_iterator(root / "pref", ec)) names.insert(e.path().filename().string());
    for (const auto& e : fs::directory_iterator(root / "pref" / "BattleTech", ec)) names.insert("BattleTech/" + e.path().filename().string());
    for (const std::string& n : names) made += n + "|";
    std::printf("  a start made %s\n", made.c_str());
    EXPECT(made == "BattleTech|BattleTech/MechWarrior 3|BattleTech/Pirate's Moon|");
  }
#endif
  upgrades::update::Game mw3 = {};
  EXPECT(upgrades::update::game_of_key("mw3", &mw3));
  const std::string game = "MechWarrior 3";  // the same game's name in both families' folders
  for (const char* family : {"BattleTech", "Zephyr Works"})
    for (const char* at : {"programs", "all", "apps"}) fs::create_directories(root / at / family / game, ec);
  const fs::path games = root / "BattleTech" / "games", older = root / "MicroProse" / "BattleTech" / "games";
  fs::create_directories(older, ec);
  std::ofstream(older / "x") << "x";
  ps::Looks win, mac;
  win.os = ps::Os::kWindows, win.user_programs = (root / "programs").u8string();
  mac.os = ps::Os::kMac, mac.applications = (root / "apps").u8string();
  const auto in = [&](const char* at, const char* family) { return (root / at / family / game).u8string(); };
  EXPECT(ps::find(mw3, win).path.rfind(in("programs", "BattleTech"), 0) == 0 && ps::find(mw3, mac).path.rfind(in("apps", "BattleTech"), 0) == 0);
  EXPECT(fs::path(sdlfe::games::root_moved(games.string(), "")) == older);  // a development build reads the older one in place
  static constexpr rekit::Family kZephyr{"Zephyr Works", nullptr, "zephyr-root.txt", "Zephyr launcher", "C:/Games/Zephyr"};
  rekit::use_family(kZephyr);
  EXPECT(ps::find(mw3, win).path.rfind(in("programs", "Zephyr Works"), 0) == 0 && ps::find(mw3, mac).path.rfind(in("apps", "Zephyr Works"), 0) == 0);
  win.user_programs.clear(), win.program_files = (root / "all").u8string();
  EXPECT(ps::find(mw3, win).path.rfind(in("all", "Zephyr Works"), 0) == 0);
  EXPECT(fs::path(sdlfe::games::root_moved(games.string(), "")) == games);
  fs::remove_all(root, ec);
}

// The LINK picker's start (launcher_pick_start.h, 2026-11-30): each platform's places with stand-ins (folders under the
// test's own; a stand-in registry and LaunchServices list; looks() never called, so nothing of this computer is read),
// each one added above the last and taking over, the program preselected where the platform's picker shows a name.
TEST(launcher_pick_start_places_in_order) {
  namespace ps = sdlfe::pick_start;
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path root = fs::u8path(MW3_TEST_TMP_ROOT) / "pick-start";
  fs::remove_all(root, ec);
  fs::create_directories(root, ec);
  upgrades::update::Game mw3 = {}, pm = {};
  EXPECT(upgrades::update::game_of_key("mw3", &mw3) && upgrades::update::game_of_key("pm", &pm));
  auto dir = [&](const fs::path& d) { fs::create_directories(d, ec); return d; };
  auto file = [&](const fs::path& f) { fs::create_directories(f.parent_path(), ec); std::ofstream(f).put('x'); return f; };
  auto folder = [](const fs::path& d, char sep) { return d.u8string() + sep; };
  auto is = [](const ps::Start& s, const std::string& path, const char* source) {
    const bool ok = s.path == path && s.source.rfind(source, 0) == 0;
    if (!ok) std::printf("  start: %s (%s), not %s (%s)\n", s.path.c_str(), s.source.c_str(), path.c_str(), source);
    return ok;
  };

  // Windows: its Setup, the family folder (for me, all users), an earlier Setup's folder, the recorded family folder's
  // game folder and itself, Program Files.
  std::map<std::string, std::string> registry;  // the stand-in uninstall entries: InstallLocation by key name
  const fs::path w = root / "win", up = w / "Programs", pf = w / "Program Files", fam = w / "Games" / "BattleTech";
  ps::Looks win;
  win.os = ps::Os::kWindows;
  win.setup_location = [&](const std::string& key) { auto it = registry.find(key); return it == registry.end() ? std::string() : it->second; };
  win.user_programs = up.u8string(), win.program_files = pf.u8string(), win.family_root = fam.u8string();
  EXPECT(is(ps::find(mw3, win), "", "none of its places"));
  dir(pf);
  EXPECT(is(ps::find(mw3, win), folder(pf, '\\'), "Program Files"));
  dir(fam);
  EXPECT(is(ps::find(mw3, win), folder(fam, '\\'), "the recorded family folder"));
  dir(fam / "MechWarrior 3");
  EXPECT(is(ps::find(mw3, win), folder(fam / "MechWarrior 3", '\\'), "the recorded family folder's game folder"));
  dir(pf / "MechWarrior 3 Rebuild");
  EXPECT(is(ps::find(mw3, win), folder(pf / "MechWarrior 3 Rebuild", '\\'), "an earlier Setup's folder"));
  EXPECT(is(ps::find(pm, win), folder(fam, '\\'), "the recorded family folder"));  // another game's names: not its own
  dir(up / "MechWarrior 3 Rebuild");
  EXPECT(is(ps::find(mw3, win), folder(up / "MechWarrior 3 Rebuild", '\\'), "an earlier Setup's folder"));
  dir(pf / "BattleTech" / "MechWarrior 3");
  EXPECT(is(ps::find(mw3, win), folder(pf / "BattleTech" / "MechWarrior 3", '\\'), "the family folder (all users)"));
  const fs::path me_exe = file(up / "BattleTech" / "MechWarrior 3" / "mw3.exe");
  EXPECT(is(ps::find(mw3, win), me_exe.u8string(), "the family folder (only for me)"));  // the program preselected
  // A Setup's folder without the program (the shared AppId's may be an old launcher's) is passed over.
  file(w / "old launcher" / "mw3launcher.exe");
  registry["{920C98A6-550D-41A3-839E-540B93B8F40D}_is1"] = (w / "old launcher").u8string();
  EXPECT(is(ps::find(mw3, win), me_exe.u8string(), "the family folder (only for me)"));
  const fs::path shared_exe = file(w / "shared" / "mw3.exe");
  registry["{920C98A6-550D-41A3-839E-540B93B8F40D}_is1"] = (w / "shared").u8string();
  EXPECT(is(ps::find(mw3, win), shared_exe.u8string(), "its Setup {920C98A6"));
  const fs::path alone_exe = file(w / "alone" / "mw3.exe");
  registry["{8C7000EA-0732-4C93-ACD2-A39F84FC8CCD}_is1"] = (w / "alone").u8string();
  EXPECT(is(ps::find(mw3, win), alone_exe.u8string(), "its Setup {8C7000EA"));
  EXPECT(is(ps::find(pm, win), folder(fam, '\\'), "the recorded family folder"));  // MechWarrior 3's Setups are not its

  // Mac: the app by its bundle id (only one holding the game's program), the family folder, the recorded family
  // folder's game folder, Applications.
  std::vector<std::string> by_id;
  const fs::path m = root / "mac", apps = m / "Applications", mfam = m / "home" / "Applications" / "BattleTech";
  ps::Looks mac;
  mac.os = ps::Os::kMac;
  mac.apps_by_id = [&](const std::string& id) { return id == "com.owenmorgan.mw3rebuild" ? by_id : std::vector<std::string>{}; };
  mac.applications = apps.u8string(), mac.family_root = mfam.u8string();
  EXPECT(is(ps::find(mw3, mac), "", "none of its places"));
  dir(apps);
  EXPECT(is(ps::find(mw3, mac), folder(apps, '/'), "Applications"));
  dir(mfam / "MechWarrior 3");
  EXPECT(is(ps::find(mw3, mac), folder(mfam / "MechWarrior 3", '/'), "the recorded family folder's game folder"));
  const fs::path game_app = m / "Applications" / "BattleTech" / "MechWarrior 3" / "MechWarrior 3.app";
  file(game_app / "Contents" / "MacOS" / "mw3");
  EXPECT(is(ps::find(mw3, mac), game_app.u8string(), "the family folder"));  // the app preselected
  const fs::path launcher_app = m / "Elsewhere" / "MechWarrior 3.app", moved_app = m / "Elsewhere" / "Moved" / "MechWarrior 3.app";
  file(launcher_app / "Contents" / "MacOS" / "mw3launcher");  // the launcher's app has the same bundle id
  by_id = {launcher_app.u8string()};
  EXPECT(is(ps::find(mw3, mac), game_app.u8string(), "the family folder"));
  file(moved_app / "Contents" / "MacOS" / "mw3");
  by_id = {launcher_app.u8string(), moved_app.u8string()};
  EXPECT(is(ps::find(mw3, mac), moved_app.u8string(), "its bundle id"));
  // One in an Applications folder before others, whatever LaunchServices' order (it lists every copy it has seen).
  const fs::path kept_app = m / "home" / "Applications" / "Mine" / "MechWarrior 3.app";
  file(kept_app / "Contents" / "MacOS" / "mw3");
  mac.home = (m / "home").u8string();
  by_id = {launcher_app.u8string(), moved_app.u8string(), kept_app.u8string()};
  EXPECT(is(ps::find(mw3, mac), kept_app.u8string(), "its bundle id"));

  // Linux: the family folder's game folder, the family folder, home; a folder only (the portal takes no file).
  const fs::path l = root / "linux", home = l / "home", lfam = home / "BattleTech";
  ps::Looks lin;
  lin.os = ps::Os::kLinux;
  lin.family_root = lfam.u8string(), lin.home = home.u8string();
  EXPECT(is(ps::find(mw3, lin), "", "none of its places"));
  dir(home);
  EXPECT(is(ps::find(mw3, lin), folder(home, '/'), "home"));
  dir(lfam);
  EXPECT(is(ps::find(mw3, lin), folder(lfam, '/'), "the family folder"));
  file(lfam / "MechWarrior 3" / "MW3-alone-v1.8.4-x86_64.AppImage");
  EXPECT(is(ps::find(mw3, lin), folder(lfam / "MechWarrior 3", '/'), "the family folder's game folder"));

  // MechCommander Gold Rebuild (BT-101): its Setup's AppId and its app's bundle id. It is a fetched catalog's eighth
  // game (the repo's own catalog), so in a child: a catalog put in use is never taken back.
#if !defined(_WIN32)
  const fs::path mcg_exe = file(w / "mcg setup" / "mcg.exe");
  registry["{1E7506F5-407B-4D1C-BB84-5DD7E52AB2EB}_is1"] = (w / "mcg setup").u8string();
  const fs::path mcg_app = m / "home" / "Applications" / "Mine" / "MechCommander Gold Rebuild.app";
  file(mcg_app / "Contents" / "MacOS" / "mcg");
  ps::Looks mcg_mac = mac;
  mcg_mac.apps_by_id = [&](const std::string& id) { return id == "io.github.mechcommanderre.mcg" ? std::vector<std::string>{mcg_app.u8string()} : std::vector<std::string>{}; };
  std::ifstream in(std::string(MW3_ASSETS_FOR_TESTS) + "/../catalog/games.json", std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  std::fflush(stdout);
  const pid_t kid = fork();
  if (kid == 0) {
    upgrades::update::Catalog c;
    std::string why;
    upgrades::update::Game mcg = {};
    int code = upgrades::update::parse_catalog(text, &c, &why) && upgrades::update::replace_catalog(c) ? 0 : 2;
    if (!code) code = upgrades::update::game_of_key("mcg", &mcg) ? 0 : 3;
    if (!code) code = is(ps::find(mcg, win), mcg_exe.u8string(), "its Setup {1E7506F5") ? 0 : 4;
    if (!code) code = is(ps::find(mcg, mcg_mac), mcg_app.u8string(), "its bundle id") ? 0 : 5;
    std::fflush(stdout);
    _exit(code);
  }
  int status = -1;
  EXPECT(kid > 0 && waitpid(kid, &status, 0) == kid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
#endif
  fs::remove_all(root, ec);
}

// Taskbar pins (launcher_pins.h, 2026-11-30): a Setup run over the shoulder leaves the user's pins going to the old,
// removed launcher, and its next start points them here. Only a pin to a missing mw3launcher.exe that is not this one.
#include "frontend/sdl/launcher_pins.h"
TEST(launcher_pins_to_a_missing_launcher_only) {
  using sdlfe::pins::needs_repoint;
  using sdlfe::pins::Root;
  const Root here = Root::local;
  const std::string own = "C:\\Users\\p\\AppData\\Local\\Programs\\BattleTech\\mw3launcher.exe";
  EXPECT(needs_repoint("C:\\Program Files\\BattleTech\\mw3launcher.exe", false, here, own));
  EXPECT(needs_repoint("C:/PROGRAM FILES/BattleTech/MW3Launcher.EXE", false, here, own));  // any case, either slash
  EXPECT(!needs_repoint("C:\\Program Files\\BattleTech\\mw3launcher.exe", true, here, own));  // still there: the player's
  EXPECT(!needs_repoint("C:\\Program Files\\BattleTech\\mw3.exe", false, here, own));  // a game's pin, not ours
  EXPECT(!needs_repoint("C:\\Old\\mw3launcher.exe.bak", false, here, own) && !needs_repoint("C:\\Old\\notmw3launcher.exe", false, here, own));
  EXPECT(!needs_repoint("c:/users/P/AppData/Local/Programs/BattleTech/MW3LAUNCHER.exe", false, here, own));  // this one
  EXPECT(!needs_repoint("", false, here, own) && !needs_repoint("C:\\Old\\mw3launcher.exe", false, here, ""));
  // Unreachable is not gone: a portable copy on an unplugged USB drive (a letter not mounted now), a mapped network
  // drive, a \\server\ share (even said to be local) are left.
  EXPECT(!needs_repoint("F:\\BattleTech\\mw3launcher.exe", false, Root::absent, own));
  EXPECT(!needs_repoint("Z:\\Games\\BattleTech\\mw3launcher.exe", false, Root::remote, own));
  EXPECT(!needs_repoint("\\\\server\\games\\BattleTech\\mw3launcher.exe", false, here, own));
  EXPECT(!needs_repoint("//server/games/BattleTech/mw3launcher.exe", false, here, own));
}

#if defined(_WIN32)
#include <windows.h>
#include <objbase.h>
#include <shobjidl.h>
#undef near
#undef far
#undef small
namespace fs = std::filesystem;
namespace {
bool make_link(const fs::path& lnk, const fs::path& target, const std::wstring& icon = L"") {
  IShellLinkW* link = nullptr;
  if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&link)))) return false;
  link->SetPath(target.wstring().c_str());
  link->SetWorkingDirectory(target.parent_path().wstring().c_str());
  link->SetIconLocation(icon.empty() ? target.wstring().c_str() : icon.c_str(), 0);
  IPersistFile* file = nullptr;
  bool ok = SUCCEEDED(link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&file)));
  if (ok) ok = SUCCEEDED(file->Save(lnk.wstring().c_str(), TRUE)), file->Release();
  link->Release();
  return ok;
}
struct Link { std::string target, dir, icon; };
Link read_link(const fs::path& lnk) {
  Link out;
  IShellLinkW* link = nullptr;
  if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&link)))) return out;
  IPersistFile* file = nullptr;
  if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&file)))) {
    wchar_t buf[2048] = {};
    int index = 0;
    if (SUCCEEDED(file->Load(lnk.wstring().c_str(), STGM_READ))) {
      if (SUCCEEDED(link->GetPath(buf, 2048, nullptr, 0))) out.target = fs::path(buf).u8string();
      buf[0] = 0;
      if (SUCCEEDED(link->GetWorkingDirectory(buf, 2048))) out.dir = fs::path(buf).u8string();
      buf[0] = 0;
      if (SUCCEEDED(link->GetIconLocation(buf, 2048, &index))) out.icon = fs::path(buf).u8string();
    }
    file->Release();
  }
  link->Release();
  return out;
}
bool same_path(const std::string& a, const fs::path& b) {
  std::string x = a, y = b.u8string();
  for (std::string* s : {&x, &y})
    for (char& c : *s) c = c == '/' ? '\\' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return x == y;
}
}  // namespace

// Real shortcut files in a scratch folder: only the one to a missing launcher changes (its folder and icon too), and a
// twin (a stand-in AppId) never looks at the user's own pins.
TEST(launcher_pins_repointed_on_windows) {
  std::error_code ec;
  const fs::path dir = fs::u8path(MW3_TEST_TMP_ROOT) / "pins-test";
  fs::remove_all(dir, ec);
  fs::create_directories(dir / "pins", ec);
  fs::create_directories(dir / "here", ec);
  fs::create_directories(dir / "new", ec);
  const fs::path own = dir / "new" / "mw3launcher.exe", here = dir / "here" / "mw3launcher.exe";
  const fs::path gone = dir / "gone" / "mw3launcher.exe", game = dir / "gone" / "mw3.exe";
  std::ofstream(own).put('x');
  std::ofstream(here).put('x');
  const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  EXPECT(make_link(dir / "pins" / "BattleTech.lnk", gone) && make_link(dir / "pins" / "Other copy.lnk", here) &&
         make_link(dir / "pins" / "MechWarrior 3.lnk", game) && make_link(dir / "pins" / "This one.lnk", own));
  EXPECT(sdlfe::pins::repoint_missing((dir / "pins").u8string(), own.u8string()) == 1);
  const Link a = read_link(dir / "pins" / "BattleTech.lnk");
  std::printf("  BattleTech.lnk: %s (in %s, icon %s)\n", a.target.c_str(), a.dir.c_str(), a.icon.c_str());
  EXPECT(same_path(a.target, own) && same_path(a.dir, own.parent_path()) && same_path(a.icon, own));
  EXPECT(same_path(read_link(dir / "pins" / "Other copy.lnk").target, here));
  // Its icon stored with a variable, as a shell may write it: still the gone copy's, so it follows too.
  _putenv_s("MW3_PINS_TEST_GONE", (dir / "gone2").u8string().c_str());
  EXPECT(make_link(dir / "pins" / "Env icon.lnk", dir / "gone2" / "mw3launcher.exe", L"%MW3_PINS_TEST_GONE%\\mw3launcher.exe"));
  EXPECT(sdlfe::pins::repoint_missing((dir / "pins").u8string(), own.u8string()) == 1);
  const Link e = read_link(dir / "pins" / "Env icon.lnk");
  std::printf("  Env icon.lnk: %s (icon %s)\n", e.target.c_str(), e.icon.c_str());
  EXPECT(same_path(e.target, own) && same_path(e.icon, own));
  _putenv_s("MW3_PINS_TEST_GONE", "");
  EXPECT(same_path(read_link(dir / "pins" / "MechWarrior 3.lnk").target, game));
  EXPECT(same_path(read_link(dir / "pins" / "This one.lnk").target, own));
  EXPECT(sdlfe::pins::repoint_missing((dir / "pins").u8string(), own.u8string()) == 0);  // once only

  // The drive a target is on: this one local, a letter nothing is mounted on absent, a share remote; a pin to the
  // unmounted letter is left.
  using sdlfe::pins::Root;
  EXPECT(sdlfe::pins::root_of(own.u8string()) == Root::local);
  EXPECT(sdlfe::pins::root_of("\\\\server\\games\\mw3launcher.exe") == Root::remote);
  const DWORD mounted = GetLogicalDrives();
  char free_letter = 0;
  for (char l = 'Z'; l >= 'D' && !free_letter; --l)
    if (!(mounted & (1u << (l - 'A')))) free_letter = l;
  EXPECT(free_letter != 0);
  if (free_letter) {
    const std::string away = std::string(1, free_letter) + ":\\BattleTech\\mw3launcher.exe";
    std::printf("  unmounted drive: %s\n", away.c_str());
    EXPECT(sdlfe::pins::root_of(away) == Root::absent);
    EXPECT(make_link(dir / "pins" / "On a USB drive.lnk", fs::u8path(away)));
    EXPECT(sdlfe::pins::repoint_missing((dir / "pins").u8string(), own.u8string()) == 0);
    EXPECT(same_path(read_link(dir / "pins" / "On a USB drive.lnk").target, fs::u8path(away)));
  }
  if (SUCCEEDED(init)) CoUninitialize();

  // Where the start looks: a check's folder when named; never the user's own for a twin.
  const char* had_pins = std::getenv("MW3_PINS_DIR");
  const char* had_id = std::getenv("MW3_LAUNCHER_APP_ID");
  const std::string keep_pins = had_pins ? had_pins : "", keep_id = had_id ? had_id : "";
  _putenv_s("MW3_PINS_DIR", "");
  _putenv_s("MW3_LAUNCHER_APP_ID", "");
  const std::string usual = sdlfe::pins::start_dir();
  std::printf("  usual pins folder: %s\n", usual.c_str());
  EXPECT(usual.find("\\User Pinned\\TaskBar") != std::string::npos);  // has() is posix-only here
  _putenv_s("MW3_LAUNCHER_APP_ID", "B7E5F001-1A2B-4C3D-8E4F-5A6B7C8D9E01");
  EXPECT(sdlfe::pins::start_dir().empty());
  _putenv_s("MW3_PINS_DIR", (dir / "pins").u8string().c_str());
  EXPECT(sdlfe::pins::start_dir() == (dir / "pins").u8string());
  _putenv_s("MW3_PINS_DIR", keep_pins.c_str());
  _putenv_s("MW3_LAUNCHER_APP_ID", keep_id.c_str());
  fs::remove_all(dir, ec);
}
#endif

#if !defined(_WIN32)
// The status checks at the start run at once, one thread a game (2026-11-30, a player's Mac log: "chi: status no
// answer (it did not start (posix_spawn() failed: Bad file descriptor))"). SDL's POSIX spawn lists the descriptors
// open without close-on-exec and asks the child to close each; one another thread closes first (a check's own pipe
// end once its child has started, any file read meanwhile) fails the spawn on macOS. Eight checks at once, 25 rounds,
// with a thread opening and closing a file meanwhile: every check starts and answers.
TEST(launcher_status_checks_at_once_all_start) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/status_at_once";
  fs::create_directories(dir, ec);
  const std::string bin = dir + "/game";
  std::ofstream(bin) << "#!/bin/sh\necho '{\"kit\": 1, \"game\": \"btx\", \"version\": \"1.0.0\", \"files\": {\"state\": \"ready\", "
                        "\"where\": \"/x\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'\n";
  fs::permissions(bin, fs::perms::owner_all, ec);
  std::atomic<bool> busy{true};
  std::thread files([&] {  // another thread's reads, as the launcher's catalog, counts and log threads make
    while (busy) {
      const int fd = ::open("/dev/null", O_RDONLY);  // no close-on-exec, as fopen and ifstream open
      if (fd >= 0) ::close(fd);
    }
  });
  std::atomic<int> answered{0};
  std::mutex mu;
  std::vector<std::string> failed;
  for (int round = 0; round < 25; ++round) {
    std::vector<std::thread> at_once;
    for (int t = 0; t < 8; ++t)
      at_once.emplace_back([&] {
        rekit::Status s;
        std::string why;
        if (sdlfe::games::kit_status(bin, &s, {}, 10, &why) && s.version == "1.0.0") return void(++answered);
        std::lock_guard<std::mutex> l(mu);
        failed.push_back(why);
      });
    for (std::thread& t : at_once) t.join();
  }
  busy = false;
  files.join();
  std::printf("  %d of 200 answered, %zu failed\n", answered.load(), failed.size());
  for (size_t i = 0; i < failed.size() && i < 5; ++i) std::printf("    %s\n", failed[i].c_str());
  EXPECT(answered == 200 && failed.empty());
}

// Every file the launcher has open marked close-on-exec before a start (BT-131, docs/launcher.md, Starting programs):
// files and a pipe opened without it (as fopen and ifstream open) are marked; stdin, stdout and stderr are left as they
// are. The child still gets what it is handed by SDL's dup2 (sdl_program_launcher_says_why_a_game_failed_at_its_start:
// a game's output file).
TEST(launcher_keeps_its_files_from_children) {
  std::vector<int> fds;
  for (int i = 0; i < 3; ++i) fds.push_back(::open("/dev/null", O_RDONLY));
  int p[2] = {-1, -1};
  EXPECT(::pipe(p) == 0);
  fds.push_back(p[0]), fds.push_back(p[1]);
  int std_was[3];
  for (int fd = 0; fd < 3; ++fd) std_was[fd] = fcntl(fd, F_GETFD);
  for (const int fd : fds) EXPECT(fd > 2 && !(fcntl(fd, F_GETFD) & FD_CLOEXEC));
  const int marked = sdlfe::keep_files_from_children();
  std::printf("  %d marked\n", marked);
  EXPECT(marked >= 5);
  for (const int fd : fds) EXPECT(fcntl(fd, F_GETFD) & FD_CLOEXEC);
  for (int fd = 0; fd < 3; ++fd) EXPECT(fcntl(fd, F_GETFD) == std_was[fd]);
  EXPECT(sdlfe::keep_files_from_children() == 0);  // nothing left to mark
  for (const int fd : fds) ::close(fd);
}

// Starts while other threads hold files open and close them (BT-131): four threads each holding a file 20 ms, eight
// starts at once, 25 rounds, at a player's open-file limit: every start answers; the starts tried again are said. The
// race is rarer here than in the launcher (whose main thread opens its fonts while the checks start): the launcher's
// own count is in docs/launcher.md, Starting programs.
TEST(launcher_starts_first_time_while_files_close) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/starts_while_files_close";
  fs::create_directories(dir, ec);
  const std::string bin = dir + "/game";
  std::ofstream(bin) << "#!/bin/sh\necho '{\"kit\": 1, \"game\": \"btx\", \"version\": \"1.0.0\", \"files\": {\"state\": \"ready\", "
                        "\"where\": \"/x\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'\n";
  fs::permissions(bin, fs::perms::owner_all, ec);
  std::atomic<bool> busy{true};
  std::vector<std::thread> holders;
  for (int h = 0; h < 4; ++h)
    holders.emplace_back([&, h] {
      std::this_thread::sleep_for(std::chrono::milliseconds(5 * h));  // staggered
      while (busy) {
        const int fd = ::open(bin.c_str(), O_RDONLY);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        if (fd >= 0) ::close(fd);
      }
    });
  rlimit was{};
  getrlimit(RLIMIT_NOFILE, &was);
  rlimit low = was;
  low.rlim_cur = 256;  // a Mac player's (Finder's): SDL's walk to a shell's 1048576 takes 0.17 s a start
  setrlimit(RLIMIT_NOFILE, &low);
  const int before = sdlfe::start_retries();
  std::atomic<int> answered{0};
  for (int round = 0; round < 25; ++round) {
    std::vector<std::thread> at_once;
    for (int t = 0; t < 8; ++t)
      at_once.emplace_back([&] {
        rekit::Status s;
        std::string why;
        if (sdlfe::games::kit_status(bin, &s, {}, 10, &why) && s.version == "1.0.0") ++answered;
      });
    for (std::thread& t : at_once) t.join();
  }
  busy = false;
  for (std::thread& t : holders) t.join();
  setrlimit(RLIMIT_NOFILE, &was);
  const int retries = sdlfe::start_retries() - before;
  std::printf("  %d of 200 answered, %d starts tried again\n", answered.load(), retries);
  EXPECT(answered == 200);
  if (!check::failures) fs::remove_all(dir, ec);
}
#endif

#if !defined(_WIN32)  // posix_spawn, waitpid
// The crash box (crash_report.cpp): its words name the family's box_title (family.json, BT-94). A check run
// (MW3_CRASH_TEST) crashes at the report's install and prints the box's words in place of the box, then exits 70.
TEST(sdl_program_launcher_crash_box_names_the_family) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_crash_box";
  fs::remove_all(dir, ec);
  fs::create_directories(dir + "/wd", ec);
  for (const char* kind : {"segv", "abort"}) {
    setenv("MW3_CRASH_TEST", kind, 1);
    const std::string log = dir + "/" + kind + ".log";
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "640x480", "--nosound"}, log);
    unsetenv("MW3_CRASH_TEST");
    int status = 0;
    EXPECT(waited(pid, &status, 60) && WIFEXITED(status) && WEXITSTATUS(status) == 70);
    std::ifstream in(log, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::string reason = std::string(kind) == "segv" ? "segmentation fault" : "aborted";
    EXPECT(has(text, ("crash box: MechWarrior 3 crashed (" + reason + ").\n\nThe log is " + dir + "/wd/mw3launcher.log\n").c_str()));
    std::printf("  %s: %s\n", kind, text.find("crash box: ") == std::string::npos ? "no box words" : "box words");
  }
}
#endif

#if !defined(_WIN32)  // run_launcher_with (posix_spawn); on Windows the PC run starts the launcher by hand
// BT-164: a pad drives the launcher by what is drawn (LAUNCHER_VPAD: a virtual pad through SDL's own events). Each
// step's focus in turn; the window never has the focus here (--hidden), so LAUNCHER_PAD_BACKGROUND lets the pad in.
namespace {
std::vector<std::string> pad_focus(const std::string& log) {
  std::vector<std::string> out;
  for (size_t at = 0; (at = log.find("pad focus ", at)) != std::string::npos; ++at)
    out.push_back(log.substr(at + 10, log.find('\n', at) - at - 10));
  return out;
}
LauncherRun pad_run(const char* name, const char* steps, bool background, const std::function<void(const std::string&)>& before = nullptr) {
  std::vector<std::pair<std::string, std::string>> env = {{"MW3_LAUNCHER_FRAMES", "400"}, {"MW3_LAUNCHER_VPAD", steps}};
  if (background) env.push_back({"MW3_LAUNCHER_PAD_BACKGROUND", "1"});
  return run_launcher_with(name, "exit 0", nullptr, env, before, false);
}
std::string joined(const std::vector<std::string>& v) {
  std::string s;
  for (const std::string& x : v) s += (s.empty() ? "" : " | ") + x;
  return s;
}
}  // namespace

// The d-pad and the stick move to the nearest button that way (the tests' screen: MECHWARRIOR 3's PLAY and gear in the
// banner, five covers under it, the top bar's gear above): from PLAY down to the cover under it, right along the row,
// up to the banner's gear, the stick down, up twice to the top bar's gear, A opens its panel. In a game's page the
// shoulders switch its tabs.
TEST(launcher_pad_moves_by_what_is_drawn) {
  const LauncherRun r = pad_run("launcher_pad_moves", "down,down,right,up,stick:down,up,up,south", true);
  const std::string f = joined(pad_focus(r.log));
  std::printf("  %s\n", f.c_str());
  EXPECT(r.exited);
  EXPECT(f == "MECHWARRIOR 3 | MECHWARRIOR 1 ORIGINAL COVER | MECHWARRIOR 1 COVER | MECHWARRIOR 3 SETTINGS | MECHWARRIOR 1 COVER | "
              "MECHWARRIOR 3 SETTINGS | LAUNCHER SETTINGS | Update the launcher automatically [on]");
  const LauncherRun t = pad_run("launcher_pad_tabs", "down,right,south,rb,lb", true);
  std::vector<std::string> pages;
  for (size_t at = 0; (at = t.log.find("launcher: screen game", at)) != std::string::npos; ++at)
    pages.push_back(t.log.substr(at, t.log.find('\n', at) - at));
  for (const std::string& s : pages) std::printf("  %s\n", s.substr(0, 110).c_str());
  EXPECT(pages.size() >= 3);
  if (pages.size() < 3) return;
  EXPECT(has(pages[0], "GAME FILES") && !has(pages[pages.size() - 2], "GAME FILES") && has(pages.back(), "GAME FILES"));  // RB: WHAT'S NEW; LB: SETTINGS
}

// Held, the d-pad repeats (and stops at the row's end): from the row's middle, a tap moves one cover left, a held left
// goes to the row's first.
TEST(launcher_pad_held_repeats) {
  const LauncherRun tap = pad_run("launcher_pad_tap", "down,down,left", true);
  const LauncherRun held = pad_run("launcher_pad_held", "down,down,hold:left:1500", true);
  const std::string a = joined(pad_focus(tap.log)), b = joined(pad_focus(held.log));
  std::printf("  tap: %s\n  held: %s\n", a.c_str(), b.c_str());
  EXPECT(a == "MECHWARRIOR 3 | MECHWARRIOR 1 ORIGINAL COVER | PIRATE'S MOON COVER");
  EXPECT(b == "MECHWARRIOR 3 | MECHWARRIOR 1 ORIGINAL COVER | MECHWARRIOR 3 COVER");
}

// A pad never drives the launcher while another window has the keyboard (a game it started, played with the same
// pad): the hidden window never has it, so nothing moves.
TEST(launcher_pad_ignored_without_the_focus) {
  const LauncherRun r = pad_run("launcher_pad_unfocused", "down,down,right,south", false);
  const std::string f = joined(pad_focus(r.log));
  std::printf("  %s\n", f.c_str());
  EXPECT(r.exited && has(r.log, "virtual pad attached"));
  EXPECT(f == "(none) | (none) | (none) | (none)");
  EXPECT(!has(r.log, "Update the launcher automatically"));
}

// BT-198: A and B by the letter printed on the controller (LAUNCHER_VPAD_IDS: its vendor and product): on the top bar's
// gear, A opens the settings' panel and B puts it away; a GameCube's X, at the right, does neither.
TEST(launcher_pad_accepts_and_goes_back_as_printed) {
  const struct {
    const char *name, *ids, *steps;
    int same;  // how many steps the panel stays
  } cases[] = {{"xbox", "045e:0b13", "down,right,up,south,east", 1}, {"playstation", "054c:0ce6", "down,right,up,south,east", 1},
               {"switch", "057e:2009", "down,right,up,east,south", 1}, {"gamecube", "057e:0337", "down,right,up,south,east,west", 2}};
  for (const auto& c : cases) {
    const LauncherRun r = run_launcher_with((std::string("launcher_pad_print_") + c.name).c_str(), "exit 0", nullptr,
                                            {{"MW3_LAUNCHER_FRAMES", "200"}, {"MW3_LAUNCHER_VPAD", c.steps}, {"MW3_LAUNCHER_VPAD_IDS", c.ids}, {"MW3_LAUNCHER_PAD_BACKGROUND", "1"}}, nullptr, false);
    const std::vector<std::string> f = pad_focus(r.log);
    std::printf("  %s: %s\n", c.name, joined(f).c_str());
    EXPECT(r.exited && f.size() == static_cast<size_t>(c.same) + 4);
    if (f.size() != static_cast<size_t>(c.same) + 4) continue;
    for (int k = 0; k < c.same; ++k) EXPECT(f[3 + k].rfind("Update the launcher automatically", 0) == 0);
    EXPECT(f[2] == "LAUNCHER SETTINGS" && f.back().rfind("Update the launcher automatically", 0) != 0);
  }
}

// The keys' arrows go by what is drawn too (MW3_LAUNCHER_NAV's up, down, left, right are the arrows'); Tab's next in
// order.
TEST(launcher_arrows_move_by_what_is_drawn) {
  const LauncherRun r = run_launcher_with("launcher_arrows", "exit 0", nullptr,
                                          {{"MW3_LAUNCHER_FRAMES", "200"}, {"MW3_LAUNCHER_NAV", "down,down,right,up,next"}}, nullptr, false);
  std::vector<std::string> f;
  for (size_t at = 0; (at = r.log.find("launcher: focus ", at)) != std::string::npos; ++at)
    f.push_back(r.log.substr(at + 16, r.log.find('\n', at) - at - 16));
  std::printf("  %s\n", joined(f).c_str());
  EXPECT(r.exited);
  EXPECT(joined(f) == "MECHWARRIOR 3 | MECHWARRIOR 1 ORIGINAL COVER | MECHWARRIOR 1 COVER | MECHWARRIOR 3 SETTINGS | MECHWARRIOR 3 COVER");
}

// WHAT'S NEW showing, the pad's up and down scroll the notes as before (held: on, and the stick too); left and right
// move along the page's buttons, and LB goes back to SETTINGS.
TEST(launcher_pad_scrolls_whats_new) {
  const LauncherRun r = pad_run("launcher_pad_notes", "down,right,south,rb,down,down,hold:down:1000,up,stick:down,right,lb", true,
                                [](const std::string& dir) {  // MechWarrior 3's notes as an earlier start cached them: 60 items
                                  std::string md = "## Fixes\n\n";
                                  for (int k = 1; k <= 60; ++k) md += "- Fix number " + std::to_string(k) + ".\n";
                                  std::filesystem::create_directories(dir + "/wd/whats-new");
                                  std::ofstream(dir + "/wd/whats-new/mw3.json") << upgrades::update::notes_cache({{"v1.12.0", md}});
                                });
  const std::vector<std::string> f = pad_focus(r.log);
  std::printf("  %s\n", joined(f).c_str());
  EXPECT(r.exited);
  EXPECT(f.size() == 11);
  if (f.size() != 11) return;
  auto line = [](const std::string& s) {
    const size_t at = s.find("(notes at line ");
    return at == std::string::npos ? -1 : std::atoi(s.c_str() + at + 15);
  };
  EXPECT(line(f[3]) == 0 && line(f[4]) == 1 && line(f[5]) == 2);  // a press a line
  EXPECT(line(f[6]) > line(f[5]) + 2);                             // held: on
  EXPECT(line(f[7]) == line(f[6]) - 1 && line(f[8]) == line(f[7]) + 1);  // up back a line; the stick down one
  EXPECT(f[8].substr(0, f[8].find(" (notes")) == f[3].substr(0, f[3].find(" (notes")));  // the focus stayed put
  EXPECT(line(f[9]) == line(f[8]) && f[9].substr(0, f[9].find(" (notes")) != f[8].substr(0, f[8].find(" (notes")));  // right: a button
  EXPECT(line(f[10]) == -1);  // LB: SETTINGS
}

// A game's page opened by a pad or the keys has its main button focused (the rebuild's DOWNLOAD when lit, else the
// open tab: here MechWarrior 3's, installed beside the launcher), so A works at once; opened by the mouse, nothing is.
TEST(launcher_page_opens_focused_for_a_pad) {
  const LauncherRun r = pad_run("launcher_page_focus_pad", "down,right,south", true);
  const std::vector<std::string> f = pad_focus(r.log);
  std::printf("  %s\n", joined(f).c_str());
  EXPECT(r.exited && has(r.log, "screen game"));
  EXPECT(f.size() == 3 && f.back() == "SETTINGS");
  const LauncherRun m = run_launcher_with("launcher_page_focus_mouse", "exit 0", nullptr,
                                          {{"MW3_LAUNCHER_FRAMES", "300"}, {"MW3_LAUNCHER_MOUSE", "move 596,171;click 596,171;move 1,1;move 2,2"}}, nullptr, false);
  const size_t at = m.log.find("launcher: screen game");
  std::printf("  mouse: %s\n", at == std::string::npos ? "no page" : "page opened");
  EXPECT(at != std::string::npos);
  if (at != std::string::npos) EXPECT(m.log.find("launcher: focus ", at) == std::string::npos);
}

namespace {
// A kit game (Inception's place, MW3_CHI_BIN) whose status says `controls` (or not), and `configure` when asked, answering
// --controls with two buttons, B skippable, its file <root>/user/settings.toml; any other start (a plain one, or
// --setup --configure) waits `play_secs` (a game running). Each start's arguments are added to <root>/asked.
void controls_stand_in(const std::string& root, bool controls, int play_secs = 0, bool configure = false) {
  namespace fs = std::filesystem;
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root + "/api", ec), fs::create_directories(root + "/games", ec), fs::create_directories(root + "/user", ec);
  for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re", "mechcommander-re"})
    std::ofstream(root + "/api/" + repo + ".json") << "[]";
  rekit::Controls c;
  c.keyboard_first = false;
  c.entries = {{"a", "A", rekit::ControlEntry::kButton, false, {}, true}, {"b", "B", rekit::ControlEntry::kButton, true, {}, true}};
  const std::string answer = rekit::controls_json(c, root + "/user/settings.toml");
  std::ofstream sh(root + "/chi");
  sh << "#!/bin/sh\nR='" << root << "'\necho \"$*\" >> \"$R/asked\"\ncase \"$1\" in\n"
        "--status) echo '{\"kit\": 1, \"game\": \"inception\", \"version\": \"0.2.0\", \"files\": {\"state\": \"ready\"}, \"first_run\": "
        "{\"pending\": []}, \"needs\": [], \"setup\": 1" << (controls ? ", \"controls\": 1" : "") << (configure ? ", \"configure\": 1" : "") << "}';;\n"
        "--controls) cat <<'EOF'\n" << answer << "\nEOF\n;;\n"
        "*) sleep " << play_secs << ";;\nesac\nexit 0\n";
  sh.close();
  fs::permissions(root + "/chi", fs::perms::owner_all, ec);
}
LauncherRun controls_run(const std::string& root, const char* name, const char* steps, bool joystick = false) {
  std::vector<std::pair<std::string, std::string>> env = {
      {"MW3_GAMES_API", "file://" + root + "/api/{repo}.json"}, {"MW3_GAMES_DIR", root + "/games"}, {"MW3_CHI_BIN", root + "/chi"},
      {"MW3_LAUNCHER_FRAMES", joystick ? "3000" : "700"}, {"MW3_LAUNCHER_VPAD", steps}, {"MW3_LAUNCHER_PAD_BACKGROUND", "1"}};
  if (joystick) env.push_back({"MW3_LAUNCHER_VJOY", "1"});
  return run_launcher_with(name, "exit 0", nullptr, env, nullptr, false);
}
void said_lines(const std::string& log, std::initializer_list<const char*> heads) {
  for (size_t at = 0; (at = log.find("mw3: launcher: ", at)) != std::string::npos; ++at) {
    const std::string l = log.substr(at + 15, log.find('\n', at) - at - 15);
    for (const char* h : heads)
      if (l.rfind(h, 0) == 0) std::printf("    %s\n", l.substr(0, 400).c_str());
  }
}
}  // namespace

// CONTROLLERS on a kit game's page (BT-164): there only when its status says `controls`; the game's recipe asked
// (--controls); a pad set up there by pad, B held to skip, saved in the game's own file as the in-game page saves it.
// CONTROLLERS on a kit game's page (BT-164): there only when its status says `controls`; the game's recipe asked
// (--controls); a pad set up there by pad (A, then B held to skip it, then the hotkey), saved in the game's own file as
// the in-game page (the kit's Capture and save_capture) saves the same presses; SET UP greyed while the game runs.
TEST(launcher_controllers_page_sets_a_pad_up) {
  // Inception's cover, its banner's gear, down the page to CONTROLLERS; the check pad's SET UP.
  const char* const to_page = "down,down,right,right,south,right,south,down,down,down";
  const std::string root = std::string(MW3_TEST_TMP) + "/launcher_ctl";
  controls_stand_in(root, true);
  const LauncherRun r = controls_run(root, "launcher_ctl_run", (std::string(to_page) + ",south,down,south,east,hold:lb:1500,back").c_str());
  said_lines(r.log, {"screen game", "screen controls", "controls:"});
  std::ifstream in(root + "/user/settings.toml");
  const std::string saved((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  std::printf("  saved:\n%s", saved.c_str());
  EXPECT(r.exited && has(r.log, "screen game: SETTINGS, WHAT'S NEW, GAME FILES, CONTROLLERS, BACK\n"));
  EXPECT(has(r.log, "screen controls: SET UP KEYBOARD, SET UP LAUNCHER CHECK PAD, BACK\n") && has(r.log, "controls: asks HOTKEY (step 3 of 3)"));
  // The kit's own capture of the same presses, saved under the pad's GUID as the launcher found it.
  rekit::Controls c;
  c.entries = {{"a", "A", rekit::ControlEntry::kButton, false, {}, true}, {"b", "B", rekit::ControlEntry::kButton, true, {}, true}};
  rekit::Capture cap(rekit::capture_steps(c, rekit::Input::kPad), rekit::Input::kPad);
  cap.press({rekit::Input::kPad, "east"}, 0), cap.release({rekit::Input::kPad, "east"}, 100);
  cap.press({rekit::Input::kPad, "leftshoulder"}, 200), cap.tick(1700), cap.release({rekit::Input::kPad, "leftshoulder"}, 1700);
  cap.press({rekit::Input::kPad, "back"}, 1800), cap.release({rekit::Input::kPad, "back"}, 1900);
  const size_t g = saved.find("[" + std::string(rekit::kDeviceTable) + ".");
  const std::string guid = g == std::string::npos ? "" : saved.substr(g + 2 + strlen(rekit::kDeviceTable), saved.find(']', g) - g - 2 - strlen(rekit::kDeviceTable));
  rekit::Toml want;
  rekit::save_capture(&want, cap, rekit::Input::kPad, guid, "Launcher check pad");
  EXPECT(cap.done() && !guid.empty() && saved == want.text);
  EXPECT(has(saved, "a = [\"east\"]") && has(saved, "hotkey = [\"back\"]") && !has(saved, "\nb = "));
  // A game whose status has no `controls`: no CONTROLLERS.
  const std::string none = std::string(MW3_TEST_TMP) + "/launcher_ctl_none";
  controls_stand_in(none, false);
  const LauncherRun n = controls_run(none, "launcher_ctl_none_run", to_page);
  said_lines(n.log, {"screen game"});
  EXPECT(n.exited && has(n.log, "screen game: SETTINGS, WHAT'S NEW, GAME FILES, BACK\n") && !has(n.log, "CONTROLLERS"));
  // The game running (started by its banner's button): every SET UP greyed, "Close the game first"; nothing asked.
  const std::string run = std::string(MW3_TEST_TMP) + "/launcher_ctl_run";
  controls_stand_in(run, true, 8);
  const LauncherRun g2 = controls_run(run, "launcher_ctl_running_run", "down,down,right,right,south,south,right,south,down,down,south,down,south");
  said_lines(g2.log, {"screen game", "screen controls", "controls:", "pad focus", "card INCEPTION"});
  EXPECT(g2.exited && has(g2.log, "controls: SET UP greyed: the game is running\n") && !has(g2.log, "controls: set up "));
}

// The keyboard set up there: a controller's B stops it, by the letter printed (BT-198: a Switch Pro's at the bottom), and
// its A doesn't.
TEST(launcher_keyboard_setup_stopped_by_the_printed_b) {
  const std::string root = std::string(MW3_TEST_TMP) + "/launcher_ctl_b";
  controls_stand_in(root, true);
  setenv("MW3_LAUNCHER_VPAD_IDS", "057e:2009", 1);
  // By Start to the page and the keyboard's SET UP, then a Switch Pro's A (east: nothing) and its B (south).
  const LauncherRun r = controls_run(root, "launcher_ctl_b_run", "down,down,right,right,start,right,start,down,down,down,start,start,east,south");
  unsetenv("MW3_LAUNCHER_VPAD_IDS");
  said_lines(r.log, {"screen controls", "controls:", "pad focus", "pad step"});
  const size_t set = r.log.find("controls: set up "), stopped = r.log.find("a controller's B");
  EXPECT(r.exited && set != std::string::npos && stopped != std::string::npos && set < stopped);
  const std::string between = set < stopped && stopped != std::string::npos ? r.log.substr(set, stopped - set) : "";
  EXPECT(has(between, "pad step east\n") && has(between, "pad step south\n"));
}

// CONTROLLERS with a joystick SDL has no layout for (BT-164): its layout asked first (the kit's generic pass: the hat
// for the d-pad, buttons for START, SELECT, A and B, the rest held to skip), added to SDL and saved under
// [gamepad_mapping], then the game's buttons on the pad it has become.
TEST(launcher_controllers_page_maps_an_unknown_joystick) {
  const std::string root = std::string(MW3_TEST_TMP) + "/launcher_ctl_joy";
  controls_stand_in(root, true);
  std::string steps = "down,down,right,right,south,right,south,down,down,down,south,down,down,south,jh1,jh4,jh8,jh2,jb7,jb6,jb0,jb1";
  for (int k = 0; k < 13; ++k) steps += ",hold:jb11:1400";
  steps += ",jb1,hold:jb0:1400,jb6";  // the game's: A on b1 (east), B skipped, the hotkey on b6 (back)
  const LauncherRun r = controls_run(root, "launcher_ctl_joy_run", steps.c_str(), true);
  said_lines(r.log, {"screen controls", "controls:", "virtual"});
  std::ifstream in(root + "/user/settings.toml");
  const std::string saved((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  std::printf("  saved:\n%s", saved.c_str());
  EXPECT(r.exited && has(r.log, "controls: controllers: Launcher check pad, Launcher check joystick (unknown)\n"));
  EXPECT(has(r.log, "screen controls: SET UP KEYBOARD, SET UP LAUNCHER CHECK PAD, SET UP LAUNCHER CHECK JOYSTICK, BACK\n"));
  EXPECT(has(r.log, "controls: Launcher check joystick's layout added\n") && has(r.log, "controls: Launcher check joystick saved in "));
  EXPECT(has(saved, "[gamepad_mapping]") && has(saved, "a:b0") && has(saved, "b:b1") && has(saved, "dpup:h0.1") && has(saved, "start:b7"));
  EXPECT(has(saved, "a = [\"east\"]") && has(saved, "hotkey = [\"back\"]"));
}

// What comes of a setup there: the keyboard's saved whole (Esc is a key like any other), one that can't
// be written, a controller's stopped by Esc; and a game that gives no recipe, or none in its 10 s, whose program is ended.
TEST(launcher_controllers_page_says_how_a_setup_ended) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string idle = "move 5,5;move 6,5;move 5,5;move 6,5;move 5,5;move 6,5;move 5,5;move 6,5;";
  struct Case {
    const char *name, *then, *keys, *log, *words, *saved;
  };
  for (const Case& c : std::vector<Case>{
           {"keys", "CONTROLLERS|SET UP KEYBOARD", "key X;key Escape", "controls: The keyboard saved in ", "The keyboard is set up.", "[keyboard]\na = [\"X\"]\nb = [\"Escape\"]\n"},
           {"unsaved", "CONTROLLERS|SET UP KEYBOARD", "key X;key Y", "controls: not saved", "Could not save ", ""},
           {"esc", "CONTROLLERS|SET UP LAUNCHER CHECK PAD", "key Escape", "controls: setting up stopped (Esc)", "", ""},
           {"unread", "CONTROLLERS", "", "controls: chi gave no setup (it exited 3)", "This game's controller setup could not be read.", ""},
           {"slow", "CONTROLLERS", "", "controls: chi gave no setup (no answer in 10 s: stopped)", "This game's controller setup could not be read.", ""}}) {
    const std::string n = c.name, root = std::string(MW3_TEST_TMP) + "/launcher_ctl_end_" + n;
    controls_stand_in(root, true);
    if (n == "unsaved") fs::remove_all(root + "/user", ec), std::ofstream(root + "/user") << "a file";
    if (n == "unread" || n == "slow") {
      std::string sh = text_of(root + "/chi");
      sh.insert(sh.find("--controls)") + 11, n == "slow" ? " echo $$ > \"$R/pid\"; exec sleep 60;;\n--never)" : " exit 3;;\n--never)");
      std::ofstream(root + "/chi") << sh;
    }
    std::vector<std::pair<std::string, std::string>> env = {
        {"MW3_GAMES_API", "file://" + root + "/api/{repo}.json"}, {"MW3_GAMES_DIR", root + "/games"}, {"MW3_CHI_BIN", root + "/chi"},
        {"MW3_LAUNCHER_FRAMES", "300"}, {"MW3_LAUNCHER_STATE", root + "/state.jsonl"}, {"MW3_LAUNCHER_PRESS", "INCEPTION ORIGINAL SETTINGS"}, {"MW3_LAUNCHER_PRESS_THEN", c.then}};
    if (*c.keys) env.push_back({"MW3_LAUNCHER_MOUSE", idle + idle + c.keys});
    if (n == "esc") env.push_back({"MW3_LAUNCHER_VPAD", "none"}), env.push_back({"MW3_LAUNCHER_PAD_BACKGROUND", "1"});
    const LauncherRun r = run_launcher_with(("launcher_ctl_end_run_" + n).c_str(), "exit 0", nullptr, env, nullptr, false);
    std::printf("  %s:\n", c.name);
    said_lines(r.log, {"screen game", "screen controls", "controls:", "key ", "pressed"});
    const size_t at = r.log.find(c.log);
    EXPECT(r.exited && at != std::string::npos);
    const bool opened = n != "unread" && n != "slow";
    EXPECT(has(r.log, "screen controls: ") == opened);
    if (opened) EXPECT(at != std::string::npos && r.log.find("screen controls: SET UP KEYBOARD", at) != std::string::npos);  // back to the devices
    EXPECT(has(text_of(root + "/state.jsonl"), c.words) && text_of(root + "/user/settings.toml") == c.saved);
    if (n == "slow") {
      const int pid = std::atoi(text_of(root + "/pid").c_str());
      EXPECT(pid > 0 && kill(pid, 0) != 0);
    }
  }
}

// CANCEL while a device is set up, by the mouse with a key already taken: the game's controls are as they were, and it can
// be started again at once. A button held skips when its second is up, not when it is let go; the last one's is saved only
// once it is let go, so what is held never presses anything on the screen after.
TEST(launcher_controllers_page_cancels_and_skips_in_time) {
  const std::string idle = "move 5,5;move 6,5;move 5,5;move 6,5;move 5,5;move 6,5;move 5,5;move 6,5;", had = "# mine\n[keyboard]\na = [\"Q\"]\n";
  const std::string pad = "down,down,right,right,south,right,south,down,down,down,south,down,south,east,hold:lb:";
  const char* const stopped = "controls: setting up stopped (CANCEL)";
  struct Case {
    const char *name, *then;
    std::string mouse, vpad;
    std::vector<const char*> log;  // in this order
    const char* never;
    std::string saved;  // "*": it holds the pad's too
  };
  for (const Case& c : std::vector<Case>{
           {"mouse", "CONTROLLERS|SET UP KEYBOARD", idle + idle + "key X;move 427,562;click 427,562", "", {"set up the keyboard", "asks B", stopped, "screen controls: SET UP KEYBOARD"}, "saved in", had},
           {"again", "CONTROLLERS|SET UP KEYBOARD|CANCEL|SET UP KEYBOARD", idle + idle + "key X;key Escape", "",
            {"set up the keyboard", stopped, "set up the keyboard", "The keyboard saved in "}, "not saved", "# mine\n[keyboard]\na = [\"X\"]\nb = [\"Escape\"]\n"},
           {"pad", "CONTROLLERS|SET UP LAUNCHER CHECK PAD|CANCEL|SET UP LAUNCHER CHECK PAD", "", "none", {"set up Launcher check pad", stopped, "set up Launcher check pad"}, "saved in", had},
           {"held", "", "", pad + "60000", {"asks B", "asks HOTKEY (step 3 of 3)"}, "saved in", had},
           {"last", "", "", pad + "1500,hold:back:60000", {"asks HOTKEY (step 3 of 3)", "pad step back"}, "saved in", had},
           {"let_go", "", "", pad + "1500,hold:back:1500", {"asks HOTKEY (step 3 of 3)", "pad step back", "Launcher check pad saved in ", "screen controls: SET UP KEYBOARD"}, "screen game: SETTINGS, WHAT'S NEW, GAME FILES, CONTROLLERS, BACK\nmw3: launcher: screen main", "*"}}) {
    const std::string root = std::string(MW3_TEST_TMP) + "/launcher_ctl_fault_" + c.name;
    controls_stand_in(root, true);
    std::ofstream(root + "/user/settings.toml") << had;
    std::vector<std::pair<std::string, std::string>> env = {
        {"MW3_GAMES_API", "file://" + root + "/api/{repo}.json"}, {"MW3_GAMES_DIR", root + "/games"}, {"MW3_CHI_BIN", root + "/chi"},
        {"MW3_LAUNCHER_FRAMES", *c.then ? "300" : "600"}, {"MW3_LAUNCHER_FRAME_SHOT", root + "/last.bmp"}};
    if (*c.then) env.push_back({"MW3_LAUNCHER_PRESS", "INCEPTION ORIGINAL SETTINGS"}), env.push_back({"MW3_LAUNCHER_PRESS_THEN", c.then});
    if (!c.mouse.empty()) env.push_back({"MW3_LAUNCHER_MOUSE", c.mouse});
    if (!c.vpad.empty()) env.push_back({"MW3_LAUNCHER_VPAD", c.vpad}), env.push_back({"MW3_LAUNCHER_PAD_BACKGROUND", "1"});
    const LauncherRun r = run_launcher_with((std::string("launcher_ctl_fault_run_") + c.name).c_str(), "exit 0", nullptr, env, nullptr, false);
    std::printf("  %s:\n", c.name);
said_lines(r.log, {"screen controls", "controls:", "key ", "mouse: click", "pad step"});
    size_t at = r.log.find("screen controls: ");
    EXPECT(r.exited && at != std::string::npos);
    for (const char* l : c.log) {
      const size_t next = r.log.find(l, at);
      EXPECT(next != std::string::npos);
      if (next == std::string::npos) std::printf("    not in its turn: %s\n", l);
      else at = next + 1;
    }
    EXPECT(!has(r.log, c.never));
    const std::string saved = text_of(root + "/user/settings.toml");
    EXPECT(c.saved == "*" ? saved.rfind(had, 0) == 0 && has(saved, "a = [\"east\"]") && has(saved, "hotkey = []") : saved == c.saved);
  }
}

// CONFIGURE on a kit game's page (BT-133): there only when its status says `configure` (launcher_controllers_page_sets_a_pad_up:
// none without it), before CONTROLLERS; pressed, the game started with --setup --configure and watched as a run, its
// exit logged as CONFIGURE's; greyed while the game runs, "Close the game first", nothing started.
TEST(launcher_configure_starts_the_games_settings) {
  const char* const to_page = "down,down,right,right,south,right,south,down,down,down";
  const std::string root = std::string(MW3_TEST_TMP) + "/launcher_cfg";
  controls_stand_in(root, true, 1, true);
  const LauncherRun r = controls_run(root, "launcher_cfg_run", (std::string(to_page) + ",south").c_str());
  said_lines(r.log, {"screen game", "configure", "pad focus", "Inception"});
  std::ifstream in(root + "/asked");
  const std::string asked((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  std::printf("  asked:\n%s", asked.c_str());
  EXPECT(r.exited && has(r.log, "screen game: SETTINGS, WHAT'S NEW, GAME FILES, CONFIGURE, CONTROLLERS, BACK\n"));
  EXPECT(has(r.log, "configure chi: ") && has(r.log, " --setup --configure started") && has(asked, "--setup --configure\n"));
  EXPECT(has(r.log, "configure chi: exit 0\n") && !has(r.log, "Inception exited ("));
  const auto played = [](const char* run) { return std::filesystem::exists(std::string(MW3_TEST_TMP) + "/" + run + "/wd/last-played.txt"); };
  EXPECT(!played("launcher_cfg_run"));  // its settings are no play
  // The game running (started by its banner's button): CONFIGURE greyed; nothing more asked.
  const std::string run = std::string(MW3_TEST_TMP) + "/launcher_cfg_running";
  controls_stand_in(run, true, 8, true);
  const LauncherRun g = controls_run(run, "launcher_cfg_running_run", "down,down,right,right,south,south,right,south,down,down,south");
  said_lines(g.log, {"screen game", "configure", "card INCEPTION"});
  std::ifstream in2(run + "/asked");
  const std::string asked2((std::istreambuf_iterator<char>(in2)), std::istreambuf_iterator<char>());
  EXPECT(g.exited && has(g.log, "configure: CONFIGURE greyed: the game is running\n") && !has(asked2, "--configure") && played("launcher_cfg_running_run"));
}
#endif

// BT-175: the launcher's mouse, keys, pad, portable, notes and UPDATE ALL fixes.
// A heading of # signs alone in release notes is a blank line (it ended the program: substr past the end), in the
// page's reader and the UPDATE box's.
TEST(whats_new_reads_a_line_of_only_hashes) {
  for (const char* odd : {"#", "##", "######", "#######", "  ## ", "#\t", "# #"}) {
    const std::string md = std::string("## Fixes\n\n- One.\n\n") + odd + "\n\n- Two.\n";
    std::string said = "threw";
    size_t blanks = 0;
    try {
      const std::vector<upgrades::update::NoteLine> page = upgrades::update::whats_new_lines(md);
      const std::vector<std::string> box = upgrades::update::notes_lines(md);
      said.clear();
      for (const auto& l : page)
        if (!l.text.empty()) said += l.text + "|";
      for (size_t k = 1; k < box.size(); ++k) blanks += box[k].empty() && box[k - 1].empty();
    } catch (const std::exception&) {
    }
    std::printf("  \"%s\": %s\n", odd, said.c_str());
    EXPECT(said.find("Fixes|") != said.npos && said.find("One.|") != said.npos && said.find("Two.|") != said.npos);
    EXPECT(blanks == 0);  // no blank line doubled
  }
}

#if !defined(_WIN32)
// The portable launcher uses the games list it fetched (it wrote one folder and read another): portable.txt beside it,
// its files in its game's folder; one start fetches revision 2, the next (nothing asked) has it in use. A process a
// start, as the catalog in use is the program's. The same without portable.txt.
TEST(games_catalog_portable_fetch_is_used_at_the_next_start) {
  namespace fs = std::filesystem;
  std::error_code ec;
  for (const bool on : {true, false}) {
    const std::string dir = std::string(MW3_TEST_TMP) + (on ? "/catalog_portable" : "/catalog_usual");
    fs::remove_all(dir, ec);
    const std::string wd = dir + "/MechWarrior 3/user-data", cat = dir + "/src/games.json";
    fs::create_directories(wd, ec), fs::create_directories(dir + "/src", ec);
    if (on) std::ofstream(dir + "/" + rekit::kPortableMark) << "x";
    std::ofstream(cat) << "{\"catalog\": 1, \"revision\": 2, \"families\": [], \"games\": []}";
    sign_fixture(cat, {1});
    write_sources(dir + "/sources.json", {"file://" + cat}, {1});
    // 0: portable as asked, and the revision the start has in use is `want`.
    const auto start = [&](bool fetches, int want) {
      std::fflush(stdout);
      const pid_t pid = fork();
      if (pid == 0) {
        setenv("REKIT_PORTABLE_ANY_SYSTEM", "1", 1);  // portable.txt read off Windows too (the kit's test build)
        rekit::use_portable(rekit::portable_mode(dir));
        setenv("MW3_SOURCES_FILE", (dir + "/sources.json").c_str(), 1), setenv("MW3_CATALOG_START", "none", 1);
        const sdlfe::catalog::Here h{wd, "2.6.0", "", [](const std::string&) { return std::string(); }};
        sdlfe::catalog::at_start(h, true);
        const int in_use = sdlfe::catalog::in_use_revision();
        if (fetches) sdlfe::catalog::fetch(h, true);
        std::printf("  %s, %s: revision %d in use\n", on ? "portable" : "usual", fetches ? "first start" : "next start", in_use);
        std::fflush(stdout);
        _exit(rekit::portable().on != on ? 3 : in_use != want ? 4 : 0);
      }
      int status = 0;
      return waited(pid, &status) && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    };
    EXPECT(start(true, 1) == 0);
    EXPECT(fs::exists((on ? dir + "/user-data" : wd) + "/catalog/games.json", ec));
    EXPECT(start(false, 2) == 0);
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

namespace {
bool log_has(const std::string& log, const std::string& what, int secs) {  // waited for in a running launcher's log
  for (int i = 0; i < secs * 20; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(50)))
    if (has(text_of(log), what.c_str())) return true;
  return false;
}
// A stand-in web server for the files under `root`; one whose name ends with `held` comes half, the rest once `go`.
class HeldServer {
 public:
  HeldServer(std::string root, std::string held) : root_(std::move(root)), held_(std::move(held)) {
    sockaddr_in a{};
    a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    srv_ = socket(AF_INET, SOCK_STREAM, 0);
    EXPECT(srv_ >= 0 && bind(srv_, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0 && listen(srv_, 8) == 0);
    socklen_t al = sizeof a;
    getsockname(srv_, reinterpret_cast<sockaddr*>(&a), &al);
    url = "http://127.0.0.1:" + std::to_string(ntohs(a.sin_port));
    pipe_was_ = std::signal(SIGPIPE, SIG_IGN);
    th_ = std::thread([this] {
      for (int c; (c = accept(srv_, nullptr, nullptr)) >= 0;) served_.emplace_back([this, c] { serve(c); });
    });
  }
  ~HeldServer() {
    go = true;
    shutdown(srv_, SHUT_RDWR), close(srv_);
    th_.join();
    for (std::thread& t : served_) t.join();
    std::signal(SIGPIPE, pipe_was_);
  }
  std::string url;
  std::atomic<bool> go{false};

 private:
  void serve(int c) {
    std::string req;
    char buf[2048];
    while (req.find("\r\n\r\n") == std::string::npos) {
      const ssize_t got = recv(c, buf, sizeof buf, 0);
      if (got <= 0) return void(close(c));
      req.append(buf, static_cast<size_t>(got));
    }
    const size_t from = req.find(' ') + 1;
    const std::string path = req.substr(from, req.find(' ', from) - from), body = text_of(root_ + path);
    const auto put = [c](const std::string& s) { send(c, s.data(), s.size(), 0); };
    put("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n");
    const bool holds = path.size() >= held_.size() && path.compare(path.size() - held_.size(), held_.size(), held_) == 0;
    const size_t half = holds ? body.size() / 2 : body.size();
    put(body.substr(0, half));
    while (holds && !go) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    put(body.substr(half));
    close(c);
  }
  std::string root_, held_;
  int srv_ = -1;
  std::thread th_;
  std::vector<std::thread> served_;
  void (*pipe_was_)(int) = nullptr;
};

// Game X (btx) of a test catalog, 0.2.0 out, its releases list and its download from `web`; installed at 0.1.0 when
// asked. Its program runs until <dir>/stop is there. `launcher`: a 98.1.0 out too, its download nowhere. `pad`: zeros
// beside its program in the download, so unpacking it takes a while.
struct GameX {
  std::string dir, log;
  std::vector<std::pair<std::string, std::string>> env;
  GameX(const std::string& d, const std::string& web, bool installed, bool launcher = false, bool good_sum = true, size_t pad = 0, bool stamp = false) : dir(d), log(d + "/launcher.log") {
    namespace fs = std::filesystem;
    std::error_code ec;
    for (const char* s : {"/api", "/games", "/wd/music", "/tmp", "/rel"}) fs::create_directories(dir + s, ec);
    std::ofstream(dir + "/wd/music/track02.wav") << "x";
    std::ofstream(dir + "/games/rebuild-games.txt") << "# the launcher's games folder\n";
    for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re", "mechcommander-re"})
      std::ofstream(dir + "/api/" + repo + ".json") << "[]";
    const auto program = [&](const std::string& v) {
      return "#!/bin/sh\nif [ \"$1\" = --status ]; then echo '{\"kit\": 1, \"game\": \"btx\", \"version\": \"" + v + "\", \"files\": "
             "{\"state\": \"ready\", \"where\": \"" + dir + "\"}, \"first_run\": {\"pending\": []}, \"needs\": []}'; exit 0; fi\n"
             ": > '" + dir + "/btx-started'\nwhile [ ! -f '" + dir + "/stop' ]; do sleep 0.1; done\nexit 0\n" + (stamp ? "# MW3-PROGRAM-VERSION:btx-v" + v + std::string(1, '\0') : std::string());
    };
    if (installed) {
      const std::string L = dir + "/games/Game X";
      fs::create_directories(L, ec);
      std::ofstream(L + "/" + rekit::kGameFolderMark) << "game=btx\n";
      std::ofstream(L + "/rebuild-game.txt") << "game=btx\ntag=btx-v0.1.0\nfrom=github\n";
      std::ofstream(L + "/btx") << program("0.1.0");
      fs::permissions(L + "/btx", fs::perms::owner_all);
    }
    const std::string zip = dir + "/rel/btx-v0.2.0-test.zip", sh = program("0.2.0");
    archive* z = archive_write_new();
    archive_write_set_format_zip(z);
    archive_write_open_filename(z, zip.c_str());
    archive_entry* e = archive_entry_new();
    archive_entry_set_pathname(e, "btx");
    archive_entry_set_size(e, static_cast<la_int64_t>(sh.size()));
    archive_entry_set_filetype(e, AE_IFREG);
    archive_entry_set_perm(e, 0755);
    archive_write_header(z, e);
    archive_write_data(z, sh.data(), sh.size());
    archive_entry_free(e);
    if (pad) {
      archive_entry* more = archive_entry_new();
      archive_entry_set_pathname(more, "pad.bin");
      archive_entry_set_size(more, static_cast<la_int64_t>(pad));
      archive_entry_set_filetype(more, AE_IFREG);
      archive_entry_set_perm(more, 0644);
      archive_write_header(z, more);
      const std::string zeros(1 << 20, '\0');
      for (size_t at = 0; at < pad; at += zeros.size()) archive_write_data(z, zeros.data(), std::min(zeros.size(), pad - at));
      archive_entry_free(more);
    }
    archive_write_close(z);
    archive_write_free(z);
    const std::string bytes = text_of(zip);
    std::ofstream(dir + "/rel/SHA256SUMS") << (good_sum ? rekit::sha256_hex(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()) : std::string(64, '0'))
                                           << "  btx-v0.2.0-test.zip\n";
    std::ofstream(dir + "/api/btx-re.json")
        << "[{\"tag_name\": \"btx-v0.2.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"btx-v0.2.0-test.zip\", "
        << "\"size\": " << bytes.size() << ", \"browser_download_url\": \"" << web << "/rel/btx-v0.2.0-test.zip\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, "
        << "\"browser_download_url\": \"" << web << "/rel/SHA256SUMS\"}]}]";
    std::ofstream(dir + "/catalog.json")
        << "{\"catalog\": 1, \"revision\": 4, \"families\": [{\"key\": \"bt\", \"name\": \"BattleTech\", \"order\": 4}], \"games\": [{\"key\": \"btx\", "
        << "\"family\": \"bt\", \"order\": 7, \"state\": \"released\", \"name\": \"Game X\", \"title\": \"GAME X\", \"heading\": \"H\", \"button\": \"GAME X\", "
        << "\"description\": \"A line.\", \"repo\": \"btx-re\", \"tag_prefix\": \"btx-v\", \"program\": \"btx\", \"assets\": {\"windows\": \"{tag}-test.zip\", "
        << "\"mac\": \"{tag}-test.zip\", \"linux\": \"{tag}-test.zip\"}, \"badge\": \"badge_mw3.png\", \"min_launcher\": \"1.5.2\"}]}";
#if defined(__APPLE__)
    const std::string tail = "-mac.dmg";
#else
    const std::string tail = "-x86_64.AppImage";
#endif
    std::ofstream(dir + "/api/launcher.json")
        << (launcher ? "[{\"tag_name\": \"v98.1.0\", \"draft\": false, \"prerelease\": false, \"body\": \"x\", \"assets\": [{\"name\": \"BattleTech-Launcher-98.1.0" +
                           tail + "\", \"size\": 1000, \"browser_download_url\": \"file:///nowhere/x\"}, {\"name\": \"SHA256SUMS\", \"size\": 10, "
                                  "\"browser_download_url\": \"file:///nowhere/s\"}]}]"
                     : std::string("[]"));
    env = {{"MW3_GAMES_API", web + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_CATALOG_URL", "file://" + dir + "/catalog.json"},
           {"MW3_UPDATE_API", "file://" + dir + "/api/launcher.json"}, {"MW3_LAUNCHER_FRAMES", "300"}, {"MW3_LAUNCHER_FRAMES_HOLD", "checks,background"},
           {"MW3_NO_IMPORT", "1"}, {"TMPDIR", dir + "/tmp"}, {"MW3_DOWNLOAD_LOCAL_HTTP", "1"}, {"MW3_LAUNCHER_PAD_BACKGROUND", "1"},
           {"MW3_COUNTS_TO", "http://127.0.0.1:9/hit"}, {"MW3_REPORT_TO", "http://127.0.0.1:9/report"}, {"MW3_PM_BIN", ""}, {"MW3_MW1_BIN", ""},
           {"MW3_MW1R_BIN", ""}, {"MW3_CHI_BIN", ""}, {"MW3_CHIRM_BIN", ""}};
  }
  void put(const char* name) const { std::ofstream(dir + "/" + name) << "x"; }  // a file a step waits for
  pid_t start() const {
    const char* tmp_was = std::getenv("TMPDIR");
    const std::string tmp_keep = tmp_was ? tmp_was : "";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--write-dir", dir + "/wd", "--window", "854x480", "--nosound", "--hidden"}, log);
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (tmp_was) setenv("TMPDIR", tmp_keep.c_str(), 1);
    return pid;
  }
  std::string end(pid_t pid) const {
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    return text_of(log);
  }
};
void lines_with(const std::string& log, std::initializer_list<const char*> what) {  // in the log's order, each once in a row
  std::istringstream in(log);
  std::string last;
  for (std::string l; std::getline(in, l);)
    for (const char* w : what)
      if (has(l, w) && l != last) {
        std::printf("    %s\n", (last = l).substr(0, 230).c_str());
        break;
      }
}
}  // namespace

// A click with no mouse move before it (a layout forgot what was under the mouse until it moved): the settings' third
// switch clicked twice; BACK on a game's page, then the cover the main screen draws there. Pressed on one switch and let go
// over another: neither.
TEST(launcher_click_without_a_move_presses) {
  // At 854x480's points: the gear, the third switch, the second.
  const LauncherRun s = run_launcher_with("launcher_still_switch", "exit 0", nullptr, {{"MW3_LAUNCHER_FRAMES", "240"},
                                          {"MW3_LAUNCHER_MOUSE", "click 600,24;click 766,184;still 766,184;still 766,184;down 766,184;up 766,140"}}, nullptr, false);
  lines_with(s.log, {"mouse: ", "launcher: setting "});
  std::string flips;
  for (size_t at = 0; (at = s.log.find("launcher: setting ", at)) != std::string::npos; ++at) flips += s.log.substr(at + 18, s.log.find('\n', at) - at - 18) + "|";
  EXPECT(s.exited && flips == "Send anonymous usage counts: off, saved|Send anonymous usage counts: on, saved|Send anonymous usage counts: off, saved|");
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_still_screen";
  GameX x(dir, "file://" + dir, true);  // BACK at 427,400 on its page, the third cover there on the main screen
  x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X SETTINGS"});
  x.env.push_back({"MW3_LAUNCHER_MOUSE", "wait " + dir + "/opened;still 427,400;still 427,400"});
  const pid_t pid = x.start();
  EXPECT(log_has(x.log, "launcher: screen game", 30));
  x.put("opened");
  const std::string log = x.end(pid);
  lines_with(log, {"mouse: ", "launcher: screen "});
  const size_t page = log.find("launcher: screen game"), first = log.find("mouse: still", page), back = log.find("launcher: screen main", first);
  const size_t second = log.find("mouse: still", back);
  EXPECT(page != std::string::npos && first != std::string::npos && back != std::string::npos && second != std::string::npos);
  EXPECT(second != std::string::npos && log.find("launcher: screen main", second) != std::string::npos);  // the cover's press draws the banner again
}

// The button a pad or the keys picked stays picked when a check that answers draws the page again (Game X's releases list
// held until the pick), so A or Enter presses it; its button gone (an UPDATE made in the background), the first of its row.
TEST(launcher_keeps_the_picked_button_when_redrawn) {
  for (const char* by : {"pad", "keys", "gone"}) {
    const std::string c = by, dir = std::string(MW3_TEST_TMP) + "/launcher_kept_" + c;
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    HeldServer web(dir, c == "gone" ? ".zip" : "btx-re.json");
    GameX x(dir, web.url, true);
    const std::string w = dir + "/answered";
    if (c == "pad") x.env.push_back({"MW3_LAUNCHER_VPAD", "down,down,right,wait:" + w + ",south,wait:" + w});
    if (c == "keys") x.env.push_back({"MW3_LAUNCHER_MOUSE", "key Down;key Down;key Right;key F9;wait " + w + ";key Return;key F9"});
    if (c == "gone") {
      x.env.push_back({"MW3_GAMES_AUTO_UPDATE", "1"}), x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X COVER"});
      x.env.push_back({"MW3_LAUNCHER_VPAD", "wait:" + dir + "/btx-asked,down,right,wait:" + w + ",wait:" + w});
    }
    const pid_t pid = x.start();
    const std::string picked = c == "pad" ? "pad focus MECHWARRIOR 1" : c == "keys" ? "key F9, at " : "pad focus GAME X UPDATE";
    if (c == "gone") {
      EXPECT(log_has(x.log, "pressed GAME X COVER", 30));
      x.put("btx-asked");
    }
    EXPECT(log_has(x.log, picked, 30));
    web.go = true;
    EXPECT(log_has(x.log, c == "gone" ? "background update: Game X 0.2.0 is installed" : "UPDATE ALL (1)", 30));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    x.put("answered");
    const std::string log = x.end(pid);
    std::printf("  %s:\n", by);
    lines_with(log, {"pad focus", "pad step", "launcher: key", "background update:", "UPDATE ALL (1)"});
    if (c == "pad") {
      const std::vector<std::string> f = pad_focus(log);
      EXPECT(f.size() == 6 && f[2] == f[3] && has(f[2], " COVER") && f[4] != "(none)" && f[4] != f[3]);  // held through the answer; A: its banner's button
    } else if (c == "keys") {
      const size_t a = log.find("key F9, at "), b = log.find("key Return, at "), d = log.find("key F9, at ", b);
      const auto name = [&](size_t at) { return at == std::string::npos ? std::string("no step") : log.substr(log.find("at ", at) + 3, log.find('\n', at) - log.find("at ", at) - 3); };
      EXPECT(has(name(a), " COVER") && name(b) == name(a) && name(d) != "(none)" && name(d) != name(a));
    } else {
      const std::vector<std::string> f = pad_focus(log);
      EXPECT(!f.empty() && f.back() == "GAME X");
    }
    if (!check::failures) std::filesystem::remove_all(dir, ec);
  }
}

// LB and RB leave the tab they open picked, so A and the d-pad go on from there.
TEST(launcher_shoulders_pick_the_tab_they_open) {
  const LauncherRun r = pad_run("launcher_shoulders", "down,right,south,rb,lb,down", true);
  const std::vector<std::string> f = pad_focus(r.log);
  std::printf("  %s\n", joined(f).c_str());
  EXPECT(r.exited && f.size() == 6);
  if (f.size() != 6) return;
  EXPECT(f[2] == "SETTINGS" && f[3].rfind("WHAT'S NEW", 0) == 0 && f[4] == "SETTINGS" && f[5] != "(none)" && f[5] != "SETTINGS");
}

// A download canceled without a mouse (its screen heard no pad or key): B or Escape; A or Enter, the first press picking
// CANCEL; the d-pad or the stick, then A; a pad plugged in meanwhile. On a Switch Pro, A and B as printed (BT-198).
TEST(launcher_download_canceled_by_a_pad_or_the_keys) {
  struct Case {
    const char* name;
    bool pad;
    const char* steps;
    const char* ids = "";
  };
  for (const Case& c : {Case{"b", true, ",east"}, Case{"b_switch", true, ",south", "057e:2009"}, Case{"a_switch", true, ",east,east", "057e:2009"}, Case{"a", true, ",south,south"}, Case{"dpad", true, ",down,south"}, Case{"stick", true, ",stick:down,south"}, Case{"replug", true, ",unplug,east"},
                        Case{"escape", false, ";key Escape"}, Case{"enter", false, ";key Return;key Return"}}) {
    const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_cancel_" + c.name;
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    HeldServer web(dir, ".zip");
    GameX x(dir, web.url, false);
    x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X"}), x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "DOWNLOAD"});
    x.env.push_back(c.pad ? std::pair<std::string, std::string>{"MW3_LAUNCHER_VPAD", "wait:" + dir + "/coming" + c.steps}
                          : std::pair<std::string, std::string>{"MW3_LAUNCHER_MOUSE", "wait " + dir + "/coming" + c.steps});
    if (*c.ids) x.env.push_back({"MW3_LAUNCHER_VPAD_IDS", c.ids});
    const pid_t pid = x.start();
    const bool work = log_has(x.log, "screen work: CANCEL", 30);
    std::this_thread::sleep_for(std::chrono::milliseconds(500));  // half of it in
    x.put("coming");
    const bool canceled = log_has(x.log, "anceled", 10);
    web.go = true;  // never canceled: it ends by itself
    const std::string log = x.end(pid);
    std::printf("  %s:\n", c.name);
    lines_with(log, {"pad step", "pad focus", "launcher: key", "screen work", "anceled", "is installed"});
    if (std::string(c.name) == "a_switch") EXPECT(has(log, "pad focus CANCEL"));  // picked first, not canceled at once
    EXPECT(work && canceled && !has(log, "is installed.") && !std::filesystem::exists(dir + "/games/Game X/btx", ec));
    EXPECT(log.find("launcher: screen main", log.find("screen work")) != std::string::npos);
    if (!check::failures) std::filesystem::remove_all(dir, ec);
  }
}

// A pad plugged in while a game starts (before its first frame, when the launcher waits for it) works afterwards.
TEST(launcher_pad_plugged_in_during_a_start_works) {
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_pad_start", s = dir + "/s-";
  std::thread plugged([&] {  // the game's first frame once the pad is in again
    const std::string log = dir + "/launcher.log";
    for (int i = 0; i < 600; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(50))) {
      const std::string t = text_of(log);
      if (const size_t at = t.find("pad step unplug"); at != std::string::npos && t.find("virtual pad attached", at) != std::string::npos) break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    std::ofstream(s + "in") << "x";
  });
  const LauncherRun r = run_launcher_with("launcher_pad_start", ": > \"" + s + "started\"; while [ ! -f \"" + s + "in\" ]; do sleep 0.1; done; READY; sleep 1; : > \"" + s + "ready\"; sleep 1", nullptr,
                                          {{"MW3_LAUNCHER_FRAMES", "300"}, {"MW3_LAUNCHER_FRAMES_HOLD", "running"}, {"MW3_LAUNCHER_PRESS", "MECHWARRIOR 3"}, {"MW3_LAUNCHER_PAD_BACKGROUND", "1"},
                                           {"MW3_LAUNCHER_VPAD", "wait:" + s + "started,unplug,wait:" + s + "ready,down,down"}}, nullptr, false);
  plugged.join();
  lines_with(r.log, {"virtual pad", "pad step", "pad focus", "started ", "first frame "});
  const size_t out = r.log.find("pad step unplug"), frame = r.log.find("the game's first frame");
  const std::vector<std::string> f = pad_focus(r.log);
  EXPECT(r.exited && out != std::string::npos && frame != std::string::npos && out < frame && r.log.find("started ") < out);
  EXPECT(has(r.log, "pad step down") && !f.empty() && f.back() != "(none)");
}

// UPDATE ALL with a game whose update is already coming in the background: waited for, then done, and the launcher's own
// goes after it (its download nowhere here). CANCEL ends the wait, not the background update. One that waits for the game to
// be closed (started outside the launcher) is skipped; one that fails is tried again as the game's own UPDATE. "closed": it
// waited for the game (the launcher's own run), which has closed since, and goes in now (the game's --update, held): waited for.
TEST(launcher_update_all_waits_for_a_background_update) {
  namespace fs = std::filesystem;
  for (const char* name : {"done", "cancel", "open", "closed", "fails"}) {
    const std::string c = name, dir = std::string(MW3_TEST_TMP) + "/launcher_all_bg_" + c;
    std::error_code ec;
    fs::remove_all(dir, ec);
    HeldServer web(dir, ".zip");
    GameX x(dir, web.url, true, true, c != "fails");
    x.env.push_back({"MW3_GAMES_AUTO_UPDATE", "1"}), x.env.push_back({"MW3_LAUNCHER_PRESS", "UPDATE ALL (2)"});
    x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", c == "cancel" ? "UPDATE ALL|CANCEL" : "UPDATE ALL"});
    pid_t outside = -1;
    if (c == "open") {  // a real program (a script runs as the shell): our stub, which answers no --status; its record is enough
      const std::string prog = dir + "/games/Game X/btx";
      fs::remove(prog, ec), fs::copy_file(MW3_VERSION_STUB, prog, ec);
      fs::permissions(prog, fs::perms::owner_all, ec);
      char a1[] = "--sleep", a2[] = "120";
      char* argv[] = {const_cast<char*>(prog.c_str()), a1, a2, nullptr};
      EXPECT(posix_spawn(&outside, prog.c_str(), nullptr, nullptr, argv, environ) == 0);
    }
    if (c == "closed") {
      std::ofstream(dir + "/games/Game X/btx")
          << "#!/bin/sh\nR='" << dir << "'\ncase \"$1\" in\n--status) echo '{\"kit\": 1, \"game\": \"btx\", \"version\": \"'$(cat \"$R/ver\" 2>/dev/null || echo 0.1.0)'\", "
             "\"files\": {\"state\": \"ready\", \"where\": \"" << dir << "\"}, \"first_run\": {\"pending\": []}, \"needs\": [], \"update\": 2}';;\n"
             "--update) : > \"$R/updating\"; while [ ! -f \"$R/finish\" ]; do sleep 0.1; done; echo 0.2.0 > \"$R/ver\"\n"
             "  printf 'game=btx\\ntag=btx-v0.2.0\\nfrom=github\\n' > \"$R/games/Game X/rebuild-game.txt\"; echo '{\"done\": true, \"ok\": true, \"version\": \"0.2.0\"}';;\n"
             "*) while [ ! -f \"$R/stop\" ]; do sleep 0.1; done;;\nesac\nexit 0\n";
      x.env.push_back({"MW3_LAUNCHER_FRAMES_HOLD", "checks,running,background"}), x.env.push_back({"MW3_LAUNCHER_PRESS_WHEN", dir + "/updating"});
      x.env.push_back({"MW3_LAUNCHER_VPAD", "wait:" + dir + "/listed,down,down,south,south,x"});  // its cover, its button; x: a few frames on
    }
    const pid_t pid = x.start();
    if (c == "closed") {
      EXPECT(log_has(x.log, "btx-v0.2.0 downloads in the background", 30));
      x.put("listed");
      EXPECT(log_has(x.log, "pad step x", 30));  // running, and the background update knows it
      web.go = true;
      EXPECT(log_has(x.log, "btx: its update waits for the game to be closed", 30));
      x.put("stop");
    }
    EXPECT(log_has(x.log, "update all: Game X 0.2.0: updating in the background: waited for", 30));
    if (c == "cancel") EXPECT(log_has(x.log, "update all: ended: ", 30));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    web.go = true, x.put("finish");
    if (outside > 0) {
      EXPECT(log_has(x.log, "update all: ended: ", 30));
      ::kill(outside, SIGTERM);
      int st = 0;
      EXPECT(waited(outside, &st));
    }
    const std::string log = x.end(pid);
    std::printf("  %s:\n", name);
    lines_with(log, {"pressed ", "in the background", "background update:", "to be closed", "update all:"});
    const size_t at = log.find("update all: ended: ");
    const std::string ended = at == std::string::npos ? std::string() : log.substr(at + 19, log.find('\n', at) - at - 19);
    EXPECT(!has(log, "it could not start"));
    if (c == "done" || c == "closed") EXPECT(ended.rfind("Game X 0.2.0: done; BattleTech launcher 98.1.0: failed: ", 0) == 0 && has(log, "BattleTech launcher 98.1.0: at work"));
    if (c == "cancel") EXPECT(ended == "Game X 0.2.0: skipped: canceled; BattleTech launcher 98.1.0: skipped: canceled");
    if (c == "open") EXPECT(ended.rfind("Game X 0.2.0: skipped: it updates once it's closed; BattleTech launcher 98.1.0: failed: ", 0) == 0);
    if (c == "fails")
      EXPECT(has(log, "update all: Game X 0.2.0: at work") && ended.rfind("Game X 0.2.0: failed: ", 0) == 0 && has(ended, "98.1.0: not yet: it restarts"));
    else
      EXPECT(has(log, c == "closed" ? "background update: Game X is updated to 0.2.0." : "background update: Game X 0.2.0 is installed.") && has(text_of(dir + "/games/Game X/rebuild-game.txt"), "tag=btx-v0.2.0"));
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// UNINSTALL on a game started outside the launcher and still running (our stub: a script runs as the shell): refused,
// nothing changed; closed, it goes. (One the launcher started has its UNINSTALL grayed.)
TEST(launcher_uninstall_refused_while_the_game_runs) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_un_running", prog = dir + "/games/Game X/btx";
  std::error_code ec;
  fs::remove_all(dir, ec);
  GameX x(dir, "file://" + dir, true);
  fs::remove(prog, ec), fs::copy_file(MW3_VERSION_STUB, prog, ec);
  fs::permissions(prog, fs::perms::owner_all, ec);
  char a1[] = "--sleep", a2[] = "120";
  char* argv[] = {const_cast<char*>(prog.c_str()), a1, a2, nullptr};
  pid_t outside = -1;
  EXPECT(posix_spawn(&outside, prog.c_str(), nullptr, nullptr, argv, environ) == 0);
  const std::string before = text_of(prog);
  x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X SETTINGS"}), x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "UNINSTALL|UNINSTALL"});
  const std::string refused = x.end(x.start());
  EXPECT(has(refused, "Nothing was removed: Game X is running. Close it and try again.") && !has(refused, "was uninstalled"));
  EXPECT(!before.empty() && text_of(prog) == before && has(text_of(dir + "/games/Game X/rebuild-game.txt"), "tag=btx-v0.1.0"));
  ::kill(outside, SIGTERM);
  int st = 0;
  EXPECT(waited(outside, &st));
  const std::string gone = x.end(x.start());
  for (const std::string& log : {refused, gone}) lines_with(log, {"pressed ", "Nothing was", "was uninstalled"});
  EXPECT(has(gone, "Game X was uninstalled.") && !fs::exists(prog, ec));
  if (!check::failures) fs::remove_all(dir, ec);
}

// A copy the player linked (BT-194): its row says why the launcher could not remove it whole, or nothing where it could;
// UNLINK forgets it, remembers it was unlinked and deletes nothing.
TEST(launcher_linked_copy_says_why_and_unlinks) {
  namespace fs = std::filesystem;
  struct Case {
    const char *name, *at, *beside, *why;  // the program; another game's beside it; what the row says after the version
  };
  for (const Case& c : {Case{"loose", "/linked/btx", nullptr, " It is in a folder of its own: delete that yourself."},
                        Case{"app", "/linked/Game X.app/Contents/MacOS/btx", nullptr, ""},
                        Case{"package", "/linked/Games.app/Contents/MacOS/btx", "mw3", " It is in one package with MechWarrior 3."}}) {
    const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_linked_" + c.name, prog = dir + c.at;
    std::error_code ec;
    fs::remove_all(dir, ec);
    GameX x(dir, "file://" + dir, true);
    fs::create_directories(fs::path(prog).parent_path(), ec);
    fs::rename(dir + "/games/Game X/btx", prog, ec), fs::remove_all(dir + "/games/Game X", ec);
    if (c.beside) std::ofstream(fs::path(prog).parent_path() / c.beside) << "x";
    std::ofstream(dir + "/wd/mw3.cfg") << "link_btx=" << prog << "\n";
    const std::string before = text_of(prog);
    x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X SETTINGS"}), x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "UNLINK"});
    const std::string log = x.end(x.start()), cfg = "\n" + text_of(dir + "/wd/mw3.cfg");
    lines_with(log, {"rebuild: GAME X", "pressed ", "unlinked "});
    EXPECT(has(log, (std::string("rebuild: GAME X | Version 0.1.0, linked.") + c.why + " | Linked: ").c_str()) && has(log, " | LOCATE UNLINK\n"));
    EXPECT(has(log, ("games: btx: unlinked " + prog + "\n").c_str()) && has(log, "rebuild: GAME X | Not installed."));
    EXPECT(has(cfg, ("\nunlinked_btx=" + prog + "\n").c_str()) && !has(cfg, "\nlink_btx=/"));
    EXPECT(!before.empty() && text_of(prog) == before);
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

namespace {
// A launcher whose steps wait for files of the test's (GameX::put); no frame limit, so it ends only by its own quit.
pid_t start_until_quit(GameX& x, const std::string& mouse, const std::string& pad = "") {
  x.env.push_back({"MW3_LAUNCHER_FRAMES", "0"}), x.env.push_back({"MW3_LAUNCHER_MOUSE", mouse});
  if (!pad.empty()) x.env.push_back({"MW3_LAUNCHER_VPAD", pad});
  return x.start();
}
std::string end_soon(const GameX& x, pid_t pid, int seconds = 15) {  // killed past that: it did not quit
  int status = 0;
  EXPECT(waited(pid, &status, seconds) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
  return text_of(x.log);
}
size_t times(const std::string& log, const char* what) {
  size_t n = 0;
  for (size_t at = 0; (at = log.find(what, at)) != std::string::npos; ++at) ++n;
  return n;
}
}  // namespace

// BT-196: the ways out while a DOWNLOAD the player pressed is half in, and each answer. KEEP GOING is picked first, and
// Escape's and B's; kept, the install ends as if nothing was asked, and the next close quits. QUIT AND STOP: nothing
// installed. The install ending under the box closes it. A signal is never asked.
TEST(launcher_quit_asks_while_a_game_installs) {
  namespace fs = std::filesystem;
  struct Case {
    const char* name;
    const char* way;     // close: the window's X; quit: the Mac's Cmd+Q and its Dock
    const char* answer;  // steps once asked (";" the mouse and keys, "," a pad)
    enum { kKeep, kStop, kEnds, kSignal, kSignalOnly } end;
  };
  for (const Case& c : {Case{"x_enter", "close", ";key Return", Case::kKeep}, Case{"x_escape", "close", ";key Escape", Case::kKeep},
                        Case{"x_click_keep", "close", ";click 315,302", Case::kKeep}, Case{"x_pad_b", "close", ",east", Case::kKeep},
                        Case{"x_pad_a", "close", ",south", Case::kKeep}, Case{"x_twice", "close", ";close;key Escape", Case::kKeep},
                        Case{"x_stop", "close", ";key Right;key Return", Case::kStop}, Case{"x_click_stop", "close", ";click 538,302", Case::kStop},
                        Case{"x_pad_stop", "close", ",right,south", Case::kStop}, Case{"x_ends", "close", "", Case::kEnds},
#if defined(__APPLE__)
                        Case{"q_enter", "quit", ";key Return", Case::kKeep}, Case{"q_stop", "quit", ";key Right;key Return", Case::kStop},
                        Case{"q_twice", "quit", ";quit;close;key Escape", Case::kKeep},
#endif
                        Case{"signal_asked", "close", "", Case::kSignal}, Case{"signal", "", "", Case::kSignalOnly}}) {
    const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_quit_" + c.name, prog = dir + "/games/Game X/btx";
    std::error_code ec;
    fs::remove_all(dir, ec);
    HeldServer web(dir, ".zip");
    GameX x(dir, web.url, false);
    x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X"}), x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "DOWNLOAD"});
    const bool pad = c.answer[0] == ',', keys = c.answer[0] == ';';
    std::string mouse = "wait " + dir + "/coming;" + (c.end == Case::kSignalOnly ? "still 1,1" : c.way);
    if (keys) mouse += ";wait " + dir + "/asked" + c.answer;
    mouse += ";wait " + dir + "/over;close";
    const pid_t pid = start_until_quit(x, mouse, pad ? "wait:" + dir + "/asked" + c.answer : "");
    EXPECT(log_has(x.log, "screen work: CANCEL", 30));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));  // half of it in
    x.put("coming");
    if (c.end == Case::kSignalOnly) std::this_thread::sleep_for(std::chrono::milliseconds(300));
    else EXPECT(log_has(x.log, "asked: Game X is still being installed. If you quit now, the install stops and is undone.", 10));
    std::string log;
    if (c.end == Case::kSignal || c.end == Case::kSignalOnly) {
      ::kill(pid, SIGTERM);
      log = end_soon(x, pid);
      EXPECT(has(log, "quit: told to by the system: not asked") && times(log, ": asked: ") == (c.end == Case::kSignal ? 1u : 0u));
    } else {
      x.put("asked");
      if (c.end == Case::kStop) {
        log = end_soon(x, pid);
        EXPECT(has(log, "quit: QUIT AND STOP"));
      } else {
        if (c.end == Case::kKeep) EXPECT(log_has(x.log, "quit: kept going", 10));
        web.go = true;
        EXPECT(log_has(x.log, "is installed.", 30));
        if (c.end == Case::kEnds) EXPECT(log_has(x.log, "quit: the work ended: the launcher stays open", 10));
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        int status = 0;
        const bool open = waitpid(pid, &status, WNOHANG) == 0;
        EXPECT(open);
        x.put("over");
        if (open) log = end_soon(x, pid);
        EXPECT(times(log, ": asked: ") == 1);  // nothing at work now: it quits
      }
    }
    std::printf("  %s:\n", c.name);
    lines_with(log, {"launcher: quit:", "launcher: step ", "launcher: key", "pad step", "screen ", "is installed"});
    const bool kept = c.end == Case::kKeep || c.end == Case::kEnds;
    EXPECT(fs::exists(prog, ec) == kept && fs::exists(dir + "/games/Game X/rebuild-game.txt", ec) == kept);
    if (kept) EXPECT(log.find("screen main", log.find(c.end == Case::kKeep ? "quit: kept going" : "quit: the work ended")) != std::string::npos);
    if (const size_t at = log.find("quit: kept going"); c.end == Case::kKeep) EXPECT(at != std::string::npos && log.find("screen work: CANCEL\n", at) != std::string::npos);
    if (std::string(c.name) == "x_twice" || std::string(c.name) == "q_twice") EXPECT(times(log, ": asked already") == (c.name[0] == 'x' ? 1u : 2u));
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// BT-195: the state the launcher writes out (MW3_LAUNCHER_STATE) against its screens: tools/launcher/state_check.py draws
// each screen again from the state alone and compares every word and button. Here a game not installed, its download half
// in, the question before quitting over it, kept going, and the game ready.
namespace {
bool state_checked(const std::string& at) {
  std::fflush(stdout);
  return std::system(("python3 '" MW3_TEST_FIXTURES "/../../tools/launcher/state_check.py' '" + at + "'").c_str()) == 0;
}
}  // namespace
TEST(launcher_state_says_what_a_run_shows) {
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_state_run", file = dir + "/state.jsonl";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  HeldServer web(dir, ".zip");
  GameX x(dir, web.url, false);
  x.env.push_back({"MW3_LAUNCHER_STATE", file});
  x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X"}), x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "DOWNLOAD"});
  const pid_t pid = start_until_quit(x, "wait " + dir + "/coming;close;wait " + dir + "/asked;key Return;wait " + dir + "/over;close");
  EXPECT(log_has(x.log, "screen work: CANCEL", 30));
  std::this_thread::sleep_for(std::chrono::milliseconds(300));  // half of it in
  x.put("coming");
  EXPECT(log_has(x.log, "asked: Game X is still being installed.", 10));
  x.put("asked");
  EXPECT(log_has(x.log, "quit: kept going", 10));
  web.go = true;
  EXPECT(log_has(x.log, "is installed.", 30));
  std::this_thread::sleep_for(std::chrono::milliseconds(500));
  x.put("over");
  end_soon(x, pid);
  // Each in its order; each line one state.
  const std::string said = text_of(file);
  size_t at = 0;
  for (const char* want : {"\"status\": \"available\"", "\"kind\": \"install\", \"game\": \"btx\"", "\"question\": {\"id\": \"quit\"",
                           "\"question\": null", "\"status\": \"ready\""}) {
    at = said.find(want, at == std::string::npos ? 0 : at);
    if (at == std::string::npos) std::printf("  not there, or not after the one before: %s\n", want);
    EXPECT(at != std::string::npos);
  }
  EXPECT(state_checked(file));
  if (!check::failures) std::filesystem::remove_all(dir, ec);
}

#if defined(__APPLE__)  // shots.sh's stand-in downloads have the Mac's names
// The same for every picture of tools/launcher/shots.sh.
TEST(launcher_state_says_what_every_picture_shows) {
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_state_shots";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  std::filesystem::create_directories(dir, ec);
  std::fflush(stdout);
  EXPECT(std::system(("bash '" MW3_TEST_FIXTURES "/../../tools/launcher/shots.sh' '" MW3_LAUNCHER_BIN "' '" + dir + "/out' '" + dir + "/scratch'").c_str()) == 0);
  size_t pictures = 0, states = 0;
  for (const auto& f : std::filesystem::directory_iterator(dir + "/out", ec)) pictures += f.path().extension() == ".bmp", states += f.path().extension() == ".jsonl";
  std::printf("  %zu pictures, %zu states\n", pictures, states);
  EXPECT(pictures > 100 && states == pictures);
  EXPECT(state_checked(dir + "/out"));
  if (!check::failures) std::filesystem::remove_all(dir, ec);
}
#endif

// BT-196: which work asks, in its own words: an UPDATE, UPDATE ALL and an uninstall (the game's own, at work until told to
// stop); not a background update, nor the launcher's own update. A game's original files coming on its card (its search of
// this computer, at work until told to stop): by the
// window's X, QUIT, Escape and B, which quit on the main screen.
TEST(launcher_quit_asks_by_what_goes_on) {
  namespace fs = std::filesystem;
  struct Case {
    const char* name;
    const char* press;
    const char* then;
    const char* going;  // in the log: at work
    const char* asks;   // the question's start, "" not asked
    const char* way = "close";
  };
  const char* const kFiles = "Game X's game files are still coming. If you quit now, that stops, and it starts over the next time.";
  for (const Case& c : {Case{"update", "GAME X UPDATE", "", "work: UPDATING GAME X", "Game X is still being updated. If you quit now, the update stops and the version you have stays."},
                        Case{"all", "UPDATE ALL (1)", "UPDATE ALL", "update all: Game X 0.2.0: at work", "Your updates are still being installed. If you quit now, the one at work stops, and what"},
                        Case{"uninstall", "GAME X SETTINGS", "UNINSTALL|UNINSTALL", "work: UNINSTALLING GAME X", "Game X is still being uninstalled. If you quit now, a part of it may stay."},
                        Case{"background", "", "", "btx-v0.2.0 downloads in the background", ""},
                        Case{"launcher", "UPDATE ALL (1)", "UPDATE ALL", "work: DOWNLOADING THE UPDATE", ""},
                        Case{"files_x", "", "", "work: GETTING THE ORIGINAL GAME FILES", kFiles}, Case{"files_quit", "QUIT", "", "work: GETTING THE ORIGINAL GAME FILES", kFiles, ""},
                        Case{"files_escape", "", "", "work: GETTING THE ORIGINAL GAME FILES", kFiles, "key Escape"},
                        Case{"files_b", "", "", "work: GETTING THE ORIGINAL GAME FILES", kFiles, "east"}}) {
    const std::string n = c.name, dir = std::string(MW3_TEST_TMP) + "/launcher_quit_by_" + n, L = dir + "/games/Game X";
    const bool files = n.rfind("files", 0) == 0, pad = std::string(c.way) == "east";
    std::error_code ec;
    fs::remove_all(dir, ec);
    HeldServer web(dir, n == "launcher" ? "held.bin" : ".zip");
    GameX x(dir, web.url, n != "launcher", n == "launcher");
    if (n == "background") x.env.push_back({"MW3_GAMES_AUTO_UPDATE", "1"});
    if (n == "launcher") {  // its own download half in, so nothing is ever put in place
      std::string api = text_of(dir + "/api/launcher.json");
      api.replace(api.find("file:///nowhere/x"), 17, web.url + "/held.bin");
      std::ofstream(dir + "/api/launcher.json") << api;
      std::ofstream(dir + "/held.bin") << std::string(1000, 'x');
      std::ofstream(dir + "/api/btx-re.json") << "[]";
    }
    if (files || n == "uninstall") {
      std::ofstream(L + "/btx") << "#!/bin/sh\ncase \"$1 $2\" in\n'--status ') echo '{\"kit\": 1, \"game\": \"btx\", \"version\": \"0.2.0\", \"files\": {\"state\": \""
                                << (files ? "missing" : "ready") << "\", \"where\": \"" << dir << "\"}, \"first_run\": {\"pending\": []}, \"needs\": [], \"setup\": 1"
                                << (files ? "" : ", \"uninstall\": 1") << "}';;\n'--setup --search') read a; echo \"$a\" > '" << dir << "/told';;\n"
                                   "'--uninstall '*) read a; echo \"$a\" > '" << dir << "/told'; echo '{\"done\": true, \"ok\": false, \"cancelled\": true}';;\nesac\nexit 0\n";
      std::ofstream(L + "/rebuild-game.txt") << "game=btx\ntag=btx-v0.2.0\nfrom=github\n";
    }
    if (files) {
      const std::string disc(300000, 'o');
      std::ofstream(dir + "/disc.zip") << disc;
      std::string cat = text_of(dir + "/catalog.json");
      const std::string at = "\"badge\": \"badge_mw3.png\"";
      cat.replace(cat.find(at), at.size(), at + ", \"original\": [{\"url\": \"file://" + dir + "/disc.zip\", \"sha256\": \"" +
                                               rekit::sha256_hex(reinterpret_cast<const uint8_t*>(disc.data()), disc.size()) + "\", \"size\": 300000, \"name\": \"disc.zip\"}]");
      std::ofstream(dir + "/catalog.json") << cat;
      x.env.push_back({"MW3_LAUNCHER_AUTO_ORIGINAL", "1"});
    }
    if (*c.press) x.env.push_back({"MW3_LAUNCHER_PRESS", c.press});
    if (*c.then) x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", c.then});
    if (n == "files_quit") x.env.push_back({"MW3_LAUNCHER_PRESS_WHEN", dir + "/coming"});
    std::string mouse = "wait " + dir + "/coming";
    if (*c.way && !pad) mouse += std::string(";") + c.way;
    if (*c.asks) mouse += ";wait " + dir + "/asked;key Right;key Return";
    const pid_t pid = start_until_quit(x, mouse, pad ? "wait:" + dir + "/coming,east" : "");
    EXPECT(log_has(x.log, c.going, 30));
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    x.put("coming");
    if (*c.asks) EXPECT(log_has(x.log, std::string("asked: ") + c.asks, 10));
    x.put("asked");
    const std::string log = end_soon(x, pid);
    std::printf("  %s:\n", c.name);
    lines_with(log, {"launcher: quit:", "launcher: step ", "launcher: key", "pad step", "pressed "});
    EXPECT(times(log, ": asked: ") == (*c.asks ? 1u : 0u) && has(log, "quit: QUIT AND STOP") == (*c.asks != 0));
    if (n == "launcher") EXPECT(!fs::exists(L + "/btx", ec));
    else EXPECT(has(text_of(L + "/rebuild-game.txt"), files || n == "uninstall" ? "tag=btx-v0.2.0" : "tag=btx-v0.1.0") && fs::exists(L + "/btx", ec));
    if (files || n == "uninstall") EXPECT(text_of(dir + "/told") == "cancel\n");
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// BT-203: a game that hands its update (or its removal) to its own Setup, here a stand-in that goes on alone until <dir>/go.
// "before": the update stops, as ever. "turns": handed over under the question, whose words and button follow. "after",
// "all" (UPDATE ALL, the launcher's own still to come), "removal": asked once handed over. "install": the game putting it in
// place itself, past its last look at a cancel. QUIT ends the launcher at once; the Setup, never told to stop, ends its work.
TEST(launcher_quit_says_a_started_setup_finishes_by_itself) {
  namespace fs = std::filesystem;
  const char* const kStops = "asked: Game X is still being updated. If you quit now, the update stops and the version you have stays.";
  const char* const kAlone = "Game X's update is almost done. You can quit now: it finishes by itself.";
  struct Case {
    const char* name;
    const char* press;
    const char* then;
    const char* asks;
  };
  for (const Case& c : {Case{"before", "GAME X UPDATE", "", kStops}, Case{"turns", "GAME X UPDATE", "", kStops}, Case{"after", "GAME X UPDATE", "", kAlone},
                        Case{"install", "GAME X UPDATE", "", kAlone},
                        Case{"all", "UPDATE ALL (2)", "UPDATE ALL", "Game X's update is almost done. If you quit now, it finishes by itself, and what is not updated yet keeps the version it has."},
                        Case{"removal", "GAME X SETTINGS", "UNINSTALL|UNINSTALL", "Game X is almost uninstalled. You can quit now: the rest finishes by itself."}}) {
    const std::string n = c.name, dir = std::string(MW3_TEST_TMP) + "/launcher_quit_setup_" + n, L = dir + "/games/Game X";
    std::error_code ec;
    fs::remove_all(dir, ec);
    GameX x(dir, "file://" + dir, true, n == "all");
    std::ofstream(L + "/btx")
        << "#!/bin/sh\nR='" << dir << "'\ncase \"$1\" in\n--status) echo '{\"kit\": 1, \"game\": \"btx\", \"version\": \"'$(cat \"$R/ver\" 2>/dev/null || echo 0.1.0)'\", \"files\": "
           "{\"state\": \"ready\", \"where\": \"" << dir << "\"}, \"first_run\": {\"pending\": []}, \"needs\": [], \"update\": 2, \"uninstall\": 1}';;\n"
           "--update|--uninstall) echo '{\"done\": false, \"step\": \"" << (n == "install" ? "install" : "download") << "\", \"fraction\": 0.5, \"words\": \"At work\"}'\n"
           "  (read a && echo \"$a\" > \"$R/told\") <&0 &\n  : > \"$R/at-work\"\n"
           "  while [ ! -f \"$R/hand-over\" ]; do if [ -f \"$R/told\" ] && [ " << (n == "install" ? "a = b" : "a = a")
        << " ]; then echo '{\"done\": true, \"ok\": false, \"cancelled\": true}'; exit 1; fi; sleep 0.05; done\n"
           "  : > \"$R/helper\"\n"
           "  (while [ ! -f \"$R/go\" ]; do sleep 0.05; done; echo 0.2.0 > \"$R/ver\"; rm -f \"$R/helper\") </dev/null >/dev/null 2>&1 &\n"
           "  echo '{\"done\": true, \"ok\": true, \"pending\": \"setup\", \"helper\": \"" << dir << "/helper\"}';;\nesac\nexit 0\n";
    x.env.push_back({"MW3_LAUNCHER_PRESS", c.press});
    if (*c.then) x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", c.then});
    const pid_t pid = start_until_quit(x, "wait " + dir + "/coming;close;wait " + dir + "/asked;key Right;key Return");
    const auto wait_for = [&](const char* file, bool there) {
      for (int i = 0; i < 400 && fs::exists(dir + "/" + file, ec) != there; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
      return fs::exists(dir + "/" + file, ec) == there;
    };
    EXPECT(wait_for("at-work", true));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));  // its step read
    const bool stops = n == "before", first = stops || n == "turns" || n == "install";
    if (!first) {
      x.put("hand-over");
      EXPECT(log_has(x.log, "to its setup; waiting", 15));
    }
    x.put("coming");
    EXPECT(log_has(x.log, c.asks, 15));
    if (n == "turns") {
      x.put("hand-over");
      EXPECT(log_has(x.log, (std::string("quit: now: ") + kAlone).c_str(), 15));
    }
    x.put("asked");
    if (n == "install") {  // still at it when the launcher is told to quit: waited for, not ended
      EXPECT(log_has(x.log, "quit: QUIT", 15));
      std::this_thread::sleep_for(std::chrono::milliseconds(300));
      x.put("hand-over");
    }
    const std::string log = end_soon(x, pid);
    std::printf("  %s:\n", c.name);
    lines_with(log, {"launcher: quit:", "handed its", "stopped waiting", "KEEP GOING"});
    EXPECT(times(log, ": asked: ") == 1 && has(log, "quit: QUIT AND STOP") == stops && has(log, "KEEP GOING, QUIT\n") == !stops);
    EXPECT(has(log, "KEEP GOING, QUIT AND STOP") == (stops || n == "turns"));
    EXPECT(fs::exists(dir + "/told", ec) == (stops || n == "install"));
    EXPECT(fs::exists(dir + "/helper", ec) == !stops && !fs::exists(dir + "/ver", ec));  // the Setup still at work
    x.put("go");
    if (!stops) EXPECT(wait_for("helper", false) && has(text_of(dir + "/ver"), "0.2.0"));
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// What the launcher's work leaves of a player's once it ends (BT-212).
namespace {
std::string cfg_line(const std::string& dir, const char* key) {  // `key`'s value in the launcher's mw3.cfg; "-": not there
  std::istringstream in(text_of(dir + "/wd/mw3.cfg"));
  for (std::string l; std::getline(in, l);)
    if (l.rfind(std::string(key) + "=", 0) == 0) return l.substr(std::strlen(key) + 1);
  return "-";
}
std::string held_in(const std::string& dir) {  // the names in a folder; "none": no folder
  std::error_code ec;
  if (!std::filesystem::exists(dir, ec)) return "none";
  std::set<std::string> n;
  for (const auto& e : std::filesystem::directory_iterator(dir, ec)) n.insert(e.path().filename().string());
  std::string all;
  for (const std::string& s : n) all += s + "|";
  return all;
}
void no_releases(const std::string& dir) {
  std::filesystem::create_directories(dir + "/api"), std::filesystem::create_directories(dir + "/games");
  for (const char* repo : {"mech3-re", "mech3-pm-re", "mech1-remake-re", "mech1-re", "inception-re", "inception-remake-re", "revenge-re", "mechcommander-re"})
    std::ofstream(dir + "/api/" + repo + ".json") << "[]";
}
// A stand-in MechWarrior 3 or Pirate's Moon (`pm`) with no game files until its --setup --install, `install`, puts them
// in; what it is asked goes in <dir>/asked, where its files are in <dir>/in.
std::string takes_a_disc(const std::string& dir, bool pm, const std::string& install) {
  return "#!/bin/sh\nR='" + dir + "'\necho \"$*\" >> \"$R/asked\"\ncase \"$1 $2\" in\n"
         "'--status '*) if [ -f \"$R/in\" ]; then ST=ready; else ST=missing; fi\n"
         "  echo '{\"kit\": 1, \"game\": \"" + (pm ? "pm" : "mech3") + "\", \"version\": \"1.0.0\", \"files\": {\"state\": \"'$ST'\", \"where\": \"'\"$(cat \"$R/in\" 2>/dev/null)\"'\", "
         "\"data\": \"1.2\"}, \"first_run\": {\"pending\": []}, \"needs\": [], \"setup\": 1, \"play\": 1}';;\n"
         "'--setup --describe') echo '{\"done\": true, \"ok\": true, \"into\": \"/x\", \"title\": \"T\", \"pick_words\": \"a disc\", \"find_sub\": \"A disc\", \"find_words\": \"Yours.\"}';;\n"
         "'--setup --look') echo '{\"done\": true, \"ok\": true, \"words\": \"A disc.\", \"path\": \"'\"$3\"'\"}';;\n"
         "'--setup --install') mkdir -p \"$5\"\n" + install + "esac\nexit 0\n" + kVersionLine;
}
const std::string kDiscGoesIn = "  mkdir -p \"$5/install\"; echo \"$5/install\" > \"$R/in\"\n"
                                "  echo '{\"done\": true, \"ok\": true, \"where\": \"'\"$5\"'/install\", \"summary\": \"It is set up.\"}';;\n";
}  // namespace

// The data folder moved from a game's find screen: all of it in the new one, the next start finds it there, and this run
// goes on in it: the game started now is given it, its install inside it followed. The old copy stays or goes as asked.
TEST(launcher_moves_the_data_folder_and_goes_on_there) {
  namespace fs = std::filesystem;
  std::error_code ec;
  for (const bool pm : {false, true})
    for (const bool remove : {false, true}) {
      const std::string name = std::string("launcher_moved_") + (pm ? "pm" : "mw3") + (remove ? "_remove" : "_keep"), dir = std::string(MW3_TEST_TMP) + "/" + name;
      const std::string mw3 = dir + "/usual/MechWarrior 3", pms = dir + "/usual/Pirate's Moon", old = pm ? pms : mw3, to = dir + "/drive";
      const std::string play = pm ? "PIRATE'S MOON" : "MECHWARRIOR 3";
      fs::remove_all(dir, ec);
      no_releases(dir), fs::create_directories(to), fs::create_directories(dir + "/bin");
      for (const std::string& d : {mw3, pms}) {
        for (const char* n : {"/install", "/music", "/saves"}) fs::create_directories(d + n);
        std::ofstream(d + "/music/track02.wav") << "x", std::ofstream(d + "/saves/mine.sav") << "my save", std::ofstream(d + "/install/map.zbd") << "a map";
      }
      std::ofstream(mw3 + "/mw3.cfg") << "install=" << mw3 << "/install\npm_install=" << pms << "/install\n";
      for (const char* bin : {"mw3", "mw3pm"}) {
        std::string asks = kAsksAsMw3;
        if (std::strcmp(bin, "mw3pm") == 0) asks.replace(asks.find("\\\"mech3\\\""), 9, "\\\"pm\\\"");
        std::ofstream(dir + "/bin/" + bin) << "#!/bin/sh\n" << asks << "printf '%s\\n' \"$@\" > '" << dir << "/" << bin << "-args'\nexit 0\n" << kVersionLine;
        fs::permissions(dir + "/bin/" + bin, fs::perms::owner_all);
      }
      const std::vector<std::pair<std::string, std::string>> env{
          {"MW3_USUAL_FOLDER", mw3}, {"MW3_PREF_ROOT", dir + "/pref"}, {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"},
          {"MW3_GAME_BIN", dir + "/bin/mw3"}, {"MW3_PM_BIN", dir + "/bin/mw3pm"}, {"MW3_NO_IMPORT", "1"}, {"MW3_LAUNCHER_FRAMES", "400"},
          {"MW3_LAUNCHER_PICKER", "path:" + to}, {"MW3_LAUNCHER_PRESS", play + " SETTINGS"},
          {"MW3_LAUNCHER_PRESS_THEN", "GAME FILES|MY DATA FOLDER|MOVE IT TO ANOTHER FOLDER|MOVE|" + std::string(remove ? "REMOVE THE OLD COPY" : "KEEP IT") + "|" + play}};
      const char* root = std::getenv("MW3_PREF_ROOT");  // the tests' own: put back
      const std::string root_was = root ? root : "";
      for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
      const pid_t pid = spawn_launcher({"--window", "640x480", "--nosound", "--hidden"}, dir + "/launcher.log");
      for (const auto& [k, v] : env) unsetenv(k.c_str());
      if (root) setenv("MW3_PREF_ROOT", root_was.c_str(), 1);
      int status = 0;
      EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
      const std::string log = text_of(dir + "/launcher.log"), cfg = text_of((pm ? mw3 : to) + "/mw3.cfg");
      std::string given;
      std::istringstream args(text_of(dir + (pm ? "/mw3pm-args" : "/mw3-args")));
      for (std::string l, was; std::getline(args, l); was = l)
        if (was == "--write-dir") given = l;
      std::printf("  %s: the new holds %s; the old %s; the game given %s\n", name.c_str(), held_in(to).c_str(), held_in(old).c_str(), given.c_str());
      lines_with(log, {"pressed ", "Your data is now", "old copy"});
      EXPECT(has(log, ("Your data is now in " + to + ".").c_str()) && has(log, remove ? "The old copy is removed." : "pressed KEEP IT"));
      EXPECT(text_of(to + "/saves/mine.sav") == "my save" && text_of(to + "/install/map.zbd") == "a map");
      EXPECT(given == to && rekit::data_folder::resolve(old, sdlfe::own::data_game()).dir == to);
      EXPECT(fs::exists(old + "/saves/mine.sav", ec) == !remove && fs::exists(old + "/install/map.zbd", ec) == !remove);
      EXPECT(has(cfg, ((pm ? "pm_install=" : "install=") + to + "/install\n").c_str()));
      EXPECT(has(cfg, pm ? ("install=" + mw3 + "/install\n").c_str() : ("pm_install=" + pms + "/install\n").c_str()));  // the other game's: as it was
      if (!check::failures) fs::remove_all(dir, ec);
    }
}

// The same move stopped half way, by CANCEL and by a quit: the old folder in use as it was, nothing left of the new one, and
// MOVE there to press again.
TEST(launcher_a_data_move_stopped_changes_nothing) {
  namespace fs = std::filesystem;
  std::error_code ec;
  for (const char* name : {"cancel", "quit"}) {
    const std::string n = name, dir = std::string(MW3_TEST_TMP) + "/launcher_move_stopped_" + n, old = dir + "/usual/MechWarrior 3", to = dir + "/drive";
    fs::remove_all(dir, ec);
    no_releases(dir), fs::create_directories(to), fs::create_directories(dir + "/bin"), fs::create_directories(old + "/install"), fs::create_directories(old + "/saves");
    for (int i = 0; i < 9000; ++i) std::ofstream(old + "/saves/" + std::to_string(10000 + i) + ".sav") << i;
    std::ofstream(old + "/mw3.cfg") << "install=" << old << "/install\n";
    std::ofstream(dir + "/bin/mw3") << "#!/bin/sh\n" << kAsksAsMw3 << "exit 0\n" << kVersionLine;
    fs::permissions(dir + "/bin/mw3", fs::perms::owner_all);
    std::vector<std::pair<std::string, std::string>> env{
        {"MW3_USUAL_FOLDER", old}, {"MW3_PREF_ROOT", dir + "/pref"}, {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"},
        {"MW3_GAME_BIN", dir + "/bin/mw3"}, {"MW3_PM_BIN", ""}, {"MW3_NO_IMPORT", "1"}, {"MW3_LAUNCHER_FRAMES", "100000"},
        {"MW3_LAUNCHER_PICKER", "path:" + to}, {"MW3_LAUNCHER_PRESS", "MECHWARRIOR 3 SETTINGS"},
        {"MW3_LAUNCHER_PRESS_THEN", std::string("GAME FILES|MY DATA FOLDER|MOVE IT TO ANOTHER FOLDER|MOVE")}, {"MW3_LAUNCHER_MOUSE", "wait " + dir + "/coming;" + (n == "quit" ? "close" : "key Escape") + ";wait " + dir + "/then;" + (n == "quit" ? "key Right;key Return" : "close")}};
    const char* root = std::getenv("MW3_PREF_ROOT");  // the tests' own: put back
    const std::string root_was = root ? root : "", at = dir + "/launcher.log";
    for (const auto& [k, v] : env) setenv(k.c_str(), v.c_str(), 1);
    const pid_t pid = spawn_launcher({"--window", "640x480", "--nosound", "--hidden"}, at);
    for (const auto& [k, v] : env) unsetenv(k.c_str());
    if (root) setenv("MW3_PREF_ROOT", root_was.c_str(), 1);
    EXPECT(log_has(at, "work: MOVING YOUR DATA", 40));
    std::ofstream(dir + "/coming") << "x";
    EXPECT(log_has(at, n == "quit" ? "asked: Your data is still being moved. If you quit now, the move stops and everything stays where it was." : "Stopped. Nothing was changed.", 20));
    std::ofstream(dir + "/then") << "x";
    int status = 0;
    EXPECT(waited(pid, &status) && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    const std::string log = text_of(at);
    std::printf("  %s: the new holds %s; %s\n", name, held_in(to).c_str(), text_of(old + "/mw3.cfg").c_str());
    lines_with(log, {"pressed ", "work", "Stopped", "quit:"});
    EXPECT(!has(log, "Your data is now") && (n == "quit" ? has(log, "quit: QUIT AND STOP") : log.find("screen data", log.find("Stopped. Nothing was changed.")) != std::string::npos));
    EXPECT(fs::is_empty(to, ec) && rekit::data_folder::resolve(old, sdlfe::own::data_game()).dir == old && !fs::exists(old + "/" + rekit::data_folder::kPointer, ec));
    EXPECT(std::distance(fs::directory_iterator(old + "/saves"), fs::directory_iterator()) == 9000 && has(text_of(old + "/mw3.cfg"), ("install=" + old + "/install\n").c_str()));
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// The launcher's own newer version as a release's: its file is `web`'s held.bin, its signed sums beside it.
static void own_release(const std::string& dir, const HeldServer& web) {
  std::string api = text_of(dir + "/api/launcher.json");
  api.replace(api.find("file:///nowhere/x"), 17, web.url + "/held.bin");
  const std::string file(1000, 'x'), at = "\"name\": \"", name = api.substr(api.find(at) + at.size(), api.find('"', api.find(at) + at.size()) - api.find(at) - at.size());
  api.replace(api.find("file:///nowhere/s\"}"), 19, web.url + "/SHA256SUMS\"}, {\"name\": \"SHA256SUMS.sig\", \"size\": 10, \"browser_download_url\": \"" + web.url + "/SHA256SUMS.sig\"}");
  std::ofstream(dir + "/api/launcher.json") << api;
  std::ofstream(dir + "/held.bin") << file;
  std::ofstream(dir + "/SHA256SUMS") << rekit::sha256_hex(reinterpret_cast<const uint8_t*>(file.data()), file.size()) << "  " << name << "\n";
  sign_fixture(dir + "/SHA256SUMS", {1});
  std::ofstream(dir + "/api/btx-re.json") << "[]";
}

// The launcher's own update canceled in UPDATE ALL's box, half of it in: nothing of it is kept, its row says so, and it is
// there to press again.
TEST(launcher_its_own_update_canceled) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_own_update_stopped";
  std::error_code ec;
  fs::remove_all(dir, ec);
  HeldServer web(dir, "held.bin");
  GameX x(dir, web.url, false, true);
  own_release(dir, web);
  x.env.push_back({"MW3_LAUNCHER_PRESS", "UPDATE ALL (1)"}), x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "UPDATE ALL"});
  const pid_t pid = start_until_quit(x, "wait " + dir + "/coming;key Escape;wait " + dir + "/over;key Escape;close");
  EXPECT(log_has(x.log, "work: DOWNLOADING THE UPDATE", 30));
  std::this_thread::sleep_for(std::chrono::milliseconds(500));  // some of it here
  x.put("coming");
  EXPECT(log_has(x.log, "update all: ended: BattleTech launcher 98.1.0: skipped: canceled", 20));
  std::string parts;  // of the download, anywhere
  for (const auto& e : fs::recursive_directory_iterator(dir, ec))
    if (e.path().extension() == ".part" || e.path().filename().string().find("98.1.0") != std::string::npos) parts += e.path().string() + "\n";
  std::printf("%s", parts.c_str());
  EXPECT(parts.empty());
  x.put("over");
  const std::string log = end_soon(x, pid);
  lines_with(log, {"pressed ", "work", "update", "screen "});
  EXPECT(log.find("UPDATE ALL (1)", log.find("update all: ended")) != std::string::npos);
  if (!check::failures) fs::remove_all(dir, ec);
}

// The same begun with the box closed, as a page may ask for it: its download on the work screen; it can't be put in place
// (a launcher run from a build), so the main screen again with why on the status line, and UPDATE ALL (1) there to try again.
TEST(launcher_its_own_update_fails_on_the_main_screen) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_own_update_alone";
  std::error_code ec;
  fs::remove_all(dir, ec);
  HeldServer web(dir, "none");
  GameX x(dir, web.url, false, true);
  own_release(dir, web);
  x.env.push_back({"MW3_LAUNCHER_UPDATE_ALONE", "1"}), x.env.push_back({"MW3_LAUNCHER_STATE", dir + "/state.jsonl"});
  const std::string log = x.end(x.start());
  lines_with(log, {"work", "update", "job", "screen "});
  const std::string why = "cannot replace itself";
  const size_t work = log.find("screen work: CANCEL"), failed = log.rfind(why), main = log.find("screen main: ", failed);
  EXPECT(work != std::string::npos && failed != std::string::npos && work < failed && main != std::string::npos);
  EXPECT(has(log.substr(std::min(main, log.size())), "UPDATE ALL (1)") && !has(log, "screen update") && !fs::exists(dir + "/wd/launcher-updated.txt", ec));
  std::string state = text_of(dir + "/state.jsonl");
  state = state.substr(state.rfind("\n{") == std::string::npos ? 0 : state.rfind("\n{"));
  EXPECT(has(state, why.c_str()) && has(state, "\"98.1.0\"") && has(state, "\"available\""));
  if (!check::failures) fs::remove_all(dir, ec);
}

// A game's file from the player: one with nothing beside it to check it by is asked about (BACK: nothing installed; ADD
// ANYWAY: in the folder picked, kept for the next start); one that isn't the release's is refused, never asked about.
TEST(launcher_asks_before_a_file_it_cannot_check) {
  namespace fs = std::filesystem;
  std::error_code ec;
  for (const char* name : {"back", "anyway", "damaged"}) {
    const std::string n = name, dir = std::string(MW3_TEST_TMP) + "/launcher_unchecked_" + n, file = dir + "/mine/btx-v0.2.0-test.zip", to = dir + "/Picked";
    fs::remove_all(dir, ec);
    GameX x(dir, "file://" + dir, false);
    fs::create_directories(dir + "/mine");
    fs::copy_file(dir + "/rel/btx-v0.2.0-test.zip", file, ec);
    if (n == "damaged") std::ofstream(dir + "/mine/SHA256SUMS") << std::string(64, '0') << "  btx-v0.2.0-test.zip\n";
    x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X SETTINGS"}), x.env.push_back({"MW3_LAUNCHER_PICKER", "path:" + file}), x.env.push_back({"MW3_LAUNCHER_INSTALL_TO", to});
    x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "LOCATE THE REBUILD|" + std::string(n == "anyway" ? "ADD ANYWAY" : "BACK")});
    const std::string log = x.end(x.start()), state = held_in(to);
    std::printf("  %s: the folder holds %s, games_btx=%s\n", name, state.c_str(), cfg_line(dir, "games_btx").c_str());
    lines_with(log, {"pressed ", "screen confirm", "It can't be checked", "arrived damaged", "games: btx now "});
    EXPECT(has(log, "screen confirm: ") == (n != "damaged") && has(log, "That file arrived damaged") == (n == "damaged"));
    if (n == "anyway") {
      EXPECT(fs::exists(to + "/btx", ec) && cfg_line(dir, "games_btx") == to && has(log, "games: btx now "));
    } else {
      EXPECT(state == "none" && held_in(dir + "/games") == "rebuild-games.txt|" && cfg_line(dir, "games_btx") == "-" && !has(log, "games: btx now "));
    }
    EXPECT(text_of(file) == text_of(dir + "/rel/btx-v0.2.0-test.zip"));  // the player's own, left as it was
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// MechWarrior 3's and Pirate's Moon's own files, copied in by the game from what the player picks: in use and named in
// mw3.cfg, each under its own key. Refused: the folder picked for them as it was, and the copy named before still named.
TEST(launcher_puts_the_players_own_copy_in_use) {
  namespace fs = std::filesystem;
  std::error_code ec;
  for (const bool pm : {false, true})
    for (const bool refuses : {false, true}) {
      const std::string name = std::string("launcher_own_copy_") + (pm ? "pm" : "mw3") + (refuses ? "_refused" : ""), dir = std::string(MW3_TEST_TMP) + "/" + name;
      const std::string to = dir + "/Picked", was = dir + "/before", bin = dir + (pm ? "/pm/mw3pm" : "/game/mw3");
      const auto lay = [&](const std::string& d) {
        no_releases(d);
        for (const std::string& n : {d + "/pm", d + "/game", d + "/wd/music", d + "/pmwd", was}) fs::create_directories(n);
        std::ofstream(d + "/wd/music/track02.wav") << "x", std::ofstream(d + "/disc.iso") << "a disc";
        std::ofstream(d + "/wd/mw3.cfg") << "install=" << was << "\npm_install=" << was << "\n";
        std::ofstream(bin) << takes_a_disc(d, pm,
                                           refuses ? "  echo '{\"done\": true, \"ok\": false, \"summary\": \"Not a disc of the game.\"}';;\n"
                                                   : kDiscGoesIn);
        fs::permissions(bin, fs::perms::owner_all);
      };
      const LauncherRun r = run_launcher_with(
          name, "exit 0", nullptr,
          {{"MW3_GAME_BIN", pm ? std::string() : bin}, {"MW3_PM_BIN", pm ? bin : std::string()}, {"MW3_PM_WRITE_DIR", dir + "/pmwd"},
           {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_LAUNCHER_FRAMES", "400"}, {"MW3_LAUNCHER_GO", "1"},
           {"MW3_LAUNCHER_PICKER", "path:" + dir + "/disc.iso"}, {"MW3_LAUNCHER_FILES_TO", to}, {"MW3_LAUNCHER_PRESS", std::string(pm ? "PIRATE'S MOON" : "MECHWARRIOR 3") + " SETTINGS"},
           {"MW3_LAUNCHER_PRESS_THEN", "GAME FILES|PICK A FILE|INSTALL"}},
          lay, false);
      const std::string mine = cfg_line(dir, pm ? "pm_install" : "install"), others = cfg_line(dir, pm ? "install" : "pm_install");
      std::printf("  %s: %s; the folder holds %s; its key %s, the other's %s\n", name.c_str(), refuses ? "refused" : "in", held_in(to).c_str(), mine.c_str(), others.c_str());
      lines_with(r.log, {"pressed ", "screen find", "screen confirm", "work: ", "left as it was", "It is set up.", "Not a disc"});
      EXPECT(r.exited && has(text_of(dir + "/asked"), ("--setup --install " + dir + "/disc.iso --folder " + to).c_str()) && others == was);
      if (refuses) EXPECT(has(r.log, "Not a disc of the game.") && held_in(to) == "none" && mine == was);
      else EXPECT(has(r.log, "It is set up.") && has(held_in(to), "install|") && has(held_in(to), rekit::kGameFolderMark) && mine == to + "/install");
      if (!check::failures) fs::remove_all(dir, ec);
    }
}

// The day a game was last played (BT-214): kept in the data folder as it is started, there at the next start, in the state
// a page gets; in no address asked and in no line of the log. A clock that has gone back makes it never.
TEST(launcher_keeps_the_day_a_game_was_played_to_itself) {
  const std::string name = "launcher_last_played", dir = std::string(MW3_TEST_TMP) + "/" + name;
  const auto run = [&](const char* today, bool play, const std::string& before) {
    const LauncherRun r = run_launcher_with(name, "READY\nsleep 1", nullptr,
                                            {{"MW3_TODAY", today}, {"MW3_REPORT_TO", "http://127.0.0.1:9/"}, {"MW3_LAUNCHER_STATE", dir + "/state.jsonl"}, {"MW3_LAUNCHER_FRAMES", "120"}, {"MW3_CURL_ARGS_TO", dir + "/curl"}},
                                            [&](const std::string& d) { if (!before.empty()) std::ofstream(d + "/wd/last-played.txt") << before; }, play);
    const std::string asked = text_of(dir + "/curl");
    EXPECT(r.exited && has(asked, "e=start"));  // a play's own: sdl_program_launcher_sends_its_report
    EXPECT(!has(asked, "2031-") && !has(r.log, "2031-"));  // neither the old day nor the new
    std::string state = text_of(dir + "/state.jsonl");
    state = state.substr(state.rfind("\n{") == std::string::npos ? 0 : state.rfind("\n{"));
    const size_t mw3 = state.find("\"key\": \"mw3\""), at = state.find("\"last_played\": ", mw3);
    return text_of(dir + "/wd/last-played.txt") + "|" + (at == std::string::npos ? "none" : state.substr(at + 15, state.find(',', at) - at - 15));
  };
  EXPECT(run("2031-05-06", false, "") == "|null");
  EXPECT(run("2031-05-06", true, "chi\t2031-05-01\n") == "chi\t2031-05-01\nmw3\t2031-05-06\n|\"2031-05-06\"");
  EXPECT(run("2031-05-07", false, "mw3\t2031-05-06\n") == "mw3\t2031-05-06\n|\"2031-05-06\"");
  EXPECT(run("2031-05-05", false, "mw3\t2031-05-06\n") == "mw3\t2031-05-06\n|null");
  if (!check::failures) std::filesystem::remove_all(dir);
}

// GAME FILES' screens on MechWarrior 3's or Pirate's Moon's own program (BT-214): the copies it knows, another one picked
// and copied in; what the copy lacks taken from the disc, the movies of it converted after; a search that finds nothing; a
// look stopped half way. The order of what the program is asked, of the log and of the screens.
TEST(launcher_game_files_screens_go_in_their_order) {
  namespace fs = std::filesystem;
  std::error_code ec;
  struct Case {
    const char *name, *then, *mouse;
    std::vector<const char*> asked, log;
  };
  const std::vector<Case> cases{
      {"copies", "GAME FILES|FIND THE GAME|COPY 2|INSTALL", "",
       {"--setup --copies", "--setup --look", "--setup --install"},
       {"copy @/one: 1.2, in use, missing music and movies", "copy @/two: 1.1, nothing missing", "screen copies: IN USE, COPY 2, PICK A FILE, PICK A FOLDER, BACK", "pressed COPY 2",
        "work: LOOKING AT YOUR GAME", "work stage: Looking", "found plate: two (A copy.)", "screen confirm: ", "work: INSTALLING #", "Copied.", "screen game: "}},
      {"disc", "GAME FILES|ADD FROM MY DISC", "",
       {"--setup --add @/disc.iso", "--setup --first-run movies"},
       {"the file picker asked for", "work: ADDING FROM YOUR DISC", "Added what it had.", "no music added: Added what it had.", "work: CONVERTING THE MOVIES", "Converted.", "screen confirm: "}},
      {"nothing", "GAME FILES|FIND THE GAME", "", {"--setup --search"}, {"pressed FIND THE GAME", "screen find: ", "the file picker asked for", "the picker answered (cancelled)"}},
      {"stopped", "GAME FILES|PICK A FILE", "wait @/looking;key Escape", {"--setup --look @/disc.iso", "told cancel"},
       {"work: LOOKING AT YOUR GAME", "key Escape", "Stopped.", "screen find: "}},
  };
  for (const bool pm : {false, true})
    for (const Case& c : cases) {
      const std::string n = c.name, name = "launcher_files_order_" + n + (pm ? "_pm" : ""), dir = std::string(MW3_TEST_TMP) + "/" + name, bin = dir + "/program";
      const auto lay = [&](const std::string& d) {
        no_releases(d);
        for (const char* f : {"/one", "/two", "/wd", "/pmwd"}) fs::create_directories(d + f);
        std::ofstream(d + "/disc.iso") << "a disc", std::ofstream(d + "/done") << "x";  // no game is started: nothing to wait for
        std::ofstream(bin)
            << "#!/bin/sh\nR='" << d << "'\necho \"$*\" >> \"$R/asked\"\ncase \"$1 $2\" in\n"
               "'--status '*) P='\"movies\"'; [ -f \"$R/added\" ] && [ ! -f \"$R/converted\" ] || P=; W=$(cat \"$R/in\" 2>/dev/null || echo \"$R/one\")\n"
               "  echo '{\"kit\": 1, \"game\": \"" << (pm ? "pm" : "mech3") << "\", \"version\": \"1.0.0\", \"files\": {\"state\": \"" << (n == "nothing" ? "missing" : "ready")
            << "\", \"where\": \"'\"$W\"'\", \"data\": \"1.2\", \"lacks\": [\"music\"" << (pm ? "" : ", \"movies\"")
            << "]}, \"first_run\": {\"pending\": ['\"$P\"']}, \"needs\": [], \"setup\": 1, \"play\": 1}';;\n"
               "'--setup --copies') echo '{\"done\": false, \"copy\": \"'\"$R\"'/one\", \"data\": \"1.2\", \"in_use\": true, \"missing\": [\"music\", \"movies\"]}'\n"
               "  echo '{\"done\": false, \"copy\": \"'\"$R\"'/two\", \"data\": \"1.1\", \"in_use\": false, \"missing\": []}'; echo '{\"done\": true, \"ok\": true}';;\n"
               "'--setup --search') echo '{\"done\": true, \"ok\": true, \"path\": \"\"}';;\n"
               "'--setup --look') echo '{\"done\": false, \"at\": 500000, \"stage\": \"Looking\", \"message\": \"\"}'\n"
            << (n == "stopped" ? "  : > \"$R/looking\"; read -r l; echo \"told $l\" >> \"$R/asked\"; echo '{\"done\": true, \"ok\": false, \"cancelled\": true, \"summary\": \"Stopped.\"}';;\n"
                               : "  echo '{\"done\": true, \"ok\": true, \"words\": \"A copy.\", \"path\": \"'\"$3\"'\"}';;\n")
            << "'--setup --install') echo \"$R/two\" > \"$R/in\"; echo '{\"done\": true, \"ok\": true, \"where\": \"'\"$R\"'/two\", \"summary\": \"Copied.\"}';;\n"
               "'--setup --add') : > \"$R/added\"; echo '{\"done\": true, \"ok\": true, \"summary\": \"Added what it had.\"}';;\n"
               "'--setup --first-run') : > \"$R/converted\"; echo '{\"done\": true, \"ok\": true, \"summary\": \"Converted.\"}';;\nesac\nexit 0\n"
            << kVersionLine;
        fs::permissions(bin, fs::perms::owner_all);
      };
      const auto full = [&](std::string t) {
        for (size_t at; (at = t.find("@/")) != std::string::npos;) t.replace(at, 1, dir);
        if (const size_t at = t.find('#'); at != std::string::npos) t.replace(at, 1, pm ? "PIRATE'S MOON" : "MECHWARRIOR 3");
        return t;
      };
      std::vector<std::pair<std::string, std::string>> env{
          {"MW3_GAME_BIN", pm ? std::string() : bin}, {"MW3_PM_BIN", pm ? bin : std::string()}, {"MW3_PM_WRITE_DIR", dir + "/pmwd"},
          {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"}, {"MW3_LAUNCHER_FRAMES", "400"},
          {"MW3_LAUNCHER_PICKER", n == "nothing" ? "cancel" : "path:" + dir + "/disc.iso"}, {"MW3_LAUNCHER_PRESS", std::string(pm ? "PIRATE'S MOON" : "MECHWARRIOR 3") + " SETTINGS"},
          {"MW3_LAUNCHER_PRESS_THEN", c.then}, {"MW3_IMPORTER", "1"}};
      if (*c.mouse) env.push_back({"MW3_LAUNCHER_MOUSE", full(c.mouse)});
      const LauncherRun r = run_launcher_with(name, "exit 0", nullptr, env, lay, false);
      const std::string asked = text_of(dir + "/asked");
      std::printf("  %s:\n", name.c_str());
      EXPECT(r.exited);
      size_t at = 0;
      for (const char* a : c.asked) {
        if (pm && std::string(a) == "--setup --first-run movies") continue;  // Pirate's Moon has none
        const size_t next = asked.find(full(a), at);
        EXPECT(next != std::string::npos);
        if (next == std::string::npos) std::printf("    not asked in its turn: %s\n%s", a, asked.c_str());
        else at = next;
      }
      at = 0;
      for (const char* l : c.log) {
        if (pm && (std::string(l).find("CONVERTING") != std::string::npos || std::string(l) == "Converted.")) continue;
        const size_t next = r.log.find(full(l), at);
        EXPECT(next != std::string::npos);
        if (next == std::string::npos) std::printf("    not in the log in its turn: %s\n%s", l, r.log.c_str());
        else at = next;
      }
      EXPECT((cfg_line(dir, pm ? "pm_install" : "install") == dir + "/two") == (n == "copies"));
      EXPECT(times(asked, "--setup --install") == (n == "copies" ? 1u : 0u) && text_of(dir + "/disc.iso") == "a disc");
      if (!check::failures) fs::remove_all(dir, ec);
    }
}

// UNINSTALL with the game files: mw3.cfg no longer names the ones that went. Without them: it still does.
TEST(launcher_uninstall_forgets_only_the_files_it_removed) {
  namespace fs = std::filesystem;
  std::error_code ec;
  for (const bool files : {true, false}) {
    const std::string name = files ? "launcher_uninstall_forgets" : "launcher_uninstall_remembers", dir = std::string(MW3_TEST_TMP) + "/" + name;
    const auto lay = [&](const std::string& d) {
      no_releases(d);
      for (const char* n : {"/games/mw3", "/wd/music", "/wd/install"}) fs::create_directories(d + n);
      std::ofstream(d + "/wd/music/track02.wav") << "x";
      std::ofstream(d + "/games/mw3/mw3") << "#!/bin/sh\n" << kAsksAsMw3 << "exit 0\n" << kVersionLine;
      fs::permissions(d + "/games/mw3/mw3", fs::perms::owner_all);
      std::ofstream(d + "/games/mw3/rebuild-game.txt") << "# x\ngame=mw3\ntag=v1.8.1\nfile=x\nsha256=x\nfrom=github\n";
      std::ofstream(d + "/games/rebuild-games.txt") << "# x\n";
      for (const char* f : {"Mech3.exe", "mw3-install.txt"}) std::ofstream(d + "/wd/install/" + f) << "the game's " << f;
      std::string why;
      EXPECT(rekit::write_manifest(d + "/wd/install", {}, nullptr, &why));
      std::ofstream(d + "/wd/mw3.cfg") << "install=" << d << "/wd/install\nvolume=80\n";
    };
    const LauncherRun r = run_launcher_with(name, "exit 0", nullptr,
                                            {{"MW3_GAME_BIN", ""}, {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"},
                                             {"MW3_LAUNCHER_FRAMES", "400"}, {"MW3_LAUNCHER_PRESS", "MECHWARRIOR 3 SETTINGS"},
                                             {"MW3_LAUNCHER_PRESS_THEN", files ? "UNINSTALL|UNINSTALL AND REMOVE GAME FILES" : "UNINSTALL|UNINSTALL"}},
                                            lay, false);
    std::printf("  %s: install=%s\n", files ? "with its files" : "without them", cfg_line(dir, "install").c_str());
    EXPECT(r.exited && has(r.log, "MechWarrior 3 was uninstalled") && !fs::exists(dir + "/games/mw3/mw3", ec) && fs::exists(dir + "/wd/install", ec) == !files);
    EXPECT(cfg_line(dir, "install") == (files ? std::string() : dir + "/wd/install") && cfg_line(dir, "volume") == "80");
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// Another game here plays these game files too (its catalog entry needs this one): they stay, and the question says whose
// they are.
TEST(launcher_uninstall_leaves_the_files_another_game_here_plays) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string name = "launcher_uninstall_shared", dir = std::string(MW3_TEST_TMP) + "/" + name;
  const auto lay = [&](const std::string& d) {
    no_releases(d);
    for (const char* n : {"/games/mw3", "/games/mw1", "/wd/install"}) fs::create_directories(d + n);
    std::ofstream(d + "/games/mw3/mw3") << "#!/bin/sh\n" << kAsksAsMw3 << "exit 0\n" << kVersionLine;
    std::ofstream(d + "/games/mw1/mw1") << "#!/bin/sh\nexit 0\n" << kVersionLine;
    for (const char* g : {"mw3", "mw1"}) {
      fs::permissions(d + "/games/" + g + "/" + g, fs::perms::owner_all);
      std::ofstream(d + "/games/" + g + "/rebuild-game.txt") << "# x\ngame=" << g << "\ntag=v1.8.1\nfile=x\nsha256=x\nfrom=github\n";
    }
    std::ofstream(d + "/games/rebuild-games.txt") << "# x\n";
    for (const char* f : {"Mech3.exe", "mw3-install.txt"}) std::ofstream(d + "/wd/install/" + f) << "the game's " << f;
    std::string why;
    EXPECT(rekit::write_manifest(d + "/wd/install", {}, nullptr, &why));
    std::ofstream(d + "/wd/mw3.cfg") << "install=" << d << "/wd/install\n";
  };
  const LauncherRun r = run_launcher_with(name, "exit 0", nullptr,
                                          {{"MW3_GAME_BIN", ""}, {"MW3_GAMES_API", "file://" + dir + "/api/{repo}.json"}, {"MW3_GAMES_DIR", dir + "/games"},
                                           {"MW3_LAUNCHER_FRAMES", "400"}, {"MW3_LAUNCHER_PRESS", "MECHWARRIOR 3 SETTINGS"}, {"MW3_LAUNCHER_STATE", dir + "/state.jsonl"},
                                           {"MW3_LAUNCHER_PRESS_THEN", "UNINSTALL|UNINSTALL"}},
                                          lay, false);
  const std::string state = text_of(dir + "/state.jsonl");
  EXPECT(r.exited && has(r.log, "MechWarrior 3 was uninstalled") && !fs::exists(dir + "/games/mw3/mw3", ec) && fs::exists(dir + "/wd/install/Mech3.exe", ec));
  EXPECT(!has(r.log, "UNINSTALL AND REMOVE GAME FILES") && has(state, "MechWarrior 1 Remake plays these game files too, so they stay."));
  if (!check::failures) fs::remove_all(dir, ec);
}

// Closed when it was too late to stop an install (unpacking; a game's own setup at its last step): what went in is kept
// where the player wanted it, and the next start finds it there.
TEST(launcher_closing_keeps_an_install_that_ended_well) {
  namespace fs = std::filesystem;
  std::error_code ec;
  {
    const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_closing_game", to = dir + "/Picked";
    fs::remove_all(dir, ec);
    GameX x(dir, "file://" + dir, false, false, true, size_t{600} << 20);
    GameX next = x;
    x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X"}), x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "CHANGE FOLDER|DOWNLOAD"}), x.env.push_back({"MW3_LAUNCHER_PICKER", "path:" + to});
    const pid_t pid = start_until_quit(x, "wait " + dir + "/over;close");
    EXPECT(log_has(x.log, "work stage: Installing Game X", 30));
    ::kill(pid, SIGTERM);
    const std::string log = end_soon(x, pid, 40);
    const bool in = fs::exists(to + "/btx", ec) && fs::exists(to + "/rebuild-game.txt", ec);
    const std::string kept = cfg_line(dir, "games_btx");
    next.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X SETTINGS"}), next.env.push_back({"MW3_LAUNCHER_FRAMES", "90"});
    const std::string after = next.end(next.start());
    std::printf("  a game's release: installed %d, games_btx=%s; the next start:\n", in, kept.c_str());
    lines_with(log, {"launcher: quit:", "is installed.", "work: ", "work stage: ", "screen "}), lines_with(after, {"rebuild: GAME X"});
    EXPECT(has(log, "told to by the system") && in && kept == to);
    EXPECT(has(after, ("rebuild: GAME X | Version 0.2.0, up to date. | Linked: " + to).c_str()));
    if (!check::failures) fs::remove_all(dir, ec);
  }
  for (const bool pm : {false, true}) {
    const std::string name = std::string("launcher_closing_") + (pm ? "pm" : "mw3"), dir = std::string(MW3_TEST_TMP) + "/" + name, to = dir + "/Picked", bin = dir + "/bin/game";
    fs::remove_all(dir, ec);
    GameX x(dir, "file://" + dir, false);  // its folders and its environment
    fs::create_directories(dir + "/bin"), fs::create_directories(dir + "/pmwd"), std::ofstream(dir + "/disc.iso") << "a disc";
    std::ofstream(bin) << takes_a_disc(dir, pm, "  : > \"$R/begun\"; while [ ! -f \"$R/finish\" ]; do sleep 0.05; done\n" + kDiscGoesIn);
    fs::permissions(bin, fs::perms::owner_all);
    for (auto& e : x.env)
      if (e.first == (pm ? "MW3_PM_BIN" : "MW3_GAME_BIN")) e.second = bin;
    if (!pm) x.env.push_back({"MW3_GAME_BIN", bin});
    for (const auto& [k, v] : std::vector<std::pair<std::string, std::string>>{
             {"MW3_PM_WRITE_DIR", dir + "/pmwd"}, {"MW3_LAUNCHER_GO", "1"}, {"MW3_LAUNCHER_PICKER", "path:" + dir + "/disc.iso"}, {"MW3_LAUNCHER_FILES_TO", to},
             {"MW3_CATALOG_URL", ""},
             {"MW3_LAUNCHER_PRESS", std::string(pm ? "PIRATE'S MOON" : "MECHWARRIOR 3") + " SETTINGS"}, {"MW3_LAUNCHER_PRESS_THEN", "GAME FILES|PICK A FILE|INSTALL"}})
      x.env.push_back({k, v});
    const pid_t pid = start_until_quit(x, "wait " + dir + "/over;close");
    for (int i = 0; i < 600 && !fs::exists(dir + "/begun", ec); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT(fs::exists(dir + "/begun", ec));
    ::kill(pid, SIGTERM);
    EXPECT(log_has(x.log, "told to by the system", 10));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    x.put("finish");
    const std::string log = end_soon(x, pid), mine = cfg_line(dir, pm ? "pm_install" : "install");
    std::printf("  %s: %s=%s, the folder holds %s\n", name.c_str(), pm ? "pm_install" : "install", mine.c_str(), held_in(to).c_str());
    lines_with(log, {"launcher: quit:", "It is set up.", "work: ", "left as it was"});
    EXPECT(mine == to + "/install" && has(held_in(to), "install|") && has(held_in(to), rekit::kGameFolderMark));
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// Installing, updating, uninstalling, a picked file and a linked copy (BT-213, docs/plan-launcher-core.md, 2.2): what a
// stop half way leaves, what each end does and in which order.
namespace {
using Files = std::map<std::string, std::string>;
Files files_under(const std::string& dir) {  // each file by its path in it, with its bytes; a folder's path ends with "/"
  std::error_code ec;
  Files all;
  for (auto it = std::filesystem::recursive_directory_iterator(dir, ec); it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
    if (ec) break;
    const std::string at = std::filesystem::relative(it->path(), dir, ec).string();
    if (it->is_directory(ec)) all[at + "/"] = "";
    else all[at] = text_of(it->path().string());
  }
  return all;
}
bool same_files(const Files& was, const Files& now) {
  for (const auto& [at, bytes] : was)
    if (!now.count(at) || now.at(at) != bytes) std::printf("    %s: %s\n", at.c_str(), now.count(at) ? "changed" : "gone");
  for (const auto& [at, bytes] : now)
    if (!was.count(at)) std::printf("    %s: new\n", at.c_str());
  return was == now;
}
// Each of `lines` in the log, in that order, from the first one on.
bool in_order(const std::string& log, const std::vector<std::string>& lines) {
  size_t at = 0;
  for (const std::string& l : lines) {
    const size_t next = log.find(l, at);
    if (next == std::string::npos) return std::printf("    not there, or not after the one before: %s\n", l.c_str()), false;
    at = next + 1;
  }
  return true;
}
// Game X's program at `at`, saying `more` in its --status and answering `other` (the arms of a case on "$1").
void put_btx(const std::string& at, const std::string& version, const std::string& where, const std::string& more, const std::string& other = "") {
  namespace fs = std::filesystem;
  std::error_code ec;
  fs::create_directories(fs::path(at).parent_path(), ec);
  std::ofstream(at) << "#!/bin/sh\ncase \"$1\" in\n--status) echo '{\"kit\": 1, \"game\": \"btx\", \"version\": \"" << version
                    << "\", \"files\": {\"state\": \"ready\", \"where\": \"" << where << "\"}, \"first_run\": {\"pending\": []}, \"needs\": []" << more << "}';;\n"
                    << other << "esac\nexit 0\n";
  fs::permissions(at, fs::perms::owner_all, ec);
}
// Its answer to --update or --uninstall: at work (<dir>/begun) until told to stop. Asked again: refused at once.
std::string until_told(const std::string& verb, const std::string& dir) {
  return verb + ") if [ -f '" + dir + "/begun' ]; then echo '{\"done\": true, \"ok\": false, \"why\": \"Not again.\"}'; exit 0; fi\n"
         "echo '{\"done\": false, \"step\": \"download\", \"words\": \"At it\", \"fraction\": 0.1}'; : > '" + dir + "/begun'\n"
         "read a; echo \"$a\" > '" + dir + "/told'; echo '{\"done\": true, \"ok\": false, \"cancelled\": true}';;\n";
}
// Another game beside Game X (Y, then Z), all of it as Game X's. `installed`: at 0.1.0, its program running until
// <dir>/stop-<key>. `more`: added to its entry in the games list. `files`: its original files "missing" until
// <dir>/<key>-in, its setup served.
struct Other {
  char letter = 'Y';
  bool installed = false, good_sum = true;
  std::string more;
  bool files = false;
};
void add_game(const GameX& x, const Other& o) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::string key = std::string("bt") + static_cast<char>(std::tolower(o.letter)), letter(1, o.letter), dir = x.dir;
  const auto as = [&](std::string s) {
    for (const auto& [a, b] : {std::pair<std::string, std::string>{"btx", key}, {"Game X", "Game " + letter}, {"GAME X", "GAME " + letter},
                               {"\"order\": 7", "\"order\": " + std::to_string(7 + o.letter - 'X')}})
      for (size_t at = 0; (at = s.find(a, at)) != std::string::npos; at += b.size()) s.replace(at, a.size(), b);
    return s;
  };
  const auto program = [&](const std::string& v) {
    return "#!/bin/sh\nR='" + dir + "'\ncase \"$1 $2\" in\n'--status ') if [ -f \"$R/" + key + "-in\" ]; then S=ready; else S=" + (o.files ? "missing" : "ready") +
           "; fi\n  echo '{\"kit\": 1, \"game\": \"" + key + "\", \"version\": \"" + v + "\", \"files\": {\"state\": \"'$S'\", \"where\": \"" + dir +
           "\"}, \"first_run\": {\"pending\": []}, \"needs\": []" + (o.files ? ", \"setup\": 1" : "") + "}';;\n"
           "'--setup --search') echo '{\"done\": true, \"ok\": true, \"path\": \"\"}';;\n"
           "--*) exit 0;;\n*) : > \"$R/" + key + "-started\"; while [ ! -f \"$R/stop-" + key + "\" ]; do sleep 0.1; done;;\nesac\nexit 0\n";
  };
  if (o.installed) {
    const std::string L = dir + "/games/Game " + letter;
    fs::create_directories(L, ec);
    std::ofstream(L + "/" + rekit::kGameFolderMark) << "game=" << key << "\n";
    std::ofstream(L + "/rebuild-game.txt") << "game=" << key << "\ntag=" << key << "-v0.1.0\nfrom=github\n";
    std::ofstream(L + "/" + key) << program("0.1.0");
    fs::permissions(L + "/" + key, fs::perms::owner_all);
  }
  const std::string zip = dir + "/rel/" + key + "-v0.2.0-test.zip", sh = program("0.2.0");
  archive* z = archive_write_new();
  archive_write_set_format_zip(z);
  archive_write_open_filename(z, zip.c_str());
  archive_entry* e = archive_entry_new();
  archive_entry_set_pathname(e, key.c_str());
  archive_entry_set_size(e, static_cast<la_int64_t>(sh.size()));
  archive_entry_set_filetype(e, AE_IFREG);
  archive_entry_set_perm(e, 0755);
  archive_write_header(z, e);
  archive_write_data(z, sh.data(), sh.size());
  archive_entry_free(e);
  archive_write_close(z);
  archive_write_free(z);
  const std::string bytes = text_of(zip);
  std::ofstream(dir + "/rel/SHA256SUMS", std::ios::app) << (o.good_sum ? rekit::sha256_hex(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()) : std::string(64, '0'))
                                                        << "  " << key << "-v0.2.0-test.zip\n";
  std::string api = as(text_of(dir + "/api/btx-re.json"));
  const size_t size = api.find("\"size\": ") + 8;
  api.replace(size, api.find(',', size) - size, std::to_string(bytes.size()));
  std::ofstream(dir + "/api/" + key + "-re.json") << api;
  std::string cat = text_of(dir + "/catalog.json");
  const size_t from = cat.find("{\"key\": \"btx\""), end = cat.find("\"min_launcher\": \"1.5.2\"", from) + 23, to = cat.rfind("]}");
  cat.insert(to, ", " + as(cat.substr(from, end - from)) + o.more + "}");
  std::ofstream(dir + "/catalog.json") << cat;
}
void add_game_y(const GameX& x) { add_game(x, {}); }
}  // namespace

// CANCEL half way through each: the game's folder and its settings as they were, nothing of the download left, the game
// told to stop where it does the work itself. "update": the next UPDATE goes through.
TEST(launcher_stopped_half_way_leaves_the_game_as_it_was) {
  namespace fs = std::filesystem;
  struct Case {
    const char *name, *press, *then, *going, *says;  // going: at work now
  };
  const char* const kCanceled = "The download was canceled. Nothing was installed.";
  for (const Case& c : {Case{"install", "GAME X", "CHANGE FOLDER|DOWNLOAD", "work: DOWNLOADING GAME X", kCanceled},
                        Case{"update", "GAME X UPDATE", "GAME X UPDATE", "work: UPDATING GAME X", kCanceled},
                        Case{"linked", "GAME X UPDATE", "", "work: UPDATING GAME X", kCanceled},
                        Case{"linked_itself", "GAME X UPDATE", "", "work stage: At it", "launcher: Canceled."},
                        Case{"uninstall_itself", "GAME X SETTINGS", "UNINSTALL|UNINSTALL", "work stage: At it", "Nothing was removed: Canceled."},
                        Case{"uninstall_behind_an_update", "GAME X SETTINGS", "UNINSTALL|UNINSTALL", "work stage: Stopping its update", "Canceled. Nothing was removed."},
                        Case{"file", "GAME X SETTINGS", "LOCATE THE REBUILD", "work stage: Unpacking", "Canceled. Nothing was installed."}}) {
    const std::string n = c.name, dir = std::string(MW3_TEST_TMP) + "/launcher_stopped_" + n, L = dir + "/games/Game X", to = dir + "/Picked", linked = dir + "/linked/btx";
    const bool installs = n == "install" || n == "file", link = n.rfind("linked", 0) == 0, asked = n == "linked_itself" || n.rfind("uninstall", 0) == 0;
    std::error_code ec;
    fs::remove_all(dir, ec);
    HeldServer web(dir, asked || n == "file" ? "nothing" : ".zip");
    GameX x(dir, web.url, !installs && !link, false, true, n == "file" ? size_t{600} << 20 : 0);
    if (link) {
      put_btx(linked, "0.1.0", dir, asked ? ", \"update\": 1" : "", asked ? until_told("--update", dir) : "");
      std::ofstream(dir + "/wd/mw3.cfg") << "link_btx=" << linked << "\n";
    }
    if (n == "uninstall_itself") put_btx(L + "/btx", "0.1.0", dir, ", \"uninstall\": 1", until_told("--uninstall", dir));
    if (n == "uninstall_behind_an_update") {
      put_btx(L + "/btx", "0.1.0", dir, ", \"update\": 2", until_told("--update", dir));
      x.env.push_back({"MW3_GAMES_AUTO_UPDATE", "1"}), x.env.push_back({"MW3_LAUNCHER_PRESS_WHEN", dir + "/begun"});
    }
    if (n == "install") x.env.push_back({"MW3_LAUNCHER_PICKER", "path:" + to});
    if (n == "file") x.env.push_back({"MW3_LAUNCHER_PICKER", "path:" + dir + "/rel/btx-v0.2.0-test.zip"}), x.env.push_back({"MW3_LAUNCHER_INSTALL_TO", to});
    x.env.push_back({"MW3_LAUNCHER_PRESS", c.press}), x.env.push_back({"MW3_LAUNCHER_MOUSE", "wait " + dir + "/coming;key Escape"});
    if (*c.then) x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", c.then});
    const Files games = files_under(dir + "/games"), theirs = files_under(dir + "/linked");
    const pid_t pid = x.start();
    const bool at_it = log_has(x.log, c.going, 40);
    if (n != "file") std::this_thread::sleep_for(std::chrono::milliseconds(400));  // half of it in
    x.put("coming");
    const bool said = log_has(x.log, c.says, 40);
    if (n == "update") EXPECT(log_has(x.log, "pressed GAME X UPDATE", 10));
    std::printf("  %s:\n", c.name);
    const bool same = same_files(games, files_under(dir + "/games")), linked_same = same_files(theirs, files_under(dir + "/linked"));
    const std::string picked = held_in(to);
    web.go = true;
    const std::string log = x.end(pid);
    lines_with(log, {"pressed ", "work: ", "anceled", "background update", "is installed", "games: btx now "});
    std::printf("    the picked folder holds %s, games_btx=%s, link_btx=%s\n", picked.c_str(), cfg_line(dir, "games_btx").c_str(), cfg_line(dir, "link_btx").c_str());
    EXPECT(at_it && said && same && linked_same && picked == "none" && cfg_line(dir, "games_btx") == "-");
    EXPECT(cfg_line(dir, "link_btx") == (link ? linked : "-"));
    if (asked) EXPECT(text_of(dir + "/told") == "cancel\n");
    if (n == "update") {
      EXPECT(times(log, "work: UPDATING GAME X") == 2 && has(text_of(L + "/rebuild-game.txt"), "tag=btx-v0.2.0"));
    } else {
      EXPECT(!has(log, "games: btx now ") && !has(log, "counts: install btx") && !has(log, "counts: update btx"));
    }
    bool left = false;
    for (const auto& [at, bytes] : files_under(dir + "/tmp")) left = left || has(at, ".zip") || has(at, ".part");
    EXPECT(!left);
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// Two games asked about in turn. "each": each into the folder picked for it. "back": the folder picked for the first,
// left with BACK, is not the second's, nor the first's own when it is asked about again.
TEST(launcher_installs_each_game_into_its_own_folder) {
  namespace fs = std::filesystem;
  for (const char* name : {"each", "back"}) {
    const std::string n = name, dir = std::string(MW3_TEST_TMP) + "/launcher_two_games_" + n, drive = dir + "/Drive";
    std::error_code ec;
    fs::remove_all(dir, ec);
    GameX x(dir, "file://" + dir, false);
    add_game_y(x);
    fs::create_directories(drive), std::ofstream(drive + "/mine.txt") << "mine";  // so each game's own folder in it
    x.env.push_back({"MW3_LAUNCHER_FRAMES", "900"}), x.env.push_back({"MW3_LAUNCHER_PICKER", "path:" + drive}), x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X"});
    x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", n == "each" ? "CHANGE FOLDER|DOWNLOAD|GAME Y COVER|GAME Y|CHANGE FOLDER|DOWNLOAD"
                                                             : "CHANGE FOLDER|BACK|GAME Y COVER|GAME Y|DOWNLOAD|GAME X COVER|GAME X|DOWNLOAD"});
    const std::string log = x.end(x.start());
    std::printf("  %s: in the drive %s, in the games folder %s, games_btx=%s, games_bty=%s\n", name, held_in(drive).c_str(), held_in(dir + "/games").c_str(),
                cfg_line(dir, "games_btx").c_str(), cfg_line(dir, "games_bty").c_str());
    lines_with(log, {"pressed ", "goes into", "work: ", "is installed", " now bt"});
    const std::string base = n == "each" ? drive : dir + "/games", other = n == "each" ? dir + "/games" : drive;
    for (const auto& [folder, key] : {std::pair<std::string, std::string>{"Game X", "btx"}, {"Game Y", "bty"}}) {
      EXPECT(fs::exists(base + "/" + folder + "/" + key, ec) && has(text_of(base + "/" + folder + "/rebuild-game.txt"), ("game=" + key).c_str()));
      EXPECT(!fs::exists(other + "/" + folder, ec));
      const std::string kept = cfg_line(dir, ("games_" + key).c_str());
      EXPECT(n == "each" ? kept == drive + "/" + folder : kept == "-" || kept.empty());
    }
    EXPECT(text_of(drive + "/mine.txt") == "mine");
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// LOCATE's pick that is no release's file: linked when it is this game's, whichever copy is the newer one plays; refused,
// and nothing kept, when it isn't or when it is the launcher's own.
TEST(launcher_links_the_copy_picked) {
  namespace fs = std::filesystem;
  struct Case {
    const char *name, *version, *says, *plays;  // the picked copy's version; the words; what the launcher then finds
  };
  for (const Case& c : {Case{"newer", "0.3.0", "Linked 0.3.0: PLAY starts it.", "games: btx: linked "},
                        Case{"older", "0.0.9", "Linked 0.0.9. The launcher's own copy is newer, so PLAY starts that one.", "games: btx: installed btx-v0.1.0"},
                        Case{"another", "", "That isn't the rebuilt Game X. For your own copy of the original game, use GAME FILES.", ""},
                        Case{"ours", "", "That is a copy the launcher installed: there is nothing to link.", ""}}) {
    const std::string n = c.name, dir = std::string(MW3_TEST_TMP) + "/launcher_link_" + n, state = dir + "/state.jsonl";
    std::string pick = dir + "/mine/btx";
    std::error_code ec;
    fs::remove_all(dir, ec);
    GameX x(dir, "file://" + dir, true);
    if (n == "ours") pick = dir + "/games/Game X/btx";
    else if (n == "another") fs::create_directories(dir + "/mine"), std::ofstream(pick) << "a letter to a friend";
    else put_btx(pick, c.version, dir, "");
    const Files games = files_under(dir + "/games"), theirs = files_under(dir + "/mine");
    x.env.push_back({"MW3_LAUNCHER_PICKER", "path:" + pick}), x.env.push_back({"MW3_LAUNCHER_STATE", state});
    x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X SETTINGS"}), x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "LOCATE THE REBUILD"});
    const std::string log = x.end(x.start());
    const size_t link = log.find("games: btx: link ");
    const bool linked = *c.version, says = has(text_of(state), c.says);
    std::printf("  %s: said %d, link_btx=%s\n", c.name, says, cfg_line(dir, "link_btx").c_str());
    lines_with(log, {"pressed ", "games: btx: "});
    EXPECT(says && link != std::string::npos && cfg_line(dir, "link_btx") == (linked ? pick : "-"));
    if (linked) EXPECT(link != std::string::npos && log.find(c.plays, link) != std::string::npos);
    EXPECT(same_files(games, files_under(dir + "/games")) && same_files(theirs, files_under(dir + "/mine")));
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// UPDATE while the game runs: said, and made once the game has closed. The launcher quit first: forgotten, the game left
// as it is, at the next start too. The game's folder deleted while it ran: dropped and said in the log, never put back.
TEST(launcher_updates_a_running_game_once_it_closes) {
  namespace fs = std::filesystem;
  for (const char* name : {"closes", "quit", "removed"}) {
    const std::string n = name, dir = std::string(MW3_TEST_TMP) + "/launcher_update_waits_" + n, record = dir + "/games/Game X/rebuild-game.txt";
    std::error_code ec;
    fs::remove_all(dir, ec);
    GameX x(dir, "file://" + dir, true);
    const GameX next = x;
    x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X"}), x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "GAME X UPDATE"});
    if (n != "quit") x.env.push_back({"MW3_LAUNCHER_FRAMES_HOLD", "checks,background,running"});
    const pid_t pid = n == "quit" ? start_until_quit(x, "wait " + dir + "/over;close") : x.start();
    EXPECT(log_has(x.log, "Game X updates when it closes.", 40));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    EXPECT(!has(text_of(x.log), "work: ") && has(text_of(record), "tag=btx-v0.1.0"));
    std::printf("  %s:\n", name);
    if (n == "quit") {
      x.put("over");
      const std::string log = end_soon(x, pid);
      x.put("stop");
      std::this_thread::sleep_for(std::chrono::milliseconds(500));
      const std::string after = next.end(next.start());
      lines_with(log + after, {"pressed ", "updates when", "quit:", "work: "});
      EXPECT(!has(log, "work: ") && !has(after, "work: ") && has(text_of(record), "tag=btx-v0.1.0"));
    } else if (n == "removed") {
      fs::remove_all(dir + "/games/Game X", ec);
      x.put("stop");
      const std::string log = x.end(pid);
      lines_with(log, {"pressed ", "updates when", "exited (", "work: ", "is installed", "waiting update"});
      EXPECT(in_order(log, {"Game X exited (0)", "games: btx: its waiting update is dropped: its program is not there"}));
      EXPECT(!has(log, "work: ") && held_in(dir + "/games") == "rebuild-games.txt|");
    } else {
      x.put("stop");
      const std::string log = x.end(pid);
      lines_with(log, {"pressed ", "updates when", "exited (", "work: ", "is installed"});
      EXPECT(in_order(log, {"Game X updates when it closes.", "Game X exited (0)", "work: UPDATING GAME X", "Game X 0.2.0 is installed."}));
      EXPECT(times(log, "launcher: work: ") == 1 && has(text_of(record), "tag=btx-v0.2.0"));
    }
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// What follows each one that ended well, in its order.
TEST(launcher_work_on_a_game_ends_in_its_order) {
  namespace fs = std::filesystem;
  const std::string fetched = "catalog: fetched again (an install or update)", summary = "launcher: Game X 0.2.0 is installed";
  struct Case {
    const char *name, *press, *then;
    std::vector<std::string> order;
  };
  for (const Case& c : {Case{"install", "GAME X", "DOWNLOAD", {"work: DOWNLOADING GAME X", summary, fetched, "counts: install btx  to 0.2.0", "games: btx now btx-v0.2.0 at "}},
                        Case{"update", "GAME X UPDATE", "", {"work: UPDATING GAME X", summary, fetched, "counts: update btx 0.1.0 to 0.2.0", "games: btx now btx-v0.2.0 at "}},
                        Case{"file", "GAME X SETTINGS", "LOCATE THE REBUILD", {"work: CHECKING THE FILE", "matches its SHA256SUMS line", "work: INSTALLING FROM A FILE", "launcher: Game X is installed from ",
                                                                               fetched, "games: btx now ", "counts: install btx  to "}},
                        Case{"uninstall", "GAME X SETTINGS", "UNINSTALL|UNINSTALL", {"work: UNINSTALLING GAME X", "launcher: Game X was uninstalled.", "games: btx: not installed", "screen game: "}}}) {
    const std::string n = c.name, dir = std::string(MW3_TEST_TMP) + "/launcher_order_" + n;
    std::error_code ec;
    fs::remove_all(dir, ec);
    GameX x(dir, "file://" + dir, n == "update" || n == "uninstall");
    for (auto& [k, v] : x.env)
      if (k == "MW3_COUNTS_TO") v.clear();  // a check run: said, not sent
    if (n == "file") x.env.push_back({"MW3_LAUNCHER_PICKER", "path:" + dir + "/rel/btx-v0.2.0-test.zip"}), x.env.push_back({"MW3_LAUNCHER_INSTALL_TO", dir + "/Picked"});
    x.env.push_back({"MW3_LAUNCHER_PRESS", c.press});
    if (*c.then) x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", c.then});
    const std::string log = x.end(x.start());
    std::printf("  %s:\n", c.name);
    lines_with(log, {"pressed ", "work: ", "is installed", "was uninstalled", "catalog: fetched again", "counts: ", "games: btx"});
    EXPECT(in_order(log, c.order));
    EXPECT(!has(log, "nothing can be installed or removed"));  // every function core::Installs calls is set
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// core::Installs with the launcher's own table of file functions, and no window: every function is there, and a real
// install, update, removal, picked file and link, stopped half way too, leave on the disk what they should. In a child:
// a catalog in use can't be put back.
TEST(launcher_installs_work_with_the_real_files_and_no_window) {
  namespace core = sdlfe::core;
  namespace u = upgrades::update;
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_installs", L = dir + "/Picked", mine = dir + "/mine/btx";
  std::error_code ec;
  fs::remove_all(dir, ec);
  EXPECT(sdlfe::games::file_work().missing().empty());
  const GameX x(dir, "file://" + dir, false, false, true, size_t{100} << 20);  // long enough at the unpacking for a CANCEL
  put_btx(mine, "0.3.0", dir, "");
  std::fflush(stdout);
  const pid_t pid = fork();
  if (pid == 0) {
    for (const auto& [k, v] : x.env) setenv(k.c_str(), v.c_str(), 1);
    int bad = 0;
    const auto check = [&](const char* what, bool ok) { bad += !ok, std::printf("  %s: %s\n", what, ok ? "ok" : "NOT AS IT SHOULD BE"); };
    u::Catalog c, mine_too;  // the shipped list and Game X: one without the known games is refused
    std::string why;
    u::Game g{};
    if (!u::parse_catalog(u::shipped_catalog_text(), &c, &why) || !u::parse_catalog(text_of(dir + "/catalog.json"), &mine_too, &why)) _exit(98);
    c.games.push_back(mine_too.games.front());
    if (!u::replace_catalog(c) || !u::game_of_key("btx", &g)) std::printf("  no catalog: %s\n", why.c_str()), std::fflush(stdout), _exit(99);
    const int i = static_cast<int>(g);
    core::Games games([](const core::Question&, const std::atomic<bool>&) { return core::Answer(); });
    core::Jobs jobs(&games, [](int) {}, [](const core::Job&, const sdlfe::own::Result&) {});
    std::string said, kept;
    bool canceled = false;
    const auto look = [&](int) {
      u::InstalledGame record;
      std::string prog;
      const bool here = sdlfe::games::installed(L, g, &record, &prog);
      games.set_copies(i, record, here ? prog : std::string(), "", "");
    };
    core::InstallEvents on;
    on.about = [&](int) {
      core::About a;
      a.id = g, a.key = "btx", a.name = "Game X", a.root = a.place = L, a.games_root = dir + "/games", a.saves = "pilots";
      const u::GameCheck newest = sdlfe::games::check(g, games[i].tag());
      a.newer = newest.kind == u::GameCheck::kNewer, a.release = newest.release;
      return a;
    };
    on.running = [](int) { return std::nullopt; };
    on.comes_by_itself = [](int) { return false; };
    on.ended_by_itself = [](int, bool, const std::string&, const std::string&, const sdlfe::own::Result&) {};
    on.answer_needed = [](int) {};
    on.files_will_change = [](int) { return nullptr; };
    on.work_begins = [](int, bool) {};
    on.keep = [&](const std::string& k, const std::string& v) { kept += k + "=" + v + "\n"; };
    on.keep_entry = [](const std::string&) {};
    on.look_again = look;
    on.install_ended = [&](const sdlfe::own::Result& r) { said = r.summary, canceled = r.cancelled; };
    on.list_may_be_newer = [] {};
    on.counted = [](const core::Count&) {};
    on.game_is_in = [&](const sdlfe::games::Done&, const std::optional<core::Where>&, bool, bool) { look(i); };
    on.new_game_goes_on = [](int) { return false; };
    on.goes_on = [](const sdlfe::own::Result&) {};
    core::FilePicked checked;
    on.file_checked = [&](const core::FilePicked& f, const sdlfe::games::FileCheck& k) { checked = f, said = k.words; };
    on.game_files_gone = [](int) {};
    on.uninstall_ended = [&](int, const sdlfe::own::Result& r) { said = r.summary; };
    core::Installs installs(&games, &jobs, sdlfe::games::file_work(), on);
    const auto over = [&](bool stop = false) {
      if (stop && jobs.now()) jobs.now()->stop();
      for (int k = 0; k < 6000 && jobs.now(); ++k) jobs.finish(), std::this_thread::sleep_for(std::chrono::milliseconds(5));
      std::printf("    %s\n", said.c_str());
      return !jobs.now();
    };
    const auto stopped_at = [&](const char* stage) {  // CANCEL once that is said (BT-255)
      for (int k = 0; k < 60000 && jobs.now() && !jobs.now()->done && jobs.now()->progress().stage.rfind(stage, 0) != 0; ++k) std::this_thread::sleep_for(std::chrono::microseconds(200));
      canceled = false;
      return over(true) && canceled && said == "Canceled. Nothing was installed.";
    };
    core::Where to;
    to.game = i, to.folder = L;
    check("every function is there", installs.missing().empty());
    installs.install(i, to);
    check("an install stopped at once leaves nothing", over(true) && !fs::exists(L + "/btx") && held_in(L) == "none");
    installs.install(i, to);
    check("an install", over() && has(text_of(L + "/rebuild-game.txt"), "tag=btx-v0.2.0") && games[i].has_own);
    check("nothing newer", installs.update(i).refused && !jobs.now());
    std::ofstream(L + "/rebuild-game.txt") << "game=btx\ntag=btx-v0.1.0\nfrom=github\n", look(i);  // an older one
    const Files was = files_under(L);
    installs.update(i);
    check("an update stopped at once changes nothing", over(true) && same_files(was, files_under(L)));
    installs.update(i);
    check("an update stopped as it is unpacked changes nothing", stopped_at("Installing Game X 0.2.0") && same_files(was, files_under(L)) && files_under(dir + "/tmp").empty());
    std::ofstream(L + "/rebuild-game.txt") << "game=btx\ntag=btx-v0.1.0\nfrom=github\n", look(i);
    installs.update(i);
    check("an update", over() && has(text_of(L + "/rebuild-game.txt"), "tag=btx-v0.2.0"));
    fs::create_directories(L + "/install"), std::ofstream(L + "/install/theirs.dat") << "x";
    installs.uninstall({i, L + "/install"});  // not marked as ours: left alone
    check("a removal, the player's files left", over() && !fs::exists(L + "/btx") && text_of(L + "/install/theirs.dat") == "x" && has(said, "its game files were left alone"));
    fs::remove_all(L);
    installs.check_file({dir + "/rel/btx-v0.2.0-test.zip", "", i});
    check("a file checked", over() && checked.game == i && checked.sha256.size() == 64);
    installs.install_file(checked, to, dir + "/games", std::vector<std::string>(static_cast<size_t>(u::game_count()), dir + "/games/Game X"));
    check("a picked file stopped as it is unpacked leaves nothing", stopped_at("Unpacking") && !fs::exists(L + "/btx") && !fs::exists(L + "/.incoming"));
#if defined(__APPLE__) || defined(__linux__)
    {  // the system's own kind of package, stopped at its second file or as it unpacks itself
      const std::string src = dir + "/src";
      fs::create_directories(src + "/X.app/Contents");
      for (const char* n : {"a", "b", "c"}) std::ofstream(src + "/X.app/Contents/" + n) << n;
#if defined(__APPLE__)
      const std::string file = dir + "/x.dmg";
      std::system(("/usr/bin/hdiutil create -quiet -fs HFS+ -volname X -srcfolder '" + src + "' -format UDZO '" + file + "'").c_str());
      unsetenv("TMPDIR");  // macOS mounts nothing on an outside drive's folder
#else
      const std::string file = dir + "/x.AppImage";
      std::ofstream(file) << "#!/bin/sh\nmkdir squashfs-root\nexec sleep 30\n";
#endif
      int asked = 0;
      const auto from = std::chrono::steady_clock::now();
      const sdlfe::games::Done d = sdlfe::games::install_file(dir + "/games", nullptr, file, "", [&](double, const std::string& w) { return w != "Unpacking" || ++asked < 5; });
      std::printf("    %s\n", d.words.c_str());
      check("the system's own package stopped as it is unpacked leaves nothing",
            d.cancelled && !d.ok && d.words == "Canceled. Nothing was installed." && !fs::exists(dir + "/games/.incoming") && std::chrono::steady_clock::now() - from < std::chrono::seconds(25));
    }
#endif
    sdlfe::games::claim_game_folder(L, g, &why);  // as DOWNLOAD and INSTALL do once asked where
    installs.install_file(checked, to, dir + "/games", std::vector<std::string>(static_cast<size_t>(u::game_count()), dir + "/games/Game X"));
    check("a picked file", over() && fs::exists(L + "/btx") && has(text_of(L + "/rebuild-game.txt"), checked.sha256.c_str()) && !fs::exists(dir + "/games/Game X"));
    std::string version;
    check("the launcher's own copy isn't linked", installs.locate(i, L + "/btx", &version).has_value() && kept.empty());
    check("a copy linked", !installs.locate(i, mine, &version) && version == "0.3.0" && has(kept, ("link_btx=" + mine).c_str()));
    std::fflush(stdout);
    _exit(bad);
  }
  int status = 0;
  EXPECT(pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
  if (!check::failures) fs::remove_all(dir, ec);
}

namespace {
bool leftovers(const std::string& dir) {  // of a download, or of files on their way in or out
  bool left = false;
  for (const char* d : {"/tmp", "/games"})
    for (const auto& [at, bytes] : files_under(dir + d))
      if (has(at, ".zip") || has(at, ".part") || has(at, ".rebuild-part") || has(at, ".rebuild-old")) std::printf("    left: %s\n", at.c_str()), left = true;
  return left;
}
std::string tag_in(const std::string& dir, const std::string& game) {
  const std::string r = text_of(dir + "/games/" + game + "/rebuild-game.txt");
  const size_t at = r.find("tag=");
  return at == std::string::npos ? "-" : r.substr(at + 4, r.find('\n', at) - at - 4);
}
std::string all_ended(const std::string& log) {  // UPDATE ALL's last line: how each went
  const size_t at = log.find("update all: ended: ");
  return at == std::string::npos ? std::string() : log.substr(at + 19, log.find('\n', at) - at - 19);
}
}  // namespace

// An older version put in from a file is left there by the updates in the background, over a restart too, until UPDATE ALL
// (BT-261). "back": the newest one was there before. "first": no copy was, and the file's program holds no version.
TEST(launcher_leaves_a_version_put_back_from_a_file) {
  namespace fs = std::filesystem;
  const char* const kStays = "It stays at this version until you press UPDATE or a version after 0.3.0 comes out.";
  for (const char* name : {"back", "first"}) {
    const std::string n = name, dir = std::string(MW3_TEST_TMP) + "/launcher_put_back_" + n, L = dir + "/games/Game X";
    std::error_code ec;
    fs::remove_all(dir, ec);
    GameX x(dir, "file://" + dir, n == "back", false, true, 0, n == "back");
    const std::string is = n == "back" ? "btx-v0.2.0" : "unknown", held = n == "back" ? "0.2.0" : "unknown";
    std::string api = text_of(dir + "/api/btx-re.json"), sums = text_of(dir + "/rel/SHA256SUMS"), all = sums;  // 0.3.0 is out
    for (std::string* s : {&api, &sums})
      for (size_t at = 0; (at = s->find("btx-v0.2.0", at)) != std::string::npos;) s->replace(at, 10, "btx-v0.3.0");
    fs::copy_file(dir + "/rel/btx-v0.2.0-test.zip", dir + "/rel/btx-v0.3.0-test.zip");
    std::ofstream(dir + "/api/btx-re.json") << api, std::ofstream(dir + "/rel/SHA256SUMS") << all + sums;
    if (n == "back") std::ofstream(L + "/rebuild-game.txt") << "game=btx\ntag=btx-v0.3.0\nfrom=github\n";
    x.env.push_back({"MW3_GAMES_AUTO_UPDATE", "1"});
    GameX again = x, all_of_them = x;
    x.env.push_back({"MW3_LAUNCHER_STATE", dir + "/said.txt"}), again.env.push_back({"MW3_LAUNCHER_STATE", dir + "/later.txt"});
    x.env.push_back({"MW3_LAUNCHER_PICKER", "path:" + dir + "/rel/btx-v0.2.0-test.zip"}), x.env.push_back({"MW3_LAUNCHER_INSTALL_TO", L});
    x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X SETTINGS"}), x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "LOCATE THE REBUILD"});
    std::string log = x.end(x.start());
    std::printf("  %s:\n", name), lines_with(log, {"is installed from", "background"});
    EXPECT(has(text_of(dir + "/said.txt"), (std::string("is installed from btx-v0.2.0-test.zip. ") + kStays).c_str()) && !has(log, "downloads in the background") && tag_in(dir, "Game X") == is);
    EXPECT(cfg_line(dir, "kept_btx") == held + " 0.3.0");
    log = again.end(again.start());
    lines_with(log, {"background"});
    EXPECT(has(log, ("btx: not updated in the background: the player installed this version (" + held + ") from a file").c_str()) && !has(log, "downloads in the background"));
    const std::string later = text_of(dir + "/later.txt");  // over a restart, for the pages
    EXPECT(has(later, "\"kept_version\"") && has(later, kStays) && tag_in(dir, "Game X") == is);
    all_of_them.env.push_back({"MW3_LAUNCHER_PRESS", "UPDATE ALL (1)"}), all_of_them.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "UPDATE ALL"});
    log = all_of_them.end(all_of_them.start());
    lines_with(log, {"pressed ", "update all: ended"});
    EXPECT(tag_in(dir, "Game X") == "btx-v0.3.0" && (cfg_line(dir, "kept_btx") == "-" || cfg_line(dir, "kept_btx").empty()));
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// UPDATE ALL over three games, the middle one going wrong. "fails": the ones after it still go in, the launcher's own
// waits. "cancel": what is done stays, the one at work is undone, the rest never begins. "quit": the same, and the next
// start finds nothing half done.
TEST(launcher_update_all_with_trouble_in_the_middle) {
  namespace fs = std::filesystem;
  for (const char* name : {"fails", "cancel", "quit"}) {
    const std::string n = name, dir = std::string(MW3_TEST_TMP) + "/launcher_all_middle_" + n;
    std::error_code ec;
    fs::remove_all(dir, ec);
    HeldServer web(dir, n == "fails" ? "nothing" : "bty-v0.2.0-test.zip");
    GameX x(dir, web.url, true, true);
    add_game(x, {'Y', true, n != "fails"}), add_game(x, {'Z', true});
    const GameX next = x;
    const Files y = files_under(dir + "/games/Game Y"), z = files_under(dir + "/games/Game Z");
    x.env.push_back({"MW3_LAUNCHER_UPDATE_ALL", "1"});
    if (n == "cancel") x.env.push_back({"MW3_LAUNCHER_CANCEL_AT", "game:bty"});
    const pid_t pid = n == "quit" ? start_until_quit(x, "wait " + dir + "/coming;close;wait " + dir + "/asked;key Right;key Return") : x.start();
    std::string log;
    if (n == "quit") {
      EXPECT(log_has(x.log, "update all: Game Y 0.2.0: at work", 40));
      std::this_thread::sleep_for(std::chrono::milliseconds(300));  // half of it in
      x.put("coming");
      EXPECT(log_has(x.log, "asked: Your updates are still being installed. If you quit now, the one at work stops, and what is not updated yet keeps the version it has.", 10));
      x.put("asked");
      log = end_soon(x, pid);
    } else {
      log = x.end(pid);
    }
    const std::string ended = all_ended(log);
    std::printf("  %s: %s | X %s, Y %s, Z %s\n", name, ended.c_str(), tag_in(dir, "Game X").c_str(), tag_in(dir, "Game Y").c_str(), tag_in(dir, "Game Z").c_str());
    lines_with(log, {"update all: ", "work: ", "quit:"});
    EXPECT(in_order(log, {"update all: Game X 0.2.0: at work", "Game X 0.2.0 is installed.", "update all: Game Y 0.2.0: at work"}));
    EXPECT(tag_in(dir, "Game X") == "btx-v0.2.0" && same_files(y, files_under(dir + "/games/Game Y")) && !leftovers(dir));
    if (n == "fails") {
      EXPECT(ended.rfind("Game X 0.2.0: done; Game Y 0.2.0: failed: ", 0) == 0 && has(ended, "; Game Z 0.2.0: done; BattleTech launcher 98.1.0: not yet: it restarts"));
      EXPECT(tag_in(dir, "Game Z") == "btz-v0.2.0");
    } else {
      EXPECT(times(log, "launcher: work: ") == 2 && same_files(z, files_under(dir + "/games/Game Z")));
    }
    if (n == "cancel")
      EXPECT(ended == "Game X 0.2.0: done; Game Y 0.2.0: skipped: canceled; Game Z 0.2.0: skipped: canceled; BattleTech launcher 98.1.0: skipped: canceled");
    if (n == "quit") {
      web.go = true;
      const std::string after = next.end(next.start());
      EXPECT(has(after, "games: btx: installed btx-v0.2.0") && has(after, "games: bty: installed bty-v0.1.0") && !has(after, "work: ") && same_files(y, files_under(dir + "/games/Game Y")));
    }
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// INSTALL ALL for a game that needs two others. "second": the first needed game is in and stays, the second fails: the
// game that needs it is not installed. "originals": only the first one's original files fail: the rest goes on.
TEST(launcher_a_needed_game_that_fails_stops_the_rest) {
  namespace fs = std::filesystem;
  for (const char* name : {"second", "originals"}) {
    const std::string n = name, dir = std::string(MW3_TEST_TMP) + "/launcher_need_fails_" + n;
    std::error_code ec;
    fs::remove_all(dir, ec);
    GameX x(dir, "file://" + dir, false);
    const bool files = n == "originals";
    std::ofstream(dir + "/disc.zip") << "not the disc";
    add_game(x, {'Y', false, true, files ? ", \"original\": [{\"url\": \"file://" + dir + "/disc.zip\", \"sha256\": \"" + std::string(64, '0') + "\", \"size\": 12, \"name\": \"disc.zip\"}]" : "", files});
    add_game(x, {'Z', false, files});
    std::string cat = text_of(dir + "/catalog.json");
    cat.insert(cat.find("\"min_launcher\""), "\"needs\": [\"bty\", \"btz\"], ");
    std::ofstream(dir + "/catalog.json") << cat;
    x.env.push_back({"MW3_LAUNCHER_GAME_INSTALL", "btx"}), x.env.push_back({"MW3_LAUNCHER_NEEDS_GO", "1"});
    const std::string log = x.end(x.start());
    std::printf("  %s: X %s, Y %s, Z %s\n", name, tag_in(dir, "Game X").c_str(), tag_in(dir, "Game Y").c_str(), tag_in(dir, "Game Z").c_str());
    lines_with(log, {"needs: ", "work: ", "job: Game X: ", "original: bt", "is installed", "job: ended"});
    EXPECT(tag_in(dir, "Game Y") == "bty-v0.2.0" && in_order(log, {"work: DOWNLOADING GAME Y", "Game Y 0.2.0 is installed.", "work: DOWNLOADING GAME Z"}));
    if (files)
      EXPECT(in_order(log, {"original: bty: not set up: ", "Game Z 0.2.0 is installed.", "work: DOWNLOADING GAME X", "Game X 0.2.0 is installed."}) && tag_in(dir, "Game X") == "btx-v0.2.0");
    else
      EXPECT(!has(log, "work: DOWNLOADING GAME X") && tag_in(dir, "Game Z") == "-" && tag_in(dir, "Game X") == "-");
    EXPECT(!leftovers(dir));
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// Two UPDATEs waiting for two running games: each begins once its own has closed, never beside the other.
TEST(launcher_two_updates_wait_for_two_games) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_two_wait";
  std::error_code ec;
  fs::remove_all(dir, ec);
  HeldServer web(dir, "bty-v0.2.0-test.zip");
  GameX x(dir, web.url, true);
  add_game(x, {'Y', true});
  x.env.push_back({"MW3_LAUNCHER_FRAMES", "900"}), x.env.push_back({"MW3_LAUNCHER_FRAMES_HOLD", "checks,background,running"});
  x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X"}), x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "GAME X UPDATE|GAME Y COVER|GAME Y|GAME Y UPDATE"});
  const pid_t pid = x.start();
  EXPECT(log_has(x.log, "Game X updates when it closes.", 40) && log_has(x.log, "Game Y updates when it closes.", 40));
  EXPECT(!has(text_of(x.log), "work: "));
  x.put("stop-bty");
  EXPECT(log_has(x.log, "work: UPDATING GAME Y", 40));
  x.put("stop");  // Game X closes while Game Y's update is half in
  EXPECT(log_has(x.log, "Game X exited (0)", 40));
  std::this_thread::sleep_for(std::chrono::milliseconds(500));
  EXPECT(!has(text_of(x.log), "work: UPDATING GAME X") && tag_in(dir, "Game X") == "btx-v0.1.0");
  web.go = true;
  const std::string log = x.end(pid);
  lines_with(log, {"pressed ", "updates when", "exited (", "work: ", "is installed"});
  EXPECT(in_order(log, {"Game Y exited (0)", "work: UPDATING GAME Y", "Game Y 0.2.0 is installed.", "work: UPDATING GAME X", "Game X 0.2.0 is installed."}));
  EXPECT(times(log, "launcher: work: ") == 2 && tag_in(dir, "Game X") == "btx-v0.2.0" && tag_in(dir, "Game Y") == "bty-v0.2.0" && !leftovers(dir));
  if (!check::failures) fs::remove_all(dir, ec);
}

// Game X's update downloads in the background while the player installs Game Y. "beside": Y never waits for it. "cancel":
// CANCEL ends Y's install alone; the background goes on.
TEST(launcher_installs_beside_a_background_update) {
  namespace fs = std::filesystem;
  for (const char* name : {"beside", "cancel"}) {
    const std::string n = name, dir = std::string(MW3_TEST_TMP) + "/launcher_beside_" + n;
    std::error_code ec;
    fs::remove_all(dir, ec);
    HeldServer web(dir, n == "cancel" ? "-test.zip" : "btx-v0.2.0-test.zip");
    GameX x(dir, web.url, true);
    add_game(x, {});
    x.env.push_back({"MW3_GAMES_AUTO_UPDATE", "1"}), x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME Y"}), x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "DOWNLOAD"});
    if (n == "cancel") x.env.push_back({"MW3_LAUNCHER_MOUSE", "wait " + dir + "/coming;key Escape"});
    const pid_t pid = x.start();
    EXPECT(log_has(x.log, "btx: btx-v0.2.0 downloads in the background", 40) && log_has(x.log, "work: DOWNLOADING GAME Y", 40));
    if (n == "cancel") std::this_thread::sleep_for(std::chrono::milliseconds(300)), x.put("coming");  // half of it in
    EXPECT(log_has(x.log, n == "cancel" ? "The download was canceled. Nothing was installed." : "Game Y 0.2.0 is installed.", 40));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    EXPECT(!has(text_of(x.log), "background update:") && tag_in(dir, "Game X") == "btx-v0.1.0");
    web.go = true;
    const std::string log = x.end(pid);
    std::printf("  %s: X %s, Y %s\n", name, tag_in(dir, "Game X").c_str(), tag_in(dir, "Game Y").c_str());
    lines_with(log, {"pressed ", "background", "work: ", "is installed", "anceled"});
    EXPECT(has(log, "btx: background update: Game X 0.2.0 is installed.") && tag_in(dir, "Game X") == "btx-v0.2.0" && !leftovers(dir));
    EXPECT(tag_in(dir, "Game Y") == (n == "cancel" ? "-" : "bty-v0.2.0") && !has(log, "background update stopped"));
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

// A background update that is putting files in place is finished, never cut off. "quit": the launcher told to quit as the
// old copy's 8000 files are on their way out: the new copy is in, whole, nothing of the old one left. "file": the game puts
// its update in itself (its helper at it 3 seconds more) as the player installs another file of the game: that begins after.
// "canceled": the same, its update ending 2 seconds later, and the player's install canceled meanwhile: the game updated all
// the same, so it is looked at again.
TEST(launcher_finishes_a_background_update_being_put_in_place) {
  namespace fs = std::filesystem;
  for (const char* name : {"quit", "file", "canceled"}) {
    const std::string n = name, dir = std::string(MW3_TEST_TMP) + "/launcher_bg_put_" + n, L = dir + "/games/Game X";
    std::error_code ec;
    fs::remove_all(dir, ec);
    HeldServer web(dir, n == "quit" ? "-test.zip" : "nothing");
    GameX x(dir, web.url, true);
    const GameX next = x;
    x.env.push_back({"MW3_GAMES_AUTO_UPDATE", "1"});
    std::string log;
    if (n == "quit") {
      for (int i = 0; i < 8000; ++i) std::ofstream(L + "/" + std::to_string(10000 + i)) << i;
      std::string why;
      EXPECT(rekit::write_manifest(L, {}, nullptr, &why));  // the launcher's, so they go with the old copy
      std::ofstream(L + "/mine.txt") << "mine";
      const pid_t pid = start_until_quit(x, "still 1,1");
      EXPECT(log_has(x.log, "btx: btx-v0.2.0 downloads in the background", 40));
      web.go = true;
      bool caught = false;
      for (int i = 0; i < 40000 && !caught; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(1))) caught = fs::exists(L + "/.rebuild-old", ec);
      const bool half = caught && fs::exists(L + "/17999", ec);
      ::kill(pid, SIGTERM);
      std::printf("  quit: told to %s\n", half ? "with the old copy half out" : caught ? "with the old copy out" : "TOO LATE");
      EXPECT(half);
      log = end_soon(x, pid, 60);
      EXPECT(has(log, "quit: told to by the system: not asked"));
    } else if (n == "canceled") {
      put_btx(L + "/btx", "0.1.0", dir, ", \"update\": 2",
              "--update) : > '" + dir + "/begun'\nsleep 2; sed 's/0\\.1\\.0/0.2.0/' '" + L + "/btx' > '" + dir + "/new'; chmod +x '" + dir + "/new'; mv '" + dir + "/new' '" + L + "/btx'\n"
              "printf 'game=btx\\ntag=btx-v0.2.0\\nfrom=github\\n' > '" + L + "/rebuild-game.txt'; echo '{\"done\": true, \"ok\": true, \"version\": \"0.2.0\"}';;\n");
      x.env.push_back({"MW3_LAUNCHER_PICKER", "path:" + dir + "/rel/btx-v0.2.0-test.zip"}), x.env.push_back({"MW3_LAUNCHER_INSTALL_TO", L});
      x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X SETTINGS"}), x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "LOCATE THE REBUILD"}), x.env.push_back({"MW3_LAUNCHER_PRESS_WHEN", dir + "/begun"});
      x.env.push_back({"MW3_LAUNCHER_MOUSE", "wait " + dir + "/stopping;key Escape"});
      const pid_t pid = x.start();
      EXPECT(log_has(x.log, "work stage: Stopping its update", 40));
      x.put("stopping");
      log = x.end(pid);
      lines_with(log, {"pressed ", "background", "work", "anceled", "installed btx"});
      EXPECT(in_order(log, {"work stage: Stopping its update", "Canceled. Nothing was installed.", "background update: Game X is updated to 0.2.0.", "games: btx: installed btx-v0.2.0"}));
      EXPECT(times(log, "downloads in the background") == 1);
    } else {
      put_btx(L + "/btx", "0.1.0", dir, ", \"update\": 2",
              "--update) : > '" + dir + "/helper'; : > '" + dir + "/begun'\n( sleep 3; echo back > '" + L + "/btx'; echo x > '" + dir + "/put'; rm '" + dir + "/helper' ) >/dev/null 2>&1 &\n"
              "echo '{\"done\": true, \"ok\": true, \"pending\": \"folder\", \"helper\": \"" + dir + "/helper\"}';;\n");
      x.env.push_back({"MW3_LAUNCHER_PICKER", "path:" + dir + "/rel/btx-v0.2.0-test.zip"}), x.env.push_back({"MW3_LAUNCHER_INSTALL_TO", L});
      x.env.push_back({"MW3_LAUNCHER_PRESS", "GAME X SETTINGS"}), x.env.push_back({"MW3_LAUNCHER_PRESS_THEN", "LOCATE THE REBUILD"}), x.env.push_back({"MW3_LAUNCHER_PRESS_WHEN", dir + "/begun"});
      log = x.end(x.start());
      lines_with(log, {"pressed ", "background", "work", "is installed"});
      EXPECT(in_order(log, {"downloads in the background", "work: INSTALLING FROM A FILE", "work stage: Stopping its update", "Game X is installed from "}));
      EXPECT(fs::exists(dir + "/put", ec) && !fs::exists(dir + "/helper", ec));  // its helper had ended
    }
    std::printf("  %s: X %s, its program %s\n", name, tag_in(dir, "Game X").c_str(), has(text_of(L + "/btx"), "\"version\": \"0.2.0\"") ? "the new one" : "NOT the new one");
    const Files now = files_under(L);
    EXPECT(has(text_of(L + "/btx"), "\"version\": \"0.2.0\"") && !leftovers(dir));
    if (n == "quit") {
      EXPECT(tag_in(dir, "Game X") == "btx-v0.2.0" && !fs::exists(L + "/10000", ec) && !fs::exists(L + "/17999", ec) && text_of(L + "/mine.txt") == "mine");
      const std::string after = next.end(next.start());
      EXPECT(has(after, "games: btx: installed btx-v0.2.0") && same_files(now, files_under(L)));
    }
    if (!check::failures) fs::remove_all(dir, ec);
  }
}

#if defined(__APPLE__)
// The disk fills up while UPDATE ALL unpacks the first of two games (a disk image of 100 MB; its new version needs 120,
// which nothing said before): it failed and says so (BT-260), its old version stays whole, and the next game, a small one, still
// goes in.
TEST(launcher_update_all_with_a_full_disk) {
  namespace fs = std::filesystem;
  const std::string dir = std::string(MW3_TEST_TMP) + "/launcher_full_disk";
  std::error_code ec;
  fs::remove_all(dir, ec);
  GameX x(dir, "file://" + dir, true, false, true, size_t{120} << 20);
  add_game(x, {'Y', true});
  const auto said = [](const std::string& command) {
    std::string out;
    if (FILE* f = ::popen((command + " 2>&1").c_str(), "r")) {
      char buf[512];
      while (std::fgets(buf, sizeof buf, f)) out += buf;
      ::pclose(f);
    }
    return out;
  };
  struct Disk {  // attached with no window; detached by its own device however the test ends
    std::string device, at;
    std::function<std::string(const std::string&)> run;
    ~Disk() {
      for (int i = 0; i < 5 && !device.empty(); ++i, std::this_thread::sleep_for(std::chrono::milliseconds(500)))
        if (has(run("/usr/bin/hdiutil detach " + device + (i == 4 ? " -force" : "")), "ejected")) std::printf("  %s detached\n", device.c_str()), device.clear();
      if (!device.empty()) std::printf("  %s NOT detached\n", device.c_str()), ++check::failures;
      std::error_code e;
      if (!at.empty()) fs::remove(at, e);  // empty again: its mount point
    }
  } disk{"", "", said};
  std::string at = (fs::temp_directory_path(ec) / "bt-full-disk-XXXXXX").string();  // macOS mounts nothing on an outside drive's folder
  EXPECT(::mkdtemp(at.data()) != nullptr);
  disk.at = at;
  const std::string image = dir + "/disk.dmg";
  const std::string made = said("/usr/bin/hdiutil create -size 100m -fs HFS+ -volname several " + image);
  const std::string attached = said("/usr/bin/hdiutil attach -nobrowse -noautoopen -mountpoint '" + at + "' " + image);
  if (const size_t dev = attached.find("/dev/disk"); dev != std::string::npos) disk.device = attached.substr(dev, attached.find_first_of(" \t\n", dev) - dev);
  EXPECT(!disk.device.empty());
  if (disk.device.empty()) return void(std::printf("  no disk: %s%s\n", made.c_str(), attached.c_str()));
  fs::copy(dir + "/games", at + "/games", fs::copy_options::recursive, ec);
  fs::remove_all(dir + "/games", ec), fs::create_directory_symlink(at + "/games", dir + "/games", ec);
  for (auto& [k, v] : x.env)
    if (k == "MW3_GAMES_DIR") v = at + "/games";
  const Files old = files_under(at + "/games/Game X");
  x.env.push_back({"MW3_LAUNCHER_UPDATE_ALL", "1"});
  const std::string log = x.end(x.start()), ended = all_ended(log);
  std::printf("  %s\n", ended.c_str());
  EXPECT(ended.rfind("Game X 0.2.0: failed: ", 0) == 0 && has(ended, "there is no room for it on the disk. Nothing was installed") && has(ended, "; Game Y 0.2.0: done"));
  EXPECT(same_files(old, files_under(at + "/games/Game X")) && tag_in(dir, "Game Y") == "bty-v0.2.0" && !leftovers(dir));
  if (!check::failures) fs::remove(dir + "/games", ec);
}
#endif

#if defined(__APPLE__)
// BT-196: the quit Apple event as macOS sends it, dispatched in this process (NSAppleEventManager): a shutdown, a restart
// and a log-out carry their reason; the Dock's Quit none. A quit outside an event (Cmd+Q): the player's.
TEST(launcher_quit_tells_a_shutdown_from_the_player) {
  static int seen = -1;
  EXPECT(SDL_InitSubSystem(SDL_INIT_EVENTS));
  sdlfe::listen_for_quits();
  const SDL_EventFilter watch = [](void*, SDL_Event* e) {
    if (e->type == SDL_EVENT_QUIT) seen = sdlfe::system_quits() ? 1 : 0;
    return true;
  };
  SDL_AddEventWatch(watch, nullptr);
  const id manager = reinterpret_cast<id (*)(id, SEL)>(objc_msgSend)(reinterpret_cast<id>(objc_getClass("NSAppleEventManager")), sel_registerName("sharedAppleEventManager"));
  struct Case {
    const char* name;
    OSType why;  // 0: none
    int system;
  };
  for (const Case& c : {Case{"the Dock", 0, 0}, Case{"quit all", kAEQuitAll, 0}, Case{"shut down", kAEShutDown, 1}, Case{"restart", kAERestart, 1},
                        Case{"log out", kAEReallyLogOut, 1}, Case{"log out, asked", kAELogOut, 1}, Case{"the Dock again", 0, 0}})
    for (const DescType type : {typeType, typeEnumerated}) {
      const pid_t self = getpid();
      AEAddressDesc to{};
      AppleEvent e{}, reply{};
      EXPECT(AECreateDesc(typeKernelProcessID, &self, sizeof self, &to) == noErr);
      EXPECT(AECreateAppleEvent(kCoreEventClass, kAEQuitApplication, &to, kAutoGenerateReturnID, kAnyTransactionID, &e) == noErr);
      if (c.why) EXPECT(AEPutAttributePtr(&e, kAEQuitReason, type, &c.why, sizeof c.why) == noErr);
      seen = -1;
      reinterpret_cast<OSErr (*)(id, SEL, const AppleEvent*, AppleEvent*, SRefCon)>(objc_msgSend)(
          manager, sel_registerName("dispatchRawAppleEvent:withRawReply:handlerRefCon:"), &e, &reply, nullptr);
      std::printf("  %s: %s\n", c.name, seen == 1 ? "the system" : seen == 0 ? "the player" : "not seen");
      EXPECT(seen == c.system);
      AEDisposeDesc(&e), AEDisposeDesc(&to);
    }
  SDL_Event q{};
  q.type = SDL_EVENT_QUIT, seen = -1;
  SDL_PushEvent(&q);
  EXPECT(seen == 0);
  SDL_RemoveEventWatch(watch, nullptr);
  SDL_FlushEvent(SDL_EVENT_QUIT);
  reinterpret_cast<void (*)(id, SEL, AEEventClass, AEEventID)>(objc_msgSend)(manager, sel_registerName("removeEventHandlerForEventClass:andEventID:"), kCoreEventClass, kAEQuitApplication);
  SDL_QuitSubSystem(SDL_INIT_EVENTS);
}
#endif
#endif
