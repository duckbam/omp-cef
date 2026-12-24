#pragma once

class HookManager;

// Hides single-player 3D markers and their radar / map icons (the red cylinders) that the server cannot remove,
// such as the LS stadium entrance. Hooks C3dMarkers::PlaceMarker and skips markers
// placed inside one of the blocked spots. Everything else (server checkpoints,
// race checkpoints, other markers) is drawn as before.
namespace MarkerHook
{
    bool Initialize(HookManager& hooks);
    void Shutdown(HookManager& hooks);
    // Call once per frame on the game thread: hides the radar/map icon of the same spots.
    void Tick();
}
