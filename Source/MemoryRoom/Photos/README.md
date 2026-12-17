# Photos

**Job:** the photo library: find, load, decode, quality, caches, saves

**Public interface:** `UMemoryPhotoLibrarySubsystem`: `GetCount`, `RequestTexture(Index, Quality)`, `OnLibraryChanged`, folder list

**May depend on:** Shared

See `docs/design/one-system/ARCHITECTURE.md` (Module map). Check includes with `python Tools/check_module_deps.py`.
