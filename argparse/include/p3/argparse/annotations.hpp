#pragma once

#include "base.hpp"

#include <string_view>
#include <array>

/*
	annotations for c++26 reflections.
*/

// 2026-06-06

namespace p3::argparse
{
	// collision policy for repeatedly mentioned arguments
	enum class collision
	{
		keep_nested,
		concatenate,
		take_first,
		take_last,
		error,
	};

	inline constexpr collision default_collision{ collision::take_last };

	// annotation object [=p3::argparse::name{ "input", "i" }]
	// overrides the member name and allows for aliases.
	template <std::size_t size, character char_type>
	struct name { std::array<std::basic_string_view<char_type>, size> aliases{}; };

	// todo: ^ type deduction guide


	// annotation object: [=p3::argparse::desc{ "input file" }]
	template <character char_type>
	struct desc { std::basic_string_view<char_type> description{}; };

	// todo: ^ type deduction guide


	// annotation object: [=p3::argparse::reduce{ p3::argparse::collision::concatenate }]
	struct reduce { collision policy{ default_collision }; };

	// annotation object: [=p3::argparse::required{}]
	// by storing a flag inside, it's easier to conditionally turn it off by passing a compile-time constant
	struct required { bool is_required{ true }; };

	// annotation object: [=p3::argparse::exit{ &print_help }]
	template <typename function_type>
	struct exit { function_type callback{}; };

	// annotation object: [=p3::argparse::ignore{}]
	// this member will be ignored.
	struct ignore { bool is_ignored{ true }; };
}