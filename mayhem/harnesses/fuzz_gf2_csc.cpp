// Fuzz the GF(2) compressed-sparse-column C API (math/gf2): construct from
// untrusted entry lists, validate untrusted CSC views, and apply validated
// matrices to bit vectors.
//
// Input: [mode][rows][cols] then payload.
//   mode bit0 == 0: payload is (row, col) byte pairs -> cudaq_gf2_csc_construct
//   mode bit0 == 1: payload is a raw CSC view: (cols + 1) little-endian u16
//                   column offsets followed by u8 row indices ->
//                   cudaq_gf2_csc_validate
// Buffers are sized exactly as core.h's caller-capacity contract requires.
#include "cudaq/gf2/core.h"
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

static void apply_validated(const cudaq_gf2_csc_view &m, const uint8_t *data,
                            size_t size) {
  std::vector<uint8_t> x(m.columns), shift(m.rows), y(m.rows);
  for (size_t i = 0; i < x.size(); ++i)
    x[i] = size ? (data[i % size] >> 1) & 1 : 0;
  for (size_t i = 0; i < shift.size(); ++i)
    shift[i] = size ? (data[i % size] >> 2) & 1 : 0;
  cudaq_gf2_status s = cudaq_gf2_csc_apply(
      &m, x.data(), x.size(), shift.data(), y.data(), y.size());
  if (s != CUDAQ_GF2_OK)
    abort(); // a validated matrix with exact-shape vectors must apply
  (void)cudaq_gf2_csc_apply(&m, x.data(), x.size(), nullptr, y.data(),
                            y.size());
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 3)
    return -1;
  const uint8_t mode = data[0];
  const uint32_t rows = data[1], cols = data[2];
  data += 3;
  size -= 3;
  (void)cudaq_gf2_status_string(static_cast<cudaq_gf2_status>(mode >> 4));

  if ((mode & 1) == 0) {
    size_t count = size / 2;
    std::vector<cudaq_gf2_entry> entries(count), scratch(count);
    for (size_t i = 0; i < count; ++i)
      entries[i] = {data[2 * i], data[2 * i + 1]};
    std::vector<uint64_t> offsets(cols + 1);
    std::vector<uint32_t> indices(count);
    cudaq_gf2_csc_view m{};
    cudaq_gf2_status s = cudaq_gf2_csc_construct(
        rows, cols, entries.data(), count, offsets.data(), offsets.size(),
        indices.data(), indices.size(), scratch.data(),
        scratch.size() * sizeof(cudaq_gf2_entry), &m);
    if (s != CUDAQ_GF2_OK)
      return 0;
    if (cudaq_gf2_csc_validate(&m) != CUDAQ_GF2_OK)
      abort(); // construct must produce a canonical matrix
    apply_validated(m, data, size);
    return 0;
  }

  size_t need = (size_t)(cols + 1) * 2;
  if (size < need)
    return -1;
  std::vector<uint64_t> offsets(cols + 1);
  for (size_t i = 0; i <= cols; ++i)
    offsets[i] = (uint64_t)data[2 * i] | ((uint64_t)data[2 * i + 1] << 8);
  std::vector<uint32_t> indices(data + need, data + size);
  cudaq_gf2_csc_view m{rows, cols, indices.size(), offsets.data(),
                       indices.empty() ? nullptr : indices.data()};
  if (cudaq_gf2_csc_validate(&m) != CUDAQ_GF2_OK)
    return 0;
  apply_validated(m, data, size);
  return 0;
}
