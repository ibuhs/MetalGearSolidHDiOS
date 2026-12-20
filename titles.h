// Which translated program and which disc belong to a name of title_switch.h. For both hosts; include
// after the menu's generated header.
#pragma once

#include <string>
#include <vector>

#include "title_switch.h"

namespace mgshd {

inline const rex::ppc::PPCImage& ProgramImage(const std::string& name, title_switch::State& state) {
  if (name == title_switch::kSonsOfLiberty) return *mgs2_image(&state);
  if (name == title_switch::kSnakeEater) return *mgs3_image(&state);
  if (name == title_switch::kPeaceWalker) return *mgspw_image(&state);
  return kPPCImageConfig;
}

// The settings that start `name`: its disc and the program's file there.
inline void AppendProgram(std::vector<std::string>& settings, const std::string& name,
                          const std::string& first_disc, const std::string& second_disc) {
  const bool second = name == title_switch::kPeaceWalker;
  settings.push_back("--title.game_root=" + (second ? second_disc : first_disc));
  settings.push_back("--title.entry=" + (second ? std::string("default.xex") : name));
}

}  // namespace mgshd
