#pragma once
#include "container_concepts.hpp"
#include "value_parser.hpp"
#include "reflect.hpp"
#include "group.hpp"

#include <numeric>
#include <ranges>
#include <map>

// 2026-06-06

namespace p3::argparse
{
	struct default_structure_parser_traits
	{
		template <character char_type>
		using alias_map_type = std::map<std::basic_string_view<char_type>, std::basic_string_view<char_type>>;
	};

	template <reflectable struct_type, typename container_traits = default_structure_parser_traits, 
		typename grouper_traits = default_grouper_traits>
	struct structure_parser
	{
	private:
		template <character char_type, typename nested_range_type>
		static constexpr auto flatten_nested(const nested_range_type &nested, collision policy)
		{
			using std::size;
			assert(policy != collision::keep_nested);
			assert(policy != collision::error);
			assert(size(nested) > 1);

			string_view_vector<char_type> flattened{};
			if (policy == collision::take_first)
			{
				const auto &first = nested.front();
				flattened.reserve(size(first));
				std::ranges::copy(first, std::back_inserter(flattened));
			}
			else if (policy == collision::take_last)
			{
				const auto &last = nested.back();
				flattened.reserve(size(last));
				std::ranges::copy(last, std::back_inserter(flattened));
			}
			else if (policy == collision::concatenate)
			{
				static constexpr auto get_size = [](auto acc, auto &&inner) { return acc + size(inner); };
				const std::size_t total_size = std::accumulate(begin(nested), end(nested), std::size_t{}, get_size);
				flattened.reserve(total_size);
				std::ranges::copy(nested | std::views::join, std::back_inserter(flattened));
			}
			else
			{
				std::unreachable();
			}
			return flattened;
		}

		template <character char_type, std::ranges::range member_type, typename nested_range_type>
		static constexpr auto parse_nested(member_type &member, const nested_range_type &nested)
		{
			using value_type = std::ranges::range_value_t<member_type>;
			static constexpr value_parser<value_type, char_type> element_parser{};

			for (const auto &inner_range : nested)
			{
				if constexpr (back_pushable_range<member_type>)
				{
					member.push_back(element_parser(inner_range));
				}
				else if constexpr (insertable_range<member_type>)
				{
					member.insert(element_parser(inner_range));
				}
				else
				{
					throw std::logic_error{ "keep_nested: no suitable container found." };
				}
			}
		}

		template <character char_type>
		static constexpr auto collect_aliases(struct_type &object)
		{
			typename container_traits::template alias_map_type<char_type> aliases{};
			const auto collect_aliases = [&aliases]<typename member_type, typename semantic_type>
				(member_info<char_type, member_type, semantic_type> info)
			{
				if (info.names.empty())
				{
					throw std::logic_error{ "member has no associated name" };
				}
				if (info.names.size() < 2)
				{
					return;
				}

				auto iter = info.names.begin();
				const std::basic_string_view<char_type> name = *iter;
				for (++iter; iter != info.names.end(); ++iter)
				{
					if (aliases.contains(*iter))
					{
						throw std::logic_error{ "found overlapping argument name aliases" };
					}
					aliases[*iter] = name;
				}
			};
			// object.visit_members(collect_aliases);
			reflect<struct_type, char_type>(collect_aliases, object);
			return aliases;
		}

		template <character char_type, typename grouped_type>
		static constexpr void populate_members(struct_type &object, const grouped_type &grouped)
		{
			const auto populate = [&grouped]<typename member_type, typename semantic_type>
				(member_info<char_type, member_type, semantic_type> info)
			{
				static constexpr bool is_flag = std::same_as<member_type, bool>;
				static constexpr bool is_optional = optional_like<member_type>;

				static constexpr value_parser<member_type, char_type> member_parser{};

				using std::begin, std::end, std::empty, std::size;
				assert(!info.names.empty()); // verified in custom_collect_aliases()
				const std::basic_string_view<char_type> name = info.names.front();

				// search for our key in the map
				const auto found = grouped.assigned.find(name);
				if (found == end(grouped.assigned))
				{
					if (info.required)
					{
						std::string message{ "required argument " };
						append_literal(message, name);
						append_literal(message, " missing");
						throw std::logic_error{ std::move(message) };
					}
					return;
				}
				const auto &nested = found->second;
				assert(!empty(nested)); // p3::argparse::group() always allocates at least one empty vector inside.

				// mentions == 1: no collision resolve required
				if (size(nested) == 1)
				{
					const auto &values = nested.front();
					if (empty(values))
					{
						if constexpr (is_flag)
						{
							// here is the one special rule I needed to hardcode in somewhere.
							// a simply mentioned flag without associated value counts as set.
							info.member = true;
							return;
						}
						else if constexpr (is_optional)
						{
							// actually, make that two special rules.
							// std::optional will get a default constructed value.
							info.member = typename member_type::value_type{};
						}

						if (info.required)
						{
							std::string message{ "value for required argument " };
							append_literal(message, name);
							append_literal(message, " missing");
							throw std::logic_error{ std::move(message) };
						}
						// otherwise, keep it default initialized
						return;
					}
					info.member = member_parser(values);
					return;
				}

				// mentions > 0: this is where it gets interesting
				if (info.policy == collision::keep_nested)
				{
					if constexpr (std::ranges::range<member_type>)
					{
						parse_nested<char_type>(info.member, nested);
						return;
					}
					else
					{
						std::string message{ "member " };
						append_literal(message, name);
						append_literal(message, " is too shallow to flatten multiple mentions");
						throw std::logic_error{ std::move(message) };
					}
				}
				if (info.policy == collision::error)
				{
					std::string message{ "too many mentions of argument " };
					append_literal(message, name);
					append_literal(message, " found");
					throw std::logic_error{ std::move(message) };
				}

				// mental checkpoint
				assert(info.policy != collision::keep_nested);
				assert(info.policy != collision::error);

				const auto flattened = flatten_nested<char_type>(nested, info.policy);
				info.member = member_parser(flattened);
			};

			reflect<struct_type, char_type>(populate, object);
		}

		template <character char_type>
		static constexpr struct_type parse(string_view_span<char_type> arguments)
		{
			static constexpr argument_grouper<grouper_traits> group{};

			struct_type result{};
			const auto aliases = collect_aliases<char_type>(result);
			const auto grouped = group(arguments, aliases);
			populate_members<char_type>(result, grouped);
			return result;
		}

	public:
		static constexpr struct_type operator()(string_view_span<char> arguments)
		{
			return parse<char>(arguments);
		}

		static constexpr struct_type operator()(string_view_span<wchar_t> arguments)
		{
			return parse<wchar_t>(arguments);
		}

		// just as mentioned in group.hpp:
		// don't ask for operator()(basic_string_view cmdline).
		// it will dangle.
	};

	template <reflectable struct_type>
	inline constexpr structure_parser<std::remove_cvref_t<struct_type>> parse{};
}