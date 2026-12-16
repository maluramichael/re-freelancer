file(GLOB FREELANCER_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
add_executable(freelancer_test ${FREELANCER_TEST_SOURCES})
target_link_libraries(freelancer_test PRIVATE freelancer_engine)
# Test frame of anvil: memory limit, background mode, time limit per case. Data file marking a game folder.
re_test_main(freelancer_test FREELANCER EXE/Freelancer.ini)
if(WIN32)
  set_target_properties(freelancer_test PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE,5.01")
endif()
