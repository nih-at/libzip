# Rejected Proposals

<!-- --8<-- [start:summary] -->
This document lists proposals that were rejected and the reasons for their rejection.
<!-- --8<-- [end:summary] -->

## `-Wunsafe-buffer-usage`

The `-Wunsafe-buffer-usage` warning disallows pointer arithmetic. It is meant for C++ code, where safer and more idiomatic alternatives exist. Its documentation explicitly states that it is intended for C++ code.

In C, every array access involved pointer arithmetic, and disallowing it would disallow arrays, which are an essential part of the language.

Hiding every array access behind an accessor function would add overhead and reduce code readability.
