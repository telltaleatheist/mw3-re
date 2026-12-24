#include <csignal>
#if defined(_WIN32)
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <execinfo.h>
#include <signal.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#endif
#if defined(_WIN32)
#include <process.h>
#endif
#include <filesystem>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "check.h"
#include "own_home.h"
#include "platform/pointer_hands_off.h"
#include "frontend/sdl/launcher_folder.h"
#include "frontend/sdl/launcher_pins.h"

namespace check {
std::vector<Test>& registry() {
  static std::vector<Test> tests;
  return tests;
}
int failures = 0;
}  // namespace check

const char* mw3_test_tmp() {
  // Never freed: the exit's cleanup runs after the statics are gone.
  static const std::string* dir = new std::string([] {
    namespace fs = std::filesystem;
    const fs::path root = fs::path(MW3_TEST_TMP_ROOT) / "test-tmp";
    std::error_code ec;
#if !defined(_WIN32)
    // The folders of runs that died (no process of that id) cleared.
    for (const fs::directory_entry& e : fs::directory_iterator(root, ec)) {
      const long pid = std::strtol(e.path().filename().string().c_str(), nullptr, 10);
      if (pid > 0 && kill(static_cast<pid_t>(pid), 0) != 0) fs::remove_all(e.path(), ec);
    }
    const long me = static_cast<long>(getpid());
#else
    const long me = static_cast<long>(_getpid());
#endif
    const fs::path d = root / std::to_string(me);
    fs::remove_all(d, ec);
    fs::create_directories(d, ec);
    return d.generic_string();  // as the program's own paths, '/' on Windows too
  }());
  static const bool cleanup = (std::atexit([] {
    std::error_code ec;
    std::filesystem::remove_all(*dir, ec);
  }), true);
  (void)cleanup;
  return dir->c_str();
}

#if !defined(_WIN32)
namespace {
// A crash prints where it happened and leaves at once (no crash report to wait
// on, which kept dying test processes stuck at exit).
void on_crash(int sig) {
  void* frames[48];
  const int n = backtrace(frames, 48);
  const char msg[] = "mw3tests: crashed, backtrace:\n";
  write(2, msg, sizeof msg - 1);
  backtrace_symbols_fd(frames, n, 2);
  _exit(128 + sig);
}
}  // namespace
#endif

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define MW3_ASAN 1
#endif
#endif

