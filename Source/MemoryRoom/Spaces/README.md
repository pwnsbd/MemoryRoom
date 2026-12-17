# Spaces

**Job:** which space you are in, switching, fades, scene actors (meadow, hallway, album room, sky, ground, dust, time of day)

**Public interface:** `UMemoryRoomSpaceSubsystem`: `GetActive`, `TravelTo`; each space is an `IMemoryRoomSpace` returning its layout and viewing spot

**May depend on:** Layout, Viewer, Gallery

See `docs/design/one-system/ARCHITECTURE.md` (Module map). Check includes with `python Tools/check_module_deps.py`.
