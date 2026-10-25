#pragma once

#include <icarus/protocol/Codec.h>

#include <google/protobuf/descriptor.h>
#include <google/protobuf/message.h>

#include <cstddef>
#include <optional>
#include <set>
#include <unordered_map>
#include <vector>

namespace icarus::protocol
{

	// The rules the codec holds packets to, read from the schema once: one
	// table for each message type under a root type, listing the fields to
	// check. A type with nothing to check has an empty table, so a walk skips
	// it.
	class Rules
	{
	  public:
		enum class Kind
		{
			// What Decode holds a client packet to: each field's bounds
			// (options.proto), finite floats, enum values other than 0 that
			// the schema knows, and strings without control bytes.
			Bounds,
			// What Encode holds every packet to: valid UTF-8 in each string.
			Text
		};

		// A field that breaks a rule, and the reason Decode gives for it:
		// ControlByte for a control byte in a string, ParseFailure for a
		// string that isn't valid UTF-8, OutOfBounds for the rest.
		struct Breach
		{
			const google::protobuf::FieldDescriptor *field = nullptr;
			MalformedReason reason = MalformedReason::None;
		};

		Rules(const google::protobuf::Descriptor *root, Kind kind);

		// The first field of `message`, or of a message inside it, that
		// breaks a rule. Its field is null when every field keeps them, and
		// for a type outside the root.
		Breach Broken(const google::protobuf::Message &message) const;

	  private:
		struct Rule
		{
			const google::protobuf::FieldDescriptor *field = nullptr;
			// repeated
			std::optional<std::size_t> maxCount;
			// string and bytes
			std::optional<std::size_t> maxBytes;
			// string
			bool utf8 = false;
			bool noControlBytes = false;
			// Numbers. Floats and doubles are finite with no option.
			bool finite = false;
			std::optional<double> min;
			std::optional<double> max;
			std::optional<double> below;
			// Enums: a value other than 0 that the schema knows, with no
			// option.
			bool knownEnum = false;

			bool Checks() const;
			bool Keeps(double number) const;
		};

		Rule RuleFor(const google::protobuf::FieldDescriptor &field) const;
		// Fills the table of `type` and of the types inside it. True when
		// `type` has something to check.
		bool Add(const google::protobuf::Descriptor *type,
		         std::set<const google::protobuf::Descriptor *> &filling);
		Breach Broken(const Rule &rule,
		              const google::protobuf::Message &message,
		              int index) const;

		Kind kind_;
		std::unordered_map<const google::protobuf::Descriptor *,
		                   std::vector<Rule>>
		    tables_;
	};

} // namespace icarus::protocol
