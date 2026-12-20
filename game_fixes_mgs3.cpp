// Metal Gear Solid 3: Snake Eater, disc 1 mgs3.xex, as pinned in
// disc-manifest.json. Hooks into the translated code. Built into libmgs3.
#include "mgs3_pch.h"

#include "common_fixes.h"
#include "title_switch.h"

MGSHD_GPU_WAIT(sub_821A66B0)
MGSHD_SOUND_REQUESTS(sub_82CD6B10, sub_82CD6C18)
MGSHD_THREAD_NAMES(sub_821C5BA0, sub_82B595F8)

const rex::ppc::PPCImage* mgs3_image(title_switch::State* state) {
  title_switch::Connect(*state);
  g_threads.Clear();
  return &kPPCImageConfig;
}
