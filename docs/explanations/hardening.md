# Security Hardening

<!-- --8<-- [start:summary] -->
libzip includes defensive security measures to reduce the impact of potential security vulnerabilities.
<!-- --8<-- [end:summary] -->

## Drop Rights in Command Line Tools

The command line tools drop unnecessary rights on Linux using Landlock, limiting their ability to perform potentially harmful actions.
