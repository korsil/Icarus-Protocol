#include <icarus/protocol/Codec.h>

#include <google/protobuf/descriptor.h>
#include <google/protobuf/descriptor.pb.h>
#include <google/protobuf/text_format.h>

#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <vector>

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

		using google::protobuf::TextFormat;

		// Prints [REDACTED] in place of a field's value.
		class Redacted : public TextFormat::FastFieldValuePrinter
		{
		  public:
			void PrintBool(bool,
			               TextFormat::BaseTextGenerator *out) const override
			{
				Redact(out);
			}
			void PrintInt32(std::int32_t,
			                TextFormat::BaseTextGenerator *out) const override
			{
				Redact(out);
			}
			void PrintUInt32(std::uint32_t,
			                 TextFormat::BaseTextGenerator *out) const override
			{
				Redact(out);
			}
			void PrintInt64(std::int64_t,
			                TextFormat::BaseTextGenerator *out) const override
			{
				Redact(out);
			}
			void PrintUInt64(std::uint64_t,
			                 TextFormat::BaseTextGenerator *out) const override
			{
				Redact(out);
			}
			void PrintFloat(float,
			                TextFormat::BaseTextGenerator *out) const override
			{
				Redact(out);
			}
			void PrintDouble(double,
			                 TextFormat::BaseTextGenerator *out) const override
			{
				Redact(out);
			}
			void PrintString(const std::string &,
			                 TextFormat::BaseTextGenerator *out) const override
			{
				Redact(out);
			}
			void PrintBytes(const std::string &,
			                TextFormat::BaseTextGenerator *out) const override
			{
				Redact(out);
			}
			void PrintEnum(std::int32_t, const std::string &,
			               TextFormat::BaseTextGenerator *out) const override
			{
				Redact(out);
			}
			bool PrintMessageContent(
			    const google::protobuf::Message &, int, int, bool,
			    TextFormat::BaseTextGenerator *out) const override
			{
				out->PrintLiteral("[REDACTED] ");
				return true;
			}

		  private:
			static void Redact(TextFormat::BaseTextGenerator *out)
			{
				out->PrintLiteral("[REDACTED]");
			}
		};

		// DebugString isn't used: since protobuf v30 it starts with a marker
		// that changes from one process to the next.
		class TracePrinter : public TextFormat::Printer
		{
		  public:
			// Walks every message a packet can hold, in both directions, and
			// prints each field marked debug_redact as [REDACTED].
			TracePrinter()
			{
				SetSingleLineMode(true);
				std::vector<const google::protobuf::Descriptor *> pending{
					client::ClientPacket::descriptor(),
					server::ServerPacket::descriptor()
				};
				std::set<const google::protobuf::Descriptor *> seen(
				    pending.begin(), pending.end());
				while (!pending.empty())
				{
					const google::protobuf::Descriptor *message =
					    pending.back();
					pending.pop_back();
					for (int i = 0; i < message->field_count(); ++i)
					{
						const google::protobuf::FieldDescriptor *field =
						    message->field(i);
						if (field->options().debug_redact())
						{
							// Takes ownership when it registers.
							auto printer = std::make_unique<Redacted>();
							if (RegisterFieldValuePrinter(field, printer.get()))
							{
								static_cast<void>(printer.release());
							}
						}
						const google::protobuf::Descriptor *inner =
						    field->message_type();
						if (inner != nullptr && seen.insert(inner).second)
						{
							pending.push_back(inner);
						}
					}
				}
			}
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
