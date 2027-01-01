anvil_add_setup(freelancer_setup NAME re-freelancer VERSION ${FREELANCER_VERSION}
  ENGINE freelancer ENGINE_NAME freelancer.exe
  LAUNCHER freelancer_launcher LAUNCHER_NAME re-freelancer-launcher.exe
  FILES "${CMAKE_SOURCE_DIR}/LICENSE=LICENSE.txt" "${CMAKE_SOURCE_DIR}/NOTICE=NOTICE.txt"
        "${CMAKE_SOURCE_DIR}/THIRD_PARTY.md=THIRD_PARTY.txt"
  ICON ../app/freelancer.ico SOURCES setup.cpp game_hooks.cpp game_hooks.h game_check.cpp game_check.h)
target_link_libraries(freelancer_setup PRIVATE freelancer_engine anvil::launcher)

# The setup embeds the launcher verbatim. Favor size in both tools, leaving the game on speed optimizations.
if(NOT RE_CHECK)
  foreach(tool freelancer_setup re_setup re_launcher re_launcher_ui)
    target_compile_options(${tool} PRIVATE "$<$<CONFIG:Release>:/Os;/Ob1>")
  endforeach()
endif()
