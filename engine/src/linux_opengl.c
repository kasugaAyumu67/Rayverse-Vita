#ifdef __vita__
#include "vita_opengl.c"
#else

#ifdef __ANDROID__
#define GL_LOG(...) SDL_Log(__VA_ARGS__) // stdout is not visible in logcat on Android
#else
#define GL_LOG(...) printf(__VA_ARGS__)
#endif

#ifdef __ANDROID__
#define GLSL_VERSION_LINE "#version 300 es\nprecision mediump float;\n"
#define GLSL_SWIZZLE ".bgra"          // texture is uploaded as RGBA, pixel bytes are B,G,R,A
#define GL_UPLOAD_FORMAT GL_RGBA
#else
#define GLSL_VERSION_LINE "#version 330 core\n"
#define GLSL_SWIZZLE ""
#define GL_UPLOAD_FORMAT GL_BGRA
#endif

#define GAME_DISPLAY_ASPECT (4.0f / 3.0f)

typedef struct basic_shader_t {
    u32 program;
    s32 u_texture0;
    s32 u_bg;
    s32 attrib_location_pos;
    s32 attrib_location_tex_coord;
} basic_shader_t;

basic_shader_t basic_shader;
static u32 vbo_screen;
static u32 vao_screen;

static char vertex_shader_source[] =
        GLSL_VERSION_LINE
        "\n"
        "layout (location = 0) in vec2 pos;\n"
        "layout (location = 1) in vec2 tex_coord;\n"
        "\n"
        "out vec2 v_tex_coord;\n"
        "\n"
        "void main() {\n"
        "    gl_Position = vec4(pos.x, -pos.y, 0.0, 1.0);\n"
        "    v_tex_coord = tex_coord;\n"
        "}";

static char fragment_shader_source[] =
        GLSL_VERSION_LINE
        "\n"
        "in vec2 v_tex_coord;\n"
        "\n"
        "uniform sampler2D texture0;\n"
        "uniform float u_bg;\n"
        "\n"
        "out vec4 fragColor;\n"
        "\n"
        "void main() {\n"
        "    vec4 c;\n"
        "    if (u_bg > 0.5) {\n"
        "        // Side bars behind the picture: a blurred, dimmed copy of the same frame.\n"
        "        vec2 px = 1.0 / vec2(textureSize(texture0, 0));\n"
        "        c = vec4(0.0);\n"
        "        for (int y = -2; y <= 2; ++y) {\n"
        "            for (int x = -2; x <= 2; ++x) {\n"
        "                c += texture(texture0, v_tex_coord + vec2(float(x), float(y)) * px * 3.0);\n"
        "            }\n"
        "        }\n"
        "        c = c * (0.4 / 25.0);\n"
        "    } else {\n"
        "        c = texture(texture0, v_tex_coord);\n"
        "    }\n"
        "    fragColor = c" GLSL_SWIZZLE ";\n"
        "}";

void load_shader(u32 shader, const char* shader_source) {
    const char* sources[] = { shader_source, };
    glShaderSource(shader, COUNT(sources), sources, NULL);
    glCompileShader(shader);

    s32 success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (success) {
//		printf("Loaded %sshader: %s\n", source_from_file ? "" : "cached ", source_filename);
    } else {
        char info_log[2048];
        glGetShaderInfoLog(shader, sizeof(info_log), NULL, info_log);
        GL_LOG("Error: compilation of shader %d failed:\n%s", shader, info_log);
        GL_LOG("Shader source: %s\n", shader_source);
    }
}

u32 load_basic_shader_program(const char* vert_source, const char* frag_source) {
    u32 vertex_shader = glCreateShader(GL_VERTEX_SHADER);
    u32 fragment_shader = glCreateShader(GL_FRAGMENT_SHADER);

    load_shader(vertex_shader, vert_source);
    load_shader(fragment_shader, frag_source);

    u32 shader_program = glCreateProgram();

    glAttachShader(shader_program, vertex_shader);
    glAttachShader(shader_program, fragment_shader);
    glLinkProgram(shader_program);

    {
        s32 success;
        glGetProgramiv(shader_program, GL_LINK_STATUS, &success);
        if (!success) {
            char info_log[2048];
            glGetProgramInfoLog(shader_program, sizeof(info_log), NULL, info_log);
            GL_LOG("Error: shader linking failed: %s", info_log);
            fatal_error();
        }
    }

    glDeleteShader(vertex_shader);
    glDeleteShader(fragment_shader);

    return shader_program;
}

s32 get_attrib(u32 program, const char *name) {
    s32 attribute = glGetAttribLocation(program, name);
    if (attribute == -1)
        printf("Could not get attribute location %s\n", name);
    return attribute;
}

s32 get_uniform(u32 program, const char *name) {
    s32 uniform = glGetUniformLocation(program, name);
    if (uniform == -1)
        printf("Could not get uniform location %s\n", name);
    return uniform;
}

