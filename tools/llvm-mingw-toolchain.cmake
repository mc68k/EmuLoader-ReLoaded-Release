# Cross-compile the Windows build from Linux with clang (llvm-mingw: clang, lld, libc++, UCRT):
#   cmake -S . -B build-win-clang -DCMAKE_TOOLCHAIN_FILE=tools/llvm-mingw-toolchain.cmake \
#         -DCMAKE_PREFIX_PATH=/opt/qt6-win-clang -DQT_HOST_PATH=/usr \
#         -DQT_HOST_PATH_CMAKE_DIR=/usr/lib/x86_64-linux-gnu/cmake
# (QT_HOST_PATH*: moc, rcc and uic run on this computer, so they are the Linux Qt's, of the same version)
# The toolchain is the folder of an llvm-mingw release (https://github.com/mstorsjo/llvm-mingw),
# /opt/llvm-mingw unless LLVM_MINGW_ROOT says otherwise; Qt has to be one built with the same
# release (its C++ library is libc++, not GCC's libstdc++, and the two don't mix).
# EL_WIN_ARCH: x86_64 (as it is) or aarch64 (Windows on ARM; needs a Qt built for it).
if(NOT LLVM_MINGW_ROOT)
  if(DEFINED ENV{LLVM_MINGW_ROOT})
    set(LLVM_MINGW_ROOT "$ENV{LLVM_MINGW_ROOT}")
  else()
    set(LLVM_MINGW_ROOT /opt/llvm-mingw)
  endif()
endif()
if(NOT EL_WIN_ARCH)
  set(EL_WIN_ARCH x86_64)
endif()
# (a toolchain file is read again for each compiler check, in a project of its own: these go with it)
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES LLVM_MINGW_ROOT EL_WIN_ARCH)

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR ${EL_WIN_ARCH})
set(CMAKE_C_COMPILER   ${LLVM_MINGW_ROOT}/bin/${EL_WIN_ARCH}-w64-mingw32-clang)
set(CMAKE_CXX_COMPILER ${LLVM_MINGW_ROOT}/bin/${EL_WIN_ARCH}-w64-mingw32-clang++)
set(CMAKE_RC_COMPILER  ${LLVM_MINGW_ROOT}/bin/${EL_WIN_ARCH}-w64-mingw32-windres)
# (the Qt asked for with CMAKE_PREFIX_PATH: a static one, say)
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES CMAKE_PREFIX_PATH)
set(CMAKE_FIND_ROOT_PATH ${LLVM_MINGW_ROOT}/${EL_WIN_ARCH}-w64-mingw32)
if(CMAKE_PREFIX_PATH)
  list(APPEND CMAKE_FIND_ROOT_PATH ${CMAKE_PREFIX_PATH})
else()
  list(APPEND CMAKE_FIND_ROOT_PATH /opt/qt6-win-clang)
endif()
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Qt 6.4's headers count on the C++ library to bring in <iterator> and a few more with other
# headers; this libc++ no longer does. Qt itself was built with the same five named.
set(CMAKE_CXX_FLAGS_INIT "-include iterator -include algorithm -include functional -include utility -include memory")
# The C++ and unwinding libraries that go beside the program (libc++.dll, libunwind.dll)
set(EL_RUNTIME_DLL_DIR ${LLVM_MINGW_ROOT}/${EL_WIN_ARCH}-w64-mingw32/bin)
