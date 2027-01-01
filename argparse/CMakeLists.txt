add_library (pitri_argparse INTERFACE)
target_include_directories(pitri_argparse INTERFACE "include/")

if (CMAKE_VERSION VERSION_GREATER 3.12)
  set_property(TARGET pitri_argparse PROPERTY CXX_STANDARD 23)
endif()
