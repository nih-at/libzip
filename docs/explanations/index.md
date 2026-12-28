# Explanations

This section contains explanations of the design and rationale behind libzip. It is intended for readers who want to understand the motivation and goals of libzip.

For a comprehensive reference manual, see the [Reference](../documentation/index.md) section. To get started, refer to the [Tutorials](../tutorials/index.md) section. For examples of using libzip and how to approach various programming problems, see the [How-To Guides](../guides/index.md) section.

## [API Changes](api-changes.md)

--8<-- "docs/explanations/api-changes.md:summary"


## [Thread Safety](threads.md)

--8<-- "docs/explanations/threads.md:summary"


## [Security Hardening](hardening.md)

--8<-- "docs/explanations/hardening.md:summary"


## [Notes on Writing a ZIP Scanner](scanner.md)

This section explains why using libzip (or any general-purpose ZIP library) to write a virus scanner for ZIP archives is not a good idea.
