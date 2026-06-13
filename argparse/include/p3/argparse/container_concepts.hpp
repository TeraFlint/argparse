#pragma once

#include <concepts>
#include <optional>
#include <utility>
#include <ranges>

/*
	container type detection concepts
*/

// 2026-06-07

namespace p3::argparse
{
	template <typename tuple_type>
	concept tuple_like = requires
	{
		typename std::integral_constant<std::size_t, std::tuple_size<tuple_type>::value>;
	};

	template <typename range_type>
	concept back_pushable_range = requires (range_type &range, std::ranges::range_value_t<range_type> &value)
	{
		{ range.push_back(std::move(value)) };
	};

	template <typename range_type>
	concept insertable_range = requires (range_type &range, std::ranges::range_value_t<range_type> &value)
	{
		{ range.insert(std::move(value)) } -> std::same_as<std::pair<std::ranges::iterator_t<range_type>, bool>>;
	};

	template <typename map_type>
	concept associative_range = requires (map_type &map, map_type::key_type key)
	{
		{ map[key] } -> std::same_as<typename map_type::mapped_type &>;
		{ map.find(key) } -> std::same_as<std::ranges::iterator_t<map_type>>;
	};

	template <typename optional_type>
	concept optional_like = std::constructible_from<optional_type, typename optional_type::value_type>
		&& std::constructible_from<optional_type, std::nullopt_t>
		&& requires (optional_type &optional)
	{
		typename optional_type::value_type;
		{ optional.value()     } -> std::same_as<typename optional_type::value_type &>;
		{ optional.has_value() } -> std::same_as<bool>;
	};
}