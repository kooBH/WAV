// Regression test for WAV::Normalize() (issue #4).
// Build: g++ -std=c++17 -Wall -Wextra -I. WAV.cpp test_normalize.cpp -o test_normalize
// Run from a writable directory; creates and removes *.wav files in the cwd.
#include "WAV.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

static int failures = 0;

static void write_wav(const char *path, short channels, uint32_t rate,
                      const std::vector<short> &samples) {
  WAV w(channels, rate);
  w.NewFile(path);
  w.Append(const_cast<short *>(samples.data()),
           static_cast<unsigned int>(samples.size()));
  w.Finish();
}

static std::vector<short> read_all(const char *path, uint32_t &rate,
                                   int &channels) {
  WAV r;
  r.OpenFile(path);
  rate = r.GetSampleRate();
  channels = r.GetChannels();
  std::vector<short> out;
  short buf[64];
  // ReadUnit returns the number of units actually read; loop until a
  // short read (feof is only set after a failed read, so a final
  // full-size read would otherwise be repeated once more).
  for (;;) {
    size_t n = r.ReadUnit(buf, 64);
    out.insert(out.end(), buf, buf + n);
    if (n < 64) break;
  }
  r.Finish();
  return out;
}

static void check(const char *name, const std::vector<short> &got,
                  const std::vector<short> &want, uint32_t want_rate,
                  int want_channels) {
  bool ok = got.size() == want.size();
  for (size_t i = 0; ok && i < want.size(); ++i) {
    if (std::abs(static_cast<int>(got[i]) - static_cast<int>(want[i])) > 1) {
      ok = false;
    }
  }
  uint32_t rate = 0;
  int channels = 0;
  // Header check is done by the caller via read_all; here only samples.
  (void)rate;
  (void)channels;
  (void)want_rate;
  (void)want_channels;
  if (ok) {
    std::printf("PASS %s\n", name);
  } else {
    ++failures;
    std::printf("FAIL %s\n  got:  ", name);
    for (short v : got) std::printf("%d ", static_cast<int>(v));
    std::printf("\n  want: ");
    for (short v : want) std::printf("%d ", static_cast<int>(v));
    std::printf("\n");
  }
}

static void run_case(const char *name, short channels, uint32_t rate,
                     const std::vector<short> &in,
                     const std::vector<short> &want) {
  char path[128];
  std::snprintf(path, sizeof(path), "test_normalize_%s.wav", name);
  write_wav(path, channels, rate, in);
  WAV r;
  r.OpenFile(path);
  r.Normalize();
  r.Finish();
  uint32_t got_rate = 0;
  int got_channels = 0;
  std::vector<short> got = read_all(path, got_rate, got_channels);
  if (got_rate != rate || got_channels != channels) {
    ++failures;
    std::printf("FAIL %s header: got rate=%u channels=%d, want rate=%u "
                "channels=%d\n",
                name, got_rate, got_channels, rate, static_cast<int>(channels));
  }
  check(name, got, want, rate, channels);
  std::remove(path);
}

int main() {
  // Mono: peak 2000 -> scale 32767/2000.
  run_case("mono", 1, 16000, {1000, -2000, 500}, {16383, -32767, 8191});
  // Stereo, per-channel peaks: L peak 1000, R peak 200.
  run_case("stereo", 2, 16000, {1000, 100, -1000, -200},
           {32767, 16383, -32767, -32767});
  // Stereo with a silent right channel: it must stay silent, not NaN/garbage.
  run_case("silent_channel", 2, 16000, {1000, 0, -1000, 0},
           {32767, 0, -32767, 0});
  // Full-scale negative sample: peak is 32768, not -32768 (short overflow).
  run_case("full_scale", 1, 16000, {-32768, 16384}, {-32767, 16383});
  // All-zero file: nothing to normalize, must stay all zero.
  run_case("all_zero", 1, 16000, {0, 0, 0}, {0, 0, 0});

  if (failures) {
    std::printf("%d case(s) FAILED\n", failures);
    return 1;
  }
  std::printf("all Normalize cases passed\n");
  return 0;
}
