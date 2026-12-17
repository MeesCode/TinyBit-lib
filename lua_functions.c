
#include "lua/lua.h"
#include "lua/lualib.h"
#include "lua/lauxlib.h"

#include <string.h>

#include "lua_functions.h"
#include "graphics.h"
#include "memory.h"
#include "font.h"
#include "input.h"
#include "audio.h"
#include "tinybit.h"

static char log_buffer[256];
void (*log_func)(const char*);
long frame_time = 0;

// Lua bindings (registered in lua_setup, defined below)
static int lua_log(lua_State* L);
static int lua_sprite(lua_State* L);
static int lua_copy_disp(lua_State* L);
static int lua_millis(lua_State* L);
static int lua_random(lua_State* L);
static int lua_stroke(lua_State* L);
static int lua_fill(lua_State* L);
static int lua_rect(lua_State* L);
static int lua_line(lua_State* L);
static int lua_oval(lua_State* L);
static int lua_pset(lua_State* L);
static int lua_pget(lua_State* L);
static int lua_sset(lua_State* L);
static int lua_sget(lua_State* L);
static int lua_btn(lua_State* L);
static int lua_btnp(lua_State* L);
static int lua_mycopy(lua_State* L);
static int lua_cls(lua_State* L);
static int lua_peek(lua_State* L);
static int lua_poke(lua_State* L);
static int lua_cursor(lua_State* L);
static int lua_print(lua_State* L);
static int lua_text(lua_State* L);
static int lua_poly(lua_State* L);
static int lua_music(lua_State* L);
static int lua_sfx(lua_State* L);
static int lua_sfx_active(lua_State* L);
static int lua_alpha(lua_State* L);
static int lua_rgb(lua_State* L);
static int lua_hsb(lua_State* L);
static int lua_torgb(lua_State* L);
static int lua_tohsb(lua_State* L);
static int lua_sleep(lua_State* L);

// Named palette exposed to Lua as all-caps globals (RED, DARK_BLUE, ...).
// Values are plain 8-bit RGB; they are packed like rgb() at registration.
struct palette_color {
    const char* name;
    uint8_t r, g, b;
};

static const struct palette_color palette_colors[] = {
    {"BLACK",       0x00, 0x00, 0x00},
    {"DARK_BLUE",   0x1D, 0x2B, 0x53},
    {"DARK_PURPLE", 0x7E, 0x25, 0x53},
    {"DARK_GREEN",  0x00, 0x87, 0x51},
    {"BROWN",       0xAB, 0x52, 0x36},
    {"DARK_GREY",   0x5F, 0x57, 0x4F},
    {"LIGHT_GREY",  0xC2, 0xC3, 0xC7},
    {"WHITE",       0xFF, 0xFF, 0xFF},
    {"RED",         0xFF, 0x00, 0x4D},
    {"ORANGE",      0xFF, 0xA3, 0x00},
    {"YELLOW",      0xFF, 0xEC, 0x27},
    {"GREEN",       0x00, 0xE4, 0x36},
    {"BLUE",        0x29, 0xAD, 0xFF},
    {"LAVENDER",    0x83, 0x76, 0x9C},
    {"PINK",        0xFF, 0x77, 0xA8},
    {"LIGHT_PEACH", 0xFF, 0xCC, 0xAA},
};

