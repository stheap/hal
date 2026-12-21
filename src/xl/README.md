# XLoader (XL)

hal's own loader for Castle's public web player core. It powers the editor's Test button.

Nothing from Castle is bundled or committed: XLoader fetches the core from the public CDN at runtime,
caches it in `~/.hal/engine`, keeps it current and works offline from the cache.

| File | Role |
|---|---|
| `xl.hpp` | public API (`hal::xl`): `cached`, `refresh`, `manifest`, `route`, `backgroundSync`, `cmd` |
| `internal.hpp` | constants and helpers shared inside the module |
| `cdn.cpp` | plain HEAD and GET requests to the CDN |
| `cache.cpp` | cache layout, update check, verified download, atomic swap, pruning, offline fallback |
| `routes.cpp` | HTTP routes the editor server mounts: `/engine`, `/engine/play`, `/engine/<variant>/<file>`, `/player/...` |
| `cmd.cpp` | `hal xl [status\|update\|path]` (alias `hal engine`) and the background refresh |
| `pages/probe.html`, `pages/play.html` | the probe and Test pages, embedded at build time |

Rules: never bypass an access control (a 403 on a missing file is just a missing file), never redistribute
the core, never push or save from the Test page. `HAL_NO_XL=1` turns the background refresh off.
