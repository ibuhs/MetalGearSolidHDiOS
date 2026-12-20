// Mac test builds only. Once a frame the game looks for the file that MGSHD_STAGE names, carries out
// its lines and deletes it:
//
//   level NAME             ask for a level as the game's own scripts do
//   poke ADDR VALUE [1|2]  write a word, or that many bytes (hexadecimal)
//   dump ADDR SIZE FILE    write a piece of the game's memory to a file
//
// Every level the game loads is logged.
#pragma once

#include <rex/logging/log_category.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>

namespace stage_command {

// Calls `level` with the guest address of each name asked for.
template <typename Level>
void Run(PPCContext& ctx, u8* base, Level level) {
  static const char* path = std::getenv("MGSHD_STAGE");
  std::FILE* file = path ? std::fopen(path, "r") : nullptr;
  if (!file) {
    return;
  }
  char line[512];
  std::string text;
  while (std::fgets(line, sizeof(line), file)) {
    text += line;
  }
  std::fclose(file);
  std::remove(path);

  const PPCContext saved = ctx;
  ctx.r1.u32 -= 256;
  const u32 scratch = ctx.r1.u32 + 128;
  std::istringstream lines(text);
  for (std::string one; std::getline(lines, one);) {
    std::istringstream words(one);
    std::string verb, name;
    u32 address = 0, value = 0, size = 4;
    words >> verb;
    if (verb == "level" && words >> name && name.size() < 16) {
      std::memcpy(base + scratch, name.c_str(), name.size() + 1);
      level(scratch);
    } else if (verb == "poke" && words >> std::hex >> address >> value) {
      words >> size;
      if (size == 1) {
        REX_STORE_U8(address, value);
      } else if (size == 2) {
        REX_STORE_U16(address, value);
      } else {
        REX_STORE_U32(address, value);
      }
    } else if (verb == "dump" && words >> std::hex >> address >> size >> name) {
      if (std::FILE* out = std::fopen(name.c_str(), "wb")) {
        std::fwrite(base + address, 1, size, out);
        std::fclose(out);
      }
    }
    REXLOG_INFO("Command: {}", one);
  }
  ctx = saved;
}

}  // namespace stage_command

#define MGSHD_LEVEL_LOG(loader)                                                            \
  REX_EXTERN(__imp__##loader);                                                             \
  REX_HOOK_RAW(loader) {                                                                   \
    REXLOG_INFO("Level: {}", reinterpret_cast<const char*>(base + ctx.r3.u32));            \
    __imp__##loader(ctx, base);                                                            \
  }
