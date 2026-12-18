# Security Hardening

<!-- --8<-- [start:summary] -->
libzip includes defensive security measures to reduce the impact of potential security vulnerabilities.
<!-- --8<-- [end:summary] -->

These measures are enabled by default but can be disabled by setting `ENABLE_HARDENING` to `OFF` when configuring the build.

If the host system does not support certain hardening features, libzip will build without them.

## Stack Protection

libzip enables stack protection using compiler flags such as `-fstack-protector-strong` to detect and prevent stack buffer overflows.

## Drop Rights in Command Line Tools

The command line tools drop unnecessary rights on Linux using Landlock, limiting their ability to perform potentially harmful actions.
