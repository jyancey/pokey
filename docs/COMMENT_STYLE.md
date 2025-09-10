---
post_title: 'Comment Style Guide for Pokey'
author1: 'John Yancey'
microsoft_alias: 'n/a'
ai_note: 'assisted'
summary: 'Compact, consistent commenting conventions for headers and sources in this C codebase.'
# internal-doc (slug/featured_image intentionally omitted)
categories: ['engine-internals']
tags: ['docs','style','comments','c']
post_date: '2025-09-10'
---
<!-- markdownlint-disable MD041 -->

## Goal

Provide a compact, easy-to-follow comment style that matches the established
pattern used in the project: short legacy-style file headers together with
Doxygen-style public API blocks in headers, and short C-style comments for
internal/static helpers in sources. Keep comments short, informative, and
placed where readers expect them.

## Scope

Applies to all new and modified .c and .h files in this repository. Existing
files may be adapted gradually; prefer minimal, targeted changes when
touching unrelated code.

## High-level rules

### File headers

Each source and header should start with a short legacy-style file header,
for example:

```c
/* @(#)filename - brief description */
```


### Public API in headers

Use Doxygen-style comment blocks (`/** ... */`) for exported types and functions. Keep the legacy file header, then add Doxygen blocks that include @brief, @param, and @return where applicable.

### Source files

Keep the legacy short file header in .c files and use standard C-style block
comments (`/* ... */`) for internal/static helpers and inline notes. Reserve
Doxygen blocks in .c for functions.

### Struct members

For public structs prefer trailing member comments using `/**< ... */` to keep
declarations compact and documentation-friendly.

### Inline comments

Prefer C-style block comments for explanatory multi-line comments. The
repository historically uses block comments; remain consistent with that
style.

### TODO and FIXMEs

Annotate actionable items as follows:

```c
/* TODO(username): short reason */
```

Keep TODOs brief and actionable.

### Noisy comments

Avoid commenting the obvious. Prefer comments that explain intent, trade-offs,
or non-obvious invariants.

## Minimal examples

### Header file (public API)

```c
/* @(#)foo.h - Public API for foo helpers
 *
 * Brief description of the module
 *
 * Copyright (c) 2025 Your Name <you@example.com>
 */

#ifndef FOO_H
#define FOO_H

/**
 * @brief Foo structure.
 * Represents a collection with an optional name.
 */
typedef struct {
  int count; /**< Number of items */
  char *name; /**< Optional name (NULL if unnamed) */
} Foo;

/**
 * @brief Initialize an existing Foo structure.
 * @param out Pointer to an existing Foo to initialize (NULL is no-op)
 * @return int 1 on success, 0 on failure
 */
int foo_init(Foo *out);

#endif /* FOO_H */
```

### Source file (implementation)

```c
/* @(#)foo.c - Foo implementation
 *
 * Brief description of the module
 *
 * Copyright (c) 2025 Your Name <you@example.com>
 */

#include "foo.h"
#include <stdlib.h>
#include <string.h>

/**
 * @brief Initialize an existing Foo structure.
 * @param out Pointer to an existing Foo to initialize (NULL is no-op)
 * @return int 1 on success, 0 on failure
 */
int foo_init(Foo *out) {
  if (!out) {
    return 1; /* no-op */
  }
  out->count = 0;
  out->name = NULL;
  return 1;
}
```

## Rationale

This hybrid style matches the repository's existing files while providing a
clear, Doxygen-friendly way to document public APIs.

Use trailing member comments (e.g. `/**< */`) for public structs to make
generated docs clearer.

## Adoption

New files should follow this guide immediately. When modifying existing files,
update comments to follow this pattern only when the change is small and
low-risk; otherwise, prefer a separate documentation-cleanup PR.

## Contact

If you want to change the style, propose a brief PR updating this file and a
small set of representative headers/sources as examples.
