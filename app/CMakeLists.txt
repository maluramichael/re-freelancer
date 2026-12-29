add_executable(freelancer main.cpp check.cpp check.h display.cpp display.h game_folder.cpp game_folder.h options.cpp options.h play.cpp play.h showcase.cpp showcase.h viewer.cpp viewer.h)
target_include_directories(freelancer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(freelancer PRIVATE freelancer_pilot)
if(WIN32)
  target_sources(freelancer PRIVATE freelancer.rc)
  # Console program for now, subsystem version 5.01 for XP.
  set_target_properties(freelancer PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
endif()
re_reserve_windows_names(freelancer)
