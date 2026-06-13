# Argument Parsing Library

With the addition of reflections to the C++26 standard, parsing arguments directly into a struct has become a very prevalent concept for argument parsing.

Since I have very particular tastes for library usages, and always had shitty argument parsing in my projects, I finally decided to put matters into my own hands.

There were several half-formulated design ideas which slowly formed over the last few years. And thanks to an unusually strong motivation spree and way too intense hyperfocus sessions, I conceptualized, designed and wrote this library in the span of 3 days. And I'm actually relatively proud of the software architecture decisions.
However, saying that it's close to perfect would be arrogant. I'm sure there are still rough edges around the library which have to be ironed out over the following years.

## Usage

The main idea is the following:

_(Types are explicitly named for clarity, just use auto)_

```cpp
int main(int argc, char **argv)
{
	// just use auto, the types are just named here for clarity:
	const std::vector<std::string_view> args = p3::argparse::make_arguments(argc, argv);
	const arguments config = p3::argparse::parse<arguments>(args);

	if (config.print_help)
	{
		p3::argparse::print_help<arguments>();
		return 0;
	}

	// let the program run
}
```

You can also use a single-string command line, a small state machine can split it properly:

```cpp
const std::vector<std::string> args = p3::argparse::split(cmdline_string);
const std::vector<std::string_view> view = p3::argparse::view_arguments(args);
const arguments config = p3::argparse::parse<arguments>(view);
```

### Target Struct: C++23

```cpp
struct arguments
{
	bool print_help{};
	std::size_t verbosity_level{};
	std::vector<std::filesystem::path> input_files{};
	std::filesystem::path output_file{};
	
	template <typename self_type, typename visitor_type>
	constexpr void visit_members(this self_type &self, visitor_type &&visit)
	{
		using namespace p3::argparse;
		visit(name_member<roles::flag>(self.print_help, { "help", "?" }, "prints this help screen and quits."));
		visit(name_member<std::vector<roles::file>>(self.input_files, { "input", "i" }, "input files."));
		visit(name_member<roles::file>(self.input_files, { "output", "o" }, "output file.\nwill be created, if not existent."));
		visit(name_member<roles::level>(self.verbosity_level, { "verbosity", "v" }, "how much the program will scream at you."));
	}
};

static_assert(p3::argparse::visitable_struct<arguments, char>);
```

For maximum visitor constraits, use the following concept on `visitor_type`:

`p3::argparse::struct_visitor<char, bool, std::size_t, std::filesystem::path, std::vector<std::filesystem::path>>`
- Name every relevant member type that gets passed into the function.
- Note, that the first `char` is not about a member, but rather about the string types you're using in your member descriptors.

The explicitly named type in `name_member<T>(...)` is the semantic tag type. It encodes the parameter names. By leaving it out, the member type becomes the semantic type. Keep in mind, that that will result in more technical names (`--verbosity <u32>` vs `--verbosity <level>`).

```cpp
int main(int argc, char **argv)
{
	const auto args = p3::argparse::make_arguments(argc, argv);
	const auto config = p3::argparse::parse<arguments>(args);
	
	if (config.print_help)
	{
		p3::argparse::print_help<arguments>();
		return 0;
	}
	
	// let the program run
}
```

### Target Struct: C++26

_Note: these are future plans, I barely have gotten any chance to play around with reflection, so far. The relevant parts (`reflect.hpp`) are not implemented and give hard `static_assert` failures, if they're attempted to be used._

Now the order inside the struct defines the order in which they will show up.

```cpp
struct arguments
{
	[=p3::argparse::name{ { "help", "?" } }] // replaces { "print_help" }
	bool print_help{};
	
	[=p3::argparse::name{ { "input", "i" } }]
	[=p3::argparse::required{}]
	std::vector<std::filesystem::path> input_files{};
	
	[=p3::argparse::name{ { "output", "o" } }]
	[=p3::argparse::required{}]
	std::filesystem::path output_file{};
	
	[=p3::argparse::name{ { "verbose", "v" } }]
	std::size_t verbosity_level{};
};
```

It's important to note, that `visit_members` has priority over C++26 reflections. If you want to automatically switch over to reflections, make sure to wrap the `visit_members` function inside a `#ifndef __cpp_impl_reflection` block.


## Quirks

One decision of mine might surprise you. I've thought long about the combination of single-letter arguments:
* `--def x y` is a long argument name
* `-def x y` is the combination of 3 shortened arguments: `d`, `e` and `f`

I decided my framework should expand them into this, which I found more elegant:
* `-d x y`
* `-e x y`
* `-f x y`

This allows to simply set a lot of flags at the same time:
* `-abcd` sets them all to true if they're flags
* `-abcd false` forces them all to false

Or if you want to read a file and then overwrite it, you could use:
* `-io my_file.txt`