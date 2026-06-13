#pragma once
#include "type_formatter.hpp"

/*
	additional semantic type names that participate in the type naming system.
	they can be used in-place of other types, 
	so a std::vector<roles::foo> will still expand into "list of foos".
*/

// 2026-06-07

namespace p3::argparse
{
	template <character char_type, std::size_t singular_count, bool disappears = false>
	struct singular_plural
	{
		using string_view = std::basic_string_view<char_type>;
		static constexpr bool disappears_when_standalone = disappears;

		std::array<string_view, singular_count> singular_labels; // { "something" } / { "a", "b", "c" }
		string_view plural_label; // "somethings" / "containers of a, b, c"
	};

	template <bool disappears = false, typename char_type, std::size_t size>
	consteval auto name_role(const char_type *const (&singular)[size], const char *plural)
	{
		using std::begin, std::end;
		using result_type = singular_plural<char_type, size, disappears>;
		decltype(result_type::singular_labels) buffer{};
		std::ranges::copy(singular, begin(buffer));
		return result_type{ buffer, plural };
	}

	namespace roles
	{
		// booleans
		struct flag { static constexpr auto names = name_role<true>({ "flag" }, "flags"); };

		// filesystem roles
		struct file      { static constexpr auto names = name_role({ "file" }, "files"); };
		struct directory { static constexpr auto names = name_role({ "directory" }, "directories"); };

		// string roles
		struct name       { static constexpr auto names = name_role({ "name" }, "names"); };
		struct first_name { static constexpr auto names = name_role({ "first name" }, "first names"); };
		struct last_name  { static constexpr auto names = name_role({ "last name" }, "last names"); };

		// various ways to describe a number
		struct integer     { static constexpr auto names = name_role({ "integer" }, "integers"); };
		struct pos_integer { static constexpr auto names = name_role({ "positive integer" }, "positive integers"); };
		struct neg_integer { static constexpr auto names = name_role({ "negative integer" }, "negative integers"); };

		struct number     { static constexpr auto names = name_role({ "number" }, "numbers"); };
		struct pos_number { static constexpr auto names = name_role({ "positive number" }, "positive numbers"); };
		struct neg_number { static constexpr auto names = name_role({ "negative number" }, "negative numbers"); };

		struct amount { static constexpr auto names = name_role({ "amount" }, "amounts"); };
		struct level  { static constexpr auto names = name_role({ "level" }, "levels"); };
		struct size   { static constexpr auto names = name_role({ "size" }, "sizes"); };
		struct age    { static constexpr auto names = name_role({ "age" }, "ages"); };
		struct index  { static constexpr auto names = name_role({ "index" }, "indices"); };

		// networking
		struct ip_addr  { static constexpr auto names = name_role({ "ip address" }, "ip addresses"); };
		struct ipv4     { static constexpr auto names = name_role({ "ipv4" }, "ipv4s"); };
		struct ipv6     { static constexpr auto names = name_role({ "ipv6" }, "ipv6s"); };
		struct port     { static constexpr auto names = name_role({ "port" }, "ports"); };
		struct protocol { static constexpr auto names = name_role({ "protocol" }, "protocols"); };
		struct email    { static constexpr auto names = name_role({ "email" }, "emails"); };

		// structural roles
		struct complex { static constexpr auto names = name_role({ "real", "imaginary" }, "complex numbers"); };
		struct rgb     { static constexpr auto names = name_role({ "r", "g", "b" }, "rgb colors"); };
		struct rgba    { static constexpr auto names = name_role({ "r", "g", "b", "a" }, "rgba colors"); };

		// time units
		struct nanosecond  { static constexpr auto names = name_role({ "nanosecond" }, "nanoseconds"); };
		struct millisecond { static constexpr auto names = name_role({ "millisecond" }, "milliseconds"); };
		struct second      { static constexpr auto names = name_role({ "second" }, "seconds"); };
		struct minute      { static constexpr auto names = name_role({ "minute" }, "minutes"); };
		struct hour        { static constexpr auto names = name_role({ "hour" }, "hours"); };
		struct day         { static constexpr auto names = name_role({ "day" }, "days"); };
		struct week        { static constexpr auto names = name_role({ "week" }, "weeks"); };
		struct month       { static constexpr auto names = name_role({ "month" }, "months"); };
		struct year        { static constexpr auto names = name_role({ "year" }, "years"); };
		struct decade      { static constexpr auto names = name_role({ "decade" }, "decades"); };
		struct century     { static constexpr auto names = name_role({ "century" }, "centuries"); };
		struct millennium  { static constexpr auto names = name_role({ "millennium" }, "millennia"); };

		// si units
	};

	// types with this constrant have their own formatter.
	template <typename role_type>
	concept predefined_role = requires
	{
		typename std::bool_constant<role_type::names.disappears_when_standalone>;
		{ role_type::names.singular_labels } -> std::ranges::range;
		{ role_type::names.plural_label    } -> std::ranges::range;
	};

	static_assert(predefined_role<roles::flag>);
	static_assert(predefined_role<roles::file>);


	// statically named tag types which have exactly 1 singular and 1 plural name
	template <predefined_role tag_type, character char_type>
	struct customize::type_formatter<tag_type, char_type>
	{
		static constexpr std::size_t singular_count = tag_type::names.singular_labels.size();

		static constexpr singular_names<char_type, 0> singular_standalone()
			requires (tag_type::names.disappears_when_standalone)
		{
			return {};
		}

		static constexpr singular_names<char_type, singular_count> singular()
		{
			singular_names<char_type, singular_count> result{};
			static constexpr auto transform = [](auto &&literal) { return string_from_literal<char_type>(literal); };
			std::ranges::transform(tag_type::names.singular_labels, result.begin(), transform);
			return result;
		}

		static constexpr plural_name<char_type> plural()
		{
			return { string_from_literal<char_type>(tag_type::names.plural_label) };
		}
	};

	static_assert(standalone_type_formattable<roles::flag, char>);
	static_assert(standalone_type_formattable<roles::flag, wchar_t>);
}