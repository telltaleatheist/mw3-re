// The BattleTech family's games as the launcher's code knows them (the kit's frontend/sdl/family_games.h, BT-94).
#include "frontend/sdl/family_games.h"

namespace sdlfe::family {

// By place: the catalog's first six games. MechWarrior 3's, Pirate's Moon's and the MW1 Remake's places are the
// older path's (BT-130).
const std::vector<KnownGame>& known_games() {
  static const std::vector<KnownGame> g = {
      {"mw3", "mech3", "GAME_BIN", "mw3"},
      {"pm", "mech3-pm", "PM_BIN", "mw3pm"},
      {"mw1", "mech1-remake", "MW1_BIN", "mw1"},     // MechWarrior 1 Remake
      {"mw1r", "mech1", "MW1R_BIN", "mw1r"},         // MW1 Rebuild (MW1's ORIGINAL tab)
      {"chi", "inception", "CHI_BIN", "chi"},        // Inception Rebuild (INCEPTION's ORIGINAL tab)
      {"chirm", "", "CHIRM_BIN", "chirm"},           // Inception Remake (its REMAKE tab)
  };
  return g;
}

// MechWarrior 3's alone Setup, then the one it shared with the launcher until 2026-11-28.
const std::vector<GamePlace>& game_places() {
  static const std::vector<GamePlace> p = {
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

}  // namespace sdlfe::family
