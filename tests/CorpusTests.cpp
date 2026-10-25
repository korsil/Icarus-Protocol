#include "Packets.h"

#include <fuzz/Corpus.h>
#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace
{

	using icarus::protocol::client::ClientPacket;
	using icarus::protocol::server::ServerPacket;

	std::filesystem::path CorpusDir(const char *direction)
	{
		return std::filesystem::path(ICARUS_PROTOCOL_CORPUS) / direction;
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

	bool UpdateCorpusRequested()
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
		const bool update = UpdateCorpusRequested();
		std::vector<std::vector<std::uint8_t>> corpus;
		if (!update)
		{
			std::string problem;
			auto read = icarus::protocol::fuzz::ReadCorpus(dir, problem);
			REQUIRE_MESSAGE(read.has_value(), problem);
			corpus = std::move(*read);
		}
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
