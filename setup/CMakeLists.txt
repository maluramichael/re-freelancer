# re-freelancer-setup.exe (docs/installer.md). Brings freelancer.exe, the launcher and the documents as RCDATA, never a
# file of the game. Built for XP like the engine.

# Text files with CRLF for Notepad.
foreach(document LICENSE NOTICE THIRD_PARTY)
  set(source ${CMAKE_SOURCE_DIR}/${document})
  if(document STREQUAL "THIRD_PARTY")
    set(source ${source}.md)
  endif()
  configure_file(${source} ${CMAKE_CURRENT_BINARY_DIR}/${document}.txt @ONLY NEWLINE_STYLE CRLF)
endforeach()

# The numbers are the IDR_* of resource.h.
set(payload "2000 RCDATA \"$<TARGET_FILE:freelancer>\"\n2001 RCDATA \"$<TARGET_FILE:freelancer_launcher>\"\n")
string(APPEND payload "2002 RCDATA \"${CMAKE_CURRENT_BINARY_DIR}/LICENSE.txt\"\n")
string(APPEND payload "2003 RCDATA \"${CMAKE_CURRENT_BINARY_DIR}/NOTICE.txt\"\n")
string(APPEND payload "2004 RCDATA \"${CMAKE_CURRENT_BINARY_DIR}/THIRD_PARTY.txt\"\n")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/payload-$<CONFIG>.rc" CONTENT "${payload}")

add_executable(freelancer_setup WIN32 setup.cpp installer.cpp installer.h game_check.cpp game_check.h resource.h
               setup.rc setup.manifest ${CMAKE_SOURCE_DIR}/launcher/window_picture.cpp
               "${CMAKE_CURRENT_BINARY_DIR}/payload-$<CONFIG>.rc")
add_dependencies(freelancer_setup freelancer freelancer_launcher)
# setup.rc already holds the manifest; Ninja (tools/check.ps1) would embed it twice.
set_source_files_properties(setup.manifest PROPERTIES HEADER_FILE_ONLY ON)
set_target_properties(freelancer_setup PROPERTIES OUTPUT_NAME re-freelancer-setup
                      LINK_FLAGS "/SUBSYSTEM:WINDOWS,5.01 /MANIFEST:NO")
target_include_directories(freelancer_setup PRIVATE ${CMAKE_SOURCE_DIR}/launcher)
target_compile_definitions(freelancer_setup PRIVATE FREELANCER_VERSION="${FREELANCER_VERSION}")
target_link_libraries(freelancer_setup PRIVATE freelancer_engine user32 gdi32 shell32 ole32 uuid advapi32 comctl32)
