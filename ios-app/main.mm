#import "background_shaders.h"
#import <Foundation/Foundation.h>

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <string>
#include <vector>

#include <rex/app/title_app.h>
#include <rex/apu/audio_system.h>
#include <rex/logging/log_category.h>
#include <rex/ui/ui_system.h>

#include "mgshd_init.h"
#include "collection.h"
#include "cpu_report.h"
#include "renderer_options.h"
#include "shader_store_seed.h"
#include "game_overlay.h"
#include "game_settings.h"
#include "titles.h"

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_main.h>

namespace {

// What installing the shipped shader store did, logged once logging is up.
std::vector<std::string> g_shader_store_seeding;

title_switch::State g_switch;
std::string g_first_disc, g_second_disc;
std::string g_running;

bool Exists(const std::string& path) {
  return [NSFileManager.defaultManager fileExistsAtPath:@(path.c_str())];
}

class MgshdApp final : public rex::app::TitleApp {
 public:
  explicit MgshdApp(const rex::ppc::PPCImage& image) : TitleApp("mgshd", image) {}

 protected:
  rex::Result<void> OnTitleLaunch(rex::kernel::TitleRuntime& title) override {
    mgshd::ResetGameFixes();
    for (const std::string& line : g_shader_store_seeding) {
      REXLOG_INFO("Shader store: {}", line);
    }
    g_shader_store_seeding.clear();
    return TitleApp::OnTitleLaunch(title);
  }

  // Another program of the collection was asked for, or the game ended itself. The runtime's own
  // "Title exited" prompt would stay out of reach.
  void OnTitleExit(rex::kernel::TitleExitReason) override { RequestShutdown(); }
};

// The direct Metal driver when the app bundles it, otherwise Vulkan on MoltenVK. Setting
// MGSHD_GPU=vulkan in the environment selects Vulkan either way.
void AppendGraphicsDriver(std::vector<std::string>& settings) {
  NSString* metal = [NSBundle.mainBundle.privateFrameworksPath
      stringByAppendingPathComponent:@"librexgpu-xenos-metal.dylib"];
  const char* choice = std::getenv("MGSHD_GPU");
  const bool vulkan = choice && std::string(choice) == "vulkan";
  if (!vulkan && [NSFileManager.defaultManager fileExistsAtPath:metal]) {
    settings.emplace_back("--gpu.driver=metal");
    return;
  }
  for (const char* setting : {
           "--gpu.driver=vulkan",
           "--gpu.vulkan.async_skip_incomplete_frames=false",
           "--gpu.anisotropic_override=-1",
       }) {
    settings.emplace_back(setting);
  }
}

// Runs one program of the collection until it ends or asks for another one.
int RunTitle(const std::string& program, std::vector<std::string> settings) {
  mgshd::AppendProgram(settings, program, g_first_disc, g_second_disc);
  g_running = program;
  g_switch.Starting(program);
  MgshdApp game(mgshd::ProgramImage(program, g_switch));
  if (game.Init(rex::CLIArgList::Parse(settings))) {
    GameOverlay* overlay = nil;
    if (const auto window = game.GetUI().GetNativeWindow();
        window && window->type == rex::NativeWindow::Type::kUIKit) {
      UIWindow* uiWindow = (__bridge UIWindow*)window->window;
      overlay = [[GameOverlay alloc] initWithGraphics:game.GetGraphics()];
      overlay.frame = uiWindow.bounds;
      [uiWindow addSubview:overlay];
    }
    if (game.LaunchTitle()) {
      auto audioReport = std::chrono::steady_clock::now();
      uint64_t audioUnderruns = 0;
      CpuReport cpuReport;
      bool leaving = false;
      while (game.RunFrame()) {
        if (!leaving && g_switch.Requested()) {
          leaving = true;
          game.RequestShutdown();
        }
        @autoreleasepool {
          [overlay refresh];
        }
        if (const std::string line = cpuReport.Update(); !line.empty()) {
          REXLOG_INFO("{}", line);
        }
        // Every 5 s, log mix periods in which a game audio stream had nothing queued.
        if (const auto now = std::chrono::steady_clock::now();
            now - audioReport >= std::chrono::seconds(5)) {
          const rex::apu::AudioStats stats = game.GetAudio().GetStats();
          if (stats.underruns != audioUnderruns) {
            REXLOG_INFO("Audio: {} empty stream periods in the last 5 s; {} streams, {} frames "
                        "queued, latency {} us",
                        stats.underruns - audioUnderruns, stats.open_streams,
                        stats.queued_frames, stats.latency_us);
            audioUnderruns = stats.underruns;
          }
          audioReport = now;
        }
      }
    }
    [overlay disconnect];
  }
  return game.Shutdown();
}

}  // namespace

