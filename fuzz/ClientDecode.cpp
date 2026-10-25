// The client Decode under libFuzzer, seeded from fuzz/corpus/client. The
// README's Fuzzing section gives the commands for a one-minute run and a
// longer session.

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
