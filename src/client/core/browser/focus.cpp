#include "focus.hpp"
#include "browser/manager.hpp"
#include <samp/components/game.hpp>
#include <samp/common.hpp>
#include <hooks/cursor_hook.hpp>
#include <game_sa/CPad.h>

void FocusManager::Update()
{
    auto* game = GetComponent<GameComponent>();
    if (!game)
        return;

    const bool is_cef_focused_now = manager_.IsAnyBrowserFocused();
    const bool force_resync = force_resync_.exchange(false);
    const bool entered_cef_focus = is_cef_focused_now && !was_cef_focused_last_frame_;
    const bool left_cef_focus = !is_cef_focused_now && was_cef_focused_last_frame_;

    if (is_cef_focused_now)
    {
        const bool move_mode = move_mode_.load();
        game->SetCursorMode(move_mode ? CMODE_LOCKCAM : CMODE_LOCKCAMANDCONTROL, FALSE);
        game->ProcessInputEnabling();

        if (move_mode)
        {
            // The mouse is read by the game through DirectInput, not through window messages,
            // so clear the buttons here or a click on the page would fire / punch.
            CPad::NewMouseControllerState.lmb = 0;
            CPad::NewMouseControllerState.rmb = 0;
            CPad::NewMouseControllerState.mmb = 0;
            CPad::NewMouseControllerState.wheelUp = 0;
            CPad::NewMouseControllerState.wheelDown = 0;
            CPad::NewMouseControllerState.bmx1 = 0;
            CPad::NewMouseControllerState.bmx2 = 0;
            if (CPad* pad = CPad::GetPad(0))
            {
                // Mouse -> pad conversion result: left click = fire, right click = aim.
                pad->PCTempMouseState.ButtonCircle = 0;
                pad->PCTempMouseState.RightShoulder1 = 0;
                pad->PCTempMouseState.ButtonSquare = 0;
            }
        }

        const cef_cursor_type_t type = manager_.GetCursorType();
        HCURSOR hCursor = nullptr;
        switch (type) {
            case CT_POINTER:
                hCursor = LoadCursor(nullptr, IDC_ARROW); 
                break;
            case CT_IBEAM:
                hCursor = LoadCursor(nullptr, IDC_IBEAM); 
                break;
            case CT_HAND:
                hCursor = LoadCursor(nullptr, IDC_HAND);  
                break;
            default:
                hCursor = LoadCursor(nullptr, IDC_ARROW); 
                break;
        }

        CursorHook::Instance().SetForcedCursor(hCursor);
        CursorHook::Instance().SetForced(true);
        ::SetCursor(hCursor);

        if (entered_cef_focus || force_resync)
        {
            while (::ShowCursor(TRUE) < 0) {}
        }
    }
    else 
    {
        if (left_cef_focus || force_resync) 
        {
            CursorHook::Instance().SetForced(false);

            while (::ShowCursor(FALSE) >= 0) {}
            ::SetCursor(nullptr);

            game->SetCursorMode(CMODE_NONE, TRUE);
            game->ProcessInputEnabling();
        }
    }

    was_cef_focused_last_frame_ = is_cef_focused_now;
}

void FocusManager::SetInputFocus(int browserId, bool has_focus)
{
    if (has_focus) { 
        input_focused_browser_id_.store(browserId); 
    }
    else {
        int expected_id = browserId; 
        input_focused_browser_id_.compare_exchange_strong(expected_id, -1);
    }
}

bool FocusManager::ShouldBlockChat() const
{
    if (!chat_input_enabled_.load())
        return true;

    const int focused_id = input_focused_browser_id_.load();
    if (focused_id == -1) 
        return false;

    // Block chat if focused browser is configured to control chat input
    auto* instance = const_cast<BrowserManager&>(manager_).GetBrowserInstance(focused_id);
    if (instance) { 
        return instance->controls_chat_input; 
    }

    return false;
}