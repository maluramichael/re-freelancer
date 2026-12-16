if(WIN32)
  add_executable(freelancer_launcher WIN32 launcher.cpp window_picture.cpp window_picture.h launcher.rc)
  set_target_properties(freelancer_launcher PROPERTIES OUTPUT_NAME re-freelancer-launcher)
  target_link_libraries(freelancer_launcher PRIVATE freelancer_engine user32 gdi32)
  # Subsystem version 5.01 for XP.
  set_target_properties(freelancer_launcher PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01")
endif()
