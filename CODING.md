# Coding Guidelines

These guidelines outline the coding standards and best practices for contributing to the libzip project. Following these guidelines helps maintain code quality, readability, and consistency across the project.

These are guidelines, not hard rules. If they get in the way of achieving their goals, use your best judgment, but don't disregard them without good reason. If you're unsure, ask us first.

## Portability

libzip is written in C89 and aims to be portable across various platforms. When contributing code, please ensure that it adheres to the following portability guidelines:

- Variables must be declared at the beginning of a block, before any executable statements.

- For fixed width integer types, use the `zip_int*_t` and `zip_uint*_t` types defined in `zipint.h`. Avoid using standard types `int*_t`, `uint*_t` directly.

- When using non-standard functions, detect their availability using cmake and provide a fallback implementation if necessary. Localize the use of `#ifdef` to one place (e.g. in `compat.h`) and use functions directly in the rest of the code.

Programs using libzip (i. e. code in the `src` and `examples` directories) should only use the public API and thus include `zip.h` and not `zipint.h`. Test programs should prefer `zip.h` but may include `zipint.h` if they test internal aspects of the library.

## Formatting

Use `clang-format` with the provided `.clang-format` configuration file to format your code. This ensures consistent code style across the project.

## Comments and Readability

If the code is not self-explanatory, add comments to clarify its purpose and logic. Use comments to describe complex algorithms, important decisions, and any non-obvious behavior or assumptions.

Avoid redundant comments that simply restate the code or reference bugs you fixed.

## Robustness

To help ensure the robustness of the code, avoid patterns that lead to errors or inconsistencies.

### Validate Arguments

Always validate function arguments to ensure they meet the expected criteria. For local functions where the arguments are known to be valid, this may be skipped.

### Managing Structures

When creating new structures, provide functions to create and initialize them, as well as functions to free them. This ensures proper memory management and encapsulation of the structure's implementation details:

```c
my_struct_t *my_struct_new(void);
void my_struct_free(my_struct_t *s);
```

If the structures are allocated on the stack or included in other structures, provide functions to initialize and finalize them. This ensures proper initialization and cleanup of the structure's resources:

```c
void my_struct_init(my_struct_t *s);
void my_struct_fini(my_struct_t *s);
```

### Parsing and Assembling Binary Data

Use `zip_buffer_t` to parse or assemble bytes that libzip interprets, for example headers, extra fields, or signatures. Its functions check that every access is within the buffer. After a failed access, all following ones fail as well, so it is enough to check for errors once at the end:

```c
version = _zip_buffer_get_16(buffer);
length = _zip_buffer_get_16(buffer);
name = _zip_buffer_get(buffer, length);

if (!_zip_buffer_ok(buffer)) {
    /* handle error */
}
```

When a buffer has to be read or filled completely, use `_zip_buffer_eof()` instead of `_zip_buffer_ok()`.

This does not apply to data that is only passed through, like file contents.

### Avoid Code Duplication

If the same logic is needed in multiple places, consider creating a helper function instead of duplicating code. This promotes code reuse and maintainability.

### Fix Underlying Issues, not Local Symptoms

When encountering a bug or unexpected behavior, focus on identifying and fixing the root cause rather than applying fixes that only address the one occurrence of the problem.

## Public API

### Naming Conventions

Prefix all public API symbols with `zip_` or `ZIP_` to avoid name collisions with other libraries or user code.

Keep private symbols in the `zipint.h` header file. 

### Avoid Incompatible Changes

When making changes to the libzip API, maintain backwards compatibility. Avoid breaking changes unless absolutely necessary. If existing code needs to be adapted, document it in `API-CHANGES.md`.

### Private Structures

In most cases, the members of a structure should be kept private. This allows changing them later without breaking the API.

In `zipint.h`:
```c
struct zip_my_struct {
    int member1;
    char *member2;
};
```

In `zip.h`:
```c
typedef struct zip_my_struct my_struct_t;
```

### No Names for Arguments

In the public API, function declarations should not include names for arguments, as these might conflict with preprocessor defines in the calling code.

```c
ZIP_EXTERN int zip_open(const char * _Nonnull, int, int * _Nullable);
ZIP_EXTERN void zip_close(zip_t * _Nonnull);
```

### Extern Functions

All functions that are part of the public API should be declared with `ZIP_EXTERN` to ensure proper symbol visibility across different platforms and compilers:

```c
ZIP_EXTERN int zip_open(const char * _Nonnull path, int flags, int * _Nullable errorp);
ZIP_EXTERN void zip_close(zip_t * _Nonnull archive);
```

### Allowing NULL

Whether a function argument or return value can be `NULL` should be annotated in the function declaration using `_Nonnull` and `_Nullable` macros:

```c
ZIP_EXTERN int zip_open(const char * _Nonnull path, int flags, int * _Nullable errorp);
ZIP_EXTERN void zip_close(zip_t * _Nonnull archive);
ZIP_EXTERN const char *_Nonnull zip_libzip_version(void);
```

## Testing

libzip has an extensive test suite. 

While we strive for good coverage, we also want to avoid the test suite being orders of magnitude larger than the library itself. 

Adhere to the following guidelines. Submissions that disregard these guidelines **will be rejected**.

### nihtest

For tests reading input files or creating output files, use [nihtest](https://nih.at/nihtest/). It is a framework to test command-line programs, allowing to set up input files and comparing output against expected results.

#### Standard Test Programs

When possible, use `zipsh_regress` or `sourcesh` instead of writing custom test programs. If your test requires functionality not provided by these tools, adding it to the tools is preferred. When in doubt, ask the maintainers first. 

We will not accept standalone test programs that could have been written using these tools, nor any such additions to existing standalone test programs. If you need to write a custom test program, clearly explain why the existing tools are insufficient.

#### Input Files

Place input files in the `data` directory or inline in the nihtest case; do not create them dynamically within the test program.

### Unit Tests

For unit tests, use [CMocka](https://cmocka.org/). We will not accept unit tests that do not use CMocka.

If your test directly calls internal functions, link it against `zip_regress`. 

We prefer using `run_test_table()` for repeated test scenarios instead of writing separate test functions for each input combination.  It is provided in `cmocka_utilities.h`.

Test programs that contain multiple sub-tests must run all tests and report the results for each sub-test individually. They should not stop execution after a sub-test fails.


## Documentation

All public functions, types, and macros should be documented in the provided man pages, which also serve as the reference section of the website.

Note that any documented aspect is part of the public API and should be considered stable and subject to the project's compatibility guarantees.  Aspects that are not documented are undefined behavior, which means users should not rely on them and they may be defined as needed later. Therefore implementation details we don't want to guarantee going forward should not be documented.

The reference documentation should be written with the user's perspective in mind: it should clearly explain which prerequisites have to be met when calling a function, what the function does, the meaning of its arguments, the expected return values, and any potential side effects or error conditions. Avoid documenting internal implementation details and keep the documented prerequisites simple and easy to understand.

The reader is expected to have a basic understanding of C programming and conventions. Use your judgment what should be obvious (e. g. an argument may only be `NULL` if explicitly allowed by the documentation) and what should be explicitly documented.