int main(int argc, char** argv) {
  // No arguments: a test's name given as one used to run the whole suite.
  if (argc > 1) {
    std::fprintf(stderr, "%s: unknown argument %s; nothing run. MW3_TEST=name picks the tests\n", argv[0], argv[1]);
    return 2;
  }
  // The real family folders, the record and each game's own user folder, noted before any test runs; a test that
  // makes, changes or removes anything there fails, naming it (the kit's own_home.h, BT-119). A program running beside
  // the tests that writes there shows the same way.
  std::vector<rekit_test::RealPlace> real = rekit_test::watch({"MechWarrior 3", "Pirate's Moon", "MechWarrior 1 Remake"});
  // BT-135: what APPDATA doesn't move on Windows (note 877), pointed into the run's folder for this program and every
  // launcher it starts: the taskbar pins (MW3_PINS_DIR; the real ones watched, deep, as the Start menu's), a stand-in
  // Setup AppId (MW3_LAUNCHER_APP_ID), SDL's pref path (MW3_PREF_ROOT). A test that sets its own puts these back.
  {
    namespace fs = std::filesystem;
    const fs::path guard = fs::path(mw3_test_tmp()) / "guard";
    const std::string pins_real = sdlfe::pins::start_dir();  // the user's own (empty but on Windows)
    if (!pins_real.empty()) real.push_back(rekit_test::look(fs::u8path(pins_real), true));
#if defined(_WIN32)
    for (const char* v : {"APPDATA", "ProgramData"}) {
      const char* base = std::getenv(v);
      if (base && *base) real.push_back(rekit_test::look(fs::u8path(base) / "Microsoft" / "Windows" / "Start Menu" / "Programs", true));
    }
#endif
    std::error_code ec;
    fs::create_directories(guard / "pins", ec), fs::create_directories(guard / "pref", ec);
    const std::pair<const char*, std::string> vars[] = {{"MW3_PINS_DIR", (guard / "pins").u8string()},
                                                        {"MW3_LAUNCHER_APP_ID", "5EC0FFEE-B135-4000-8000-000000000135"},
                                                        {"MW3_PREF_ROOT", (guard / "pref").u8string()}};
    for (const auto& [n, v] : vars) {
#if defined(_WIN32)
      _putenv_s(n, v.c_str());
#else
      setenv(n, v.c_str(), 1);
#endif
    }
    // Refused when a place still resolves outside it (a launcher that took another way to the real ones).
    const std::string root = guard.u8string();
    std::vector<std::string> places = {sdlfe::own::usual_folder()};
#if defined(_WIN32)
    places.push_back(sdlfe::pins::start_dir());  // none to look at elsewhere
#endif
    for (const std::string& p : places)
      if (p.empty() || fs::u8path(p).lexically_normal().u8string().rfind(fs::u8path(root).lexically_normal().u8string(), 0) != 0) {
        std::printf("launchertests: refused: %s is outside the run's folder %s (BT-135)\n", p.empty() ? "(none)" : p.c_str(), root.c_str());
        return 2;
      }
  }
  // Ours (MW1's FIXES 30): no test touches the system's pointer, nor do the programs a test starts (they inherit
  // the variable): pointer_hands_off.h.
  platform::set_pointer_hands_off(true);
  // SDL_MAC_BACKGROUND_APP (SDL's hint, read from the environment): on the Mac every test program and every program it
  // starts stays a background process, never taking the keyboard from the app in front (MW1 lead, 2026-11-23).
  // The checks' own built-in games catalog (revision 1, as 1.8.0 shipped it), for this program and every launcher it
  // starts: the shipped one follows the live catalog at each release (games_catalog_shipped_reads checks that one).
  const std::string builtin = std::string(MW3_TEST_FIXTURES) + "/builtin-catalog.json";
#if defined(_WIN32)
  _putenv_s("MW3_BUILTIN_CATALOG_FILE", builtin.c_str());
  _putenv_s("MW3_POINTER_HANDS_OFF", "1");
#else
  setenv("MW3_BUILTIN_CATALOG_FILE", builtin.c_str(), 1);
  setenv("MW3_POINTER_HANDS_OFF", "1", 1);
  setenv("SDL_MAC_BACKGROUND_APP", "1", 1);
#endif
#if defined(_WIN32)
  // No crash dialogs: a test that crashes exits (the run is often headless, over ssh).
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
  _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#elif !defined(MW3_ASAN)  // AddressSanitizer reports crashes itself
  static char alt[1 << 16];
  stack_t ss{};
  ss.ss_sp = alt, ss.ss_size = sizeof alt;
  sigaltstack(&ss, nullptr);
  for (int sig : {SIGABRT, SIGSEGV, SIGBUS, SIGILL, SIGFPE}) {
    struct sigaction sa{};
    sa.sa_handler = on_crash;
    sa.sa_flags = SA_ONSTACK;
    sigaction(sig, &sa, nullptr);
  }
#endif
  // A test that crashes still shows where. Windows' CRT has no line buffering
  // (and takes size 0 as an invalid argument): unbuffered there.
#if defined(_WIN32)
  std::setvbuf(stdout, nullptr, _IONBF, 0);
#else
  std::setvbuf(stdout, nullptr, _IOLBF, 0);
#endif
  // MW3_TEST=name runs only the tests whose names contain it; a,b,c any of them.
  // MW3_SKIP=name (the same form) leaves those out: MW3_SKIP=headless skips the
  // whole-mission runs, nearly all of the suite's time.
  const char* only = std::getenv("MW3_TEST");
  const char* skip = std::getenv("MW3_SKIP");
  auto any_in = [](const char* list, const char* name) {
    for (const char* p = list; *p;) {
      const char* e = std::strchr(p, ',');
      const std::string part(p, e ? e - p : std::strlen(p));
      if (!part.empty() && std::strstr(name, part.c_str())) return true;
      if (!e) break;
      p = e + 1;
    }
    return false;
  };
  auto wanted = [&](const char* name) {
    if (skip && any_in(skip, name)) return false;
    return !only || any_in(only, name);
  };
  size_t ran = 0;
  for (const check::Test& t : check::registry()) {
    if (!wanted(t.name)) continue;
    ++ran;
    if (std::getenv("MW3_TEST_TRACE")) std::fprintf(stderr, "start %s\n", t.name);
    const int before = check::failures;
    t.fn();
    if (const std::vector<std::string> what = rekit_test::changed(real); !what.empty()) {
      for (const std::string& w : what) std::printf("  FAILED %s touched a real folder: %s\n", t.name, w.c_str());
      ++check::failures;
      for (rekit_test::RealPlace& r : real) r = rekit_test::look(r.path, r.deep);  // each change named once
    }
    std::printf("%s %s\n", check::failures == before ? "ok  " : "FAIL", t.name);
#if !defined(_WIN32)
    // Ours: MW3_TEST_FDS=1, the open files after each test (a leak would
    // starve Windows' 512 FILEs long before a POSIX limit).
    if (std::getenv("MW3_TEST_FDS")) {
      int n = 0;
      if (DIR* d = opendir("/dev/fd")) {
        while (readdir(d)) ++n;
        closedir(d);
      }
      std::fprintf(stderr, "fds %d after %s\n", n, t.name);
#if defined(__APPLE__)
      if (std::strcmp(std::getenv("MW3_TEST_FDS"), "2") == 0)  // each one's file
        for (int fd = 3; fd < 4096; ++fd) {
          char path[1024];
          if (fcntl(fd, F_GETPATH, path) == 0) std::fprintf(stderr, "  fd %d %s\n", fd, path);
        }
#endif
    }
#endif
  }
  std::printf("%zu tests, %d failed checks\n", ran, check::failures);
  return check::failures == 0 ? 0 : 1;
}
