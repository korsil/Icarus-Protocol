#include "Packets.h"

#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <vector>

namespace
{

	using icarus::protocol::client::ClientPacket;
	using icarus::protocol::server::ServerPacket;

	std::filesystem::path CorpusDir(const char *direction)
	{
		return std::filesystem::path(ICARUS_PROTOCOL_CORPUS) / direction;
	}

	// Every input in the corpus, a seed or a finding. A directory that
	// doesn't read has none.
	std::vector<std::vector<std::uint8_t>>
	ReadCorpus(const std::filesystem::path &dir)
	{
		std::vector<std::vector<std::uint8_t>> inputs;
		std::error_code error;
		for (auto entry = std::filesystem::directory_iterator(dir, error);
		     entry != std::filesystem::directory_iterator();
		     entry.increment(error))
		{
			std::ifstream file(entry->path(), std::ios::binary);
			inputs.emplace_back(std::istreambuf_iterator<char>(file),
			                    std::istreambuf_iterator<char>());
		}
		return inputs;
	}

	void WriteSeed(const std::filesystem::path &dir, const std::string &name,
	               const std::vector<std::uint8_t> &bytes)
	{
		std::error_code error;
		std::filesystem::create_directories(dir, error);
		std::ofstream file(dir / name, std::ios::binary | std::ios::trunc);
		file.write(reinterpret_cast<const char *>(bytes.data()),
		           static_cast<std::streamsize>(bytes.size()));
	}

	bool UpdateCorpusSet()
	{
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
		return std::getenv("ICARUS_PROTOCOL_UPDATE_CORPUS") != nullptr;
#ifdef _MSC_VER
#pragma warning(pop)
#endif
	}

	// Each packet's round-trip encoding, the same bytes the round-trip test
	// sends, has to be in the corpus: libFuzzer starts from them, and the
	// replay runs them under ASan on every check.
	template <typename Envelope> void CheckEveryPacketIsSeeded()
	{
		const char *direction =
		    std::is_same_v<Envelope, ClientPacket> ? "client" : "server";
		const std::filesystem::path dir = CorpusDir(direction);
		const bool update = UpdateCorpusSet();
		const std::vector<std::vector<std::uint8_t>> corpus =
		    update ? std::vector<std::vector<std::uint8_t>>{} : ReadCorpus(dir);
		for (const auto *packet : Packets::PacketsOf<Envelope>())
		{
			CAPTURE(packet->name());
			const std::vector<std::uint8_t> bytes =
			    Packets::Encoded(Packets::Filled<Envelope>(packet));
			if (update)
			{
				WriteSeed(dir, std::string(packet->name()), bytes);
				continue;
			}
			bool seeded = false;
			for (const auto &input : corpus)
			{
				seeded = seeded || input == bytes;
			}
			CHECK(seeded);
		}
	}

} // namespace

TEST_SUITE("unit")
{
	// The corpus keeps every packet's encoding. With
	// ICARUS_PROTOCOL_UPDATE_CORPUS set, this case rewrites the seeds
	// instead of checking them; a schema change that moves a packet's bytes
	// needs that, and so does a packet with no seed yet.
	TEST_CASE("The fuzz corpus holds every packet's encoding")
	{
		CheckEveryPacketIsSeeded<ClientPacket>();
		CheckEveryPacketIsSeeded<ServerPacket>();
	}
}
