#pragma once

// What every fuzz input runs, in the libFuzzer targets and in the corpus
// replay under ASan: the same bytes through the same code. A crash is the
// finding; nothing here returns a verdict.

#include <icarus/protocol/Codec.h>

#include <google/protobuf/descriptor.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace icarus::protocol::fuzz
{

	// An invariant of the codec's contract. libFuzzer and the replay both
	// take a broken one as a crash.
	inline void Check(const bool holds, const char *what)
	{
		if (holds)
		{
			return;
		}
		std::fprintf(stderr, "harness invariant broken: %s\n", what);
		std::abort();
	}

	inline void CheckComplete(const DecodeResult &result, std::size_t size)
	{
		Check(result.size > 0 && result.size <= size,
		      "a complete decode reports the bytes the packet took");
	}

	// A client packet: Decode, then the stages a core runs on what decodes,
	// the phase gate in every phase and the packet trace.
	inline int RunClientBytes(const std::uint8_t *data, std::size_t size)
	{
		client::ClientPacket packet;
		const DecodeResult result = Decode(data, size, packet);
		if (result.status != DecodeStatus::Complete)
		{
			return 0;
		}
		CheckComplete(result, size);
		const google::protobuf::EnumDescriptor *phases = Phase_descriptor();
		for (int i = 0; i < phases->value_count(); ++i)
		{
			const int number = phases->value(i)->number();
			if (number != PHASE_UNSPECIFIED)
			{
				static_cast<void>(
				    Accepts(static_cast<Phase>(number), packet.packet_case()));
			}
		}
		static_cast<void>(ToText(packet));
		return 0;
	}

	// A server packet: Decode, which for this direction is the whole path.
	inline int RunServerBytes(const std::uint8_t *data, std::size_t size)
	{
		server::ServerPacket packet;
		const DecodeResult result = Decode(data, size, packet);
		if (result.status != DecodeStatus::Complete)
		{
			return 0;
		}
		CheckComplete(result, size);
		return 0;
	}

} // namespace icarus::protocol::fuzz
