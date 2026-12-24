# Security Hardening

<!-- --8<-- [start:summary] -->
libzip includes defensive security measures to reduce the impact of potential security vulnerabilities.
<!-- --8<-- [end:summary] -->

These measures are enabled by default but can be disabled by setting `ENABLE_HARDENING` to `OFF` when configuring the build.

If the host system does not support certain hardening features, libzip will build without them.

## Stack Protection

libzip enables stack protection using compiler flags such as `-fstack-protector-strong` to detect and prevent stack buffer overflows.

## Control Flow Guard

With Visual Studio 2015 or later, MSVC builds enable Control Flow Guard in `Release`, `RelWithDebInfo`, and `MinSizeRel` to check the targets of indirect calls.
If you link libzip statically, use `/GUARD:CF` when linking your application to enable these checks.

## Drop Rights in Command Line Tools

The command line tools drop unnecessary rights on Linux using Landlock and on macOS using the system sandbox, limiting their ability to perform potentially harmful actions.
