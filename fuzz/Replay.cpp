// Replays the committed fuzz corpus through the same code the libFuzzer
// targets run, without libFuzzer. The check workflow builds this driver and
// ctest runs it under ASan, so a codec change that crashes on a known input
// fails the gate.

#include "Corpus.h"
#include "Harness.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace
{

	using icarus::protocol::fuzz::RunClientBytes;
	using icarus::protocol::fuzz::RunServerBytes;

	// Every input in `dir` through `run`; -1 when the corpus doesn't read.
	int ReplayInputs(const std::filesystem::path &dir,
	                 int (*run)(const std::uint8_t *, std::size_t))
	{
		std::string problem;
		const auto inputs = icarus::protocol::fuzz::ReadCorpus(dir, problem);
		if (!inputs)
		{
			std::fprintf(stderr, "IcarusProtocol.Replay: %s\n",
			             problem.c_str());
			return -1;
		}
		for (const std::vector<std::uint8_t> &bytes : *inputs)
		{
			run(bytes.data(), bytes.size());
		}
		return static_cast<int>(inputs->size());
	}

} // namespace

int main(int argc, char *argv[])
{
	if (argc != 2)
	{
		std::fprintf(stderr, "usage: IcarusProtocol.Replay <corpus root>\n");
		return 2;
	}
	const std::filesystem::path root = argv[1];
	const int client = ReplayInputs(root / "client", RunClientBytes);
	const int server = ReplayInputs(root / "server", RunServerBytes);
	if (client < 0 || server < 0)
	{
		return 1;
	}
	std::printf("replayed %d client and %d server inputs from %s\n", client,
	            server, root.string().c_str());
	return 0;
}
