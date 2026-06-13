#pragma once

#include <string_view>
#include <functional>
#include <algorithm>
#include <concepts>
#include <iterator>
#include <cassert>
#include <string>
#include <vector>
#include <span>

// 2026-06-05

namespace p3::argparse
{
	template <typename char_type>
	concept character = std::integral<char_type>;

	template <typename range_type>
	concept string_range = std::ranges::range<range_type>
		&& std::ranges::sized_range<std::ranges::range_value_t<range_type>>
		&& character<std::ranges::range_value_t<std::ranges::range_value_t<range_type>>>;

	template <string_range range_type>
	using string_range_char_type = std::ranges::range_value_t<std::ranges::range_value_t<range_type>>;


	// owning container of owning strings
	template <character char_type>
	using string_vector = std::vector<std::basic_string<char_type>>;

	// owning container of viewing strings
	template <character char_type>
	using string_view_vector = std::vector<std::basic_string_view<char_type>>;

	// viewing container of viewing strings
	template <character char_type>
	using string_view_span = std::span<const std::basic_string_view<char_type>>;


	static_assert(!string_range<int>);
	static_assert(!string_range<std::vector<int>>);
	static_assert(string_range<string_vector<char>>);
	static_assert(string_range<string_view_vector<char>>);
	static_assert(string_range<string_view_span<char>>);


	constexpr string_view_vector<char> make_arguments(int argc, char **argv, std::size_t skipped = 0)
	{
		assert(skipped <= argc);
		return string_view_vector<char>(argv + skipped, argv + argc);
	}

	constexpr string_view_vector<wchar_t> make_arguments(int argc, wchar_t **argv, std::size_t skipped = 0)
	{
		assert(skipped <= argc);
		return string_view_vector<wchar_t>(argv + skipped, argv + argc);
	}


	/*
	constexpr string_view_vector<char> view_arguments(const string_vector<char> &strings)
	{
		string_view_vector<char> result(strings.size());
		std::transform(strings.begin(), strings.end(), result.begin(), std::identity{});
		return result;
	}

	constexpr string_view_vector<wchar_t> view_arguments(const string_vector<wchar_t> &strings)
	{
		string_view_vector<wchar_t> result(strings.size());
		std::transform(strings.begin(), strings.end(), result.begin(), std::identity{});
		return result;
	}
	*/

	// creates a vector of string views that view into the original strings.
	template <string_range range_type>
	constexpr auto view_arguments(range_type &&strings)
	{
		using result_type = string_view_vector<string_range_char_type<range_type>>;
		using result_string_type = std::ranges::range_value_t<result_type>;

		static constexpr auto cast_string = [](auto &&string) { return result_string_type(begin(string), end(string)); };
		result_type result(strings.size());
		std::transform(strings.begin(), strings.end(), result.begin(), cast_string);
		return result;
	}


	// allows to append your program arguments to an already present argument vector.
	// like one retrieved from a config file via split(cmdline).
	// creates an std::vector of either strings or string_views, depending on the arguments
	template <string_range first_type, string_range ...appended_types>
		requires ((std::same_as<string_range_char_type<first_type>, string_range_char_type<appended_types>> && ...))
	constexpr auto concatenate_arguments(first_type &&first, appended_types &&...appended)
	{
		using std::size, std::begin, std::end;
		using char_type = std::ranges::range_value_t<std::ranges::range_value_t<first_type>>;

		static constexpr bool all_views = std::ranges::view<std::ranges::range_value_t<first_type>>
			&& (std::ranges::view<std::ranges::range_value_t<appended_types>> && ...);

		using result_type = std::conditional_t<all_views, string_view_vector<char_type>, string_vector<char_type>>;
		using result_string_type = std::ranges::range_value_t<result_type>;
		result_type result{};
		result.reserve(size(first) + (size(appended) + ...));
		auto inserter = std::back_inserter(result);

		static constexpr auto cast_string = [](auto &&string) { return result_string_type(begin(string), end(string)); };
		std::transform(first.begin(), first.end(), inserter, cast_string);
		(std::transform(appended.begin(), appended.end(), inserter, cast_string), ...);
		return result;
	}
}