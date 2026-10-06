#include <icarus/protocol/Codec.h>

#include <google/protobuf/descriptor.h>

namespace icarus::protocol
{

	namespace
	{

		std::string_view
		PacketNameIn(const google::protobuf::Descriptor *envelope, int id)
		{
			const google::protobuf::FieldDescriptor *packet =
			    envelope->FindFieldByNumber(id);
			if (packet == nullptr || packet->message_type() == nullptr)
			{
				return {};
			}
			// Generated descriptors live as long as the program.
			const auto name = packet->message_type()->name();
			return { name.data(), name.size() };
		}

	} // namespace

	std::string_view PacketName(client::ClientPacket::PacketCase id)
	{
		return PacketNameIn(client::ClientPacket::descriptor(), id);
	}

	std::string_view PacketName(server::ServerPacket::PacketCase id)
	{
		return PacketNameIn(server::ServerPacket::descriptor(), id);
	}

} // namespace icarus::protocol
