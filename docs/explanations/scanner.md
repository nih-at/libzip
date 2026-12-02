# Notes about Writing a ZIP Scanner

The ZIP archive specification is complicated, ambiguous, and poorly defined. These shortcomings can be exploited to craft archives that can be interpreted in wildly different ways, including showing a completely different set of files, depending on how an implementation interprets the specification and resolves the ambiguities.

In the past, we had multiple requests to change libzip’s interpretation to better align with other major implementations. This is good for usability, up to a point: users expect consistent results across implementations.

However, the main argument for these changes has been to improve security: When libzip is used to implement a virus scanner for ZIP archives, it will miss files that other implementations would process.

The lesson that should have been taken from this is that libzip, or any other library meant for normal use, is not suitable for a scanner, which should check the archive according to **all** possible interpretations, checking the files and data included by any of them. That is the only way to ensure that, no matter which implementation a user uses, the data they see will have been screened by the scanner.

These ambiguities occur mostly in specifically constructed archives that exploit edge cases in the ZIP specification, and those are exactly the kind of archives that a scanner needs to handle correctly.

## The Structure of ZIP Archives

A ZIP archive consists of a sequence of file entries, followed by a central directory, an end-of-central-directory record, and optionally an archive comment.

The end-of-central-directory record points to the central directory, which in turn points to all the file entries in the archive. 

Inside a file entry, the file name and modification time can be stored in multiple places.

## Parsing Direction

There are two main approaches to parsing a ZIP archive: starting at the beginning of the file and reading through each file entry sequentially, or finding the central directory and following its references to the file entries. If an archive contains a sequence of file entries, a central directory, another sequence of file entries, and another central directory, the two approaches will see different sets of files. 

There are common implementations for both approaches, and they cannot be made to agree. At best they can detect such inconsistencies and report an error, possibly after already having processed files.

## Hiding in the Comment

The archive comment is any data after the end-of-central-directory record. This means it can contain another end-of-central-directory record. 

An implementation may process a different central directory, and therefore a different set of files, depending on how it handles slightly invalid central directories and whether it searches for another end-of-central-directory record after rejecting the first.

## Duplicated Metadata

Since the original format had severe limitations, multiple extensions were introduced to store additional or more detailed metadata about files, such as UTF-8 file names and extended timestamps. Also, most metadata is duplicated between the local file header and the central directory.

Depending on the implementation and which extensions are supported, they can see different file names or even different compression algorithms, leading to different file data.

## Gaps and Overlaps

There can be gaps between file entries or before the first one. This can make a file look like a ZIP archive if read from the back, while looking like a completely different type of file when read from the beginning. (This is even explicitly documented for creating self-extracting archives by prepending the executable stub before the ZIP data.)

Overlapping file entries can be used to make a small archive expand into a large amount of data when extracted.

