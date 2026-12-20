#include "mgs3_pch.h"

#include "stage_command.h"

MGSHD_LEVEL_LOG(sub_822768E0)

REX_EXTERN(sub_82253750);  // (status, name): the level to load next

// Runs once a frame and carries out a level change that has been asked for.
REX_EXTERN(__imp__sub_82253430);
REX_HOOK_RAW(sub_82253430) {
  stage_command::Run(ctx, base, [&](u32 name) {
    ctx.r3.u64 = REX_LOAD_U32(REX_LOAD_U32(0x8326B72C) + 16);
    ctx.r4.u64 = name;
    sub_82253750(ctx, base);
    REX_STORE_U32(0x846096C0, REX_LOAD_U32(0x846096C0) | 1);
  });
  __imp__sub_82253430(ctx, base);
}
