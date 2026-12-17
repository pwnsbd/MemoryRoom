# Viewer

**Job:** open / close / hold a photo

**Public interface:** `UMemoryRoomPhotoViewer`: `Open`, `Close`, `Toggle`, `GetOpenPhoto`, `OnOpened/OnClosed`; `Hold`/`Drop`. Registers itself as the Interaction handler for prints

**May depend on:** Interaction, Prints, Rig, Layout (spot interface only)

See `docs/design/one-system/ARCHITECTURE.md` (Module map). Check includes with `python Tools/check_module_deps.py`.
