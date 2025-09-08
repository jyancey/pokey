Comment style guide for pokey
Comment style guide for pokey
=============================

Goal
----

Provide a compact, easy-to-follow comment style that matches the established
pattern used in the project: short legacy-style file headers together with
Doxygen-style public API blocks in headers, and short C-style comments for
internal/static helpers in sources. Keep comments short, informative, and
placed where readers expect them.

Scope
-----

Applies to all new and modified .c and .h files in this repository. Existing
files may be adapted gradually; prefer minimal, targeted changes when
touching unrelated code.

High-level rules
----------------

File header
-----------

Each source and header should start with a short legacy-style file header,
for example:

```c
/* @(#)filename - brief description */
```

This preserves historical provenance and matches existing files (see
`src/movegen.c` and `inc/movegen.h`).

Public API in headers
---------------------

Use Doxygen-style comment blocks (/** ... */) for exported functions and types.
Keep the legacy file header, then add Doxygen blocks that include @brief,
@param and @return where applicable.

Source files
------------

Keep the legacy short file header in .c files and use standard C-style block
comments (/* ... */) for internal/static helpers and inline notes. Reserve
Doxygen blocks in .c only for functions that are part of the public API and
are implemented in the same file.

Struct members
--------------

For public structs prefer trailing member comments using /**< ... */ to keep
declarations compact and documentation-friendly.

Inline comments
---------------

Prefer C-style block comments for explanatory multi-line comments. The
repository historically uses block comments; remain consistent with that
style.

TODO and FIXMEs
---------------

Annotate actionable items as follows:

```c
/* TODO(username): short reason */
```

Keep TODOs brief and actionable.

Noisy comments
--------------

Avoid commenting the obvious. Prefer comments that explain intent, trade-offs,
or non-obvious invariants.

Minimal examples
-----------------

Header file (public API)
------------------------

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
 * @brief Initialize an existing Foo
 *
 * @param out pointer to an existing Foo to initialize (NULL is no-op)
 * @return 1 on success, 0 on failure
 */
int foo_init(Foo *out);

#endif /* FOO_H */
```

Source file (implementation)
-----------------------------

```c
/* @(#)foo.c - Foo implementation
 *
 * Brief description of the module
 *
 * Copyright (c) 2025 Your Name <you@example.com>
 */


Comment style guide for pokey
=============================

This document defines the preferred comment style for the pokey repository.
It keeps the historical short file headers while encouraging Doxygen-style
public API blocks in headers and concise C-style comments in implementation
files.

Applicability
-------------

Apply these rules to all new files and to small, low-risk edits of existing
files. For large-scale reformatting prefer a dedicated cleanup PR.

Rules
-----

File header
^^^^^^^^^^^

Start each file with a short legacy-style header, for example:

```c
/* @(#)filename - brief description */
```

Public headers
^^^^^^^^^^^^^^

Document exported functions, types and macros with Doxygen-style blocks
using `/** ... */`. Include `@brief`, `@param` and `@return` where useful.

Implementation files
^^^^^^^^^^^^^^^^^^^^

Keep the short file header. Use plain C block comments (e.g. `/* ... */`) for
internal helpers and explanatory notes. Use Doxygen in `.c` only for symbols
that are part of the public API implemented in the file.

Struct member comments
^^^^^^^^^^^^^^^^^^^^^^

For public structs prefer trailing member comments such as `/**< ... */` so
generated docs show member descriptions next to fields.

Inline comments
^^^^^^^^^^^^^^^

Use block comments for multi-line explanations. Avoid commenting obvious
lines; prefer comments that explain intent, invariants, or non-obvious
behaviour.

TODOs
^^^^^

Mark actionable items with a short TODO tag:

```c
/* TODO(username): short reason */
```

Examples
--------

Header (public API):

```c
/* @(#)foo.h - Public API for foo helpers
 *
 * Brief description
 */

#ifndef FOO_H
#define FOO_H

/**
 * @brief Initialize an existing Foo
 * @param out pointer to an existing Foo to initialize (NULL is no-op)
 * @return 1 on success, 0 on failure
 */
int foo_init(Foo *out);

#endif /* FOO_H */
```

Implementation (internal helper):

```c
/* @(#)foo.c - Foo implementation */

#include "foo.h"

/* Reset internal fields; does not free backing storage. */
static void helper_reset(Foo *f) {
  f->count = 0;
}
```

Rationale
---------

This hybrid style matches the repository's existing files while providing a
clear, Doxygen-friendly way to document public APIs.

If you'd like, I can apply this style to one representative header (for
example `inc/movegen.h`) and then run the test suite to confirm there are
no accidental API breaks.

Notes and rationale
-------------------

This hybrid pattern keeps the repository consistent with existing files while
enabling Doxygen-compatible public API documentation.

Use trailing member comments (e.g. `/**< */`) for public structs to make
generated docs clearer.

Adoption
--------

New files should follow this guide immediately. When modifying existing files,
update comments to follow this pattern only when the change is small and
low-risk; otherwise, prefer a separate documentation-cleanup PR.

Contact
-------

If you want to change the style, propose a brief PR updating this file and a
small set of representative headers/sources as examples.
