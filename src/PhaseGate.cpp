#include <icarus/protocol/Codec.h>

#include <google/protobuf/descriptor.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace icarus::protocol
{

	namespace
	{

		// A packet's phases are bits of one word.
		static_assert(Phase_MAX < 32);

		// The phases that accept each client packet, one bit per phase,
		// indexed by packet id, from the accepted_in options in the schema.
		std::vector<std::uint32_t> AcceptingPhases()
		{
			const google::protobuf::Descriptor *envelope =
			    client::ClientPacket::descriptor();
			std::vector<std::uint32_t> phases;
			for (int i = 0; i < envelope->field_count(); ++i)
			{
				const google::protobuf::FieldDescriptor *packet =
				    envelope->field(i);
				const auto id = static_cast<std::size_t>(packet->number());
				if (phases.size() <= id)
				{
					phases.resize(id + 1);
				}
				const google::protobuf::FieldOptions &options =
				    packet->options();
				for (int n = 0; n < options.ExtensionSize(accepted_in); ++n)
				{
					phases[id] |= 1u << options.GetExtension(accepted_in, n);
				}
			}
			return phases;
		}

	} // namespace

	bool Accepts(Phase phase, client::ClientPacket::PacketCase id)
	{
		// Built on the first call. Generated descriptors aren't safe to read
		// from another file's static initializer.
		static const std::vector<std::uint32_t> accepting = AcceptingPhases();
		if (phase <= PHASE_UNSPECIFIED || phase > Phase_MAX || id < 0 ||
		    static_cast<std::size_t>(id) >= accepting.size())
		{
			return false;
		}
		return (accepting[id] >> phase & 1u) != 0;
	}

} // namespace icarus::protocol