// Initialize Lua state with TinyBit libraries and global variables
void lua_setup(lua_State* L) {
    
    // load lua libraries
    static const luaL_Reg loadedlibs[] = {
        {LUA_GNAME, luaopen_base},
        {LUA_COLIBNAME, luaopen_coroutine},
        {LUA_TABLIBNAME, luaopen_table},
        {LUA_STRLIBNAME, luaopen_string},
        {LUA_MATHLIBNAME, luaopen_math},
        {NULL, NULL}
    };

    const luaL_Reg* lib;
    for (lib = loadedlibs; lib->func; lib++) {
        luaL_requiref(L, lib->name, lib->func, 1);
        lua_pop(L, 1);  /* remove lib */
    }

    // set lua waveforms
    lua_pushinteger(L, SINE);
    lua_setglobal(L, "SINE");
    lua_pushinteger(L, SAW);
    lua_setglobal(L, "SAW");
    lua_pushinteger(L, SQUARE);
    lua_setglobal(L, "SQUARE");
    lua_pushinteger(L, NOISE);
    lua_setglobal(L, "NOISE");

    lua_pushinteger(L, TB_SCREEN_WIDTH);
    lua_setglobal(L, "TB_SCREEN_WIDTH");
    lua_pushinteger(L, TB_SCREEN_HEIGHT);
    lua_setglobal(L, "TB_SCREEN_HEIGHT");

    lua_pushinteger(L, TB_BUTTON_A);
	lua_setglobal(L, "A");
	lua_pushinteger(L, TB_BUTTON_B);
	lua_setglobal(L, "B");
	lua_pushinteger(L, TB_BUTTON_UP);
	lua_setglobal(L, "UP");
	lua_pushinteger(L, TB_BUTTON_DOWN);
	lua_setglobal(L, "DOWN");
	lua_pushinteger(L, TB_BUTTON_LEFT);
	lua_setglobal(L, "LEFT");
	lua_pushinteger(L, TB_BUTTON_RIGHT);
	lua_setglobal(L, "RIGHT");
	lua_pushinteger(L, TB_BUTTON_START);
	lua_setglobal(L, "START");
    lua_pushinteger(L, TB_BUTTON_SELECT);
	lua_setglobal(L, "SELECT");

    // named palette colors, packed the same way rgb(r, g, b) packs them
    for (size_t i = 0; i < sizeof(palette_colors) / sizeof(palette_colors[0]); i++) {
        const struct palette_color* c = &palette_colors[i];
        lua_pushinteger(L, pack_color(c->r, c->g, c->b, 255));
        lua_setglobal(L, c->name);
    }
    lua_pushinteger(L, pack_color(0, 0, 0, 0));
    lua_setglobal(L, "TRANSPARENT");

    lua_pushcfunction(L, lua_sprite);
    lua_setglobal(L, "sprite");
    lua_pushcfunction(L, lua_copy_disp);
    lua_setglobal(L, "duplicate");
    lua_pushcfunction(L, lua_line);
    lua_setglobal(L, "line");
    lua_pushcfunction(L, lua_millis);
    lua_setglobal(L, "millis");
    lua_pushcfunction(L, lua_stroke);
    lua_setglobal(L, "stroke");
    lua_pushcfunction(L, lua_fill);
    lua_setglobal(L, "fill");
    lua_pushcfunction(L, lua_rect);
    lua_setglobal(L, "rect");
    lua_pushcfunction(L, lua_oval);
    lua_setglobal(L, "oval");
    lua_pushcfunction(L, lua_btn);
    lua_setglobal(L, "btn");
    lua_pushcfunction(L, lua_btnp);
    lua_setglobal(L, "btnp");
    lua_pushcfunction(L, lua_mycopy);
    lua_setglobal(L, "copy");
    lua_pushcfunction(L, lua_cls);
    lua_setglobal(L, "cls");
    lua_pushcfunction(L, lua_peek);
    lua_setglobal(L, "peek");
    lua_pushcfunction(L, lua_poke);
    lua_setglobal(L, "poke");
    lua_pushcfunction(L, lua_random);
    lua_setglobal(L, "random");
    lua_pushcfunction(L, lua_cursor);
    lua_setglobal(L, "cursor");
    lua_pushcfunction(L, lua_print);
    lua_setglobal(L, "print");
    lua_pushcfunction(L, lua_text);
    lua_setglobal(L, "text");
    lua_pushcfunction(L, lua_log);
    lua_setglobal(L, "log");
    lua_pushcfunction(L, lua_poly);
    lua_setglobal(L, "poly");
    lua_pushcfunction(L, lua_music);
    lua_setglobal(L, "music");
    lua_pushcfunction(L, lua_sfx);
    lua_setglobal(L, "sfx");
    lua_pushcfunction(L, lua_sfx_active);
    lua_setglobal(L, "sfx_active");
    lua_pushcfunction(L, lua_pset);
    lua_setglobal(L, "pset");
    lua_pushcfunction(L, lua_pget);
    lua_setglobal(L, "pget");
    lua_pushcfunction(L, lua_sset);
    lua_setglobal(L, "sset");
    lua_pushcfunction(L, lua_sget);
    lua_setglobal(L, "sget");
    lua_pushcfunction(L, lua_alpha);
    lua_setglobal(L, "alpha");
    lua_pushcfunction(L, lua_rgb);
    lua_setglobal(L, "rgb");
    lua_pushcfunction(L, lua_hsb);
    lua_setglobal(L, "hsb");
    lua_pushcfunction(L, lua_torgb);
    lua_setglobal(L, "torgb");
    lua_pushcfunction(L, lua_tohsb);
    lua_setglobal(L, "tohsb");
    lua_pushcfunction(L, lua_sleep);
    lua_setglobal(L, "sleep");
}

