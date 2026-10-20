// The client Decode under libFuzzer. fuzz/corpus/client seeds it; a short
// run proves no crash, a long one hunts (the README's Fuzzing section says
// how).

#include "Harness.h"

#include <absl/log/globals.h>

#include <cstddef>
#include <cstdint>

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
	// protobuf logs one error line per parse failure, and a fuzzing loop
	// buries the console in them.
	absl::SetMinLogLevel(absl::LogSeverityAtLeast::kInfinity);
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data,
                                      std::size_t size)
{
	return icarus::protocol::fuzz::RunClientBytes(data, size);
}
