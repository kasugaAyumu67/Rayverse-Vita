// Backend OpenGL para PS Vita (vitaGL, pipeline fijo: sin shaders).
// Se incluye desde linux_opengl.c solo cuando __vita__ está definido.

#define GL_LOG(...) printf(__VA_ARGS__)

#include <stdarg.h>
// Log de diagnóstico en la propia Vita: ux0:data/RAYVRS002/vita_log.txt (se puede abrir con VitaShell).
static int vita_log_lines = 0;
void vita_log(const char* fmt, ...) {
    if (vita_log_lines > 600) return;   // limitar tamaño
    vita_log_lines++;
    FILE* f = fopen("ux0:data/RAYVRS002/vita_log.txt", "a");
    if (!f) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

#define GAME_DISPLAY_ASPECT (4.0f / 3.0f)

void surface_clear(surface_t* surface) {
    memset(surface->memory, 0, surface->memory_size);
}

void surface_resize(surface_t* surface, int width, int height) {
    surface->width = width;
    surface->height = height;
    surface->bytes_per_pixel = 4;
    surface->width_pow2 = width;   // vitaGL acepta texturas que no son potencia de 2
    surface->height_pow2 = height;
    surface->pitch = surface->width * surface->bytes_per_pixel;
    u32 memory_needed = surface->width * surface->height * surface->bytes_per_pixel;
    if (memory_needed > surface->memory_size) {
        u8* new_ptr = (u8*) realloc(surface->memory, memory_needed);
        if (!new_ptr) {
            fatal_error();
        }
        surface->memory = new_ptr;
        surface->memory_size = memory_needed;
    }
    surface_clear(surface);
}

bool linux_init_opengl(app_state_t* app_state) {
    SDL_GLContext gl_context = SDL_GL_CreateContext(app_state->sdl.window);
    SDL_GL_MakeCurrent(app_state->sdl.window, gl_context);

    SDL_GL_SetSwapInterval(1); // vsync
    app_state->vsync_enabled = true;

    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &app_state->opengl.max_texture_size);

    glEnable(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);

    glGenTextures(1, &app_state->opengl.screen_texture);
    glBindTexture(GL_TEXTURE_2D, app_state->opengl.screen_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

void opengl_upload_surface(app_state_t* app_state, surface_t* surface, int client_width, int client_height) {
    if (client_width <= 0 || client_height <= 0) {
        return;
    }

    // Mismo criterio que en escritorio/Android: la imagen conserva su proporción (4:3 de píxeles)
    // y se centra; los laterales quedan negros. El ancho del búfer ya viene de g_screen_w.
    const float game_aspect = (float)surface->width / 240.0f;
    float window_aspect = (float)client_width / (float)client_height;
    int vp_w, vp_h;
    if (window_aspect > game_aspect) {
        vp_h = client_height;
        vp_w = (int)((float)client_height * game_aspect + 0.5f);
    } else {
        vp_w = client_width;
        vp_h = (int)((float)client_width / game_aspect + 0.5f);
    }
    int vp_x = (client_width - vp_w) / 2;
    int vp_y = (client_height - vp_h) / 2;
    static bool logged_viewport = false;
    if (!logged_viewport) {
        logged_viewport = true;
        vita_log("viewport: ventana %dx%d, buffer %dx%d, vp %d,%d %dx%d", client_width, client_height,
                 surface->width, surface->height, vp_x, vp_y, vp_w, vp_h);
    }

    glBindTexture(GL_TEXTURE_2D, app_state->opengl.screen_texture);
    // Los píxeles del búfer son B,G,R,A en memoria: se suben como BGRA.
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, surface->width_pow2, surface->height_pow2, 0, GL_BGRA, GL_UNSIGNED_BYTE, surface->memory);

    glViewport(vp_x, vp_y, vp_w, vp_h);
    // Quad a pantalla completa con arrays de vértices (glBegin/glEnd en vitaGL provocaba un crash en glVertex2f).
    static const float quad_pos[8] = { -1.0f,  1.0f,  1.0f,  1.0f,  -1.0f, -1.0f,  1.0f, -1.0f };
    static const float quad_uv[8]  = {  0.0f,  0.0f,  1.0f,  0.0f,   0.0f,  1.0f,  1.0f,  1.0f };
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, quad_pos);
    glTexCoordPointer(2, GL_FLOAT, 0, quad_uv);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    glViewport(0, 0, client_width, client_height);
}
