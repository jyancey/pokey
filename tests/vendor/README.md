# Vendored test harness: greatest.h

This directory contains a vendored copy of the single-header test harness
`greatest.h` used by the project's unit tests. The header was copied from the
upstream project and includes the original license block in the header.

Upstream source
- Repository: https://github.com/silentbicycle/greatest
- Canonical raw header: https://raw.githubusercontent.com/silentbicycle/greatest/master/greatest.h

License
- The upstream header includes a permissive ISC-style license and copyright
  notice (Scott Vokes). The full license text is preserved at the top of the
  vendored `greatest.h` file. Keep that license header in place if you update
  or replace the file.

Updating the vendored header
- To update to the latest upstream single-file header, download and replace
  `tests/vendor/greatest.h`. Example (from project root):

```sh
curl -fsSL -o tests/vendor/greatest.h \
  https://raw.githubusercontent.com/silentbicycle/greatest/master/greatest.h
```

- For reproducible builds consider pinning to a specific tag/commit and
  recording the commit hash here (you can add it as `VENDOR_COMMIT: <sha>`).

Attribution
- Upstream project: "greatest" by Scott Vokes (https://github.com/silentbicycle/greatest).
