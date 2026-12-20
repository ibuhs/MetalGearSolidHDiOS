// Metal Gear Solid 2: Sons of Liberty, disc 1 mgs2.xex, as pinned in
// disc-manifest.json. Hooks into the translated code. Built into libmgs2.
#include "mgs2_pch.h"

#include "common_fixes.h"
#include "title_switch.h"

MGSHD_GPU_WAIT(sub_8214A488)
MGSHD_SOUND_REQUESTS(sub_82AEF3C8, sub_82AEF4D0)
MGSHD_THREAD_NAMES(sub_82169970, sub_82975FE0)

const rex::ppc::PPCImage* mgs2_image(title_switch::State* state) {
  title_switch::Connect(*state);
  g_threads.Clear();
  return &kPPCImageConfig;
}

// A music track without data. The sound player (sub_8240F2C8) reads the next command of a track through
// a pointer at 0x83D3D2C8 and answers 1 when the track has ended. Once, as a test opened one level after
// another, the pointer was 0 and the read ended the game. Such a track now counts as ended; the log line
// shows whether this ever happens in play.
REX_EXTERN(__imp__sub_8240F2C8);
REX_HOOK_RAW(sub_8240F2C8) {
  if (REX_LOAD_U32(0x83D3D2C8) == 0) {
    static bool logged = false;
    if (!logged) {
      logged = true;
      REXLOG_WARN("A music track without data was ended");
    }
    ctx.r3.u64 = 1;
    return;
  }
  __imp__sub_8240F2C8(ctx, base);
}
