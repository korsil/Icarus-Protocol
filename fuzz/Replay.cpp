// Replays the committed fuzz corpus through the same code the libFuzzer
// targets run, without libFuzzer. The check workflow builds this driver and
// ctest runs it under ASan, so a codec change that crashes on a known input
// fails the gate.

#include "Harness.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <vector>

namespace
{

	using icarus::protocol::fuzz::RunClientBytes;
	using icarus::protocol::fuzz::RunServerBytes;

	bool ReadInput(const std::filesystem::path &path,
	               std::vector<std::uint8_t> &bytes)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			return false;
		}
		bytes.assign(std::istreambuf_iterator<char>(file),
		             std::istreambuf_iterator<char>());
		return true;
	}

	// Every input in `dir` through `run`. A directory that doesn't read is
	// a broken checkout, not an empty corpus.
	int ReplayInputs(const std::filesystem::path &dir,
	                 int (*run)(const std::uint8_t *, std::size_t))
	{
		std::error_code error;
		int replayed = 0;
		for (auto input = std::filesystem::directory_iterator(dir, error);
		     input != std::filesystem::directory_iterator();
		     input.increment(error))
		{
			std::vector<std::uint8_t> bytes;
			if (!ReadInput(input->path(), bytes))
			{
				std::fprintf(stderr, "IcarusProtocol.Replay: cannot read %s\n",
				             input->path().string().c_str());
				return -1;
			}
			run(bytes.data(), bytes.size());
			++replayed;
		}
		if (error)
		{
			std::fprintf(stderr, "IcarusProtocol.Replay: cannot list %s\n",
			             dir.string().c_str());
			return -1;
		}
		return replayed;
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
