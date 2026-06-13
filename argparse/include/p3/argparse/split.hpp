#pragma once

#include "base.hpp"

#include <string_view>
#include <stdexcept>
#include <cassert>
#include <utility>
#include <string>
#include <vector>

// 2026-06-05

namespace p3::argparse
{
	struct splitter_state_machine 
	{
		static constexpr std::wstring_view escaped = LR"(\")";
		static constexpr std::wstring_view whitespace = L" \t\r\n";

		// important: these map to the indices in the array.
		// keep that in mind when re-arranging.
		enum class state
		{
			whitespace = 0,
			quoted_token = 1,
			quoted_escape = 2,
			quoted_exit = 3,
			unquoted_token = 4,
			error = 5,
		};

		template <character char_type>
		struct context_type
		{
			std::vector<std::basic_string<char_type>> result{};
			std::basic_string<char_type> current_token{};
			state current_state{ state::whitespace };

			constexpr void transition(state new_state)
			{
				current_state = new_state;
			}

			constexpr void commit_token()
			{
				result.push_back(std::move(current_token));
				current_token.clear();
			}

			constexpr void accept_char(char_type c)
			{
				current_token.push_back(c);
			}

			constexpr void cleanup()
			{
				if (current_state == state::unquoted_token)
				{
					commit_token();
				}
			}

			constexpr bool valid_end_state() const
			{
				return current_state == state::whitespace
					|| current_state == state::unquoted_token
					|| current_state == state::quoted_exit;
			}
		};

		// again, important: array indices == state enum values
		template <character char_type>
		static constexpr std::array state_functions
		{
			// 0: whitespace
			+[](char_type c, context_type<char_type> &context)
			{
				if (whitespace.contains(c))
				{
					return;
				}
				if (c == '"')
				{
					context.transition(state::quoted_token);
					return;
				}
				context.accept_char(c);
				context.transition(state::unquoted_token);
			},
			// 1: quoted_token
			+[](char_type c, context_type<char_type> &context)
			{
				if (c == '\\')
				{
					context.transition(state::quoted_escape);
					return;
				}
				if (c == '"')
				{
					context.commit_token();
					context.transition(state::quoted_exit);
					return;
				}
				context.accept_char(c);
			},
			// 2: quoted_escape
			+[](char_type c, context_type<char_type> &context)
			{
				if (!escaped.contains(c))
				{
					context.transition(state::error);
					return;
				}
				context.accept_char(c);
				context.transition(state::quoted_token);
			},
			// 3: quoted_exit
			+[](char_type c, context_type<char_type> &context)
			{
				if (!whitespace.contains(c))
				{
					context.transition(state::error);
					return;
				}
				context.transition(state::whitespace);
			},
			// 4: unquoted_token
			+[](char_type c, context_type<char_type> &context)
			{
				if (whitespace.contains(c))
				{
					context.commit_token();
					context.transition(state::whitespace);
					return;
				}
				context.accept_char(c);
			},
			// 5: error trap
			+[](char_type c, context_type<char_type> &context)
			{
			}
		};

		template <character char_type>
		static constexpr string_vector<char_type> run(std::basic_string_view<char_type> cmdline)
		{
			using std::size;
			static constexpr auto &table = state_functions<char_type>;

			context_type<char_type> context{};
			for (const char_type c : cmdline)
			{
				const auto state_index = std::to_underlying(context.current_state);
				assert(static_cast<std::size_t>(state_index) < size(table));
				const auto function = table[state_index];
				function(c, context);
			}
			context.cleanup();

			if (!context.valid_end_state())
			{
				throw std::logic_error{ "could not parse command line: invalid end state." };
			}
			return context.result;
		}

		static constexpr std::vector<std::string> operator()(std::string_view cmdline)
		{
			return run<char>(cmdline);
		}

		static constexpr std::vector<std::wstring> operator()(std::wstring_view cmdline)
		{
			return run<wchar_t>(cmdline);
		}
	};

	// splits a command line by whitespace, but retains quoted parts.
	inline constexpr splitter_state_machine split{};
}