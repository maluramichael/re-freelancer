file(GLOB_RECURSE FREELANCER_ENGINE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
add_library(freelancer_engine STATIC ${FREELANCER_ENGINE_SOURCES})
target_include_directories(freelancer_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(freelancer_engine PUBLIC anvil::core)