// Lua function to log messages to the console
static int lua_log(lua_State* L) {

    if (log_func == NULL) {
        return 0; // No log function set
    }

    int log_buffer_index = 0;
    int nargs = lua_gettop(L);

    for (int i = 1; i <= nargs; i++) {
        if (lua_isstring(L, i)) {
            const char* str = lua_tostring(L, i);
            size_t str_len = strlen(str);
            size_t written = 0;
            while (written < str_len) {
                size_t space_left = sizeof(log_buffer) - log_buffer_index - 2; // reserve for space and null
                size_t chunk = (str_len - written > space_left) ? space_left : (str_len - written);
                if (chunk > 0) {
                    memcpy(log_buffer + log_buffer_index, str + written, chunk);
                    log_buffer_index += chunk;
                    written += chunk;
                }
                if (written < str_len) {
                    // Buffer full, flush and continue
                    log_buffer[log_buffer_index] = '\0';
                    log_func(log_buffer);
                    log_buffer_index = 0;
                }
            }
            // Always add a space after each argument
            if (log_buffer_index < sizeof(log_buffer) - 2) {
                log_buffer[log_buffer_index++] = ' ';
            } else {
                // Buffer full, flush and add space
                log_buffer[log_buffer_index] = '\0';
                log_func(log_buffer);
                log_buffer_index = 0;
                log_buffer[log_buffer_index++] = ' ';
            }
        }
    }

    // Add newline and flush
    if (log_buffer_index < sizeof(log_buffer) - 1) {
        log_buffer[log_buffer_index++] = '\n';
    } else {
        log_buffer[sizeof(log_buffer) - 2] = '\n';
        log_buffer_index = sizeof(log_buffer) - 1;
    }
    log_buffer[log_buffer_index] = '\0';
    log_func(log_buffer);

    return 0;
}

// Lua function to draw a line between two points
static int lua_line(lua_State* L) {
    if (lua_gettop(L) != 4) {
        return 0;
    }

    int sourceX1 = (int)luaL_checknumber(L, 1);
    int sourceY1 = (int)luaL_checknumber(L, 2);
    int sourceX2 = (int)luaL_checknumber(L, 3);
    int sourceY2 = (int)luaL_checknumber(L, 4);

    draw_line(sourceX1, sourceY1, sourceX2, sourceY2);
    return 0;
}

static int lua_sprite_copy(lua_State* L, TARGET target) {
    if (lua_gettop(L) != 8 && lua_gettop(L) != 9) {
        return 0;
    }

    int sourceX = (int)luaL_checknumber(L, 1);
    int sourceY = (int)luaL_checknumber(L, 2);
    int sourceW = (int)luaL_checknumber(L, 3);
    int sourceH = (int)luaL_checknumber(L, 4);

    int targetX = (int)luaL_checknumber(L, 5);
    int targetY = (int)luaL_checknumber(L, 6);
    int targetW = (int)luaL_checknumber(L, 7);
    int targetH = (int)luaL_checknumber(L, 8);

    if(lua_gettop(L) == 8) {
        draw_sprite(sourceX, sourceY, sourceW, sourceH, targetX, targetY, targetW, targetH, target);
        return 0;
    }

    int targetR = (int)luaL_checknumber(L, 9);

    draw_sprite_rotated(sourceX, sourceY, sourceW, sourceH, targetX, targetY, targetW, targetH, targetR, target);
    return 0;
}

