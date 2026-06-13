#pragma once

#include "base.hpp"
#include "container_concepts.hpp"

#include <type_traits>
#include <string_view>
#include <filesystem>
#include <algorithm>
#include <stdexcept>
#include <concepts>
#include <charconv>
#include <variant>
#include <limits>
#include <string>
#include <ranges>
#include <tuple>
#include <array>
#include <span>

#ifdef __cpp_impl_reflection
#include <meta>
#endif

/*
	value parsers take from string_view_span. 

	customize::value_parser<T, C>::parse_into()
	(span<string_view>, T&) -> (success, span<string_view>)
	consumes the span piece by piece

	parser wrapper: generates 
	T value_parser<T, C>::operator()(span<string_view>)
	bool value_parser<T, C>::operator()(span<string_view>, T&)
*/

// 2026-06-06

namespace p3::argparse
{
	// customize namespace: "you are invited to introduce your own specializations"
	namespace customize
	{
		/*
			specialize this struct for your own custom types:

			static constexpr value_parser_result<char_type> parse_into(string_view_span<char_type> source, value_type &value)
			{
				if (fail)
				{
					return { false, source };
				}
				value = something(); // consumed n tokens
				return { true, source.subspan(n) };
			}

		*/
		template <typename value_type, character char_type>
		struct value_parser;
	}

	template <character char_type>
	struct value_parser_result
	{
		bool success{};
		string_view_span<char_type> remaining{};
		// future: might park optional error diagnostics data in here.

		// chainable (monadic?) interface for underlying types
		// ignores further attempts once success == false
		template <typename value_type>
		constexpr value_parser_result<char_type> and_then_parse(value_type &value, 
			const customize::value_parser<value_type, char_type> &parser = {}) const
		{
			if (!success)
			{
				return *this;
			}
			return parser.parse_into(remaining, value);
		}
	};


	template <typename parser_type, typename value_type, typename char_type = char,
		typename source_type = string_view_span<char_type>>
	concept implemented_value_parser = character<char_type>
		&& std::constructible_from<parser_type>
		&& requires (value_type &value, source_type source)
	{
		{ parser_type::parse_into(source, value) } -> std::same_as<value_parser_result<char_type>>;
	};

	template <typename value_type, typename char_type = char>
	concept value_parsable = implemented_value_parser<customize::value_parser<value_type, char_type>, value_type, char_type>;

	template <typename value_type, typename char_type>
	concept from_chars_parsable = requires (const char_type * ptr, value_type & value)
	{
		{ std::from_chars(ptr, ptr, value) } -> std::same_as<std::from_chars_result>;
	};


	// wraps customize::value_parser
	template <typename value_type, character char_type = char>
		requires (value_parsable<value_type, char_type>)
	struct value_parser
	{
		static constexpr customize::value_parser<value_type, char_type> underlying{};

		static constexpr bool operator()(string_view_span<char_type> source, value_type &value)
		{
			value_type result{};
			const auto [success, leftover] = underlying.parse_into(source, result);
			if (success && leftover.empty())
			{
				value = std::move(result);
				return true;
			}
			return false;
		}

		static constexpr value_type operator()(string_view_span<char_type> source)
		{
			value_type result{};
			const auto [success, leftover] = underlying.parse_into(source, result);
			if (success && leftover.empty())
			{
				return result;
			}

#ifdef __cpp_impl_reflection
			// todo: use reflection
			const std::string type_name = typeid(value_type).name();
#else
			const std::string type_name = typeid(value_type).name();
#endif
			if (!success)
			{
				throw std::invalid_argument
				{
					"p3::argparse::value_parser could not parse type " 
					+ type_name + ". reason: formatting." 
				};
			}
			throw std::out_of_range
			{
				"p3::argparse::value_parser could not parse type "
					+ type_name + ". reason: not everything got consumed."
			};
		}
	};


	// bool: is true if just named, or can alternatively explicitly be set via keywords.
	template <character char_type>
	struct customize::value_parser<bool, char_type>
	{
		using pair_type = std::pair<std::string_view, std::string_view>;
		static constexpr std::array keywords
		{
			pair_type{ "false",   "true"   },
			pair_type{ "0",       "1"      },
			pair_type{ "no",      "yes"    },
			pair_type{ "f",       "t"      },
			pair_type{ "n",       "y"      },
			pair_type{ "disable", "enable" },
		};

		static constexpr bool matches(std::string_view option, std::basic_string_view<char_type> string)
		{
			static constexpr auto to_lower = [](char_type c)
			{
				const bool capital = (c >= 'A' && c <= 'Z');
				return c | (32 * capital);
			};
			return std::ranges::equal(option, string | std::views::transform(to_lower));
		}

