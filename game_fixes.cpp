// The collection's menu, disc 1 default.xex 0.0.0.4 (title 4B4E0840, media 34C740C3), as pinned in
// disc-manifest.json. Hooks into the translated code.
#include "mgshd_pch.h"

#include "common_fixes.h"
#include "renderer_options.h"
#include "title_switch.h"

MGSHD_GPU_WAIT(sub_820CAF20)
MGSHD_SOUND_REQUESTS(sub_82108090, sub_82108198)
MGSHD_THREAD_NAMES(sub_820E7270, sub_82254D98)

// The menu has pages for all three games, but the Xbox 360 discs split the collection: a byte that
// nothing in the program sets leaves Peace Walker's pages (14 to 17) out of the row and its pictures
// unloaded. With disc 2 there it is set as the menu is constructed, before it links its pages, and choosing Peace
// Walker starts MGS_PW.xex, which title_switch.h knows as disc 2's program.
REX_EXTERN(__imp__sub_820B7A50);
REX_HOOK_RAW(sub_820B7A50) {
  constexpr u32 kShowPeaceWalker = 0x8324AAFF;
  if (title_switch::Connected().PeaceWalker()) {
    REX_STORE_U8(kShowPeaceWalker, 1);
  }
  __imp__sub_820B7A50(ctx, base);
}

// Thread numbers begin again each time a program of the collection starts.
void mgshd::ResetGameFixes() {
  g_threads.Clear();
}
