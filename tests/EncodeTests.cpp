#include "Packets.h"

#include <icarus/protocol/Codec.h>

#include <absl/base/log_severity.h>
#include <absl/log/log_entry.h>
#include <absl/log/log_sink.h>
#include <absl/log/log_sink_registry.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

namespace
{

	using icarus::protocol::Encode;
	using icarus::protocol::client::ClientPacket;
	using icarus::protocol::server::ServerPacket;

	// The error lines abseil logs while it's alive.
	class LoggedErrors : public absl::LogSink
	{
	  public:
		LoggedErrors() { absl::AddLogSink(this); }
		~LoggedErrors() override { absl::RemoveLogSink(this); }
		LoggedErrors(const LoggedErrors &) = delete;
		LoggedErrors &operator=(const LoggedErrors &) = delete;

		void Send(const absl::LogEntry &entry) override
		{
			if (entry.log_severity() >= absl::LogSeverity::kError)
			{
				lines.emplace_back(entry.text_message());
			}
		}

		std::vector<std::string> lines;
	};

} // namespace

TEST_SUITE("unit")
{
	TEST_CASE("An over-cap packet encodes to nothing, and is logged by name")
	{
		std::string out = "bytes already there";
		LoggedErrors errors;
		std::string packetName;

		SUBCASE("A client packet of 4097 bytes")
		{
			ClientPacket packet;
			Packets::PadTo(packet, *packet.mutable_hello(), 4097);
			CHECK_FALSE(Encode(packet, out));
			packetName = "client packet Hello";
		}
		SUBCASE("A server packet of 65537 bytes")
		{
			ServerPacket packet;
			Packets::PadTo(packet, *packet.mutable_disconnect(), 65537);
			CHECK_FALSE(Encode(packet, out));
			packetName = "server packet Disconnect";
		}

		CHECK(out == "bytes already there");
		REQUIRE(errors.lines.size() == 1);
		CAPTURE(errors.lines[0]);
		CHECK(errors.lines[0].find(packetName) != std::string::npos);
	}

	TEST_CASE("A string that isn't valid UTF-8 encodes to nothing, and is "
	          "logged with its field")
	{
		std::string out = "bytes already there";
		LoggedErrors errors;
		std::string packetName;
		std::string field;

		SUBCASE("A client login with half of a 2-byte letter")
		{
			ClientPacket packet;
			packet.mutable_credentials()->set_login("\xc3");
			CHECK_FALSE(Encode(packet, out));
			packetName = "client packet Credentials";
			field = "icarus.protocol.client.Credentials.login";
		}
		SUBCASE("The second character name in a server packet")
		{
			ServerPacket packet;
			auto *list = packet.mutable_character_list();
			list->add_characters()->set_name("N\xc3\xa9ro");
			list->add_characters()->set_name("\xff");
			CHECK_FALSE(Encode(packet, out));
			packetName = "server packet CharacterList";
			field = "icarus.protocol.server.CharacterList.Character.name";
		}

		CHECK(out == "bytes already there");
		REQUIRE(errors.lines.size() == 1);
		CAPTURE(errors.lines[0]);
		CHECK(errors.lines[0].find(packetName) != std::string::npos);
		CHECK(errors.lines[0].find(field) != std::string::npos);
	}
}