		static constexpr value_parser_result<char_type> parse_into(string_view_span<char_type> source, bool &value)
		{
			if (source.empty())
			{
				// technically, it's enough for boolean flags to show up for arguments
				// however, since this is also a recursive parser (where parts of structs can be parser)
				// we can't easily do that in there.
				// we'll need to do a special case inside the actual argument parser machinery.
				return { false, source };
			}
			for (const auto &[false_keyword, true_keyword] : keywords)
			{
				if (matches(false_keyword, source.front()))
				{
					value = false;
					return { true, source.subspan(1) };
				}
				if (matches(true_keyword, source.front()))
				{
					value = true;
					return { true, source.subspan(1) };
				}
			}
			return { false, source };
		}
	};

	// primitive types. all integrals and floating point values
	template <character char_type, from_chars_parsable<char_type> value_type>
	struct customize::value_parser<value_type, char_type>
	{
		static constexpr value_parser_result<char_type> parse_into(string_view_span<char_type> source, value_type &value)
		{
			if (source.empty())
			{
				return { false, source };
			}

			auto string = source.front();
			const char_type *begin = string.data();
			const char_type *end = string.data() + string.size();

			value_type result{};
			const auto parsed = std::from_chars(begin, end, result);
			if (parsed.ptr != end || parsed.ec != std::errc{})
			{
				return { false, source };
			}
			value = result;
			return { true, source.subspan(1) };
		}
	};

	// enum types
	template <typename value_type, character char_type>
		requires (std::is_enum_v<value_type>)
	struct customize::value_parser<value_type, char_type>
	{
		using underlying_type = std::underlying_type_t<value_type>;
		static constexpr customize::value_parser<underlying_type, char_type> underlying{};

		static constexpr value_parser_result<char_type> parse_into(string_view_span<char_type> source, value_type &value)
		{
			if (source.empty())
			{
				return { false, source };
			}

#ifdef __cpp_impl_reflection
			// reflect over all the names and compare them to string
			// untested code, so commented out.

			/*
			const auto string = source.front();
			template for (constexpr auto enum_entry : std:define_static_array(std::meta::enumerators_of(^^value_type)))
			{
				if (string == std::meta::identifier_of(enum_entry))
				{
					value = [: enum_entry :];
					return { true, source.subspan(1) };
				}
			}
			*/
#endif

			// delegate to the underlying parser for numeric values
			underlying_type result{};
			const auto parse_result = underlying.parse_into(source, result);
			if (parse_result.success)
			{
				value = static_cast<value_type>(result);
			}
			return parse_result;
		}
	};


	// string
	template <character string_char_type, typename traits_type, typename allocator_type, character char_type>
	struct customize::value_parser<std::basic_string<string_char_type, traits_type, allocator_type>, char_type>
	{
		using string_type = std::basic_string<string_char_type, traits_type, allocator_type>;
		using src_limits = std::numeric_limits<char_type>;
		using dst_limits = std::numeric_limits<string_char_type>;
		static constexpr bool performs_narrow_cast = (src_limits::min)() < (dst_limits::min)() 
			|| (src_limits::max)() > (dst_limits::max)();

		static constexpr bool converts_losslessly(char_type c)
		{
			return c >= (dst_limits::min)() && c <= (dst_limits::max)();
		}

		static constexpr value_parser_result<char_type> parse_into(string_view_span<char_type> source, string_type &value)
		{
			if (source.empty())
			{
				return { false, source };
			}

			const auto string = source.front();
			if constexpr (performs_narrow_cast)
			{
				string_type result(string.size(), string_char_type{});
				for (auto &&[src, dst] : std::views::zip(string, result))
				{
					if (!converts_losslessly(src))
					{
						return { false, source };
					}
					dst = src;
				}
				value = std::move(result);
				return { true, source.subspan(1) };
			}
			else
			{
				value.resize(string.size());
				std::ranges::copy(string, value.begin());
				return { true, source.subspan(1) };
			}
		}
	};

	// string view. handle with care. this is fine, as long as the original argument vector is still intact.
	// so don't use it when split() was involved on-the-fly.
	template <character char_type>
	struct customize::value_parser<std::basic_string_view<char_type>, char_type>
	{
		using string_type = std::basic_string_view<char_type>;

		static constexpr value_parser_result<char_type> parse_into(string_view_span<char_type> source, string_type &value)
		{
			if (source.empty())
			{
				return { false, source };
			}
			value = source.front();
			return { true, source.subspan(1) };
		}
	};


	// file path
	template <character char_type>
	struct customize::value_parser<std::filesystem::path, char_type>
	{
		using string_type = std::filesystem::path::string_type;
		static constexpr customize::value_parser<string_type, char_type> string_parser{};

		static constexpr value_parser_result<char_type> parse_into(string_view_span<char_type> source, 
			std::filesystem::path &value)
		{
			string_type buffer{};
			const auto parse_result = string_parser.parse_into(source, buffer);
			if (!parse_result.success)
			{
				return { false, source };
			}
			value = std::filesystem::path{ std::move(buffer) };
			return { true, source.subspan(1) };
		}
	};

	
	// std::optional. can take 0 or 1 value
	template <typename value_type, character char_type>
	struct customize::value_parser<std::optional<value_type>, char_type>
	{
		static constexpr customize::value_parser<value_type, char_type> underlying_parser{};

