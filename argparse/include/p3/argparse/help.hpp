#pragma once

#include "type_formatter.hpp"
#include "reflect.hpp"

#include <algorithm>
#include <iterator>
#include <cassert>
#include <format>
#include <ranges>
#include <vector>
#include <vector>
#include <array>
#include <print>

// 2026-06-08

namespace p3::argparse
{
	// I'm aware, std::print doesn't care about wide characters.
	// this will be changed later to use std::cout and std::wcout.
	template <character char_type>
	struct default_table_printer
	{
		static constexpr void print_cell(std::basic_string_view<char_type> content, std::size_t width)
		{
			std::print("{0:<{1}}", content, width);
		}

		static constexpr void print_gap(std::size_t width)
		{
			std::print("{0:<{1}}", "", width);
		}

		static constexpr void print_newline()
		{
			std::println();
		}
	};


	template <character char_type>
	using help_row_type = std::array<std::basic_string<char_type>, 2>;

	using help_width_type = std::array<std::size_t, 2>;

	template <character char_type, std::size_t columns>
	struct help_table
	{
		using string_type = std::basic_string<char_type>;
		using row_type = std::array<string_type, columns>;
		using width_type = std::array<std::size_t, columns>;

		width_type column_widths{};
		std::vector<row_type> rows{};

		constexpr void push_back(row_type &&row)
		{
			for (auto &&[width, cell] : std::views::zip(column_widths, row))
			{
				width = std::max<std::size_t>(width, cell.size());
			}
			rows.push_back(std::move(row));
		}
	};

	template <character char_type>
	struct argument_info
	{
		using string_type = std::basic_string<char_type>;
		using entry_type = std::vector<string_type>;
		entry_type aliases{};           // already --formatted
		entry_type parameters{};        // already <formatted>
		entry_type description_lines{}; // split by '\n'
	};


	/*
		--help, -?:         show help.
							quits on use.
		--input, -i <file>: my input file.
	*/
	struct listed_table_layout
	{
		template <character char_type, std::ranges::range argument_list_type>
		static constexpr help_table<char_type, 2> make_table(argument_list_type &&arguments)
		{
			using string_type = std::basic_string<char_type>;

			help_table<char_type, 2> result{};
			for (argument_info<char_type> &argument : arguments)
			{
				// "--input, -i <file>"
				string_type usage{};
				bool first = true;
				for (const auto &alias : argument.aliases)
				{
					if (!std::exchange(first, false))
					{
						append_literal(usage, ", ");
					}
					append_literal(usage, alias);
				}
				for (const auto &param : argument.parameters)
				{
					append_literal(usage, " ");
					append_literal(usage, param);
				}
				if (!argument.description_lines.empty())
				{
					append_literal(usage, ":");
				}

				auto desc_iter = argument.description_lines.begin();
				if (desc_iter == argument.description_lines.end())
				{
					result.push_back({ std::move(usage), string_type{} });
					continue;
				}
				else
				{
					result.push_back({ std::move(usage), std::move(*desc_iter) });
					++desc_iter;
				}

				for (; desc_iter != argument.description_lines.end(); ++desc_iter)
				{
					result.push_back({ string_type{}, std::move(*desc_iter) });
				}
			}
			return result;
		}
	};

