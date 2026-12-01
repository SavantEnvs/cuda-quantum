// Fuzz the QIR output-record log decoder (cudaq::RecordLogParser), the parser
// the runtime uses on result logs returned by QPU providers.
#include "common/RecordLogParser.h"
#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  const std::string log(reinterpret_cast<const char *>(data), size);
  try {
    cudaq::RecordLogParser parser;
    parser.parse(log);
    // Touch every byte of the decoded host buffer so out-of-bounds layouts
    // are caught by ASan.
    const auto *buf = static_cast<const volatile uint8_t *>(parser.getBufferPtr());
    std::size_t n = parser.getBufferSize();
    uint8_t acc = 0;
    if (buf)
      for (std::size_t i = 0; i < n; ++i)
        acc ^= buf[i];
    (void)acc;
    (void)parser.getResultCount();
  } catch (const std::exception &) {
  }
  try {
    cudaq::RecordLogParser parser;
    auto results = parser.parseResults(log);
    std::size_t bits = 0;
    for (auto &shot : results)
      for (bool b : shot)
        bits += b;
    (void)bits;
  } catch (const std::exception &) {
  }
  return 0;
}
