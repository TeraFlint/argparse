# CMakeList.txt : CMake project for essence_system, include source and define
# project specific logic here.
#
cmake_minimum_required (VERSION 3.8)

set(CMAKE_COMPILE_WARNING_AS_ERROR ON)

# Add source to this project's executable.
add_executable (argparse_example
	"example.cpp"
)

if (CMAKE_VERSION VERSION_GREATER 3.12)
	set_property(TARGET argparse_example PROPERTY CXX_STANDARD 23)
endif()

target_link_libraries(argparse_example argparse)