// Lua function to draw a sprite (with optional rotation).
// Two call forms:
//   sprite(n, x, y)                                  - draw the n-th 8x8 cell at (x, y)
//   sprite(sx, sy, sw, sh, tx, ty, tw, th[, rot])    - full source/target region copy
static int lua_sprite(lua_State* L) {
    if (lua_gettop(L) == 3) {

        int n = (int)luaL_checknumber(L, 1);
        int targetX = (int)luaL_checknumber(L, 2);
        int targetY = (int)luaL_checknumber(L, 3);

        // invalid sprite number
        if(n < 1 || n > (TB_SCREEN_WIDTH / 8) * (TB_SCREEN_HEIGHT / 8)){
            return 0;
        }

        n--; // the lua api is 1 indexed

        // Spritesheet is TB_SCREEN_WIDTH x TB_SCREEN_HEIGHT laid out as 8x8 cells.
        int cells_per_row = TB_SCREEN_WIDTH / 8;
        int sourceX = (n % cells_per_row) * 8;
        int sourceY = (n / cells_per_row) * 8;

        draw_sprite(sourceX, sourceY, 8, 8, targetX, targetY, 8, 8, TARGET_SPRITESHEET);
        return 0;
    }
    return lua_sprite_copy(L, TARGET_SPRITESHEET);
}

static int lua_copy_disp(lua_State* L) {
    return lua_sprite_copy(L, TARGET_DISPLAY);
}

// Lua function to get current frame time in milliseconds
static int lua_millis(lua_State* L) {
    lua_Integer m = frame_time;
    lua_pushinteger(L, m);
    return 1;
}

// Lua function to generate random number within range
static int lua_random(lua_State* L) {
    if (lua_gettop(L) != 2) {
        return 0;
    }

    int min = (int)luaL_checknumber(L, 1);
    int max = (int)luaL_checknumber(L, 2);

    lua_pushinteger(L, random_range(min, max));
    
    return 1;
}

// Lua function: stroke(width, color) - set stroke width and color
static int lua_stroke(lua_State* L) {
    if (lua_gettop(L) != 2) {
        return 0;
    }

    int width = (int)luaL_checknumber(L, 1);
    uint16_t color = (uint16_t)luaL_checkinteger(L, 2);

    set_stroke(width, color);
    return 0;
}

// Lua function: fill(color) - set fill color
static int lua_fill(lua_State* L) {
    if (lua_gettop(L) != 1) {
        return 0;
    }

    uint16_t color = (uint16_t)luaL_checkinteger(L, 1);
    set_fill(color);
    return 0;
}

// Lua function: text(color) - set text color
static int lua_text(lua_State* L) {
    if (lua_gettop(L) != 1) {
        return 0;
    }

    uint16_t color = (uint16_t)luaL_checkinteger(L, 1);
    font_text_color(color);
    return 0;
}

// Split a packed hex value into `count` 8-bit channels, most significant first.
// e.g. 0xRRGGBBAA with count 4 -> {RR, GG, BB, AA}; 0xRRGGBB with count 3 -> {RR, GG, BB}
static void unpack_channels(lua_Integer hex, int count, int* out) {
    for (int i = 0; i < count; i++) {
        out[i] = (int)((hex >> (8 * (count - 1 - i))) & 0xFF);
    }
}

// Lua function: torgb(c) - unpack into R G B A
static int lua_torgb(lua_State* L) {
    uint16_t color = (uint16_t)luaL_checkinteger(L, 1);
    lua_pushinteger(L, ((color >> 4)  & 0x0F) * 17);  // R
    lua_pushinteger(L, ( color        & 0x0F) * 17);  // G
    lua_pushinteger(L, ((color >> 12) & 0x0F) * 17);  // B
    lua_pushinteger(L, ((color >> 8)  & 0x0F) * 17);  // A
    return 4;
}

