// SPDX-License-Identifier: MIT
// Fuzz target for the UART side, the only input an attacker with access to the
// controller board controls. libFuzzer:
//   clang++ -std=c++17 -g -fsanitize=fuzzer,address,undefined
//     -I firmware/WindCalmController tests/fuzz/tuya_fuzz.cpp -o tuya_fuzz
// Without libFuzzer, -DWINDCALM_FUZZ_STANDALONE runs a fixed-seed corpus
// (used by tests/test_tuya_fuzz.py under ASan/UBSan).
#include "Controller.h"
#include <cassert>
#include <cstddef>
#include <cstdint>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  using namespace windcalm;
  // Direct datapoint decoding: atomic on failure, values always in range.
  Snapshot state, before;
  uint8_t present = 0;
  if (decodeDatapoints(data, size, state, &present)) {
    assert(state.speed <= 6 && state.direction <= 1 && state.temperature <= 1000);
    assert((present & ~0x3F) == 0);
  } else {
    assert(state.known == before.known && state.speed == before.speed);
  }
  // Full controller: the first byte of each pair is a time step, the second a
  // UART byte. Outgoing frames must stay well formed and bounded.
  Controller controller;
  uint32_t now = 0;
  controller.start(now);
  for (size_t i = 0; i + 1 < size; i += 2) {
    now += data[i] * 16u;
    controller.feed(data[i + 1], now);
    if (data[i] & 1) controller.tick(now);
    if ((data[i] & 6) == 6) controller.requestFan(data[i + 1] % 8, now);
    if ((data[i] & 10) == 10) controller.requestLight(data[i + 1] & 1, now);
    if ((data[i] & 18) == 18) controller.requestDirection(data[i + 1] & 1, now);
    Frame frame;
    for (unsigned n = 0; n < 8 && controller.pop(frame); ++n) {
      assert(frame.size >= 7 && frame.size <= MaxFrame);
      assert(frame.bytes[0] == 0x55 && frame.bytes[1] == 0xaa);
    }
    assert(controller.level() <= 6);
  }
  return 0;
}

#ifdef WINDCALM_FUZZ_STANDALONE
#include <cstdio>
#include <vector>
int main() {
  uint64_t seed = 0x57434D46u;
  const auto next = [&seed]() { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return seed; };
  std::vector<uint8_t> buffer;
  for (unsigned round = 0; round < 30000; ++round) {
    buffer.resize(next() % 600);
    for (auto &byte : buffer) byte = uint8_t(next());
    // Bias some rounds toward the frame header so the parser goes deep.
    if (round % 3 == 0)
      for (size_t i = 0; i + 2 < buffer.size(); i += 37) { buffer[i] = 0x55; buffer[i + 1] = 0xaa; }
    // Others carry valid, checksummed frames with random commands and
    // datapoints (ids near the real ones), so the session and controller see
    // well-formed but hostile reports.
    if (round % 3 == 1) {
      buffer.clear();
      for (unsigned frames = next() % 12; frames; --frames) {
        uint8_t payload[24]; size_t length = 0;
        while (length + 8 <= sizeof(payload) && (next() & 3)) {
          const uint8_t ids[] = {20, 23, 60, 62, 63, 64, 66, uint8_t(next())};
          const uint8_t type = uint8_t(next() % 6), n = type == 2 ? 4 : uint8_t(1 + next() % 4);
          payload[length++] = ids[next() % 8]; payload[length++] = type;
          payload[length++] = 0; payload[length++] = n;
          for (uint8_t k = 0; k < n; ++k) payload[length++] = uint8_t(next() % 8);
        }
        windcalm::Frame frame;
        const uint8_t commands[] = {0, 1, 2, 3, 7, 8, 0x22, uint8_t(next())};
        if (!windcalm::encode(commands[next() % 8], payload, length, frame, uint8_t(next() % 4))) continue;
        for (size_t k = 0; k < frame.size; ++k) { buffer.push_back(uint8_t(next() % 4)); buffer.push_back(frame.bytes[k]); }
      }
    }
    LLVMFuzzerTestOneInput(buffer.data(), buffer.size());
  }
  puts("Tuya fuzz corpus: 30000 fixed-seed inputs passed");
}
#endif
