#pragma once

#include "annotations.hpp" // collision enum
#include "base.hpp"

#include <type_traits>
#include <string_view>
#include <concepts>
#include <vector>

/*
	pre c++26 custom reflection mechanism and its concepts.
*/

// 2026-06-06

namespace p3::argparse
{
	namespace detail
	{
		template <typename member_type>
		struct member_info_fragment_reference
		{
			static constexpr bool has_member{ true };
			member_type &member;
		};

		// allows for static introspection, if so desired.
		template <>
		struct member_info_fragment_reference<void>
		{
			static constexpr bool has_membe{ false };
		};

		template <character char_type>
		struct member_info_fragment_info
		{
			std::vector<std::basic_string_view<char_type>> names{};
			std::basic_string_view<char_type> description{};
			bool required{};
			collision policy{ default_collision };
		};
	}

	// semantic type is later used to determine the argument parameter names.
	template <character char_type, typename member_type, typename semantic_type = member_type>
		requires (!std::same_as<semantic_type, void>)
	struct member_info
		: detail::member_info_fragment_reference<member_type>
		, detail::member_info_fragment_info<char_type>
	{
	};

	template <typename semantic_type = void, typename member_type>
	constexpr auto name_member(member_type &member, std::vector<std::string_view> names, std::string_view description, 
		bool required = false, collision policy = default_collision)
	{
		using tag_type = std::conditional_t<std::same_as<semantic_type, void>, member_type, semantic_type>;
		return member_info<char, member_type, tag_type>{ member, std::move(names), description, required, policy };
	}

	template <typename semantic_type = void, typename member_type>
	constexpr auto name_member(member_type &member, std::vector<std::wstring_view> names, std::wstring_view description,
		bool required = false, collision policy = default_collision)
	{
		using tag_type = std::conditional_t<std::same_as<semantic_type, void>, member_type, semantic_type>;
		return member_info<wchar_t, member_type, tag_type>{ member, std::move(names), description, required, policy };
	}

	// static data without any member reference
	template <typename semantic_type>
		requires (!std::same_as<semantic_type, void>)
	constexpr auto name_type(std::vector<std::string_view> names, std::string_view description,
		bool required = false, collision policy = default_collision)
	{
		return member_info<char, void, semantic_type>{ std::move(names), description, required, policy };
	}

	// static data without any member reference
	template <typename semantic_type>
		requires (!std::same_as<semantic_type, void>)
	constexpr auto name_type(std::vector<std::wstring_view> names, std::wstring_view description,
		bool required = false, collision policy = default_collision)
	{
		return member_info<wchar_t, void, semantic_type>{ std::move(names), description, required, policy };
	}


	template <typename reflectable_type, typename char_type = char>
	concept visitable_struct = requires(reflectable_type object)
	{
		{ object.visit_members([]<typename m, typename s>(member_info<char_type, m, s>) {}) } -> std::same_as<void>;
	};

	template <typename function_type, typename char_type, typename member_type, typename semantic_type = member_type>
	concept member_visitor = std::invocable<function_type, member_info<char_type, member_type, semantic_type>>;

	template <typename function_type, typename char_type, typename ...member_types>
	concept struct_visitor = (member_visitor<function_type, char_type, member_types> && ...);
}