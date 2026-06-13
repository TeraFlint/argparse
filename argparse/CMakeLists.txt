# I'm not quite sure how CMake handles header-only libraries.
# I'm hoping I'm doing this right.

add_library (argparse INTERFACE)
target_include_directories(argparse INTERFACE "include/")

if (CMAKE_VERSION VERSION_GREATER 3.12)
  set_property(TARGET argparse PROPERTY CXX_STANDARD 23)
endif()
