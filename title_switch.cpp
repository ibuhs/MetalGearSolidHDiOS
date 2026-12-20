// The system calls behind title_switch.h. Built into the app and into each game's library.

#include "title_switch.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cstring>
#include <utility>

#include <rex/logging/log_category.h>
#include <rex/ppc/hook.h>
#include <rex/ppc/recompiled_code.h>

namespace title_switch {

namespace {
State* host_state = nullptr;
}

void Connect(State& state) {
  host_state = &state;
}

State& Connected() {
  return *host_state;
}

void State::SetPeaceWalker(bool available) {
  const std::lock_guard lock(mutex_);
  peace_walker_ = available;
}

bool State::PeaceWalker() {
  const std::lock_guard lock(mutex_);
  return peace_walker_;
}

void State::Starting(std::string name) {
  const std::lock_guard lock(mutex_);
  running_ = std::move(name);
}

void State::Request(std::string path) {
  // The name alone: the programs are in the disc's root folder.
  if (const size_t folder = path.find_last_of("\\/:"); folder != std::string::npos) {
    path.erase(0, folder + 1);
  }
  std::transform(path.begin(), path.end(), path.begin(),
                 [](unsigned char letter) { return std::tolower(letter); });
  const std::lock_guard lock(mutex_);
  if (path.empty() && running_ != kMenu) {
    path = kMenu;
  }
  requested_ = std::move(path);
}

std::string State::TakeRequest() {
  const std::lock_guard lock(mutex_);
  return std::exchange(requested_, {});
}

bool State::Requested() {
  const std::lock_guard lock(mutex_);
  return !requested_.empty();
}

void State::SetLaunchData(const uint8_t* data, size_t size) {
  const std::lock_guard lock(mutex_);
  launch_data_.assign(data, data + size);
}

std::vector<uint8_t> State::LaunchData() {
  const std::lock_guard lock(mutex_);
  return launch_data_;
}

}  // namespace title_switch

REX_HOOK_RAW(__imp__XamLoaderSetLaunchData) {  // (data, size)
  title_switch::host_state->SetLaunchData(base + ctx.r3.u32, ctx.r3.u32 ? ctx.r4.u32 : 0);
  ctx.r3.u64 = 0;
}

REX_HOOK_RAW(__imp__XamLoaderGetLaunchDataSize) {  // (size *)
  const size_t size = title_switch::host_state->LaunchData().size();
  if (size == 0) {
    ctx.r3.u64 = 1168;  // ERROR_NOT_FOUND
    return;
  }
  const uint32_t stored = std::byteswap(static_cast<uint32_t>(size));
  std::memcpy(base + ctx.r3.u32, &stored, sizeof(stored));
  ctx.r3.u64 = 0;
}

REX_HOOK_RAW(__imp__XamLoaderGetLaunchData) {  // (buffer, size)
  const std::vector<uint8_t> data = title_switch::host_state->LaunchData();
  if (data.empty()) {
    ctx.r3.u64 = 1168;  // ERROR_NOT_FOUND
    return;
  }
  std::memcpy(base + ctx.r3.u32, data.data(), std::min<size_t>(data.size(), ctx.r4.u32));
  ctx.r3.u64 = 0;
}

REX_EXTERN(__imp__XamLoaderTerminateTitle);
REX_HOOK_RAW(__imp__XamLoaderLaunchTitle) {  // (path, flags)
  const std::string path(ctx.r3.u32 ? reinterpret_cast<const char*>(base + ctx.r3.u32) : "");
  REXLOG_INFO("Title switch: the game starts '{}', flags {:08X}", path, ctx.r4.u32);
  title_switch::host_state->Request(path);
  __imp__XamLoaderTerminateTitle(ctx, base);  // does not return
}
