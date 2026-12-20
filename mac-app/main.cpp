// Windowed macOS host for the same translated code, for testing without a phone.

#include <objc/message.h>
#include <objc/runtime.h>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include <rex/app/title_app.h>

#include "generated/default/mgshd_init.h"
#include "renderer_options.h"
#include "titles.h"

void StartInputScript();  // input_script.cpp

// macOS slows the timers of an app whose window is covered (App Nap): the game's sound mixer, which
// sleeps 1 ms between looks at the play position, then woke every 11 ms and fell behind. Tests run
// with the window behind others, so this asks for NSActivityUserInitiated | LatencyCritical.
static void PreventAppNap() {
  const auto cls = [](const char* name) { return reinterpret_cast<id>(objc_getClass(name)); };
  const id info = reinterpret_cast<id (*)(id, SEL)>(objc_msgSend)(
      cls("NSProcessInfo"), sel_registerName("processInfo"));
  const id reason = reinterpret_cast<id (*)(id, SEL, const char*)>(objc_msgSend)(
      cls("NSString"), sel_registerName("stringWithUTF8String:"), "game running");
  const id activity = reinterpret_cast<id (*)(id, SEL, uint64_t, id)>(objc_msgSend)(
      info, sel_registerName("beginActivityWithOptions:reason:"), 0xFF00FFFFFFULL, reason);
  reinterpret_cast<id (*)(id, SEL)>(objc_msgSend)(activity, sel_registerName("retain"));
}

namespace {

title_switch::State g_switch;

class MgshdApp : public rex::app::TitleApp {
 public:
  explicit MgshdApp(const rex::ppc::PPCImage& image) : TitleApp("mgshd", image) {}

 protected:
  rex::Result<void> OnTitleLaunch(rex::kernel::TitleRuntime& title) override {
    mgshd::ResetGameFixes();
    StartInputScript();
    return TitleApp::OnTitleLaunch(title);
  }

  // Another program of the collection was asked for, or the game ended itself. The runtime's own
  // "Title exited" prompt would leave a still picture that the gamepad cannot reach.
  void OnTitleExit(rex::kernel::TitleExitReason) override { RequestShutdown(); }
};

std::string Environment(const char* name, const char* otherwise) {
  const char* value = std::getenv(name);
  return value && *value ? value : otherwise;
}

}  // namespace

// MGSHD_DISC1 and MGSHD_DISC2 name the two disc images; MGSHD_ENTRY=mgs2.xex, mgs3.xex or mgs_pw.xex
// starts with that game instead of the collection's menu. MGSHD_BACKGROUND_SHADERS=1 or 0 stands for
// the switch in the iOS app's settings.
int main(int argc, char** argv) {
  PreventAppNap();
  const std::string background = Environment("MGSHD_BACKGROUND_SHADERS", "");
  mgshd::ConfigureShaders(background.empty() ? mgshd::kBackgroundByDefault : background == "1");
  title_switch::Connect(g_switch);
  g_switch.SetPeaceWalker(std::filesystem::exists(Environment("MGSHD_DISC2", "")));
  std::string program = Environment("MGSHD_ENTRY", title_switch::kMenu);
  for (;;) {
    std::vector<std::string> settings(argv + 1, argv + argc);
    mgshd::AppendProgram(settings, program, Environment("MGSHD_DISC1", ""),
                         Environment("MGSHD_DISC2", ""));
    g_switch.Starting(program);
    MgshdApp game(mgshd::ProgramImage(program, g_switch));
    if (game.Init(rex::CLIArgList::Parse(settings)) && game.LaunchTitle()) {
      game.Run();
    }
    const int code = game.Shutdown();
    program = g_switch.TakeRequest();
    if (program.empty()) {
      return code;
    }
  }
}
