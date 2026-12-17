#include "frontend/sdl/launcher_pick_start.h"

#include <cstdlib>
#include <filesystem>
#include <string_view>
#include <system_error>

#include "rekit/family_folder.h"
#include "rekit/family_root.h"
#include "rekit/test_build.h"
#include "rekit/portable.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <CoreServices/CoreServices.h>
#include <sys/mount.h>
#endif

namespace sdlfe::pick_start {

namespace fs = std::filesystem;
namespace u = upgrades::update;

namespace {

// Each game's own Setups (their AppIds: the same every version; MechWarrior 3's alone Setup, then the one it shared
// with the launcher until 2026-11-28), the folder its Setups used before the BattleTech family folder, and its Mac
// app's bundle id. By the catalog's key: a game the catalog adds has the family folders only.
struct Place {
  std::string_view key;
  std::vector<std::string_view> setups;
  std::string_view older, bundle;
};
const std::vector<Place>& places() {
  static const std::vector<Place> p = {
      {"mw3", {"{8C7000EA-0732-4C93-ACD2-A39F84FC8CCD}_is1", "{920C98A6-550D-41A3-839E-540B93B8F40D}_is1"},
       "MechWarrior 3 Rebuild", "com.owenmorgan.mw3rebuild"},
      {"pm", {"{797310CA-3FB8-4FBB-8D21-47E588714765}_is1"}, "Pirate's Moon Rebuild", "com.owenmorgan.mw3pmrebuild"},
      {"mw1", {"{C33F5AC5-1EFA-4952-81EA-A76A9A48AF28}_is1"}, "MechWarrior 1 Remake", "com.owenmorgan.mw1remake"},
      {"mw1r", {"{56BFB0C4-541E-42DD-909E-874C8EDA0D47}_is1"}, "MechWarrior 1 Rebuild", "io.github.mech1re.mechwarrior"},
      {"chi", {"{11AFD380-EF35-4002-81BC-7312A6971E0F}_is1"}, "Inception Rebuild", "io.github.inceptionre.chi"},
      {"chr", {"{332207BE-F98B-4055-A1AF-5DCD78F47FEB}_is1"}, "Revenge Rebuild", "io.github.revengere.chr"},
      {"mcg", {"{1E7506F5-407B-4D1C-BB84-5DD7E52AB2EB}_is1"}, "MechCommander Gold Rebuild", "io.github.mechcommanderre.mcg"},
  };
  return p;
}
const Place* place_of(std::string_view key) {
  for (const Place& p : places())
    if (p.key == key) return &p;
  return nullptr;
}

bool is_dir(const std::string& d) {
  std::error_code ec;
  return !d.empty() && fs::is_directory(fs::u8path(d), ec);
}
std::string join(const std::string& a, std::string_view b) { return (fs::u8path(a) / fs::u8path(std::string(b))).u8string(); }

// The game's program in a folder, as the picker would show it: Windows its .exe, Mac the .app holding it.
std::string program_in(const std::string& dir, Os os, const std::string& program) {
  std::error_code ec;
  if (os == Os::kWindows) {
    const fs::path exe = fs::u8path(dir) / fs::u8path(program + ".exe");
    return fs::is_regular_file(exe, ec) ? exe.u8string() : std::string();
  }
  if (os == Os::kMac)
    for (const auto& e : fs::directory_iterator(fs::u8path(dir), ec))
      if (e.path().extension() == ".app" && fs::is_regular_file(e.path() / "Contents" / "MacOS" / fs::u8path(program), ec))
        return e.path().u8string();
  return {};
}

}  // namespace

Start find(u::Game g, const Looks& l) {
  const u::GameInfo& info = u::game_info(g);
  const std::string name = info.name, program = info.program;
  const Place* p = place_of(info.key);
  const char sep = l.os == Os::kWindows ? '\\' : '/';
  // A folder that exists: its program preselected (not on Linux: the portal takes a folder only), else the folder.
  auto at = [&](const std::string& dir, const std::string& source, Start* s) {
    if (!is_dir(dir)) return false;
    const std::string prog = l.os == Os::kLinux ? std::string() : program_in(dir, l.os, program);
    std::string folder = dir;
    if (folder.back() != '/' && folder.back() != '\\') folder += sep;
    return *s = {prog.empty() ? folder : prog, source}, true;
  };
  Start s;
  if (l.os == Os::kWindows) {
    // A Setup's registration counts when the program is there (the shared AppId's may be an old launcher's folder).
    if (p && l.setup_location)
      for (std::string_view key : p->setups) {
        const std::string dir = l.setup_location(std::string(key));
        if (is_dir(dir) && !program_in(dir, l.os, program).empty() && at(dir, "its Setup " + std::string(key), &s)) return s;
      }
    if (!l.user_programs.empty() && at(join(join(l.user_programs, rekit::kFamilyOrg), name), "the family folder (only for me)", &s)) return s;
    if (!l.program_files.empty() && at(join(join(l.program_files, rekit::kFamilyOrg), name), "the family folder (all users)", &s)) return s;
    if (p && !p->older.empty())
      for (const std::string& parent : {l.user_programs, l.program_files})
        if (!parent.empty() && at(join(parent, p->older), "an earlier Setup's folder", &s)) return s;
    if (!l.family_root.empty() && at(join(l.family_root, name), "the recorded family folder's game folder", &s)) return s;
    if (at(l.family_root, "the recorded family folder", &s)) return s;
    if (at(l.program_files, "Program Files", &s)) return s;
  } else if (l.os == Os::kMac) {
    // An app by its bundle id counts when it holds the game's program (MechWarrior 3's id is the launcher app's too);
    // LaunchServices lists every copy it has seen in no useful order, so one in an Applications folder first.
    if (p && !p->bundle.empty() && l.apps_by_id) {
      std::error_code ec;
      std::vector<std::string> ours;
      for (const std::string& app : l.apps_by_id(std::string(p->bundle)))
        if (fs::is_regular_file(fs::u8path(app) / "Contents" / "MacOS" / fs::u8path(program), ec)) ours.push_back(app);
      auto under = [](const std::string& path, const std::string& dir) {
        return !dir.empty() && path.size() > dir.size() && path.compare(0, dir.size(), dir) == 0 &&
               (path[dir.size()] == '/' || path[dir.size()] == '\\');  // '\\' in the tests' stand-ins on Windows
      };
      for (const std::string& app : ours)
        if (under(app, l.applications) || (!l.home.empty() && under(app, join(l.home, "Applications")))) return {app, "its bundle id"};
      if (!ours.empty()) return {ours.front(), "its bundle id"};
    }
    if (!l.applications.empty() && at(join(join(l.applications, rekit::kFamilyOrg), name), "the family folder", &s)) return s;
    if (!l.family_root.empty() && at(join(l.family_root, name), "the recorded family folder's game folder", &s)) return s;
    if (at(l.applications, "Applications", &s)) return s;
  } else {
    if (!l.family_root.empty() && at(join(l.family_root, name), "the family folder's game folder", &s)) return s;
    if (at(l.family_root, "the family folder", &s)) return s;
    if (at(l.home, "home", &s)) return s;
  }
  return {"", "none of its places exists: the picker's own"};
}

namespace {
std::string env(const char* n) {
  const char* v = std::getenv(n);
  return v ? v : "";
}
std::string recorded_root() {
  rekit::FamilyRoot r;
  return rekit::read_family_root(&r) ? r.root : std::string();
}
}  // namespace

Looks looks() {
  Looks l;
  l.home = env("HOME");
#if defined(_WIN32)
  l.os = Os::kWindows;
  l.setup_location = [](const std::string& key) -> std::string {
    if (rekit::portable().on) return {};  // a portable launcher reads no registry (rekit/portable.h)
    const std::string at = "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\" + key;
    for (HKEY hive : {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE})
      for (DWORD view : {static_cast<DWORD>(KEY_WOW64_64KEY), static_cast<DWORD>(KEY_WOW64_32KEY)}) {
        wchar_t buf[2048];
        DWORD size = sizeof buf;
        if (RegGetValueW(hive, fs::u8path(at).wstring().c_str(), L"InstallLocation", RRF_RT_REG_SZ | view, nullptr, buf, &size) ==
            ERROR_SUCCESS)
          return fs::path(buf).u8string();
      }
    return {};
  };
  if (const std::string local = env("LOCALAPPDATA"); !local.empty()) l.user_programs = join(local, "Programs");
  l.program_files = env("ProgramFiles");
  l.home = env("USERPROFILE");
  l.family_root = recorded_root();
#elif defined(__APPLE__)
  l.os = Os::kMac;
  l.apps_by_id = [](const std::string& id) {
    std::vector<std::string> out;
    CFStringRef s = CFStringCreateWithCString(nullptr, id.c_str(), kCFStringEncodingUTF8);
    if (!s) return out;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    CFArrayRef urls = LSCopyApplicationURLsForBundleIdentifier(s, nullptr);
#pragma clang diagnostic pop
    CFRelease(s);
    if (!urls) return out;
    // Not one gone, in the Trash or on a read-only volume (a mounted disk image): LaunchServices keeps them all.
    for (CFIndex i = 0; i < CFArrayGetCount(urls); ++i) {
      char buf[4096];
      struct statfs fsb;
      if (CFURLGetFileSystemRepresentation(static_cast<CFURLRef>(CFArrayGetValueAtIndex(urls, i)), true,
                                           reinterpret_cast<UInt8*>(buf), sizeof buf) &&
          std::string_view(buf).find("/.Trash/") == std::string_view::npos && statfs(buf, &fsb) == 0 && !(fsb.f_flags & MNT_RDONLY))
        out.push_back(buf);
    }
    CFRelease(urls);
    return out;
  };
  // Not default_family_root: it tries writing to /Applications/BattleTech. The kit's /Applications: a test build's
  // stand-in, never one a shipped program takes from the environment (rekit/test_build.h).
  l.applications = rekit::applications_folder();
  l.family_root = recorded_root();
#else
  l.os = Os::kLinux;
  l.family_root = recorded_root();
  if (l.family_root.empty()) l.family_root = rekit::default_family_root(false);
#endif
  return l;
}

}  // namespace sdlfe::pick_start
