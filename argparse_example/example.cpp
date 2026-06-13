#include <p3/argparse/argparse.hpp>

#include <ranges>
#include <print>
#include <map>

struct arguments
{
	bool print_help{};
	std::size_t verbosity_level{};
	std::vector<std::filesystem::path> input_files{};
	std::filesystem::path output_file{};

	template <typename self_type, typename visitor_type>
	constexpr void visit_members(this self_type &self, visitor_type &&visit)
	{
		using namespace p3::argparse;
		visit(name_member<roles::flag>(self.print_help, { "help", "?" }, "prints this help screen and quits."));
		visit(name_member<std::vector<roles::file>>(self.input_files, { "input", "i" }, "input files."));
		visit(name_member<roles::file>(self.input_files, { "output", "o" }, "output file.\nwill be created, if not existent."));
		visit(name_member<roles::level>(self.verbosity_level, { "verbosity", "v" }, "how much the program will scream at you."));
	}
};

int main(int argc, char **argv)
{
	const auto args = p3::argparse::make_arguments(argc, argv, 1); // 1 skips executable name
	const auto config = p3::argparse::parse<arguments>(args);

	if (config.print_help)
	{
		std::println("This is just an example program for argument parsing. It just prints a structured representation of the arguments.");
		std::println("None of these arguments are actually in use, though. This just demonstrates the generated help screen.");
		std::println();
		p3::argparse::print_help<arguments>();
		return 0;
	}

	// at this point, just run your regular program.

	// below is some code to print whatever has been seen in the command line:

	// collecting aliases.
	// thinking about it, it would probably be nice to provide a function for that.
	std::map<std::string_view, std::string_view> aliases{};
	config.visit_members([&aliases](auto &&info)
	{
		if (info.names.size() < 2)
		{
			return;
		}
		auto iter = info.names.begin();
		const std::string_view canonical = *iter++;
		for (; iter != info.names.end(); ++iter)
		{
			aliases[*iter] = canonical;
		}
	});

	const auto grouped = p3::argparse::group(args, aliases);
	if (!grouped.unassigned.empty())
	{
		std::println("unassigned arguments:");
		for (const std::string_view argument : grouped.unassigned)
		{
			std::println("- {}", argument);
		}
		std::println();
	}
	for (const auto &[argument, values] : grouped.assigned)
	{
		// values is a vector of vectors.
		std::println("argument {}{}:", (argument.size() == 1 ? "-" : "--"), argument);

		for (const auto &[index, mentions] : values | std::views::enumerate)
		{
			std::println(" `-> mention {}:", index);
			for (const auto &value : mentions)
			{
				std::println("     `-> {}", value);
			}
		}
		std::println();
	}
}