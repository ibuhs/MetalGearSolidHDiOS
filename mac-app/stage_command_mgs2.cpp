#include "mgs2_pch.h"

#include "stage_command.h"

MGSHD_LEVEL_LOG(sub_82838B40)

REX_EXTERN(sub_82828480);  // (status, name): the level to load next

// Runs once a frame and carries out a level change that has been asked for.
REX_EXTERN(__imp__sub_8281B258);
REX_HOOK_RAW(sub_8281B258) {
  stage_command::Run(ctx, base, [&](u32 name) {
    ctx.r3.u64 = REX_LOAD_U32(REX_LOAD_U32(0x82F63410) + 188);
    ctx.r4.u64 = name;
    sub_82828480(ctx, base);
    REX_STORE_U32(0x83BA7664, 1);
  });
  __imp__sub_8281B258(ctx, base);
}
