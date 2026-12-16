add_executable(freelancer main.cpp)
target_link_libraries(freelancer PRIVATE freelancer_engine)
if(WIN32)
  # Console program for now, subsystem version 5.01 for XP.
  set_target_properties(freelancer PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
endif()
