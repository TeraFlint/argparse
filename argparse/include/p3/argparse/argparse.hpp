#pragma once

#include "semantic_roles.hpp"
#include "split.hpp"
#include "parse.hpp"
#include "help.hpp"

/*
	internal include graph:

	base.hpp:               {}
	container_concepts.hpp: {}
	string_functions.hpp { base.hpp }

	value_parser.hpp:   { base.hpp, container_concepts.hpp, string_functions.hpp }
	type_formatter.hpp: { base.hpp, container_concepts.hpp, string_functions.hpp }

	split.hpp: { base.hpp }
	group.hpp: { split.hpp }

	annotations.hpp:   { base.hpp }
	visit_members.hpp: { base.hpp, annotations.hpp }
	reflect.hpp:       { annotations.hpp, visit_members.hpp, group.hpp, value_parser.hpp }

	semantic_roles.hpp: { type_formatter.hpp }
	help.hpp:           { reflect.hpp, type_formatter.hpp }
	parse.hpp:          { reflect.hpp }
*/