// Lua function: rgb(r, g, b, [a]) or rgba(0xRRGGBBAA) - pack into RGBA4444
static int lua_rgb(lua_State* L) {
    int c[4];
    int nargs = lua_gettop(L);

    if (nargs == 1) {
        unpack_channels(luaL_checkinteger(L, 1), 4, c);
    } else if (nargs == 3) {
        for (int i = 0; i < 3; i++) c[i] = (int)luaL_checknumber(L, i + 1) & 0xFF;
        c[3] = 255;
    } else if (nargs == 4) {
        for (int i = 0; i < 4; i++) c[i] = (int)luaL_checknumber(L, i + 1) & 0xFF;
    } else {
        return 0;
    }

    lua_pushinteger(L, pack_color(c[0], c[1], c[2], c[3]));
    return 1;
}

// Lua function: alpha(color, a) - the same color with its alpha replaced (0-255)
// e.g. alpha(RED, 128) for a half-transparent palette red
static int lua_alpha(lua_State* L) {
    uint16_t color = (uint16_t)luaL_checkinteger(L, 1);
    int a = (int)luaL_checknumber(L, 2);
    a = a < 0 ? 0 : (a > 255 ? 255 : a);

    // RGBA4444: alpha is the low nibble of the high byte (bits 8-11)
    lua_pushinteger(L, (color & 0xF0FF) | ((a >> 4) << 8));
    return 1;
}

// Helper: convert HSB (all 0-255) to RGB (0-255)
static void hsb_to_rgb(float h, float s, float b, int* r, int* g, int* bl) {
    h = h * 360.0f / 255.0f;
    s /= 255.0f;
    b /= 255.0f;

    float c = b * s;
    float hh = h / 60.0f;
    float rem = hh - (int)(hh / 2.0f) * 2.0f;
    float diff = rem - 1.0f;
    float x = c * (1.0f - (diff < 0 ? -diff : diff));
    float m = b - c;

    float rr, gg, bb;
    if (h < 60)       { rr = c; gg = x; bb = 0; }
    else if (h < 120) { rr = x; gg = c; bb = 0; }
    else if (h < 180) { rr = 0; gg = c; bb = x; }
    else if (h < 240) { rr = 0; gg = x; bb = c; }
    else if (h < 300) { rr = x; gg = 0; bb = c; }
    else              { rr = c; gg = 0; bb = x; }

    *r = (int)((rr + m) * 255.0f + 0.5f);
    *g = (int)((gg + m) * 255.0f + 0.5f);
    *bl = (int)((bb + m) * 255.0f + 0.5f);
}

// Helper: convert RGB (0-255) to HSB (all 0-255), the inverse of hsb_to_rgb
static void rgb_to_hsb(int r, int g, int bl, int* h, int* s, int* b) {
    int max = r > g ? (r > bl ? r : bl) : (g > bl ? g : bl);
    int min = r < g ? (r < bl ? r : bl) : (g < bl ? g : bl);
    int delta = max - min;

    float hue = 0.0f; // degrees, 0 for greys
    if (delta > 0) {
        if (max == r)      hue = 60.0f * (float)(g - bl) / delta;
        else if (max == g) hue = 60.0f * ((float)(bl - r) / delta + 2.0f);
        else               hue = 60.0f * ((float)(r - g) / delta + 4.0f);
        if (hue < 0.0f) hue += 360.0f;
    }

    *h = (int)(hue * 255.0f / 360.0f + 0.5f);
    *s = max > 0 ? (int)(delta * 255.0f / max + 0.5f) : 0;
    *b = max;
}

