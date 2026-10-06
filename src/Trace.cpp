#include <icarus/protocol/Codec.h>

#include <google/protobuf/descriptor.h>
#include <google/protobuf/text_format.h>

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

		// DebugString isn't used: since protobuf v30 it starts with a marker
		// that changes from one process to the next.
		class TracePrinter : public google::protobuf::TextFormat::Printer
		{
		  public:
			TracePrinter() { SetSingleLineMode(true); }
		};

	} // namespace

	std::string_view PacketName(client::ClientPacket::PacketCase id)
	{
		return PacketNameIn(client::ClientPacket::descriptor(), id);
	}

	std::string_view PacketName(server::ServerPacket::PacketCase id)
	{
		return PacketNameIn(server::ServerPacket::descriptor(), id);
	}

	std::string ToText(const google::protobuf::Message &message)
	{
		static const TracePrinter printer;
		std::string text;
		static_cast<void>(printer.PrintToString(message, &text));
		// Single-line mode ends every field with a space, the last one too.
		if (!text.empty() && text.back() == ' ')
		{
			text.pop_back();
		}
		return text;
	}

} // namespace icarus::protocol
