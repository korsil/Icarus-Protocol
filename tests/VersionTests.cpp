#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

namespace
{

	namespace fs = std::filesystem;

	std::string Quoted(const fs::path &path)
	{
		return "\"" + path.string() + "\"";
	}

	void Run(const std::string &command)
	{
		INFO(command);
#ifdef _WIN32
		// cmd.exe drops the first and the last quote of a command line that
		// starts with one.
		REQUIRE(std::system(("\"" + command + "\"").c_str()) == 0);
#else
		REQUIRE(std::system(command.c_str()) == 0);
#endif
	}

	std::string Read(const fs::path &file)
	{
		std::ifstream in(file, std::ios::binary);
		REQUIRE(in);
		return { std::istreambuf_iterator<char>(in),
			     std::istreambuf_iterator<char>() };
	}

	void Write(const fs::path &file, const std::string &text)
	{
		std::ofstream out(file, std::ios::binary | std::ios::trunc);
		REQUIRE(out);
		out << text;
	}

	// Replaces every `from` in `file`, which has to hold at least one.
	void Replace(const fs::path &file, std::string_view from,
	             std::string_view to)
	{
		std::string text = Read(file);
		std::size_t at = text.find(from);
		REQUIRE(at != std::string::npos);
		for (; at != std::string::npos; at = text.find(from, at + to.size()))
		{
			text.replace(at, from.size(), to);
		}
		Write(file, text);
	}

	// Turns CRLF line endings into LF, or LF into CRLF.
	void SwapLineEndings(const fs::path &file)
	{
		const std::string text = Read(file);
		const bool crlf = text.find("\r\n") != std::string::npos;
		std::string swapped;
		for (const char c : text)
		{
			if (c == '\r')
			{
				continue;
			}
			if (c == '\n' && !crlf)
			{
				swapped += '\r';
			}
			swapped += c;
		}
		REQUIRE(swapped != text);
		Write(file, swapped);
	}

	// An empty directory of its own for each test case, kept after the run.
	fs::path Scratch(const char *name)
	{
		const fs::path dir = fs::path(ICARUS_PROTOCOL_SCRATCH) / name;
		fs::remove_all(dir);
		fs::create_directories(dir);
		return dir;
	}

	// A copy of the schema directory in `work`.
	fs::path CopyOfSchema(const fs::path &work)
	{
		const fs::path copy = work / "proto";
		fs::copy(ICARUS_PROTOCOL_SCHEMA_DIR, copy, fs::copy_options::recursive);
		return copy;
	}

	// The protocol version by its definition: the first 64 bits of a SHA-256
	// over the descriptor set protoc writes for the schema files in
	// `schemaDir`, with no source info and no imports, as 16 hex digits.
	std::string VersionOf(const fs::path &schemaDir, const fs::path &work)
	{
		const fs::path set = work / "schema.binpb";
		const fs::path sum = work / "schema.sha256";
		Run(Quoted(ICARUS_PROTOCOL_PROTOC) + " -I " + Quoted(schemaDir) + " " +
		    Quoted("--descriptor_set_out=" + set.string()) + " " +
		    ICARUS_PROTOCOL_SCHEMA);
		Run(Quoted(ICARUS_PROTOCOL_CMAKE) + " -E sha256sum " + Quoted(set) +
		    " > " + Quoted(sum));
		return Read(sum).substr(0, 16);
	}

	std::string Hex(std::uint64_t version)
	{
		char hex[17];
		std::snprintf(hex, sizeof hex, "%016" PRIx64, version);
		return hex;
	}

} // namespace

TEST_SUITE("unit")
{
	TEST_CASE("The protocol version is the first 64 bits of a SHA-256 over the "
	          "schema's descriptor set")
	{
		const fs::path work = Scratch("definition");
		CHECK(Hex(icarus::protocol::kProtocolVersion) ==
		      VersionOf(ICARUS_PROTOCOL_SCHEMA_DIR, work));
	}

	TEST_CASE("The short protocol version is the first 8 of its 16 hex digits")
	{
		CHECK(Hex(icarus::protocol::kProtocolVersion).substr(0, 8) ==
		      icarus::protocol::kProtocolVersionShort);
	}

	// The edits below go to Hello, whose text is frozen with its fields.
	TEST_CASE("Comments and formatting leave the protocol version as it is")
	{
		const fs::path work = Scratch("formatting");
		const std::string version = VersionOf(ICARUS_PROTOCOL_SCHEMA_DIR, work);
		const fs::path copy = CopyOfSchema(work);
		const fs::path client = copy / "icarus/protocol/client.proto";

		SUBCASE("Comments changed and added")
		{
			Replace(client, "// ", "// Edited. ");
			Replace(client, "message Hello {",
			        "/* A new comment. */ message Hello { // And another.");
		}
		SUBCASE("Whitespace changed")
		{
			Replace(client, "message Hello {", "message  Hello\n\n{");
			Replace(client, "fixed64 protocol_version = 1;",
			        "fixed64\tprotocol_version=1 ;");
		}
		SUBCASE("Line endings swapped") { SwapLineEndings(client); }

		CHECK(VersionOf(copy, work) == version);
	}

	TEST_CASE("Renaming, renumbering or retyping a field changes the protocol "
	          "version")
	{
		const fs::path work = Scratch("field");
		const std::string version = VersionOf(ICARUS_PROTOCOL_SCHEMA_DIR, work);
		const fs::path copy = CopyOfSchema(work);
		const fs::path client = copy / "icarus/protocol/client.proto";

		SUBCASE("Renamed")
		{
			Replace(client, "fixed64 protocol_version = 1;",
			        "fixed64 schema_version = 1;");
		}
		SUBCASE("Renumbered")
		{
			Replace(client, "fixed64 protocol_version = 1;",
			        "fixed64 protocol_version = 2;");
		}
		SUBCASE("Retyped")
		{
			Replace(client, "fixed64 protocol_version = 1;",
			        "uint64 protocol_version = 1;");
		}

		CHECK(VersionOf(copy, work) != version);
	}
}