// Lua function: hsb(h, s, b, [a]) or hsba(0xHHSSBBAA) - convert HSB + optional alpha to RGBA4444
static int lua_hsb(lua_State* L) {
    float h, s, b;
    int a;
    int nargs = lua_gettop(L);

    if (nargs == 1) {
        int c[4];
        unpack_channels(luaL_checkinteger(L, 1), 4, c);
        h = c[0]; s = c[1]; b = c[2]; a = c[3];
    } else if (nargs == 3) {
        h = luaL_checknumber(L, 1);
        s = luaL_checknumber(L, 2);
        b = luaL_checknumber(L, 3);
        a = 255;
    } else if (nargs == 4) {
        h = luaL_checknumber(L, 1);
        s = luaL_checknumber(L, 2);
        b = luaL_checknumber(L, 3);
        a = (int)luaL_checknumber(L, 4) & 0xFF;
    } else {
        return 0;
    }

    int r, g, bl;
    hsb_to_rgb(h, s, b, &r, &g, &bl);
    lua_pushinteger(L, pack_color(r & 0xFF, g & 0xFF, bl & 0xFF, a));
    return 1;
}

// Lua function: tohsb(c) - unpack an RGBA4444 color into h, s, b, a (all 0-255)
static int lua_tohsb(lua_State* L) {
    uint16_t color = (uint16_t)luaL_checkinteger(L, 1);
    int h, s, b;
    rgb_to_hsb(((color >> 4) & 0x0F) * 17, (color & 0x0F) * 17, ((color >> 12) & 0x0F) * 17, &h, &s, &b);
    lua_pushinteger(L, h);
    lua_pushinteger(L, s);
    lua_pushinteger(L, b);
    lua_pushinteger(L, ((color >> 8) & 0x0F) * 17);  // A
    return 4;
}

// Lua function: pset(x, y, color) - set a pixel to a specific color
static int lua_pset(lua_State* L) {
    if (lua_gettop(L) != 3) {
        return 0;
    }

    int x = (int)luaL_checknumber(L, 1);
    int y = (int)luaL_checknumber(L, 2);
    uint16_t color = (uint16_t)luaL_checkinteger(L, 3);

    pset(x, y, color);
    return 0;
}

// Lua function: pget(x, y) - get the color of a pixel as RGBA4444
static int lua_pget(lua_State* L) {
    if (lua_gettop(L) != 2) {
        return 0;
    }

    int x = (int)luaL_checknumber(L, 1);
    int y = (int)luaL_checknumber(L, 2);

    uint16_t color = pget(x, y);
    lua_pushinteger(L, color);
    return 1;
}

// Lua function: sset(x, y, color) - set a spritesheet pixel to a specific color
static int lua_sset(lua_State* L) {
    if (lua_gettop(L) != 3) {
        return 0;
    }

    int x = (int)luaL_checknumber(L, 1);
    int y = (int)luaL_checknumber(L, 2);
    uint16_t color = (uint16_t)luaL_checkinteger(L, 3);

    sset(x, y, color);
    return 0;
}

// Lua function: sget(x, y) - get the color of a pixel as RGBA4444 from the spritesheet
static int lua_sget(lua_State* L) {
    if (lua_gettop(L) != 2) {
        return 0;
    }

    int x = (int)luaL_checknumber(L, 1);
    int y = (int)luaL_checknumber(L, 2);

    uint16_t color = sget(x, y);
    lua_pushinteger(L, color);
    return 1;
}

// Lua function to draw a rectangle
static int lua_rect(lua_State* L) {
    if (lua_gettop(L) != 4) {
        return 0;
    }

    int x = (int)luaL_checknumber(L, 1);
    int y = (int)luaL_checknumber(L, 2);
    int w = (int)luaL_checknumber(L, 3);
    int h = (int)luaL_checknumber(L, 4);

    draw_rect(x, y, w, h);
    return 0;
}

// Lua function to draw an oval
static int lua_oval(lua_State* L) {
    if (lua_gettop(L) != 4) {
        return 0;
    }

    int x = (int)luaL_checknumber(L, 1);
    int y = (int)luaL_checknumber(L, 2);
    int w = (int)luaL_checknumber(L, 3);
    int h = (int)luaL_checknumber(L, 4);

    draw_oval(x, y, w, h);
    return 0;
}

