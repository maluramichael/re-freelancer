file(GLOB FREELANCER_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
add_executable(freelancer_test ${FREELANCER_TEST_SOURCES})
# The parts of the setup and the program that need no window (test_setup.cpp).
target_sources(freelancer_test PRIVATE ${CMAKE_SOURCE_DIR}/app/game_folder.cpp ${CMAKE_SOURCE_DIR}/app/options.cpp
  ${CMAKE_SOURCE_DIR}/app/start.cpp ${CMAKE_SOURCE_DIR}/app/benchmark_scene.cpp)
target_compile_definitions(freelancer_test PRIVATE FREELANCER_VERSION="${FREELANCER_VERSION}")
target_include_directories(freelancer_test PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(freelancer_test PRIVATE freelancer_pilot)
# The model of the launcher brings setup/game_check.cpp along.
target_link_libraries(freelancer_test PRIVATE freelancer_launcher_model)
# The start tests run the real programs. The launcher ones look for both beside the test: one
# CMAKE_RUNTIME_OUTPUT_DIRECTORY, as the build scripts set it.
add_dependencies(freelancer_test freelancer freelancer_launcher)
target_compile_definitions(freelancer_test PRIVATE FREELANCER_EXE="$<TARGET_FILE:freelancer>")
# Test frame of anvil: memory limit, background mode, time limit per case. Data file marking a game folder.
re_test_main(freelancer_test FREELANCER EXE/Freelancer.ini)
if(RE_CHECK)
  target_compile_definitions(freelancer_test PRIVATE FREELANCER_CHECK_BUILD)  # story_pilot.h
endif()
if(WIN32)
  set_target_properties(freelancer_test PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
endif()
re_reserve_windows_names(freelancer_test)
