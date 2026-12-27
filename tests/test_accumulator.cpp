#include "../components/powerpal_ble/accumulator.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <initializer_list>

using namespace esphome::powerpal_ble::accounting;

int main() {
  Checkpoint s{};
  s.device_key = meter_identity_hash("AA:BB:CC:DD:EE:FF");
  s.pulses_per_kwh = 3200.0f;
  assert(compatible(s, s.device_key, 3200.0f));
  assert(!compatible(s, s.device_key, 1000.0f));
  assert(apply(s, 120, 50, 2026308));
  assert(!apply(s, 120, 50, 2026308));
  assert(s.total_pulses == 50 && s.daily_pulses == 50);
  assert(apply(s, 180, 80, 2026308));
  assert(s.total_pulses == 130 && s.daily_pulses == 130);
  assert(apply(s, 240, 10, 2026309));
  assert(s.total_pulses == 140 && s.daily_pulses == 10);
  auto p = measure_power(300, 240, 32, 3200.0f);
  assert(p.is_new && p.has_value && std::fabs(p.watts - 600.0f) < 0.01f);
  assert(!measure_power(240, 240, 32, 3200.0f).is_new);
  assert(!measure_power(900, 240, 32, 3200.0f).has_value);
  auto w = next_window(1000, 1000 + 90 * 60, 0, 300);
  assert(w.valid && w.start == 1000 + 85 * 60 && w.end == 1000 + 90 * 60);
  w = next_window(1000, 1000 + 90 * 60, 1000 + 10 * 60, 300);
  assert(w.start == 1000 + 11 * 60 && w.end == 1000 + 40 * 60);
  assert(!next_window(1000, 1500, 1500, 300).valid);
  assert(on_record_phase(1060, 1000) && !on_record_phase(1061, 1000));
  assert(stream_position(1000, 0, 1000) == StreamPosition::EXPECTED);
  assert(stream_position(1000, 1, 1000) == StreamPosition::DUPLICATE);
  assert(stream_position(1000, 1, 1120) == StreamPosition::GAP);
  assert(stream_position(1000, 1, 1060) == StreamPosition::EXPECTED);
  // Real Christmas gap and non-zero native phase, all four batches.
  const uint32_t start = 1798192800u, end = 1798200000u;
  for (uint32_t phase : {0u, 17u, 59u}) {
    uint32_t cursor = start;
    for (uint32_t batch = 0; batch < 4; ++batch) {
      auto historical = historical_window(cursor, end, start - 3600 + phase, end + 3600 + phase);
      assert(historical.valid && historical.start == start + phase + batch * 1800);
      assert(historical.end == historical.start + 29 * 60);
      cursor = historical.end + 60;
    }
    assert(cursor >= end);
    assert(!historical_window(cursor, end, start - 3600 + phase, end + 3600 + phase).valid);
  }
  assert(!historical_window(start, end, start + 60, end + 3600).valid);
  assert(!historical_window(start, end, start - 3600, end - 120).valid);
  assert(historical_poll_delay(300000, true) == 1000);
  assert(historical_poll_delay(300000, false) == 300000);
  assert(historical_poll_delay(500, true) == 500);
  // A byte-for-byte save/restore does not alter the v1 structure.
  Checkpoint restored;
  std::memcpy(&restored, &s, sizeof(s));
  assert(compatible(restored, s.device_key, 3200.0f));
  assert(restored.total_pulses == 140);
}
