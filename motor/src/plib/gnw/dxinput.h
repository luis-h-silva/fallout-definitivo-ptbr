#ifndef FALLOUT_PLIB_GNW_DXINPUT_H_
#define FALLOUT_PLIB_GNW_DXINPUT_H_

#include <SDL.h>

namespace fallout {

typedef struct MouseData {
    int x;
    int y;
    unsigned char buttons[2];
    int wheelX;
    int wheelY;
} MouseData;

typedef struct KeyboardData {
    int key;
    unsigned char down;
} KeyboardData;

bool dxinput_init();
void dxinput_exit();
bool dxinput_acquire_mouse();
bool dxinput_unacquire_mouse();
bool dxinput_get_mouse_state(MouseData* mouseData);
void dxinput_get_mouse_movement(int* x, int* y);
bool dxinput_acquire_keyboard();
bool dxinput_unacquire_keyboard();
bool dxinput_flush_keyboard_buffer();
bool dxinput_read_keyboard_buffer(KeyboardData* keyboardData);

void handleMouseEvent(SDL_Event* event);
void handleMouseEventsEnd();

// PT-BR: use position of the system cursor instead of raw movement.
extern bool gUseAbsoluteMouse;
bool dxinput_get_absolute_position(int* x, int* y);
void dxinput_set_absolute_mouse(bool enabled);

} // namespace fallout

#endif /* FALLOUT_PLIB_GNW_DXINPUT_H_ */
