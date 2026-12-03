// Research hooks (tracing tools; not intended for the upstream project): the NIS fisheye lens and camera (b1077).
// Category: SKATE3_TRACE=nis.
//   NISFE <ms> fn | take | override | active[10] | base[10] | eye xyz | dir xyz
//     fn: 82679430 (ICE) or 82687258 (ICELITE), the per-frame FishEye channel apply (after the call).
//     take: r4, the take; override: the take's FISHEYE_OVERRIDE word (+0x1E4 ICE / +0x1C8 ICELITE).
//     active = render globals [0x83083C38] +0x7D30..+0x7D54, base = +0x7BC0..+0x7BE4 (floats, %.6g).
//     eye / dir = the listener camera [0x830CFDD4] +0 / +32.
//   Logged when any value changes (at most 20 / s) and once a second.
#include "trace_common.h"

#include <atomic>
#include <cstdio>

using namespace skate3_research;

namespace {
std::atomic<uint64_t> g_last{0};
std::atomic<uint64_t> g_hash{0};

void FishEye(PPCContext& ctx, uint8_t* base, const char* fn, uint32_t take, uint32_t override_at) {
  const uint64_t now = GetTickCount64();
  const uint64_t last = g_last.load();
  if (now - last < 50) return;
  const uint32_t g = TryU32(base, 0x83083C38u, 0);
  if (!Plausible(g)) return;
  float active[10], basev[10];
  uint64_t hash = 1469598103934665603ull;
  for (uint32_t i = 0; i < 10; ++i) {
    active[i] = TryF32(base, g + 0x7D30u + i * 4u, 0.0f);
    basev[i] = TryF32(base, g + 0x7BC0u + i * 4u, 0.0f);
    hash = (hash ^ TryU32(base, g + 0x7D30u + i * 4u, 0)) * 1099511628211ull;
    hash = (hash ^ TryU32(base, g + 0x7BC0u + i * 4u, 0)) * 1099511628211ull;
  }
  const uint32_t over = Plausible(take) ? TryU32(base, take + override_at, 0xFFFFFFFFu) : 0xFFFFFFFFu;
  hash = (hash ^ over) * 1099511628211ull;
  const bool changed = hash != g_hash.exchange(hash);
  if (!changed && now - last < 1000) return;
  g_last = now;
  const uint32_t cam = TryU32(base, 0x830CFDD4u, 0);
  float eye[3] = {0, 0, 0}, dir[3] = {0, 0, 0};
  if (Plausible(cam)) {
    for (uint32_t i = 0; i < 3; ++i) {
      eye[i] = TryF32(base, cam + i * 4u, 0.0f);
      dir[i] = TryF32(base, cam + 32u + i * 4u, 0.0f);
    }
  }
  char a[200], b[200];
  int n = 0, m = 0;
  for (uint32_t i = 0; i < 10; ++i) {
    n += std::snprintf(a + n, sizeof a - n, "%s%.6g", i ? " " : "", active[i]);
    m += std::snprintf(b + m, sizeof b - m, "%s%.6g", i ? " " : "", basev[i]);
  }
  rex::audio_trace::line("NISFE", "%s\t%08X\t%08X\t%s\t%s\t%.3f %.3f %.3f\t%.4f %.4f %.4f", fn, take, over, a, b,
                         eye[0], eye[1], eye[2], dir[0], dir[1], dir[2]);
  (void)ctx;
}
}  // namespace

extern "C" REX_FUNC(sub_82679430) {  // ICE FishEye channel apply (r4 = take)
  const uint32_t take = ctx.r4.u32;
  __imp__sub_82679430(ctx, base);
  if (On("nis")) FishEye(ctx, base, "82679430", take, 0x1E4u);
}

extern "C" REX_FUNC(sub_82687258) {  // ICELITE FishEye channel apply (r4 = take)
  const uint32_t take = ctx.r4.u32;
  __imp__sub_82687258(ctx, base);
  if (On("nis")) FishEye(ctx, base, "82687258", take, 0x1C8u);
}
