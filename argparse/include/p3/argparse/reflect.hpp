#pragma once

#include "visit_members.hpp"
#include "annotations.hpp"

#include <concepts>
#include <utility>

#ifdef __cpp_impl_reflection
#include <meta>
#endif

/*
	merges the custom reflection mechanism with C++26 reflections.
	...at least once C++26 reflections are usable.
*/

// 2026-06-06

namespace p3::argparse
{
#ifdef __cpp_impl_reflection

	// the sky is the limit
	template <typename reflectable_type, typename char_type = char>
	concept reflectable = true;

#else

	template <typename reflectable_type, typename char_type = char>
	concept reflectable = visitable_struct<reflectable_type, char_type>;

#endif

	template <character char_type, reflectable<char_type> struct_type>
	struct reflector
	{
	private:
		template <typename>
		static constexpr bool always_false{ false };

	public:
		template <struct_visitor<char_type> visitor_type, typename object_type>
			requires (std::same_as<std::remove_cvref_t<object_type>, struct_type>)
		static constexpr void operator()(visitor_type &&visitor, object_type &&object)
		{
			// struct.visit_members() still has priority. because it's more specific/custom.
			// if you want to change that priority, wrap your visit_members() member function
			// into a `#ifndef __cpp_impl_reflection` block.
			if constexpr (visitable_struct<struct_type, char_type>)
			{
				object.visit_members(std::forward<visitor_type>(visitor));
			}
			else
			{
#ifdef __cpp_impl_reflection
				// reflect over:
				// - public members without [=p3::argparse::ignore{}].
				// - private members, only if they have (non-ignore) argparse annotations.

				// todo.
				static_assert(always_false<struct_type>, "c++26 reflection mechanism currently not implemented.");
#else
				static_assert(always_false<struct_type>, "can't visit members of struct type.");
#endif
			}
		}

		// version without an object, just type inspection
		template <struct_visitor<char_type> visitor_type>
		static constexpr void operator()(visitor_type &&visitor)
		{
			// except for the old way to inspect, in which case we still need one.
			if constexpr (visitable_struct<struct_type, char_type>)
			{
				struct_type{}.visit_members(std::forward<visitor_type>(visitor));
			}
			else
			{
#ifdef __cpp_impl_reflection
				// the same as above, just without a struct object.

				// todo.
				static_assert(always_false<struct_type>, "c++26 reflection mechanism currently not implemented.");
#else
				static_assert(always_false<struct_type>, "can't visit members of struct type.");
#endif
			}
		}
	};

	template <typename struct_type, character char_type = char>
	inline constexpr reflector<char_type, std::remove_cvref_t<struct_type>> reflect{};
}