# Run at each build (cmake -P): the build identifier shown with the version, from git when it's
# built, so it's never left over from when the build folder was set up.
#   ID       a given identifier (tools/package-windows.sh's); empty: git's short revision, with
#            "-modified" when files differ from it (as the packaging script marks it), "dev" without git
#   SRC      the source folder; OUT the folder for BuildRev.h
#   RC_IN    emuloader.rc.in, with RC_OUT where it goes (Windows: the file properties' version)
# The files are rewritten only when what they say changes, so a build that changed nothing
# compiles nothing again.
if(ID)
  set(REV "${ID}")
else()
  execute_process(COMMAND git rev-parse --short HEAD WORKING_DIRECTORY "${SRC}" OUTPUT_VARIABLE REV
                  RESULT_VARIABLE failed OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
  if(failed OR NOT REV)
    set(REV "dev")
  else()
    execute_process(COMMAND git status --porcelain --untracked-files=no WORKING_DIRECTORY "${SRC}"
                    OUTPUT_VARIABLE changed ERROR_QUIET)
    if(changed)
      set(REV "${REV}-modified")
    endif()
  endif()
endif()

function(write_if_changed file text)
  if(EXISTS "${file}")
    file(READ "${file}" old)
    if(old STREQUAL text)
      return()
    endif()
  endif()
  file(WRITE "${file}" "${text}")
endfunction()

write_if_changed("${OUT}/BuildRev.h"
  "// Made at each build by tools/build-rev.cmake\n#pragma once\n#define EL_BUILD_REV \"${REV}\"\n")

if(RC_IN)
  set(EL_BUILD_REV "${REV}")
  set(CMAKE_SOURCE_DIR "${SRC}")
  configure_file("${RC_IN}" "${RC_OUT}.new" @ONLY)
  file(READ "${RC_OUT}.new" rc)
  file(REMOVE "${RC_OUT}.new")
  write_if_changed("${RC_OUT}" "${rc}")
endif()
