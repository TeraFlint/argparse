#pragma once

/*
	gives a representative name for a type.
	{s} means singular
	{p} means plural

	dynamic range -> {"list of {p}"} / "lists of {p}"
	array -> {"list of 3 {p}"} / "lists of 3 {p}"
	map -> {"map of {p} to {p}"} / "maps of {p} to {p}"
	tuple/array
		-> size == 1:  delegate to single type
		-> diff types: {"{s}", "{s}", "{s}"} / {"tuples of {s}, {s}, {s}"}
*/

#include "base.hpp"
#include "container_concepts.hpp"
#include "string_functions.hpp"

#include <string_view>
#include <filesystem>
#include <algorithm>
#include <concepts>
#include <optional>
#include <variant>
#include <utility>
#include <cstddef>
#include <cstdint>
#include <string>
#include <tuple>
#include <array>

// 2026-06-07

namespace p3::argparse
{
	// customize namespace: "you are invited to introduce your own specializations"
	namespace customize
	{
		/*
			specialize this struct for your own custom types:

			static constexpr singular_names<char_type, 1> singular() { return { "foo" }; }
			static constexpr plural_name<char_type> plural() { return "foos"; }

			// optional: provide a name when it's not inside another type. will override singular().
			// currently only used to make flag values disappear, it's unclear if it has any other uses.
			static constexpr singular_names<char_type, 1> singular_standalone() { return { "foo_" }; }
		*/
		template <typename value_type, character char_type>
		struct type_formatter;
	}

	template <typename range_type, typename char_type>
	concept static_string_range = std::ranges::range<range_type>
		&& std::same_as<std::ranges::range_value_t<range_type>, std::basic_string<char_type>>
		&& requires
	{
		typename std::integral_constant<std::size_t, std::tuple_size_v<range_type>>;
	};

	template <typename formatter_type, typename value_type, typename char_type = char>
	concept implemented_type_formatter = character<char_type> 
		&& std::constructible_from<formatter_type>
		&& requires
	{
		{ formatter_type::singular() } -> static_string_range<char_type>;
		{ formatter_type::plural()   } -> std::same_as<std::basic_string<char_type>>;
	};

	template <typename value_type, typename char_type = char>
	concept type_formattable = implemented_type_formatter<customize::type_formatter<value_type, char_type>, value_type, char_type>;


	template <typename value_type, typename char_type = char>
	concept standalone_type_formattable = type_formattable<value_type, char_type>
		&& requires
	{
		{ customize::type_formatter<value_type, char_type>::singular_standalone() } -> static_string_range<char_type>;
	};


	template <character char_type>
	using plural_name = std::basic_string<char_type>;

	template <character char_type, std::size_t size = 1>
	using singular_names = std::array<plural_name<char_type>, size>;


	// "user-facing" formatter.
	template <typename value_type, character char_type = char>
	struct type_formatter;

	// the formatter that can delegate to an underlying formatter
	template <typename value_type, character char_type>
		requires (type_formattable<value_type, char_type>)
	struct type_formatter<value_type, char_type>
	{
		using underlying_formatter = customize::type_formatter<value_type, char_type>;

		template <bool inside_type = false>
		static constexpr static_string_range<char_type> auto singular()
		{
			if constexpr (!inside_type && standalone_type_formattable<value_type, char_type>)
			{
				return underlying_formatter::singular_standalone();
			}
			else
			{
				return underlying_formatter::singular();
			}
		}

		static constexpr plural_name<char_type> plural()
		{
			return underlying_formatter::plural();
		}
	};

	// fallback formatter. just uses the type name
	// ideally never used, but good(?) to have.
	template <typename value_type, character char_type>
		requires (!type_formattable<value_type, char_type>)
	struct type_formatter<value_type, char_type>
	{
		template <bool inside_type = false>
		static constexpr static_string_range<char_type> auto singular()
		{
#ifdef __cpp_impl_reflection
			// todo: use reflection, when it arrives
			const std::string name = typeid(value_type).name();
#else
			// as the fallback of the fallback, use rtti
			const std::string name = typeid(value_type).name();
#endif
			return singular_names<char_type>{ string_from_literal<char_type>(typeid(value_type).name()) };
		}

