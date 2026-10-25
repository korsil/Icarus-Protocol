#pragma once

// Reads a committed fuzz corpus directory, for the replay and for the unit
// case that checks the seeds.

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

namespace icarus::protocol::fuzz
{

	// Every input in `dir`, seeds and findings. Nullopt when the directory
	// or a file in it doesn't read, which is a broken checkout rather than
	// an empty corpus; `problem` then says which.
	inline std::optional<std::vector<std::vector<std::uint8_t>>>
	ReadCorpus(const std::filesystem::path &dir, std::string &problem)
	{
		std::vector<std::vector<std::uint8_t>> inputs;
		std::error_code error;
		for (auto entry = std::filesystem::directory_iterator(dir, error);
		     entry != std::filesystem::directory_iterator();
		     entry.increment(error))
		{
			std::ifstream file(entry->path(), std::ios::binary);
			if (!file)
			{
				problem = "cannot read " + entry->path().string();
				return std::nullopt;
			}
			inputs.emplace_back(std::istreambuf_iterator<char>(file),
			                    std::istreambuf_iterator<char>());
		}
		if (error)
		{
			problem = "cannot list " + dir.string();
			return std::nullopt;
		}
		return inputs;
	}

} // namespace icarus::protocol::fuzz
