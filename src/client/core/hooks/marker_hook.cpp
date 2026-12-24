#include "marker_hook.hpp"
#include "hook_manager.hpp"
#include "system/logger.hpp"

#include <game_sa/CVector.h>
#include <game_sa/CRadar.h>

#include <cstdint>

class C3dMarker;

namespace {
    // C3dMarker* __cdecl C3dMarkers::PlaceMarker(uint id, ushort type, CVector& posn, float size,
    //     uchar r, uchar g, uchar b, uchar a, ushort pulsePeriod, float pulseFraction, short rotateRate,
    //     float nrm_x, float nrm_y, float nrm_z, bool zCheck)   (GTA SA 1.0 US)
    constexpr uintptr_t kPlaceMarkerAddr = 0x725120;
    constexpr const char* kHookName = "MarkerHook::C3dMarkers_PlaceMarker";

    using PlaceMarker_t = C3dMarker*(__cdecl*)(unsigned int, unsigned short, CVector&, float,
        unsigned char, unsigned char, unsigned char, unsigned char, unsigned short, float, short,
        float, float, float, bool);
    PlaceMarker_t s_original = nullptr;

    struct BlockedSpot { float x, y, z, radius; };
    // LS stadium entrance (single-player stadium event marker). Radius in metres, 2D; z within 10 m.
    constexpr BlockedSpot kBlocked[] = {
        { 2695.67f, -1704.72f, 10.9f, 4.0f },
    };

    bool IsBlocked(const CVector& p)
    {
        for (const auto& s : kBlocked) {
            const float dx = p.x - s.x, dy = p.y - s.y, dz = p.z - s.z;
            if (dx * dx + dy * dy <= s.radius * s.radius && dz > -10.0f && dz < 10.0f) return true;
        }
        return false;
    }

    C3dMarker* __cdecl hkPlaceMarker(unsigned int id, unsigned short type, CVector& posn, float size,
        unsigned char r, unsigned char g, unsigned char b, unsigned char a, unsigned short pulsePeriod,
        float pulseFraction, short rotateRate, float nx, float ny, float nz, bool zCheck)
    {
        if (IsBlocked(posn)) return nullptr;   // the game handles nullptr (it is what PlaceMarker returns when no slot is free)
        return s_original(id, type, posn, size, r, g, b, a, pulsePeriod, pulseFraction, rotateRate, nx, ny, nz, zCheck);
    }
}

bool MarkerHook::Initialize(HookManager& hooks)
{
    if (!hooks.Install(kHookName, reinterpret_cast<void*>(kPlaceMarkerAddr), reinterpret_cast<void*>(&hkPlaceMarker))) {
        LOG_ERROR("[MarkerHook] Failed to hook C3dMarkers::PlaceMarker.");
        return false;
    }
    s_original = reinterpret_cast<PlaceMarker_t>(hooks.GetOriginal(kHookName));
    if (!s_original) {
        hooks.Uninstall(kHookName);
        LOG_ERROR("[MarkerHook] No original for C3dMarkers::PlaceMarker.");
        return false;
    }
    LOG_INFO("[MarkerHook] Installed (blocked spots: {}).", (int)(sizeof(kBlocked) / sizeof(kBlocked[0])));
    return true;
}

void MarkerHook::Tick()
{
    // CRadar::ms_RadarTrace (175 entries at 0xBA86F0). The stadium trophy is a script blip at the entrance;
    // setting its display flag to BLIP_DISPLAY_NEITHER (0) hides it on the radar and on the pause map.
    static bool s_logged = false;
    for (unsigned int i = 0; i < MAX_RADAR_TRACES; i++) {
        tRadarTrace& t = CRadar::ms_RadarTrace[i];
        if (t.m_nBlipType == 0 || t.m_nBlipDisplayFlag == 0) continue;   // BLIP_NONE, or already hidden
        for (const auto& s : kBlocked) {
            const float dx = t.m_vPosition.x - s.x, dy = t.m_vPosition.y - s.y;
            if (dx * dx + dy * dy > 10.0f * 10.0f) continue;
            t.m_nBlipDisplayFlag = 0;
            if (!s_logged) { s_logged = true; LOG_INFO("[MarkerHook] Hid radar blip {} (sprite {}).", (int)i, (int)t.m_nBlipSprite); }
        }
    }
}

void MarkerHook::Shutdown(HookManager& hooks)
{
    if (hooks.IsInstalled(kHookName)) hooks.Uninstall(kHookName);
    s_original = nullptr;
}