		static constexpr plural_name<char_type> plural()
		{
			return singular<true>()[0] + static_cast<char_type>('s');
		}
	};


	// bool -> "bool" // "bools"
	template <character char_type>
	struct customize::type_formatter<bool, char_type>
	{
		// makes the parameter name disappear
		static constexpr singular_names<char_type, 0> singular_standalone()
		{
			return {}; 
		}

		static constexpr singular_names<char_type> singular()
		{
			return { string_from_literal<char_type>("bool") };
		}

		static constexpr plural_name<char_type> plural()
		{
			return string_from_literal<char_type>("bools");
		}
	};

	static_assert(type_formattable<bool, char>);
	static_assert(type_formattable<bool, wchar_t>);


	// std::byte -> "byte" / "bytes"
	template <character char_type>
	struct customize::type_formatter<std::byte, char_type>
	{
		static constexpr singular_names<char_type> singular()
		{
			return { string_from_literal<char_type>("byte") };
		}

		static constexpr plural_name<char_type> plural()
		{
			return string_from_literal<char_type>("bytes");
		}
	};

	static_assert(type_formattable<std::byte, char>);
	static_assert(type_formattable<std::byte, wchar_t>);


	template <typename value_type, character char_type>
	constexpr std::basic_string<char_type> make_integral_name(char_type id_char, bool plural = false)
	{
		// static constexpr std::size_t bits = CHAR_BIT * sizeof(value_type);
		static constexpr std::size_t bits = 8 * sizeof(value_type);
		std::basic_string<char_type> reversed{};
		if (plural)
		{
			reversed.push_back(static_cast<char_type>('s'));
		}
		auto number = bits;
		while (number)
		{
			reversed.push_back(static_cast<char_type>('0' + number % 10));
			number /= 10;
		}
		reversed.push_back(id_char);
		std::reverse(reversed.begin(), reversed.end());
		return reversed;
	}

	
	// signed integral -> "i8", "i16", "i32", "i64"
	template <std::signed_integral value_type, character char_type>
		requires (!std::same_as<value_type, char>)
	struct customize::type_formatter<value_type, char_type>
	{
		static constexpr std::size_t bits{ 8 * sizeof(value_type) };

		static constexpr singular_names<char_type> singular()
		{
			return { make_integral_name<value_type, char_type>('i') };
		}
		static constexpr plural_name<char_type> plural()
		{
			return make_integral_name<value_type, char_type>('i', true);
		}
	};

	static_assert(type_formattable<std::int32_t, char>);
	static_assert(type_formattable<std::int32_t, wchar_t>);


	// unsigned integral -> "u8", "u16", "u32", "u64"
	template <std::unsigned_integral value_type, character char_type>
		requires (!std::same_as<value_type, char>)
	struct customize::type_formatter<value_type, char_type>
	{
		static constexpr std::size_t bits{ 8 * sizeof(value_type) };

		static constexpr singular_names<char_type> singular()
		{
			return { make_integral_name<value_type, char_type>('u') };
		}
		static constexpr plural_name<char_type> plural()
		{
			return make_integral_name<value_type, char_type>('u', true);
		}
	};

	static_assert(type_formattable<std::uint32_t, char>);
	static_assert(type_formattable<std::uint32_t, wchar_t>);


	// floating point -> "f32", "f64"
	// unsure how brain floats would be formatted.
	template <std::floating_point value_type, character char_type>
	struct customize::type_formatter<value_type, char_type>
	{
		static constexpr std::size_t bits{ 8 * sizeof(value_type) };

		static constexpr singular_names<char_type> singular()
		{
			return { make_integral_name<value_type, char_type>('f') };
		}
		static constexpr plural_name<char_type> plural()
		{
			return make_integral_name<value_type, char_type>('f', true);
		}
	};

