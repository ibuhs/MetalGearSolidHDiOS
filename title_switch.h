// Running the collection's four programs in one app.
//
// Disc 1 has default.xex (the menu that chooses a game), mgs2.xex and mgs3.xex; disc 2's default.xex
// is Peace Walker, under a title ID of its own. The programs of disc 1 go from one to the other with
// XamLoaderLaunchTitle, which ends the running title and starts the named one, after leaving a
// command line for it with XamLoaderSetLaunchData (controller, sign-in state, language). ReXGlue
// 0.13.1 ends the title and starts nothing.
//
// title_switch.cpp supplies those system calls instead and is built into every translated program:
// it keeps the request in a State the host owns. The host then takes the app down the normal way
// and starts it again with the other program and the same State.

#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include <rex/ppc/image.h>

namespace title_switch {

// The programs, by the names the menu starts them with.
inline constexpr const char* kMenu = "default.xex";
inline constexpr const char* kSonsOfLiberty = "mgs2.xex";
inline constexpr const char* kSnakeEater = "mgs3.xex";
inline constexpr const char* kPeaceWalker = "mgs_pw.xex";  // disc 2's default.xex

class State {
 public:
  // The program that is about to run.
  void Starting(std::string name);
  // The title asked for `path`, such as "MGS2.xex", or for the dashboard (an empty path). The
  // dashboard stands for the collection's menu, unless the menu itself asked.
  void Request(std::string path);
  // The program to run next, or an empty string when the title did not ask for one.
  std::string TakeRequest();
  bool Requested();

  // Whether disc 2 is there, so the menu can offer Peace Walker.
  void SetPeaceWalker(bool available);
  bool PeaceWalker();

  void SetLaunchData(const uint8_t* data, size_t size);
  std::vector<uint8_t> LaunchData();

 private:
  std::mutex mutex_;
  std::string running_;
  std::string requested_;
  std::vector<uint8_t> launch_data_;
  bool peace_walker_ = false;
};

// Gives this program's copy of the system calls the host's State. Before the program first runs.
void Connect(State& state);
State& Connected();

}  // namespace title_switch

// The three games are libraries of their own (libmgs2, libmgs3, libmgspw): all four programs load at
// the same address and define functions of the same names, so nothing else of them is exported.
// Each call also forgets what the game's fixes kept from an earlier start.
extern "C" {
__attribute__((visibility("default"))) const rex::ppc::PPCImage* mgs2_image(title_switch::State*);
__attribute__((visibility("default"))) const rex::ppc::PPCImage* mgs3_image(title_switch::State*);
__attribute__((visibility("default"))) const rex::ppc::PPCImage* mgspw_image(title_switch::State*);
}
