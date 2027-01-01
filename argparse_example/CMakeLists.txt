cmake_minimum_required (VERSION 3.8)

set(CMAKE_COMPILE_WARNING_AS_ERROR ON)

add_executable (pitri_argparse_example
	"example.cpp"
)

if (CMAKE_VERSION VERSION_GREATER 3.12)
	set_property(TARGET pitri_argparse_example PROPERTY CXX_STANDARD 23)
endif()

target_link_libraries(pitri_argparse_example pitri_argparse)