	static_assert(type_formattable<float, char>);
	static_assert(type_formattable<float, wchar_t>);


	// char -> "char" / "chars"
	template <character char_type>
	struct customize::type_formatter<char, char_type>
	{
		static constexpr singular_names<char_type> singular()
		{
			return { string_from_literal<char_type>("char") };
		}

		static constexpr plural_name<char_type> plural()
		{
			return string_from_literal<char_type>("chars");
		}
	};

	static_assert(type_formattable<char, char>);
	static_assert(type_formattable<char, wchar_t>);


	// std::string and std::wstring -> "string" / "strings"
	template <character string_char_type, typename traits_type, typename allocator_type, character char_type>
	struct customize::type_formatter<std::basic_string<string_char_type, traits_type, allocator_type>, char_type>
	{
		static constexpr singular_names<char_type> singular()
		{
			return { string_from_literal<char_type>("string") };
		}

		static constexpr plural_name<char_type> plural()
		{
			return string_from_literal<char_type>("strings"); 
		}
	};

	static_assert(type_formattable<std::string, char>);
	static_assert(type_formattable<std::string, wchar_t>);
	static_assert(type_formattable<std::wstring, char>);
	static_assert(type_formattable<std::wstring, wchar_t>);


	// std::string_view and std::wstring_view -> "string" / "strings"
	template <character string_char_type, character char_type>
	struct customize::type_formatter<std::basic_string_view<string_char_type>, char_type>
	{
		static constexpr singular_names<char_type> singular()
		{
			return { string_from_literal<char_type>("string") };
		}

		static constexpr plural_name<char_type> plural()
		{
			return string_from_literal<char_type>("strings");
		}
	};

	static_assert(type_formattable<std::string_view, char>);
	static_assert(type_formattable<std::string_view, wchar_t>);
	static_assert(type_formattable<std::wstring_view, char>);
	static_assert(type_formattable<std::wstring_view, wchar_t>);


	// std::filesystem::path -> "path" / "paths"
	template <character char_type>
	struct customize::type_formatter<std::filesystem::path, char_type>
	{
		static constexpr singular_names<char_type> singular()
		{
			return { string_from_literal<char_type>("path") };
		}

		static constexpr plural_name<char_type> plural()
		{
			return string_from_literal<char_type>("paths");
		}
	};

	static_assert(type_formattable<std::filesystem::path, char>);
	static_assert(type_formattable<std::filesystem::path, wchar_t>);


	// optional:
	// -> "optional {s}" / "optional {p}"
	// -> "optional of {s[0]}, {s[1]}, {s[2]}" / "optionals of {s[0]}, {s[1]}, {s[2]}"
	template <typename value_type, character char_type>
	struct customize::type_formatter<std::optional<value_type>, char_type>
	{
		using value_formatter_type = argparse::type_formatter<value_type, char_type>;
		using singular_result_type = decltype(std::declval<value_formatter_type>().template singular<true>());

		static constexpr auto singular_size = std::tuple_size_v<singular_result_type>;
		static constexpr value_formatter_type value_formatter{};

		static constexpr void append_options(std::basic_string<char_type> &string, std::string_view delimiter)
		{
			bool first = true;
			for (const auto &singular : value_formatter.template singular<true>())
			{
				if (!std::exchange(first, false))
				{
					append_literal(string, delimiter);
				}
				append_literal(string, singular);
			}
		}

		static constexpr singular_names<char_type> singular()
			requires (singular_size == 1)
		{
			// "optional {s}"
			auto result = string_from_literal<char_type>("optional ");
			append_literal(result, value_formatter.template singular<true>()[0]);
			return { std::move(result) };
		}

		static constexpr plural_name<char_type> plural()
			requires (singular_size == 1)
		{
			// "optional {p}"
			auto result = string_from_literal<char_type>("optional ");
			append_literal(result, value_formatter.plural());
			return result;
		}

