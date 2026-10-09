#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <google/protobuf/descriptor.h>

#include <vector>

namespace
{

	using icarus::protocol::Accepts;
	using icarus::protocol::Phase;
	using icarus::protocol::client::ClientPacket;

	// Every phase the schema declares, unspecified left out.
	std::vector<Phase> Phases()
	{
		const google::protobuf::EnumDescriptor *type =
		    icarus::protocol::Phase_descriptor();
		std::vector<Phase> phases;
		for (int i = 0; i < type->value_count(); ++i)
		{
			const int phase = type->value(i)->number();
			if (phase != icarus::protocol::PHASE_UNSPECIFIED)
			{
				phases.push_back(static_cast<Phase>(phase));
			}
		}
		return phases;
	}

} // namespace

TEST_SUITE("unit")
{
	TEST_CASE("Hello is accepted only in hello")
	{
		for (const Phase phase : Phases())
		{
			CAPTURE(icarus::protocol::Phase_Name(phase));
			CHECK(Accepts(phase, ClientPacket::kHello) ==
			      (phase == icarus::protocol::PHASE_HELLO));
		}
	}

	TEST_CASE("Ping is accepted in every phase after hello")
	{
		for (const Phase phase : Phases())
		{
			CAPTURE(icarus::protocol::Phase_Name(phase));
			CHECK(Accepts(phase, ClientPacket::kPing) ==
			      (phase != icarus::protocol::PHASE_HELLO));
		}
	}
}
