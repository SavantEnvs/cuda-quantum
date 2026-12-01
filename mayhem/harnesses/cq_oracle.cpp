// Known-answer driver for mayhem/test.sh: prints what the upstream decoders
// produce for a given input so test.sh can diff it against golden output.
//   cq_oracle record <file>   RecordLogParser::parseResults + parse buffer size
//   cq_oracle ahs <file>      ahs::fromJsonString -> toJsonString round trip
#include "common/AnalogHamiltonian.h"
#include "common/RecordLogParser.h"
#include <cstdio>
#include <exception>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

int main(int argc, char **argv) {
  if (argc != 3)
    return 2;
  std::ifstream f(argv[2], std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  const std::string in = ss.str();
  const std::string mode = argv[1];
  try {
    if (mode == "record") {
      try {
        cudaq::RecordLogParser rp;
        auto shots = rp.parseResults(in);
        for (auto &shot : shots) {
          for (bool b : shot)
            std::cout << (b ? '1' : '0');
          std::cout << '\n';
        }
      } catch (const std::exception &e) {
        std::cout << "results error: " << e.what() << '\n';
      }
      cudaq::RecordLogParser bp;
      bp.parse(in);
      std::cout << "buffer " << bp.getBufferSize() << " results "
                << bp.getResultCount() << '\n';
      // Aggregates hold heap pointers; dump bytes only for scalar records.
      if (in.find("ARRAY") == std::string::npos &&
          in.find("TUPLE") == std::string::npos) {
        const auto *b = static_cast<const unsigned char *>(bp.getBufferPtr());
        for (std::size_t i = 0; b && i < bp.getBufferSize(); ++i)
          std::printf("%02x", b[i]);
        std::fflush(stdout);
        std::cout << '\n';
      }
    } else if (mode == "ahs") {
      std::cout << cudaq::ahs::toJsonString(cudaq::ahs::fromJsonString(in))
                << '\n';
    } else {
      return 2;
    }
  } catch (const std::exception &e) {
    std::cout << "error: " << e.what() << '\n';
  }
  return 0;
}