		static constexpr singular_names<char_type> singular()
			requires (singular_size > 1)
		{
			// "optional of {s[0]}, {s[1]}, {s[2]}"
			auto result = string_from_literal<char_type>("optional of ");
			append_options(result, ", ");
			return { std::move(result) };
		}

		static constexpr plural_name<char_type> plural()
			requires (singular_size > 1)
		{
			// "optionals of {s[0]}, {s[1]}, {s[2]}"
			auto result = string_from_literal<char_type>("optionals of ");
			append_options(result, ", ");
			return result;
		}
	};

	static_assert(type_formattable<std::optional<int>, char>);
	static_assert(type_formattable<std::optional<int>, wchar_t>);


	// variant: "{s}|{s}|{s}" / "variants of {s}, {s}, {s}"
	template <typename ...value_types, character char_type>
	struct customize::type_formatter<std::variant<value_types...>, char_type>
	{
		using tuple_type = std::tuple<value_types...>;

		static constexpr std::make_index_sequence<std::tuple_size_v<tuple_type>> index_sequence{};

		template <std::size_t index>
		using element_type = std::tuple_element_t<index, tuple_type>;

		template <std::size_t index>
		using element_formatter_type = argparse::type_formatter<element_type<index>, char_type>;

		template <std::size_t index>
		static constexpr element_formatter_type<index> element_formatter{};

		template <std::size_t index>
		using element_singular_type = decltype(std::declval<element_formatter_type<index>>().template singular<true>());

		template <std::size_t ...indices>
		static constexpr void append_options(std::index_sequence<indices...>, std::basic_string<char_type> &string, std::string_view delimiter)
		{
			bool first = true;
			const auto append_option = [&](const auto &formatter)
			{
				if (!std::exchange(first, false))
				{
					append_literal(string, delimiter);
				}

				auto first_inner = true;
				for (auto singular : formatter.template singular<true>())
				{
					if (!std::exchange(first_inner, false))
					{
						append_literal(string, " ");
					}
					append_literal(string, singular);
				}
			};
			(append_option(element_formatter<indices>), ...);
		}

		static constexpr singular_names<char_type> singular()
		{
			std::basic_string<char_type> result{};
			append_options(index_sequence, result, " | ");
			return { std::move(result) };
		}

		static constexpr plural_name<char_type> plural()
		{
			auto result = string_from_literal<char_type>("variants of ");
			append_options(index_sequence, result, " | ");
			return result;
		}
	};

	static_assert(type_formattable<std::variant<int, char>, char>);
	static_assert(type_formattable<std::variant<int, char>, wchar_t>);



	// tuples:
	// -> size 1: "{s}" / "{p}"
	// -> larger: { "{s}", "{s}", "{s}" } / "tuples of {p}, {p}, {p}"
	// structs/tuples are the reason why we return collections of strings.
	template <tuple_like tuple_type, character char_type>
	struct customize::type_formatter<tuple_type, char_type>
	{
		static constexpr std::make_index_sequence<std::tuple_size_v<tuple_type>> index_sequence{};

		template <std::size_t index>
		using element_type = std::tuple_element_t<index, tuple_type>;

		template <std::size_t index>
		using element_formatter_type = argparse::type_formatter<element_type<index>, char_type>;

		template <std::size_t index>
		static constexpr element_formatter_type<index> element_formatter{};

		template <std::size_t index>
		using element_singular_type = decltype(std::declval<element_formatter_type<index>>().template singular<true>());

		template <std::size_t ...indices>
		static constexpr auto element_component_count(std::index_sequence<indices...>)
		{
			return (std::tuple_size_v<element_singular_type<indices>> +...);
		}

		template <std::size_t ...indices, typename iterator_type>
		static constexpr auto insert_components(std::index_sequence<indices...>, iterator_type iterator)
		{
			([&iterator](auto &&formatter)
			{
				for (const auto &component : formatter.template singular<true>())
				{
					*iterator++ = string_from_literal<char_type>(component);
				}
			}(element_formatter<indices>), ...);
		}

