// Mac test builds only, with MGSHD_GAME_LOG=1: the program's own debug messages. The function that
// printed them is empty in the released game, and other empty functions were merged with it, so only
// calls whose first argument is a text are logged.
#include "mgspw_pch.h"

#include <rex/logging/log_category.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

const char* Text(u8* base, u32 address, int shortest = 4) {
  if (address < 0x1000 || (shortest == 4 && (address < 0x82000000 || address >= 0x84000000))) {
    return nullptr;
  }
  const char* text = reinterpret_cast<const char*>(base + address);
  for (int i = 0; i < 300; ++i) {
    const auto c = static_cast<unsigned char>(text[i]);
    if (c == 0) {
      return i >= shortest ? text : nullptr;
    }
    if ((c < 32 && c != '\n' && c != '\t') || c > 126) {
      return nullptr;
    }
  }
  return nullptr;
}

}  // namespace

REX_EXTERN(__imp__sub_82DCB0E0);
REX_HOOK_RAW(sub_82DCB0E0) {
  static const bool enabled = std::getenv("MGSHD_GAME_LOG") != nullptr;
  if (!enabled) {
    return;
  }
  if (const char* text = Text(base, ctx.r3.u32)) {
    // The second value is only a text where the message says so.
    const char* second = std::strstr(text, "%s") ? Text(base, ctx.r4.u32, 2) : nullptr;
    char number[16];
    std::snprintf(number, sizeof(number), "%X", ctx.r4.u32);
    REXLOG_INFO("Game says: {} | {} {:X} {:X}", text, second ? second : number,
                ctx.r5.u32, ctx.r6.u32);
  }
}
