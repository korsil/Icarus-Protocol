#include "Rules.h"

#include <icarus/protocol/Codec.h>

#include <absl/log/log.h>
#include <absl/strings/str_cat.h>

namespace icarus::protocol
{

	namespace
	{

		// Each table is built on first use, once the schema's custom options
		// are registered.
		const Rules &ClientBounds()
		{
			static const Rules rules(client::ClientPacket::descriptor(),
			                         Rules::Kind::Bounds);
			return rules;
		}

		template <typename Envelope> const Rules &TextIn()
		{
			static const Rules rules(Envelope::descriptor(), Rules::Kind::Text);
			return rules;
		}

		// Generated descriptors live as long as the program.
		std::string_view
		FullName(const google::protobuf::FieldDescriptor &field)
		{
			const auto name = field.full_name();
			return { name.data(), name.size() };
		}

		// "client packet Hello (id 100)", for log lines.
		template <typename Packet>
		std::string Named(const Packet &packet, std::string_view direction)
		{
			return absl::StrCat(direction, " packet ",
			                    PacketName(packet.packet_case()), " (id ",
			                    static_cast<int>(packet.packet_case()), ")");
		}

		template <typename Packet>
		bool EncodeEnvelope(const Packet &packet, std::string_view direction,
		                    std::size_t cap, std::string &out)
		{
			const std::size_t length = packet.ByteSizeLong();
			if (length > cap)
			{
				ABSL_LOG(ERROR)
				    << "Not encoding " << Named(packet, direction) << ": "
				    << length << " bytes, over the cap of " << cap;
				return false;
			}
			// Serializing would only log invalid UTF-8, and send it.
			if (const Rules::Breach broken = TextIn<Packet>().Broken(packet);
			    broken.field != nullptr)
			{
				ABSL_LOG(ERROR)
				    << "Not encoding " << Named(packet, direction) << ": "
				    << FullName(*broken.field) << " isn't valid UTF-8";
				return false;
			}
			AppendLengthPrefix(out, length);
			const std::size_t start = out.size();
			out.resize(start + length);
			// Writes exactly the `length` bytes ByteSizeLong just cached.
			static_cast<void>(packet.SerializeWithCachedSizesToArray(
			    reinterpret_cast<std::uint8_t *>(out.data() + start)));
			return true;
		}

		constexpr std::size_t VarintSize(std::uint64_t value)
		{
			std::size_t bytes = 1;
			for (; value >= 0x80; value >>= 7)
			{
				++bytes;
			}
			return bytes;
		}

		DecodeResult Malformed(MalformedReason reason)
		{
			return { DecodeStatus::Malformed, 0, reason };
		}

		template <typename Packet>
		DecodeResult DecodeEnvelope(const std::uint8_t *data, std::size_t size,
		                            std::size_t cap, Packet &out)
		{
			// A length within the cap never takes more bytes than the cap.
			const std::size_t maxPrefix = VarintSize(cap);
			std::uint64_t length = 0;
			std::size_t prefix = 0;
			for (bool more = true; more; ++prefix)
			{
				if (prefix == maxPrefix)
				{
					return Malformed(MalformedReason::OverCap);
				}
				if (prefix == size)
				{
					return { DecodeStatus::NeedMore, 0, MalformedReason::None };
				}
				length |= std::uint64_t{ data[prefix] & 0x7fu } << (7 * prefix);
				more = (data[prefix] & 0x80) != 0;
			}
			if (length > cap)
			{
				return Malformed(MalformedReason::OverCap);
			}
			// Only a varint with a redundant high byte ends in a zero byte.
			if (prefix > 1 && data[prefix - 1] == 0)
			{
				return Malformed(MalformedReason::BadLength);
			}
			if (size - prefix < length)
			{
				return { DecodeStatus::NeedMore, prefix + length,
					     MalformedReason::None };
			}
			if (!out.ParseFromArray(data + prefix, static_cast<int>(length)))
			{
				return Malformed(MalformedReason::ParseFailure);
			}
			// Fields the envelope doesn't know are packet ids from another
			// schema. Unknown fields inside a known packet are skipped.
			if (!out.GetReflection()->GetUnknownFields(out).empty())
			{
				return Malformed(MalformedReason::UnknownId);
			}
			if (out.packet_case() == Packet::PACKET_NOT_SET)
			{
				return Malformed(MalformedReason::NoPacket);
			}
			return { DecodeStatus::Complete, prefix + length,
				     MalformedReason::None };
		}

	} // namespace

	DecodeResult Decode(const std::uint8_t *data, std::size_t size,
	                    client::ClientPacket &out)
	{
		const DecodeResult result =
		    DecodeEnvelope(data, size, kClientPacketCap, out);
		if (result.status != DecodeStatus::Complete)
		{
			return result;
		}
		if (const Rules::Breach broken = ClientBounds().Broken(out);
		    broken.field != nullptr)
		{
			DecodeResult malformed = Malformed(broken.reason);
			malformed.field = FullName(*broken.field);
			return malformed;
		}
		return result;
	}

	DecodeResult Decode(const std::uint8_t *data, std::size_t size,
	                    server::ServerPacket &out)
	{
		return DecodeEnvelope(data, size, kServerPacketCap, out);
	}

	bool Encode(const client::ClientPacket &packet, std::string &out)
	{
		return EncodeEnvelope(packet, "client", kClientPacketCap, out);
	}

	bool Encode(const server::ServerPacket &packet, std::string &out)
	{
		return EncodeEnvelope(packet, "server", kServerPacketCap, out);
	}

	void AppendLengthPrefix(std::string &out, std::uint64_t length)
	{
		while (length >= 0x80)
		{
			out.push_back(static_cast<char>(length | 0x80));
			length >>= 7;
		}
		out.push_back(static_cast<char>(length));
	}

} // namespace icarus::protocol
