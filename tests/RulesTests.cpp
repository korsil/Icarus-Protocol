#include "Rules.h"

#include <icarus/protocol/test/values.pb.h>

#include <doctest/doctest.h>

#include <limits>
#include <string>

// The rules Decode holds client packets to, on the tests' own schema: kinds
// of field that no slice client packet has, a repeated field, an enum and a
// message inside one of its own type. Decode takes only a ClientPacket, so
// these cases reach Rules directly; once a client packet has such a field,
// its case belongs in BoundsTests, through Decode.
namespace
{

	using icarus::protocol::Rules;
	using icarus::protocol::test::Values;

	// Every field keeps its rules.
	Values Kept()
	{
		Values values;
		values.set_speed(1.5f);
		values.set_colour(icarus::protocol::test::COLOUR_RED);
		return values;
	}

	std::string BrokenIn(const Values &values)
	{
		static const Rules rules(Values::descriptor(), Rules::Kind::Bounds);
		const google::protobuf::FieldDescriptor *broken =
		    rules.Broken(values).field;
		return broken == nullptr ? "" : std::string(broken->full_name());
	}

} // namespace

TEST_SUITE("unit")
{
	TEST_CASE("A float that isn't finite breaks a rule with no bound declared")
	{
		Values values = Kept();
		CHECK(BrokenIn(values) == "");

		SUBCASE("NaN")
		{
			values.set_speed(std::numeric_limits<float>::quiet_NaN());
		}
		SUBCASE("Infinite")
		{
			values.set_speed(std::numeric_limits<float>::infinity());
		}
		SUBCASE("Minus infinite")
		{
			values.set_speed(-std::numeric_limits<float>::infinity());
		}
		CHECK(BrokenIn(values) == "icarus.protocol.test.Values.speed");
	}

	TEST_CASE("An enum value of 0, or one the schema doesn't know, breaks a "
	          "rule with no bound declared")
	{
		Values values = Kept();
		values.set_colour(icarus::protocol::test::COLOUR_GREEN);
		CHECK(BrokenIn(values) == "");

		SUBCASE("0")
		{
			values.set_colour(icarus::protocol::test::COLOUR_UNSPECIFIED);
		}
		SUBCASE("Unknown")
		{
			// Enums are open in edition 2024, so a parsed packet keeps a
			// value the schema doesn't know.
			values.set_colour(static_cast<icarus::protocol::test::Colour>(3));
		}
		CHECK(BrokenIn(values) == "icarus.protocol.test.Values.colour");
	}

	TEST_CASE("A repeated field holds at most its maximum count")
	{
		Values values = Kept();
		values.add_colours(icarus::protocol::test::COLOUR_RED);
		values.add_colours(icarus::protocol::test::COLOUR_GREEN);
		*values.add_children() = Kept();
		*values.add_children() = Kept();
		CHECK(BrokenIn(values) == "");

		SUBCASE("A number")
		{
			values.add_colours(icarus::protocol::test::COLOUR_RED);
			CHECK(BrokenIn(values) == "icarus.protocol.test.Values.colours");
		}
		SUBCASE("A message")
		{
			*values.add_children() = Kept();
			CHECK(BrokenIn(values) == "icarus.protocol.test.Values.children");
		}
	}

	TEST_CASE("Each element of a repeated field keeps the rules, and so does "
	          "each message inside")
	{
		Values values = Kept();
		*values.add_children() = Kept();
		*values.add_children() = Kept();

		SUBCASE("An enum element")
		{
			values.add_colours(icarus::protocol::test::COLOUR_RED);
			values.add_colours(icarus::protocol::test::COLOUR_UNSPECIFIED);
			CHECK(BrokenIn(values) == "icarus.protocol.test.Values.colours");
		}
		SUBCASE("A message inside one of its own type")
		{
			values.mutable_children(1)->set_speed(
			    std::numeric_limits<float>::quiet_NaN());
			CHECK(BrokenIn(values) == "icarus.protocol.test.Values.speed");
		}
	}
}
