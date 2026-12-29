# The compiler's libraries

On Windows, `EmuLoader-ReLoaded.exe` has parts of its compiler's own libraries built in, as every program made with
that compiler does. The compiler is llvm-mingw (https://github.com/mstorsjo/llvm-mingw):

| Part | Source | License |
|------|--------|---------|
| libc++, libunwind and compiler-rt (LLVM) | https://github.com/llvm/llvm-project | Apache 2.0 with LLVM Exceptions (`LLVM-license.txt`) |
| MinGW-w64's runtime | https://www.mingw-w64.org | several permissive licenses (`MinGW-w64-runtime.txt`) |
| winpthreads (MinGW-w64) | https://www.mingw-w64.org | MIT and BSD (`winpthreads.txt`) |

They're used without changes.
