#pragma once

#include "base.hpp"

#include <string_view>
#include <algorithm>
#include <iterator>
#include <string>

// 2026-06-07

namespace p3::argparse
{
	// unifies usage for "foo" and L"foo".
	template <character char_type>
	constexpr auto string_from_literal(const std::string_view string)
	{
		std::basic_string<char_type> result(string.size(), char_type{});
		std::ranges::copy(string, result.begin());
		return result;
	}

	// unifies usage for "foo" and L"foo".
	template <character char_type>
	constexpr auto string_from_literal(const std::wstring_view string)
	{
		std::basic_string<char_type> result(string.size(), char_type{});
		std::ranges::copy(string, result.begin());
		return result;
	}

	template <character char_type>
	constexpr auto append_literal(std::basic_string<char_type> &string, std::string_view append)
	{
		string.reserve(string.size() + append.size());
		std::ranges::copy(append, std::back_inserter(string));
	}

	template <character char_type>
	constexpr auto append_literal(std::basic_string<char_type> &string, std::wstring_view append)
	{
		string.reserve(string.size() + append.size());
		std::ranges::copy(append, std::back_inserter(string));
	}
}