	/*
		--help:         show help.
						quits on use.
		-?:             (same as --help)
		--input <file>: my input file.
		-i <file>:      (same as --input)
	*/
	struct stacked_table_layout
	{
		// basically, put what help_formatter::make_stacked_table() does here.
		template <character char_type, std::ranges::range argument_list_type>
		static constexpr help_table<char_type, 2> make_table(argument_list_type &&arguments)
		{
			using string_type = std::basic_string<char_type>;

			help_table<char_type, 2> result{};
			for (argument_info<char_type> &argument : arguments)
			{
				auto alias_iter = argument.aliases.begin();
				auto desc_iter = argument.description_lines.begin();

				// "--input <file>:"
				string_type usage{};
				if (alias_iter != argument.aliases.end())
				{
					usage = *alias_iter;
				}
				for (const auto &param : argument.parameters)
				{
					append_literal(usage, " ");
					append_literal(usage, param);
				}
				if (!argument.description_lines.empty())
				{
					append_literal(usage, ":");
				}

				// first iteration:
				// --input <file>: lorem ipsum
				//                 dolor sid amet
				if (desc_iter == argument.description_lines.end())
				{
					result.push_back({ std::move(usage), string_type{} });
				}
				else
				{
					result.push_back({ std::move(usage), std::move(*desc_iter) });
					++desc_iter;
				}

				// finish the description block
				for (; desc_iter != argument.description_lines.end(); ++desc_iter)
				{
					result.push_back({ string_type{}, std::move(*desc_iter) });
				}

				if (alias_iter == argument.aliases.end())
				{
					continue;
				}

				// "(alias of --input)"
				string_type reference = string_from_literal<char_type>("(alias of ");
				append_literal(reference, *alias_iter);
				append_literal(reference, ")");
				++alias_iter;

				// 2-nth iteration:
				// -i:             (alias of --input)
				for (; alias_iter != argument.aliases.end(); ++alias_iter)
				{
					result.push_back({ std::move(*alias_iter), reference });
				}
			}
			return result;
		}
	};

	/*
		--help, -?
			show help.
			quits on use.

		--input, -i <file>
			my input file.
	*/
	struct man_page_layout
	{

	};


	template <character char_type, visitable_struct struct_type, typename layout_type>
	struct help_formatter
	{
		using string_view_type = std::basic_string_view<char_type>;
		using string_type = std::basic_string<char_type>;

		static constexpr string_type argument_name(string_view_type raw_name, bool colon = false)
		{
			assert(raw_name.size() > 0);
			auto result = string_from_literal<char_type>(raw_name.size() == 1 ? "-" : "--");
			append_literal(result, raw_name);
			if (colon)
			{
				append_literal(result, ":");
			}
			return result;
		}

		static constexpr std::vector<string_type> split_description(string_view_type description)
		{
			std::vector<string_type> result{};
			while (true)
			{
				const auto found = description.find('\n');
				if (found == description.npos)
				{
					result.emplace_back(description);
					break;
				}
				result.emplace_back(description.substr(0, found));
				description = description.substr(found + 1);
			}
			return result;
		}

		static constexpr auto collect_arguments()
		{
			std::vector<argument_info<char_type>> result{};

			const auto register_argument = [&result]<typename member_type, typename semantic_type>
				(member_info<char_type, member_type, semantic_type> info)
			{
				static constexpr type_formatter<semantic_type, char_type> formatter{};
				const auto format_name = [](string_view_type name) { return argument_name(name); };

				argument_info<char_type> arg{};
				arg.description_lines = split_description(info.description);
				arg.aliases.resize(info.names.size());
				std::ranges::transform(info.names, arg.aliases.begin(), format_name);
				for (const auto &param : formatter.singular())
				{
					auto formatted = string_from_literal<char_type>("<");
					append_literal(formatted, param);
					append_literal(formatted, ">");
					arg.parameters.push_back(std::move(formatted));
				}
				result.push_back(std::move(arg));
			};

			struct_type specifications{};
			reflect<struct_type, char_type>(register_argument, specifications);
			return result;
		}

		template <typename printer_type = default_table_printer<char_type>>
		static constexpr void operator()(printer_type &&printer = {})
		{
			const auto data = layout_type::template make_table<char_type>(collect_arguments());
			for (const auto &row : data.rows)
			{
				for (auto &&[cell, width] : std::views::zip(row, data.column_widths))
				{
					printer.print_cell(cell, width);
					printer.print_gap(1);
				}
				printer.print_newline();
			}
		}
	};

	template <visitable_struct struct_type, typename layout_type = listed_table_layout, character char_type = char>
	inline constexpr help_formatter<char_type, struct_type, layout_type> print_help{};
}