#include "plib/gnw/dxinput.h"

#include "plib/gnw/debug.h"
#include "plib/gnw/svga.h"

namespace fallout {

static bool dxinput_mouse_init();
static void dxinput_mouse_exit();
static bool dxinput_keyboard_init();
static void dxinput_keyboard_exit();

bool gUseAbsoluteMouse = false;

// PT-BR: a click shorter than one frame (touchpads, slow frames) is not visible
// in the polled state. Press events which were not seen by polling are kept
// until the next poll.
static bool gButtonWasDown[2] = { false, false };
static bool gButtonPressSeen[2] = { false, false };
static bool gButtonPressPending[2] = { false, false };

static int gMouseWheelDeltaX = 0;
static int gMouseWheelDeltaY = 0;

// 0x4E0400
bool dxinput_init()
{
    if (SDL_InitSubSystem(SDL_INIT_EVENTS) != 0) {
        return false;
    }

    if (!dxinput_mouse_init()) {
        goto err;
    }

    if (!dxinput_keyboard_init()) {
        goto err;
    }

    return true;

err:

    dxinput_mouse_exit();

    return false;
}

// 0x4E0478
void dxinput_exit()
{
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
}

// 0x4E04E8
bool dxinput_acquire_mouse()
{
    return true;
}

// 0x4E0514
bool dxinput_unacquire_mouse()
{
    return true;
}

// 0x4E053C
bool dxinput_get_mouse_state(MouseData* mouseState)
{
    // CE: This function is sometimes called outside loops calling `get_input`
    // and subsequently `GNW95_process_message`, so mouse events might not be
    // handled by SDL yet.
    //
    // TODO: Move mouse events processing into `GNW95_process_message` and
    // update mouse position manually.
    SDL_PumpEvents();

    Uint32 buttons = SDL_GetRelativeMouseState(&(mouseState->x), &(mouseState->y));

    int cursorX;
    int cursorY;
    if (dxinput_get_absolute_position(&cursorX, &cursorY)) {
        int windowWidth;
        int windowHeight;
        SDL_GetWindowSize(gSdlWindow, &windowWidth, &windowHeight);
        if (cursorX >= 0 && cursorX < windowWidth && cursorY >= 0 && cursorY < windowHeight) {
            buttons |= SDL_GetGlobalMouseState(NULL, NULL);
        }
    }

    mouseState->buttons[0] = (buttons & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
    mouseState->buttons[1] = (buttons & SDL_BUTTON(SDL_BUTTON_RIGHT)) != 0;
    for (int index = 0; index < 2; index++) {
        bool isDown = mouseState->buttons[index] != 0;
        if (isDown && !gButtonWasDown[index] && !gButtonPressPending[index]) {
            gButtonPressSeen[index] = true;
        }
        gButtonWasDown[index] = isDown;

        if (gButtonPressPending[index]) {
            gButtonPressPending[index] = false;
            mouseState->buttons[index] = 1;
        }
    }
    mouseState->wheelX = gMouseWheelDeltaX;
    mouseState->wheelY = gMouseWheelDeltaY;

    gMouseWheelDeltaX = 0;
    gMouseWheelDeltaY = 0;

    return true;
}

// PT-BR: Only the movement, clicks stay in the queue for `dxinput_get_mouse_state`.
void dxinput_get_mouse_movement(int* x, int* y)
{
    SDL_PumpEvents();
    SDL_GetRelativeMouseState(x, y);
}

// 0x4E05A8
bool dxinput_acquire_keyboard()
{
    return true;
}

// 0x4E05D4
bool dxinput_unacquire_keyboard()
{
    return true;
}

// 0x4E05FC
bool dxinput_flush_keyboard_buffer()
{
    SDL_FlushEvents(SDL_KEYDOWN, SDL_TEXTINPUT);
    return true;
}

// 0x4E0650
bool dxinput_read_keyboard_buffer(KeyboardData* keyboardData)
{
    return true;
}

// 0x4E070C
bool dxinput_mouse_init()
{
    if (gUseAbsoluteMouse) {
        SDL_ShowCursor(SDL_DISABLE);
        if (gSdlWindow != NULL) {
            SDL_SetWindowMouseGrab(gSdlWindow, SDL_TRUE);
        }
        return true;
    }
    return SDL_SetRelativeMouseMode(SDL_TRUE) == 0;
}

void dxinput_set_absolute_mouse(bool enabled)
{
    if (enabled == gUseAbsoluteMouse) {
        return;
    }

    gUseAbsoluteMouse = enabled;
    if (enabled) {
        SDL_SetRelativeMouseMode(SDL_FALSE);
    } else if (gSdlWindow != NULL) {
        SDL_SetWindowMouseGrab(gSdlWindow, SDL_FALSE);
    }
    dxinput_mouse_init();
}

bool dxinput_get_absolute_position(int* x, int* y)
{
    if (!gUseAbsoluteMouse || gSdlWindow == NULL || SDL_GetKeyboardFocus() != gSdlWindow) {
        return false;
    }

    // Asks the system directly, does not depend on delivery of mouse messages.
    int windowX;
    int windowY;
    SDL_GetGlobalMouseState(x, y);
    SDL_GetWindowPosition(gSdlWindow, &windowX, &windowY);
    *x -= windowX;
    *y -= windowY;
    return true;
}

// 0x4E078C
void dxinput_mouse_exit()
{
}

// 0x4E07B8
bool dxinput_keyboard_init()
{
    return true;
}

// 0x4E0874
void dxinput_keyboard_exit()
{
}

void handleMouseEvent(SDL_Event* event)
{
    // Mouse movement and buttons are accumulated in SDL itself and will be
    // processed later in `mouseDeviceGetData` via `SDL_GetRelativeMouseState`.

    if (event->type == SDL_MOUSEWHEEL) {
        gMouseWheelDeltaX += event->wheel.x;
        gMouseWheelDeltaY += event->wheel.y;
    } else if (event->type == SDL_MOUSEBUTTONDOWN) {
        debug_printf("mouse button %d at %d, %d device %u\n", event->button.button, event->button.x, event->button.y, event->button.which);
        int index = event->button.button == SDL_BUTTON_LEFT ? 0 : (event->button.button == SDL_BUTTON_RIGHT ? 1 : -1);
        if (index != -1) {
            if (gButtonPressSeen[index]) {
                gButtonPressSeen[index] = false;
            } else {
                gButtonPressPending[index] = true;
            }
        }
    }
}

// There are no more events in the queue.
void handleMouseEventsEnd()
{
    gButtonPressSeen[0] = false;
    gButtonPressSeen[1] = false;
}

} // namespace fallout
