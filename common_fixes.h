// Fixes every program of the collection needs, for the Direct3D and XAPI libraries they all contain.
// Each program's own file names its addresses (MGSHD_GPU_WAIT, MGSHD_THREAD_NAMES) and includes its
// generated header first.
#pragma once

#include <rex/logging/log_category.h>

#include <sched.h>
#include <time.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>

// The XDK Direct3D library waits for the GPU (ring buffer space, fences, the swap) in loops that
// call one check until the GPU has caught up. The check looks for a GPU hang and returns 1 to keep
// waiting, and pauses with db16cyc instructions, which translate to nothing, so a waiting thread
// would spin a host core. A check that says "keep waiting" yields during the first millisecond of a
// wait, so short waits end as soon as the GPU catches up, and sleeps 0.1 ms at a time after that. A
// check that comes more than 2 ms after the previous one starts a new wait.
namespace common_fixes {

using Clock = std::chrono::steady_clock;

inline void PauseGpuWait() {
  static thread_local Clock::time_point started;
  static thread_local Clock::time_point last;
  const Clock::time_point now = Clock::now();
  if (now - last > std::chrono::milliseconds(2)) {
    started = now;
  }
  last = now;
  if (now - started < std::chrono::milliseconds(1)) {
    sched_yield();
  } else {
    const timespec pause = {0, 100000};
    nanosleep(&pause, nullptr);
  }
}

// Threads that have reached their XAPI entry.
struct StartedThreads {
  std::mutex lock;
  std::unordered_set<u32> ids;
  void Add(u32 id) {
    std::lock_guard guard(lock);
    ids.insert(id);
  }
  bool Has(u32 id) {
    std::lock_guard guard(lock);
    return ids.contains(id);
  }
  void Clear() {
    std::lock_guard guard(lock);
    ids.clear();
  }
};

// XAudio2's requests for sound, one set for each program.
//
// Pacing. The games' sound library looks at the play position of a short ring every millisecond or
// so. The position moves one block per request, which the console makes every 5.33 ms. A host device
// that takes 1024 samples at a time makes four requests at once: the position goes once around the
// ring between two looks, and a line of speech never ends. Requests are therefore spaced 5 ms apart,
// at most one of them early, which is still faster than the host takes them. MGSHD_AUDIO_PACING=0 in
// the environment turns it off, for comparison.
//
// Ending a client. The library expects that no request is under way once its client is unregistered,
// and clears the client's "stop" event with a plain store, which the runtime's host event does not
// follow. A new client at the same address would find "stop" still set and never play.
struct SoundRequests {
  std::mutex lock;
  std::unordered_map<u32, Clock::time_point> due_by_client;
  std::atomic<int> running{0};

  void Pace(u32 client) {
    static const bool enabled = [] {
      const char* given = std::getenv("MGSHD_AUDIO_PACING");
      return !given || *given != '0';
    }();
    if (!enabled) {
      return;
    }
    constexpr auto kSpacing = std::chrono::microseconds(5000);
    Clock::time_point due;
    const auto now = Clock::now();
    {
      std::lock_guard guard(lock);
      Clock::time_point& next = due_by_client[client];
      next = std::max(next + kSpacing, now - kSpacing);
      due = next;
    }
    if (due > now) {
      std::this_thread::sleep_until(due);
    }
  }

  void WaitUntilDone() {
    const timespec pause = {0, 100000};
    for (int i = 0; running != 0 && i < 10000; ++i) {
      nanosleep(&pause, nullptr);
    }
  }
};

}  // namespace common_fixes

REX_EXTERN(__imp__KeResetEvent);

// `request`: the render client's callback. `unregister`: ends a client; its "stop" event is at +48.
#define MGSHD_SOUND_REQUESTS(request, unregister)            \
  namespace {                                                \
  common_fixes::SoundRequests g_sound_requests;              \
  thread_local bool t_in_sound_request = false;              \
  }                                                          \
  REX_EXTERN(__imp__##request);                              \
  REX_HOOK_RAW(request) {                                    \
    g_sound_requests.Pace(ctx.r3.u32);                       \
    ++g_sound_requests.running;                              \
    t_in_sound_request = true;                               \
    __imp__##request(ctx, base);                             \
    t_in_sound_request = false;                              \
    --g_sound_requests.running;                              \
  }                                                          \
  REX_EXTERN(__imp__##unregister);                           \
  REX_HOOK_RAW(unregister) {                                 \
    const u32 stop = REX_LOAD_U32(ctx.r3.u32 + 48);          \
    __imp__##unregister(ctx, base);                          \
    if (!t_in_sound_request) {                               \
      g_sound_requests.WaitUntilDone();                      \
    }                                                        \
    if (stop != 0) {                                         \
      const PPCContext saved = ctx;                          \
      ctx.r3.u64 = stop;                                     \
      __imp__KeResetEvent(ctx, base);                        \
      ctx = saved;                                           \
    }                                                        \
  }

#define MGSHD_GPU_WAIT(check)       \
  REX_EXTERN(__imp__##check);       \
  REX_HOOK_RAW(check) {             \
    __imp__##check(ctx, base);      \
    if (ctx.r3.u32 != 0) {          \
      common_fixes::PauseGpuWait(); \
    }                               \
  }

// Thread names. A program names its threads from outside (the SetThreadName exception through XAPI's
// RaiseException). In the runtime a new thread stores its own first name before it enters guest
// code; when both happen at the same moment, the same string is freed twice and the app aborts (seen
// in other ports). Names only serve debuggers, so one that arrives before the thread has reached its
// XAPI entry is dropped.
#define MGSHD_THREAD_NAMES(entry, raise_exception)                                         \
  namespace {                                                                              \
  common_fixes::StartedThreads g_threads;                                                  \
  }                                                                                        \
  REX_EXTERN(__imp__##entry);                                                              \
  REX_HOOK_RAW(entry) {                                                                    \
    g_threads.Add(REX_LOAD_U32(REX_LOAD_U32(ctx.r13.u32 + 256) + 332));                    \
    __imp__##entry(ctx, base);                                                             \
  }                                                                                        \
  REX_EXTERN(__imp__##raise_exception);                                                    \
  REX_HOOK_RAW(raise_exception) {                                                          \
    constexpr u32 kSetThreadName = 0x406D1388;                                             \
    if (ctx.r3.u32 == kSetThreadName && ctx.r5.u32 == 4 && ctx.r6.u32 != 0 &&              \
        REX_LOAD_U32(ctx.r6.u32) == 0x1000) {                                              \
      const u32 target = REX_LOAD_U32(ctx.r6.u32 + 8);                                     \
      if (target != ~u32{0} && !g_threads.Has(target)) {                                   \
        return;                                                                            \
      }                                                                                    \
    }                                                                                      \
    __imp__##raise_exception(ctx, base);                                                   \
  }
