# The story pilot: it plays the story missions, in the tests (tests/) and in the program (`freelancer -story`).
# Its namespace is fltest, it began as part of the story tests.
file(GLOB FREELANCER_PILOT_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
add_library(freelancer_pilot STATIC ${FREELANCER_PILOT_SOURCES})
target_include_directories(freelancer_pilot PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(freelancer_pilot PUBLIC freelancer_engine)
re_reserve_windows_names(freelancer_pilot)