		static constexpr value_parser_result<char_type> parse_into(string_view_span<char_type> source, 
			std::optional<value_type> &value)
		{
			if (source.empty())
			{
				value = std::nullopt;
				return { true, source };
			}

			value_type result{};
			auto result_state = underlying_parser.parse_into(source, result);
			if (!result_state.success)
			{
				return { false, source };
			}

			value = result;
			return result_state;
		}
	};


	// std::variant. tries each and takes the first one that passes.
	// fails otherwise.
	template <typename ...value_types, character char_type>
	struct customize::value_parser<std::variant<value_types...>, char_type>
	{
		static constexpr value_parser_result<char_type> parse_into(string_view_span<char_type> source,
			std::variant<value_types...> &value)
		{
			value_parser_result<char_type> final_state { false, source };
			const bool try_parsing = [&]<typename value_type>
				(const value_parser<value_type, char_type> &formatter)
			{
				value_type result{};
				final_state = formatter.parse_into(source, result);
				if (final_state.success)
				{
					value = result;
				}
				// false on success short-circuits the && below.
				return !final_state.success;
			};

			(try_parsing(value_parser<value_types, char_type>{}) && ...);
			return final_state;
		}
	};



	// structured/tuple type. this also includes std::array.
	template <tuple_like value_type, character char_type>
	struct customize::value_parser<value_type, char_type>
	{
		static constexpr std::make_index_sequence<std::tuple_size<value_type>::value> index_sequence{};

		static constexpr value_parser_result<char_type> parse_into(string_view_span<char_type> source, value_type &value)
		{
			value_type result_value{};
			value_parser_result<char_type> result_state{ true, source };
			const auto visit = [&] <std::size_t ...indices>(std::index_sequence<indices...>)
			{
				const auto parse = [&]<typename element_type>(element_type &element)
				{
					static constexpr customize::value_parser<element_type, char_type> value_parser{};
					result_state = value_parser.parse_into(result_state.leftover, element);
					return result_state.success;
				};
				// using the short-circuit behavior for early exit
				return (parse(std::get<indices>(result_value)) && ...);
			};
			visit(index_sequence);

			if (!result_state.success)
			{
				return { false, source };
			}
			value = std::move(result_value);
			return result_state;
		}
	};


	// range with push_back
	template <back_pushable_range range_type, character char_type>
		requires (!tuple_like<range_type>)
	struct customize::value_parser<range_type, char_type>
	{
		using value_type = std::ranges::range_value_t<range_type>;
		static constexpr customize::value_parser<value_type, char_type> element_parser{};

		static constexpr value_parser_result<char_type> parse_into(string_view_span<char_type> source, range_type &range)
		{
			range_type result{};
			while (!source.empty())
			{
				value_type element{};
				const auto parse_result = element_parser.parse_into(source, element);
				if (!parse_result.success)
				{
					return { false, source };
				}
				source = parse_result.remaining;
				result.push_back(std::move(element));
			}
			range = std::move(result);
			return { true, source };
		}
	};


	// associative map types with operator[]
	template <associative_range map_type, character char_type>
		requires (!tuple_like<map_type> && !back_pushable_range<map_type>)
	struct customize::value_parser<map_type, char_type>
	{
		using key_type = map_type::key_type;
		using mapped_type = map_type::mapped_type;

		static constexpr customize::value_parser<key_type, char_type> key_parser{};
		static constexpr customize::value_parser<mapped_type, char_type> mapped_parser{};

		static constexpr value_parser_result<char_type> parse_into(string_view_span<char_type> source, map_type &map)
		{
			using std::begin, std::end;
			map_type result{};
			value_parser_result<char_type> result_state{ true, source };
			while (!result_state.remaining.empty())
			{
				key_type key{};
				result_state = key_parser.parse_into(result_state.remaining, key);
				if (!result_state.success)
				{
					return { false, source };
				}

				mapped_type value{};
				result_state = mapped_parser.parse_into(result_state.remaining, value);
				if (!result_state.success)
				{
					return { false, source };
				}

				const auto found = result.find(key);
				if (found != end(result))
				{
					return { false, source };
				}
				result[std::move(key)] = std::move(value);
			}
			map = std::move(result);
			return result_state;
		}
	};


	// range with insert: set types
	template <insertable_range range_type, character char_type>
		requires (!tuple_like<range_type> && !back_pushable_range<range_type> && !associative_range<range_type>)
	struct customize::value_parser<range_type, char_type>
	{
		using value_type = std::ranges::range_value_t<range_type>;
		static constexpr customize::value_parser<value_type, char_type> underlying{};

		static constexpr value_parser_result<char_type> parse_into(string_view_span<char_type> source, range_type &range)
		{
			range_type result{};
			while (!source.empty())
			{
				value_type element{};
				const auto parse_result = underlying.parse_into(source, element);
				if (!parse_result.success)
				{
					return { false, source };
				}
				source = parse_result.leftover;
				const auto [iter, success] = result.insert(std::move(element));
				if (!success)
				{
					return { false, source };
				}
			}
			range = std::move(result);
			return { true, source };
		}
	};
}