std::vector<collection::Choice> collection::Choices() {
  std::vector<Choice> choices;
  if (g_running != title_switch::kMenu && Exists(g_first_disc)) {
    choices.push_back({"MGS 2 & 3 Menu", title_switch::kMenu});
  }
  if (g_running != title_switch::kPeaceWalker && Exists(g_second_disc)) {
    choices.push_back({"Peace Walker", title_switch::kPeaceWalker});
  }
  return choices;
}

void collection::Start(const char* program) {
  g_switch.Request(program);
}

int main(int argc, char** argv) {
  @autoreleasepool {
    NSURL* documents = [[NSFileManager defaultManager] URLsForDirectory:NSDocumentDirectory
                                                            inDomains:NSUserDomainMask].firstObject;
    const char* path = documents.fileSystemRepresentation;
    if (!path) {
      NSLog(@"Metal Gear Solid HD Collection could not find the app's Documents directory.");
      return 1;
    }

    const std::string root(path);
    std::vector<std::string> settings{
        "--app.root=" + root,
        "--ui.sdl.high_pixel_density=false",
        "--apu.driver=remoteio",
        "--hid.shared_pads=true",
        // Xbox system dialogs (keyboard, message boxes) answer with their default instead of
        // showing the runtime's window, which touch and gamepad input do not reach.
        "--kernel.headless=true",
    };
    AppendGraphicsDriver(settings);
    AppendGraphicsPreferences(settings);
    for (int i = 1; i < argc; ++i) {
      settings.emplace_back(argv[i]);
    }
    {
      const auto start = std::chrono::steady_clock::now();
      g_shader_store_seeding = shader_store::SeedFromBundle();
      g_shader_store_seeding.push_back(std::format(
          "seeding took {} ms", std::chrono::duration_cast<std::chrono::milliseconds>(
                                    std::chrono::steady_clock::now() - start)
                                    .count()));
    }
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    mgshd::ConfigureShaders(background_shaders::Enabled(mgshd::kBackgroundByDefault));
    title_switch::Connect(g_switch);
    g_switch.TakeRequest();
    g_switch.SetLaunchData(nullptr, 0);
    g_first_disc = root + "/Metal Gear Solid HD Collection.iso";
    g_second_disc = root + "/Metal Gear Solid HD Collection Disc 2.iso";
    g_switch.SetPeaceWalker(Exists(g_second_disc));
    // With the second disc alone, Peace Walker is the whole collection.
    const char* usual = !Exists(g_first_disc) && Exists(g_second_disc) ? title_switch::kPeaceWalker
                                                                        : title_switch::kMenu;
    // MGSHD_ENTRY=mgs2.xex, mgs3.xex or mgs_pw.xex starts with that game, for testing.
    const char* first = std::getenv("MGSHD_ENTRY");
    std::string program = first ? first : usual;
    for (;;) {
      @autoreleasepool {
        const int code = RunTitle(program, settings);
        program = g_switch.TakeRequest();
        if (program.empty()) {
          return code;
        }
      }
    }
  }
}
