// Metal Gear Solid: Peace Walker, disc 2 default.xex 0.0.0.9 (title 4B4E083C, media 64B881AA), as pinned in
// disc-manifest.json. Hooks into the translated code. Built into libmgspw.
#include "mgspw_pch.h"

#include "common_fixes.h"
#include "title_switch.h"

MGSHD_GPU_WAIT(sub_82F53B10)
MGSHD_SOUND_REQUESTS(sub_82FAAE08, sub_82FAAF10)
MGSHD_THREAD_NAMES(sub_82E45AA8, sub_82E45378)

const rex::ppc::PPCImage* mgspw_image(title_switch::State* state) {
  title_switch::Connect(*state);
  g_threads.Clear();
  return &kPPCImageConfig;
}

// A black screen at the start. The loading thread has a gate: a word that closes it (+0) and a count of
// threads waiting there (+8). sub_82558E78 closes the gate: it waits until nobody is waiting, closes it,
// and waits until the thread has arrived. The program starts the thread with the gate already closed and
// then calls this function. On the console the new thread had not got to the gate by then; here it often
// has, so the count never goes back to 0 and the main thread waits for ever. With the gate already
// closed, only the last step is left to do.
REX_EXTERN(__imp__sub_82558E78);
REX_HOOK_RAW(sub_82558E78) {
  const u32 gate = ctx.r3.u32;
  if (REX_LOAD_U32(gate) != 1) {
    __imp__sub_82558E78(ctx, base);
    return;
  }
  const timespec pause = {0, 100000};
  while (static_cast<int32_t>(REX_LOAD_U32(gate + 8)) < 1) {
    nanosleep(&pause, nullptr);
  }
  std::atomic_thread_fence(std::memory_order_acquire);
}

// The file manager did not start, and the first request to it read address 0x20. Before it starts, the
// program calls two functions of xam.xex that only newer dashboards have (ordinals 2491 and 2496); the
// wrappers answer 0 when they are not there. The runtime has empty functions for both, which leave the
// argument in place, and the program took that for an error. They now answer as on a console without them.
REX_HOOK_RAW(sub_82F3D250) { ctx.r3.u64 = 0; }
REX_HOOK_RAW(sub_82F3D2D8) { ctx.r3.u64 = 0; }
