#include "mgspw_pch.h"

#include "stage_command.h"

MGSHD_LEVEL_LOG(sub_825EF9D8)

REX_EXTERN(sub_825F1048);  // (status, name): the level to load next

// Runs once a frame and carries out a level change that has been asked for.
REX_EXTERN(__imp__sub_825ADDC0);
REX_HOOK_RAW(sub_825ADDC0) {
  stage_command::Run(ctx, base, [&](u32 name) {
    // As the game's own request does: a place of the story ("w…") is marked as one.
    if (REX_LOAD_U8(name) == 'w') {
      REX_STORE_U8(0x834B28B0, 1);
      REX_STORE_U8(0x834B28B1, 1);
    }
    ctx.r3.u64 = REX_LOAD_U32(REX_LOAD_U32(0x83274C14) + 20);
    ctx.r4.u64 = name;
    sub_825F1048(ctx, base);
    REX_STORE_U32(0x833F5760, REX_LOAD_U32(0x833F5760) | 1);
  });
  __imp__sub_825ADDC0(ctx, base);
}