// Lua function to draw a polygon: poly(x1, y1, x2, y2, x3, y3, ...)
// Fill and stroke apply like rect/oval. Up to MAX_POLYGON_POINTS points; the
// vertices go into the engine's fixed buffer, so nothing is allocated.
static int lua_poly(lua_State* L) {
    int nargs = lua_gettop(L);

    if (nargs % 2 != 0) {
        return luaL_error(L, "poly: expected x, y pairs, got %d values", nargs);
    }
    if (nargs / 2 > MAX_POLYGON_POINTS) {
        return luaL_error(L, "poly: at most %d points, got %d", MAX_POLYGON_POINTS, nargs / 2);
    }

    poly_clear();
    for (int i = 1; i < nargs; i += 2) {
        poly_add((int)luaL_checknumber(L, i), (int)luaL_checknumber(L, i + 1));
    }
    draw_polygon();
    return 0;
}

// Lua function to check if button is currently pressed
static int lua_btn(lua_State* L) {
    enum TinyBitButton btn = luaL_checkinteger(L, 1);
    lua_pushboolean(L, input_btn(btn));
    return 1;
}

// Lua function to check if button was just pressed this frame
static int lua_btnp(lua_State* L) {
    enum TinyBitButton btn = luaL_checkinteger(L, 1);
    lua_pushboolean(L, input_btnp(btn));
    return 1;
}

// Lua function to clear the display
static int lua_cls(lua_State* L) {
    draw_cls();
    return 0;
}

// Lua function to copy memory between addresses
static int lua_mycopy(lua_State* L) {
    if (lua_gettop(L) != 3) {
        return 0;
    }

    int dst = luaL_checkinteger(L, 1);
    int src = luaL_checkinteger(L, 2);
    int size = luaL_checkinteger(L, 3);

    mem_copy(dst, src, size);
    return 0;
}

// Lua function to read a byte from memory
static int lua_peek(lua_State* L) {
    if (lua_gettop(L) != 1) {
        return 0;
    }

    int dst = luaL_checkinteger(L, 1);

    lua_pushinteger(L, mem_peek(dst));
    return 1;
}

// Lua function to write a byte to memory
static int lua_poke(lua_State* L) {
    if (lua_gettop(L) != 2) {
        return 0;
    }

    int dst = luaL_checkinteger(L, 1);
    int val = luaL_checkinteger(L, 2);

    mem_poke(dst, val);
    return 0;
}

// Lua function to set text cursor position
static int lua_cursor(lua_State* L) {
    if (lua_gettop(L) != 2) {
        return 0;
    }

    int x = (int)luaL_checknumber(L, 1);
    int y = (int)luaL_checknumber(L, 2);

    font_cursor(x, y);
    return 0;
}

// Lua function to print text at cursor position
// Like log, accepts any number of arguments: strings and numbers are printed
// separated by a single space, anything else is skipped. No trailing space or
// newline is added, so consecutive print calls continue on the same line.
static int lua_print(lua_State* L) {
    int nargs = lua_gettop(L);
    int printed = 0;

    for (int i = 1; i <= nargs; i++) {
        if (!lua_isstring(L, i)) {
            continue;
        }
        if (printed) {
            font_print(" ");
        }
        font_print(lua_tostring(L, i));
        printed = 1;
    }

    return 0;
}

// Lua function to play a music track
static int lua_music(lua_State* L) {

    if (lua_gettop(L) != 1) {
        return 0;
    }

    const char* str = luaL_checkstring(L, 1);

    audio_load_abc(0, str, SINE, true);
    return 0;
}

// Lua function to play a short sfx
static int lua_sfx(lua_State* L) {

    if (lua_gettop(L) != 1) {
        return 0;
    }

    const char* str = luaL_checkstring(L, 1);

    audio_load_abc(1, str, SINE, false);
    return 0;
}

static int lua_sfx_active(lua_State* L) {
    lua_pushboolean(L, is_channel_active(1));
    return 1;
}

static int lua_sleep(lua_State* L) {
    int ms = luaL_checkinteger(L, 1);
    tinybit_sleep(ms);
    return 0;
}