#pragma once
#include "base.hpp"

#include <string_view>
#include <algorithm>
#include <concepts>
#include <cassert>
#include <utility>
#include <vector>
#include <ranges>
#include <map>

// 2026-06-05

namespace p3::argparse
{
	struct default_number_predicate
	{
		template <character char_type>
		static constexpr bool validate(std::basic_string_view<char_type> string)
		{
			auto iter = string.begin();
			if (iter != string.end() && *iter == '-')
			{
				// consume one optional minus sign
				++iter;
			}
			return std::all_of(iter, string.end(), [](char_type c) { return c == '.' || c >= '0' && c <= '9'; });
		}

		static constexpr bool operator()(std::string_view string)
		{
			return validate<char>(string);
		}

		static constexpr bool operator()(std::wstring_view string)
		{
			return validate<wchar_t>(string);
		}
	};

	struct default_grouper_traits
	{
		template <character char_type>
		using unassigned_range_type = std::vector<std::basic_string_view<char_type>>;

		template <character char_type>
		using assigned_map_type = std::map<std::basic_string_view<char_type>,
			std::vector<unassigned_range_type<char_type>>>;
	};

	// handles the grouping of command line arguments
	// everything is entirely string_view based, any kind of typing needs to happen later.
	// note that alias name lookups stop after 1 step.
	template <typename container_traits = default_grouper_traits>
	struct argument_grouper
	{
	public:
		template <character char_type>
		struct result_type
		{
			using assigned_type   = container_traits::template assigned_map_type<char_type>;
			using unassigned_type = container_traits::template unassigned_range_type<char_type>;
			assigned_type assigned{};
			unassigned_type unassigned{};
		};

		template <character char_type>
		using default_alias_map_type = std::map<std::basic_string_view<char_type>, std::basic_string_view<char_type>>;

	private:
		// syntax is not unified across char types:
		// char:    argument.starts_with("--")
		// wchar_t: argument.starts_with(L"--")
		template <character char_type>
		static constexpr bool starts_with_dashes(std::basic_string_view<char_type> argument, std::size_t amount)
		{
			if (argument.size() < amount)
			{
				return false;
			}
			return std::ranges::all_of(argument.substr(0, amount), [](char_type c) { return c == '-'; });
		}

		template <character char_type, std::ranges::range alias_map_type, std::predicate<std::basic_string_view<char_type>> predicate_type>
		static constexpr result_type<char_type> group(string_view_span<char_type> args, const alias_map_type &aliases,
			predicate_type &&number_predicate)
		{
			using std::begin, std::end, std::empty;
			using string_view = std::basic_string_view<char_type>;

			const auto rename = [&aliases](std::basic_string_view<char_type> key)
			{
				const auto found = aliases.find(key);
				return (found == end(aliases)) ? key : found->second;
			};

			result_type<char_type> result{};
			std::vector<string_view> current_keys{};
			const auto create_slots = [&result, &current_keys]()
			{
				for (const string_view key : current_keys)
				{
					result.assigned[key].emplace_back();
				}
			};

			for (const string_view argument : args)
			{
				// large key argument
				if (starts_with_dashes(argument, 2))
				{
					current_keys = std::vector<string_view>{ rename(argument.substr(2)) };
					create_slots();
					continue;
				}
				// list of short key arguments, all treated equally
				if (starts_with_dashes(argument, 1) && !number_predicate(argument))
				{
					current_keys.clear();
					current_keys.reserve(argument.size() - 1);
					for (std::size_t i = 1; i < argument.size(); ++i)
					{
						const string_view part = argument.substr(i, 1);
						current_keys.push_back(rename(part));
					}
					create_slots();
					continue;
				}

				// value argument, without previously mentioned key argument
				if (current_keys.empty())
				{
					result.unassigned.push_back(argument);
					continue;
				}

				// value argument, which knows where to go
				for (const std::string_view key : current_keys)
				{
					auto &slot = result.assigned[key];
					assert(!empty(slot)); // guaranteed by create_slots
					slot.back().push_back(argument);
				}
			}
			return result;
		}

	public:
		template <std::ranges::range alias_map_type = default_alias_map_type<char>,
			std::predicate<std::string_view> predicate_type = default_number_predicate>
		static constexpr result_type<char> operator()(string_view_span<char> args, const alias_map_type &aliases = {},
			predicate_type &&number_predicate = {})
		{
			return group<char>(args, aliases, std::forward<predicate_type>(number_predicate));
		}

		template <std::ranges::range alias_map_type = default_alias_map_type<wchar_t>,
			std::predicate<std::string_view> predicate_type = default_number_predicate>
		static constexpr result_type<wchar_t> operator()(string_view_span<wchar_t> args, const alias_map_type &aliases = {},
			predicate_type &&number_predicate = {})
		{
			return group<wchar_t>(args, aliases, std::forward<predicate_type>(number_predicate));
		}

		// don't ask for operator()(basic_string_view cmdline).
		// it will never exist, because it breaks ownership and returns dangling string views.
		// it's your responsibility to save the result of make_arguments() in your outermost scope (probably main),
		// and pass view_arguments() of that into the machinery.
	};

	inline constexpr argument_grouper group{};
}