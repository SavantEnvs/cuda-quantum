// Fuzz the Analog Hamiltonian Simulation program JSON deserializer
// (cudaq::ahs::fromJsonString, runtime/common/AnalogHamiltonian.cpp), the
// entry AnalogRydberg uses on serialized AHS programs, plus the
// toJsonString/fromJsonString round trip of whatever it accepted.
// (ahs::TaskResult's from_json is not called: no production code deserializes
// TaskResult; only unit tests do.)
#include "common/AnalogHamiltonian.h"
#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  const std::string text(reinterpret_cast<const char *>(data), size);
  try {
    cudaq::ahs::Program p = cudaq::ahs::fromJsonString(text);
    std::string again = cudaq::ahs::toJsonString(p);
    (void)cudaq::ahs::fromJsonString(again);
  } catch (const std::exception &) {
  }
  return 0;
}