void init_draw_normalized_quad() {
    static bool initialized = false;
    ASSERT(!initialized);
    initialized = true;

    glGenVertexArrays(1, &vao_screen);
    glBindVertexArray(vao_screen);

    glGenBuffers(1, &vbo_screen);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_screen);

    static float vertices[] = {
            -1.0f, -1.0f, 0.0f, 0.0f, // x, y, (z = 0,)  u, v
            +1.0f, -1.0f, 1.0f, 0.0f,
            -1.0f, +1.0f, 0.0f, 1.0f,

            -1.0f, +1.0f, 0.0f, 1.0f,
            +1.0f, -1.0f, 1.0f, 0.0f,
            +1.0f, +1.0f, 1.0f, 1.0f,
    };
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    GLsizei vertex_stride = 4 * sizeof(float);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, vertex_stride, (void*)0); // position coordinates
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, vertex_stride, (void*)(2*sizeof(float))); // texture coordinates
    glEnableVertexAttribArray(1);
}

bool linux_init_opengl(app_state_t* app_state) {

    SDL_GLContext gl_context = SDL_GL_CreateContext(app_state->sdl.window);
    SDL_GL_MakeCurrent(app_state->sdl.window, gl_context);

//    char* version_string = (char*)glGetString(GL_VERSION);
//    printf("OpenGL supported version: %s\n", version_string);

    SDL_GL_SetSwapInterval(1); // Enable vsync
    app_state->vsync_enabled = true;

#if !defined(__APPLE__) && !defined(__ANDROID__)
    bool err = glewInit() != GLEW_OK;
    if (err) {
        fprintf(stderr, "Failed to initialize OpenGL loader!\n");
        fatal_error();
    }
#endif
    // load the shader that renders the surface to the screen
    basic_shader.program = load_basic_shader_program(vertex_shader_source, fragment_shader_source);
    basic_shader.u_texture0 = get_uniform(basic_shader.program, "texture0");
    basic_shader.u_bg = get_uniform(basic_shader.program, "u_bg");
    basic_shader.attrib_location_pos = get_attrib(basic_shader.program, "pos");
    basic_shader.attrib_location_tex_coord = get_attrib(basic_shader.program, "tex_coord");

    glUseProgram(basic_shader.program);
    glUniform1i(basic_shader.u_texture0, 0);
    glUniform1f(basic_shader.u_bg, 0.0f);

    init_draw_normalized_quad();
	glGetIntegerv(GL_MAX_TEXTURE_SIZE, &app_state->opengl.max_texture_size);

	#ifndef __ANDROID__
	glEnable(GL_TEXTURE_2D);
#endif
	glGenTextures(1, &app_state->opengl.screen_texture);
	glBindTexture(GL_TEXTURE_2D, app_state->opengl.screen_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);



	return true;
}

void surface_clear(surface_t* surface) {
	memset(surface->memory, 0, surface->memory_size);
}

void surface_resize(surface_t* surface, int width, int height) {
	surface->width = width;
	surface->height = height;
	surface->bytes_per_pixel = 4;
    // NOTE: on Windows, we use OpenGL textures with a power-of-2 size here. This is for compatibility with old GPUs.
    // (On Windows, you might want to run on old GPUs paired with Win9x.)
    // However, on platforms other than Windows there is not really a need to deal with this restriction.
    surface->width_pow2 = width;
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

void opengl_upload_surface(app_state_t* app_state, surface_t* surface, int client_width, int client_height) {
    if (client_width <= 0 || client_height <= 0) {
        return;
    }
#ifndef __ANDROID__
    glDrawBuffer(GL_BACK);
#endif

    // Keep the game's aspect ratio (never stretch): fit the image inside the window and centre it.
    // Extra space (ultrawide screens, phones) stays black.
    // The game is a 320x200 image that was designed for 4:3 displays (non-square pixels), so the
    // picture must be shown at 4:3, not at the texture's own 320:200 (1.6) ratio: using 1.6 made
    // everything about 20% too wide, which looked stretched on every screen.
    // 200 rows at 4:3 pixels: display aspect = width / 240 (320 wide gives 4:3, as before).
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
    glBindTexture(GL_TEXTURE_2D, app_state->opengl.screen_texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, surface->width_pow2, surface->height_pow2, 0, GL_UPLOAD_FORMAT, GL_UNSIGNED_BYTE, surface->memory);

    glUseProgram(basic_shader.program);
    glBindVertexArray(vao_screen);
    glDisable(GL_DEPTH_TEST); // because we want to make sure the quad always renders in front of everything else
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, app_state->opengl.screen_texture);

    // Pass 1: the whole window with a blurred, dimmed copy of the frame (fills the side bars).
    glViewport(0, 0, client_width, client_height);
    glUniform1f(basic_shader.u_bg, 1.0f);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    // Pass 2: the game at its own 4:3 proportion, sharp, centred over it (never stretched).
    glViewport(vp_x, vp_y, vp_w, vp_h);
    glUniform1f(basic_shader.u_bg, 0.0f);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
}

#endif // __vita__
