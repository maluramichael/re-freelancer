if(NOT WIN32 AND NOT APPLE)
  return()
endif()

# What the launcher adds to the one of anvil, as a library so that tests have it.
add_library(freelancer_launcher_model STATIC freelancer.cpp freelancer.h ${CMAKE_SOURCE_DIR}/setup/game_check.cpp)
target_include_directories(freelancer_launcher_model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
  PRIVATE ${CMAKE_SOURCE_DIR}/setup)
target_compile_definitions(freelancer_launcher_model PRIVATE FREELANCER_VERSION="${FREELANCER_VERSION}")
target_link_libraries(freelancer_launcher_model PUBLIC anvil::launcher_ui freelancer_engine)
anvil_embed(freelancer_launcher_model freelancer_title art/title.png)
anvil_embed(freelancer_launcher_model freelancer_lettering art/lettering.png)
anvil_embed(freelancer_launcher_model freelancer_spine art/spine.png)
anvil_embed(freelancer_launcher_model freelancer_icon art/icon.png)

add_executable(freelancer_launcher WIN32 main.cpp launcher.rc)
set_target_properties(freelancer_launcher PROPERTIES OUTPUT_NAME re-freelancer-launcher)
target_link_libraries(freelancer_launcher PRIVATE freelancer_launcher_model)
# Subsystem version 5.01 for XP.
if(WIN32)
  set_target_properties(freelancer_launcher PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01")
endif()
