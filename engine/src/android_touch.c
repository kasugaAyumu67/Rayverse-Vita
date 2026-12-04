// Android-only input glue (included from rayverse.c, only when __ANDROID__ is defined):
//  * touch gestures for the game menus: tap = Enter, swipe = arrow keys (menus only);
//  * JNI entry point used by the Java overlay (virtual pad and buttons) to inject keys.
//
// In-game input does not come from touch gestures: the Java overlay sends key events
// (DOS scancodes) through nativeKey(), exactly like a hardware keyboard would.

#include <jni.h>
#include <math.h>
#include <stdint.h>

#define ANDROID_KEY_EVENT_CODE 0x4B45 // SDL_USEREVENT code for keys pushed from Java
#define AND_PULSE_FRAMES 3            // game frames a tap/swipe key stays pressed
#define AND_PULSE_MAX 16
#define AND_TAP_MAX_DISTANCE 0.03f    // normalized screen units
#define AND_SWIPE_MIN_DISTANCE 0.05f  // normalized screen units

typedef struct and_key_pulse_t {
    u8 scancode;
    s32 frames_left;
} and_key_pulse_t;

static bool and_menu_mode = false;
static bool and_finger_active = false;
static SDL_FingerID and_finger_id = 0;
static float and_finger_x0, and_finger_y0, and_finger_x1, and_finger_y1;
static and_key_pulse_t and_key_pulses[AND_PULSE_MAX];

// Menu mode covers every menu: the loops inside DO_MENU() (pause menu, options, main menu) and
// everything outside a level (world map, save choice, title). RaymanDansUneMapDuJeu is 1 only
// while Rayman plays a level (pcmain.c), so outside it the whole UI is a menu.
// Time of the last game frame that ran the level loop (DO_MAIN_LOOP_PC_NORMAL). Used together with
// RaymanDansUneMapDuJeu: a level counts as running if either says so recently, so the touch controls
// can not stay hidden for the whole level just because that flag was cleared on some other path.
static u32 and_last_gameplay_ticks = 0;
#define AND_GAMEPLAY_RECENT_MS 500u

// Called once per level frame from DO_MAIN_LOOP_PC_NORMAL.
void and_mark_gameplay_frame(void) {
    and_last_gameplay_ticks = SDL_GetTicks();
    static u32 frames_seen = 0;
    if (++frames_seen % 600 == 0) {
        rv_log("juego en marcha: %u fotogramas de nivel", frames_seen);
    }
}

static bool and_in_level(void) {
    if (RaymanDansUneMapDuJeu) {
        return true;
    }
    return (SDL_GetTicks() - and_last_gameplay_ticks) < AND_GAMEPLAY_RECENT_MS;
}

static bool and_is_menu(void) {
    return and_menu_mode || !and_in_level();
}

// Called by menu.c around the menu loop.
void and_set_menu_mode(bool active) {
    and_menu_mode = active;
    if (!active) {
        and_finger_active = false;
    }
}

// Press a key now and release it a few frames later (so the game sees it even for a quick tap).
static void and_press_pulse(u8 scancode) {
    for (s32 i = 0; i < AND_PULSE_MAX; ++i) {
        if (and_key_pulses[i].frames_left <= 0) {
            and_key_pulses[i].scancode = scancode;
            and_key_pulses[i].frames_left = AND_PULSE_FRAMES;
            PC_keyboard_interrupt_handler(scancode);
            return;
        }
    }
}

// Called once per game frame, before the game reads the keyboard state.
void android_update_key_pulses(void) {
    for (s32 i = 0; i < AND_PULSE_MAX; ++i) {
        if (and_key_pulses[i].frames_left > 0) {
            if (--and_key_pulses[i].frames_left == 0) {
                PC_keyboard_interrupt_handler(and_key_pulses[i].scancode | 0x80); // release
            }
        }
    }
}

// Called from process_input() for SDL_FINGERDOWN / SDL_FINGERMOTION / SDL_FINGERUP.
void android_handle_finger_event(SDL_Event* event) {
    if (!and_is_menu()) {
        return; // gestures only act in menus
    }
    switch (event->type) {
        case SDL_FINGERDOWN: {
            if (!and_finger_active) {
                and_finger_active = true;
                and_finger_id = event->tfinger.fingerId;
                and_finger_x0 = and_finger_x1 = event->tfinger.x;
                and_finger_y0 = and_finger_y1 = event->tfinger.y;
            }
        } break;
        case SDL_FINGERMOTION: {
            if (and_finger_active && event->tfinger.fingerId == and_finger_id) {
                and_finger_x1 = event->tfinger.x;
                and_finger_y1 = event->tfinger.y;
            }
        } break;
        case SDL_FINGERUP: {
            if (and_finger_active && event->tfinger.fingerId == and_finger_id) {
                and_finger_active = false;
                and_finger_x1 = event->tfinger.x;
                and_finger_y1 = event->tfinger.y;
                float dx = and_finger_x1 - and_finger_x0;
                float dy = and_finger_y1 - and_finger_y0;
                float adx = fabsf(dx);
                float ady = fabsf(dy);
                if (adx < AND_TAP_MAX_DISTANCE && ady < AND_TAP_MAX_DISTANCE) {
                    and_press_pulse(SC_ENTER); // tap = confirm
                } else if (adx > ady) {
                    if (adx >= AND_SWIPE_MIN_DISTANCE) {
                        and_press_pulse(dx > 0 ? SC_RIGHT : SC_LEFT);
                    }
                } else if (ady >= AND_SWIPE_MIN_DISTANCE) {
                    and_press_pulse(dy > 0 ? SC_DOWN : SC_UP);
                }
            }
        } break;
        default: break;
    }
}

// JNI: RayverseActivity.nativeKey(dosScancode, down). Thread-safe: SDL_PushEvent queues it
// and the game thread applies it in process_input().
JNIEXPORT void JNICALL
Java_com_rayverse_rayman_RayverseActivity_nativeKey(JNIEnv* env, jclass clazz, jint dos_scancode, jboolean down) {
    (void)env;
    (void)clazz;
    SDL_Event event;
    SDL_zero(event);
    event.type = SDL_USEREVENT;
    event.user.code = ANDROID_KEY_EVENT_CODE;
    event.user.data1 = (void*)(uintptr_t)((((u32)dos_scancode) & 0x7Fu) | (down ? 0u : 0x80u));
    SDL_PushEvent(&event);
}

// JNI: RayverseActivity.nativeIsMenuMode(). The Java side polls it to hide the touch overlay in menus,
// so that touches reach SDL directly and the menu gestures above can work.
JNIEXPORT jboolean JNICALL
Java_com_rayverse_rayman_RayverseActivity_nativeIsMenuMode(JNIEnv* env, jclass clazz) {
    (void)env;
    (void)clazz;
    // Diagnostics: log only when the answer changes (Java asks every 120 ms).
    static int last_answer = -1;
    bool menu = and_is_menu();
    if ((int)menu != last_answer) {
        last_answer = (int)menu;
        SDL_Log("Rayverse touch: menu=%d (and_menu_mode=%d, in_level=%d, flag=%d)",
                (int)menu, (int)and_menu_mode, (int)and_in_level(), (int)RaymanDansUneMapDuJeu);
    }
    return menu ? JNI_TRUE : JNI_FALSE;
}
