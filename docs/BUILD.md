Building 9xdriversbkp

The release binary was built on an x86-64 Linux host with Python 3, GCC 14.2.0 and GNU binutils 2.44. The GNU build needs the 32-bit x86 compiler backend and an ld supporting the i386pe emulation. No 32-bit C library, Windows SDK or target machine is needed to compile.

From the project root on Linux, run

```sh
python3 build.py --gnu
python3 audit_pe.py
sha256sum -c SHA256SUMS
python3 tests/run_tests.py
```

The first command creates 9xdriversbkp.exe. The second checks the PE, disassembly, import list and the icon payload against assets/9xdriversbkp.ico, then writes AUDIT.TXT. Run the scripts with assertions enabled. SHA256SUMS records the distributed binary. A different toolchain can produce a different digest.

The default build.py route uses Clang, lld-link and llvm-objdump (LLVM 17 or newer) to target i686-pc-windows-msvc with the i386 instruction set. Use CLANG, LLD_LINK and LLVM_OBJDUMP to override their paths. The GNU route accepts CC, LD and AS. The release checks below used the GNU route.

Both routes link a freestanding ANSI x86 GUI executable with OS and subsystem versions set to 4.0, relocations and a zero PE timestamp. The icon is linked from a COFF resource object generated from the single-image Windows ICO. Import libraries, GNU export placeholders, object files and synthetic test data remain in build/. The build-time placeholders are never distributed or loaded by the application.

Host tests require a POSIX host, Python with zlib and GCC or Clang with AddressSanitizer and UndefinedBehaviorSanitizer. Set CC to select the host C compiler. The runner compiles six native suites, generates synthetic devices, INF, CREG and CAB data and writes TESTS.TXT. An independent CAB check runs when host libarchive is available. The program itself uses neither libarchive nor zlib.

The delivered run used ASAN_OPTIONS=detect_leaks=0 because the host prevented LeakSanitizer from inspecting processes. AddressSanitizer's memory-access checks and UndefinedBehaviorSanitizer remained active. An unrestricted host can use the runner's default leak detection setting.

The release check rebuilt in a fresh directory and compared the two executables byte for byte. To repeat it, extract a second clean copy, run the same GNU build there with the same tools, and compare the two files with cmp. The executable audit and host tests do not exercise the historical Windows loader or GUI.