		// flattened list of all components
		static constexpr auto singular()
		{
			static constexpr auto size = element_component_count(index_sequence);
			singular_names<char_type, size> result{};
			insert_components(index_sequence, result.begin());
			return result;
		}

		static constexpr plural_name<char_type> plural()
			requires (std::tuple_size_v<tuple_type> == 1)
		{
			return element_formatter<0>.plural();
		}

		static constexpr plural_name<char_type> plural()
			requires (std::tuple_size_v<tuple_type> > 1)
		{
			std::string name = "tuples of ";
			bool first = true;
			for (const auto &component : singular())
			{
				if (!std::exchange(first, false))
				{
					name += ", ";
				}
				name += component;
			}
			return string_from_literal<char_type>(name);
		}
	};

	static_assert(type_formattable<std::tuple<int, int, char>, char>);
	static_assert(type_formattable<std::tuple<int, int, char>, wchar_t>);


	// array: "list of 10 {p}" / "lists of 10 {p}"
	template <typename value_type, std::size_t size, character char_type>
	struct customize::type_formatter<std::array<value_type, size>, char_type>
	{
		static constexpr argparse::type_formatter<value_type, char_type> element_formatter{};

		static constexpr std::basic_string<char_type> size_string()
		{
			std::basic_string<char_type> result{};
			auto value = size;
			do
			{
				result.push_back(static_cast<char_type>('0' + value % 10));
				value /= 10;
			} while (value);
			std::reverse(result.begin(), result.end());
			return result;
		}

		static constexpr singular_names<char_type> singular()
		{
			// "list of 10 {p}"
			auto result = string_from_literal<char_type>("list of ");
			append_literal(result, size_string());
			append_literal(result, " ");
			append_literal(result, element_formatter.plural());
			return { std::move(result) };
		}

		static constexpr plural_name<char_type> plural()
		{
			// "lists of 10 {p}"
			auto result = string_from_literal<char_type>("lists of ");
			append_literal(result, size_string());
			append_literal(result, " ");
			append_literal(result, element_formatter.plural());
			return result;
		}
	};

	static_assert(type_formattable<std::array<int, 10>, char>);
	static_assert(type_formattable<std::array<int, 10>, wchar_t>);


	// maps: "map of {p} to {p}" / "maps of {p} to {p}"
	template <associative_range map_type, character char_type>
	struct customize::type_formatter<map_type, char_type>
	{
		using key_type = map_type::key_type;
		using mapped_type = map_type::mapped_type;

		static constexpr argparse::type_formatter<key_type, char_type> key_formatter{};
		static constexpr argparse::type_formatter<mapped_type, char_type> mapped_formatter{};

		static constexpr singular_names<char_type> singular()
		{
			const auto key = key_formatter.plural();
			const auto mapped = mapped_formatter.plural();
			auto result = string_from_literal<char_type>("map of ");
			append_literal(result, key);
			append_literal(result, " to ");
			append_literal(result, mapped);
			return { std::move(result) };
		}

		static constexpr plural_name<char_type> plural()
		{
			const auto key = key_formatter.plural();
			const auto mapped = mapped_formatter.plural();
			auto result = string_from_literal<char_type>("maps of ");
			append_literal(result, key);
			append_literal(result, " to ");
			append_literal(result, mapped);
			return result;
		}
	};


	// ranges: "list of {p}" / "lists of {p}"
	template <std::ranges::range range_type, character char_type>
		requires (!tuple_like<range_type> && !associative_range<range_type>)
	struct customize::type_formatter<range_type, char_type>
	{
		using element_type = std::ranges::range_value_t<range_type>;
		static constexpr argparse::type_formatter<element_type, char_type> element_formatter{};

		static constexpr singular_names<char_type> singular()
		{
			auto result = string_from_literal<char_type>("list of ");
			append_literal(result, element_formatter.plural());
			return { std::move(result) };
		}

		static constexpr plural_name<char_type> plural()
		{
			auto result = string_from_literal<char_type>("lists of ");
			append_literal(result, element_formatter.plural());
			return result;
		}
	};
}