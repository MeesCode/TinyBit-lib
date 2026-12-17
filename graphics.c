
#include <time.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>

#include "graphics.h"
#include "memory.h"
#include "tinybit.h"

uint16_t fillColor = 0;
static uint16_t strokeColor = 0;
static int strokeWidth = 0;

typedef struct {
    int x, y;
} Point;

static Point polygon_points[MAX_POLYGON_POINTS];
static int polygon_point_count = 0;

static const int sin_table[] = {
    0, 1143, 2287, 3429, 4571, 5711, 6850, 7986, 9120, 10252, 11380,
    12504, 13625, 14742, 15854, 16961, 18064, 19160, 20251, 21336, 22414,
    23486, 24550, 25606, 26655, 27696, 28729, 29752, 30767, 31772, 32768,
    33753, 34728, 35693, 36647, 37589, 38521, 39440, 40347, 41243, 42125,
    42995, 43852, 44695, 45525, 46340, 47142, 47929, 48702, 49460, 50203,
    50931, 51643, 52339, 53019, 53683, 54331, 54963, 55577, 56175, 56755,
    57319, 57864, 58393, 58903, 59395, 59870, 60326, 60763, 61183, 61583,
    61965, 62328, 62672, 62997, 63302, 63589, 63856, 64103, 64331, 64540,
    64729, 64898, 65047, 65176, 65286, 65376, 65446, 65496, 65526, 65536,
};

// Reset all graphics state to defaults (called from tinybit_init)
void graphics_init() {
    fillColor = 0;
    strokeColor = 0;
    strokeWidth = 0;
    polygon_point_count = 0;
}

// Fast sine approximation using lookup table
static int fast_sin(int angle) {
    angle = angle % 360;
    if (angle < 0) angle += 360;

    if (angle <= 90) return sin_table[angle];
    else if (angle <= 180) return sin_table[180 - angle];
    else if (angle <= 270) return -sin_table[angle - 180];
    else return -sin_table[360 - angle];
}

// Fast cosine approximation using sine lookup table
static int fast_cos(int angle) {
    return fast_sin(angle + 90);
}

// Alpha blend foreground pixel onto destination pixel
// Pixel format: uint16_t where low byte = RRRRGGGG, high byte = BBBBAAAA
void blend(uint16_t* dst, uint16_t fg) {
    uint8_t fg_r = fg & 0xF0;
    uint8_t fg_g = (fg & 0x0F) << 4;
    uint8_t fg_b = (fg >> 8) & 0xF0;
    uint8_t fg_a = ((fg >> 8) & 0x0F) << 4;

    if (fg_a == 0xF0) {
        *dst = fg;
        return;
    }
    if (fg_a == 0x00) {
        return;
    }

    uint16_t bg = *dst;
    uint8_t bg_r = bg & 0xF0;
    uint8_t bg_g = (bg & 0x0F) << 4;
    uint8_t bg_b = (bg >> 8) & 0xF0;
    uint8_t bg_a = ((bg >> 8) & 0x0F) << 4;

    uint8_t inverse_alpha = 0xF0 - fg_a;

    uint8_t out_r = (fg_r * fg_a + bg_r * inverse_alpha) >> 8;
    uint8_t out_g = (fg_g * fg_a + bg_g * inverse_alpha) >> 8;
    uint8_t out_b = (fg_b * fg_a + bg_b * inverse_alpha) >> 8;
    uint8_t out_a = fg_a + ((bg_a * inverse_alpha) >> 8);

    *dst = pack_color(out_r, out_g, out_b, out_a);
}

// Generate random integer within specified range
int random_range(int min, int max) {
    if(min > max){
        int temp = min;
        min = max;
        max = temp;
    }
    return min + rand() / (RAND_MAX / (max - min + 1) + 1);
}

// Draw a sprite from spritesheet to display with scaling and clipping
void draw_sprite(int sourceX, int sourceY, int sourceW, int sourceH, int targetX, int targetY, int targetW, int targetH, TARGET target) {
    uint16_t* src_buf;
    if (target == TARGET_SPRITESHEET) {
        src_buf = tinybit_memory->spritesheet;
    } else {
        src_buf = tinybit_memory->display;
    }

    int clipStartX = targetX < 0 ? -targetX : 0;
    int clipStartY = targetY < 0 ? -targetY : 0;
    int clipEndX = (targetX + targetW > TB_SCREEN_WIDTH) ? TB_SCREEN_WIDTH - targetX : targetW;
    int clipEndY = (targetY + targetH > TB_SCREEN_HEIGHT) ? TB_SCREEN_HEIGHT - targetY : targetH;

    if (clipStartX >= clipEndX || clipStartY >= clipEndY) return;

    int scale_x_fixed_point = (sourceW << 16) / targetW;
    int scale_y_fixed_point = (sourceH << 16) / targetH;

    // When copying display -> display the source and target can overlap. Like
    // memmove, walk the target backwards along an axis where it lies after the
    // source, so every source pixel is read before it gets overwritten. Exact
    // for unscaled copies (e.g. scrolling / slide transitions) and needs no
    // scratch buffer.
    bool reverseY = target == TARGET_DISPLAY && targetY > sourceY;
    bool reverseX = target == TARGET_DISPLAY && targetX > sourceX;

    for (int iy = clipStartY; iy < clipEndY; ++iy) {
        int y = reverseY ? clipEndY - 1 - (iy - clipStartY) : iy;
        int sourcePixelY = sourceY + ((y * scale_y_fixed_point) >> 16);

        if (sourcePixelY < 0 || sourcePixelY >= TB_SCREEN_HEIGHT) {
            continue;
        }

        uint16_t* src_row = src_buf + sourcePixelY * TB_SCREEN_WIDTH;
        uint16_t* dst_row = tinybit_memory->display + (targetY + y) * TB_SCREEN_WIDTH + targetX;

        for (int ix = clipStartX; ix < clipEndX; ++ix) {
            int x = reverseX ? clipEndX - 1 - (ix - clipStartX) : ix;
            int sourcePixelX = sourceX + ((x * scale_x_fixed_point) >> 16);
            if (sourcePixelX >= 0 && sourcePixelX < TB_SCREEN_WIDTH) {
                blend(&dst_row[x], src_row[sourcePixelX]);
            }
        }
    }
}

// Draw a rotated sprite from spritesheet to display with scaling and clipping
void draw_sprite_rotated(int sourceX, int sourceY, int sourceW, int sourceH, int targetX, int targetY, int targetW, int targetH, int angleDegrees, TARGET target) {
    uint16_t* src_buf;
    if (target == TARGET_SPRITESHEET) {
        src_buf = tinybit_memory->spritesheet;
    } else {
        src_buf = tinybit_memory->display;
    }

    int cosA = fast_cos(angleDegrees);
    int sinA = fast_sin(angleDegrees);

    int centerX = targetW >> 1;
    int centerY = targetH >> 1;

    // Calculate expanded bounds for rotated sprite to prevent clipping
    int absCosSin = (abs(cosA) + abs(sinA)) >> 16;
    if (absCosSin == 0) absCosSin = 1;

    int expandedW = (targetW * absCosSin) + targetW;
    int expandedH = (targetH * absCosSin) + targetH;

    int expandX = (expandedW - targetW) >> 1;
    int expandY = (expandedH - targetH) >> 1;

    int clipStartX = (targetX - expandX) < 0 ? -(targetX - expandX) : 0;
    int clipStartY = (targetY - expandY) < 0 ? -(targetY - expandY) : 0;
    int clipEndX = (targetX - expandX + expandedW > TB_SCREEN_WIDTH) ? TB_SCREEN_WIDTH - (targetX - expandX) : expandedW;
    int clipEndY = (targetY - expandY + expandedH > TB_SCREEN_HEIGHT) ? TB_SCREEN_HEIGHT - (targetY - expandY) : expandedH;

    if (clipStartX >= clipEndX || clipStartY >= clipEndY) return;

    int scale_x_fixed_point = (sourceW << 16) / targetW;
    int scale_y_fixed_point = (sourceH << 16) / targetH;

    uint16_t* display = tinybit_memory->display;

    for (int y = clipStartY; y < clipEndY; ++y) {
        for (int x = clipStartX; x < clipEndX; ++x) {
            int screenX = targetX - expandX + x;
            int screenY = targetY - expandY + y;

            if (screenX < 0 || screenX >= TB_SCREEN_WIDTH || screenY < 0 || screenY >= TB_SCREEN_HEIGHT) continue;

            int relX = x - expandX - centerX;
            int relY = y - expandY - centerY;

            int rotX = ((relX * cosA + relY * sinA) >> 16) + centerX;
            int rotY = ((-relX * sinA + relY * cosA) >> 16) + centerY;

            if (rotX >= 0 && rotX < targetW && rotY >= 0 && rotY < targetH) {
                int sourcePixelX = sourceX + ((rotX * scale_x_fixed_point) >> 16);
                int sourcePixelY = sourceY + ((rotY * scale_y_fixed_point) >> 16);

                if (sourcePixelX >= 0 && sourcePixelX < TB_SCREEN_WIDTH &&
                    sourcePixelY >= 0 && sourcePixelY < TB_SCREEN_HEIGHT) {

                    blend(&display[screenY * TB_SCREEN_WIDTH + screenX],
                          src_buf[sourcePixelY * TB_SCREEN_WIDTH + sourcePixelX]);
                }
            }
        }
    }
}

// Draw a rectangle with optional stroke and fill
void draw_rect(int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return;

    // visible region in screen space
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = (x + w > TB_SCREEN_WIDTH) ? TB_SCREEN_WIDTH : x + w;
    int y1 = (y + h > TB_SCREEN_HEIGHT) ? TB_SCREEN_HEIGHT : y + h;

    if (x0 >= x1 || y0 >= y1) return;

    uint16_t* display = tinybit_memory->display;
    int fillVisible = (fillColor & 0x0F00) != 0;

    // stroke/fill is decided by position within the unclipped rect, so the
    // border stays on the real edges and is simply cut off at the screen edge
    for (int py = y0; py < y1; py++) {
        int ly = py - y;
        bool strokeRow = ly < strokeWidth || ly >= h - strokeWidth;

        for (int px = x0; px < x1; px++) {
            int lx = px - x;
            bool stroke = strokeRow || lx < strokeWidth || lx >= w - strokeWidth;
            if (!stroke && !fillVisible) {
                // transparent fill: jump over the inside to the right border
                px = x + w - strokeWidth - 1;
                continue;
            }
            blend(&display[py * TB_SCREEN_WIDTH + px], stroke ? strokeColor : fillColor);
        }
    }
}

// Draw an oval with optional stroke and fill
void draw_oval(int x, int y, int w, int h) {
    int rx = w >> 1;
    int ry = h >> 1;
    int rx2 = rx * rx;
    int ry2 = ry * ry;

    int strokeRx = rx - strokeWidth;
    int strokeRy = ry - strokeWidth;
    int strokeRx2 = strokeRx * strokeRx;
    int strokeRy2 = strokeRy * strokeRy;

    // a transparent fill draws nothing; without a stroke ring that's the whole oval
    int fillVisible = (fillColor & 0x0F00) != 0;
    int hasRing = strokeWidth > 0 && strokeRx > 0 && strokeRy > 0;
    if (!fillVisible && !hasRing) return;

    uint16_t* display = tinybit_memory->display;

    for (int j = 0; j < h; j++) {
        int dy = j - ry;
        int dy2 = dy * dy;

        for (int i = 0; i < w; i++) {
            int px = x + i;
            int py = y + j;

            if (px < 0 || px >= TB_SCREEN_WIDTH || py < 0 || py >= TB_SCREEN_HEIGHT) continue;

            int dx = i - rx;
            int dx2 = dx * dx;

            int outer_test = dx2 * ry2 + dy2 * rx2;

            if (outer_test <= rx2 * ry2) {
                if (hasRing) {
                    int inner_test = dx2 * strokeRy2 + dy2 * strokeRx2;
                    if (inner_test > strokeRx2 * strokeRy2) {
                        blend(&display[py * TB_SCREEN_WIDTH + px], strokeColor);
                    }
                    else if (fillVisible) {
                        blend(&display[py * TB_SCREEN_WIDTH + px], fillColor);
                    }
                    else if (dx < 0) {
                        // transparent fill: the inside of a row is symmetric around
                        // the center, so jump to its mirrored right end
                        i = 2 * rx - i;
                    }
                }
                else {
                    blend(&display[py * TB_SCREEN_WIDTH + px], fillColor);
                }
            }
        }
    }
}

// Set stroke color and width for drawing operations
void set_stroke(int width, uint16_t color) {
    strokeWidth = width >= 0 ? width : 0;
    strokeColor = color;
}

// Set fill color for drawing operations
void set_fill(uint16_t color) {
    fillColor = color;
}

// Draw a single pixel at specified coordinates
void draw_pixel(int x, int y) {
    if (x < 0 || x >= TB_SCREEN_WIDTH || y < 0 || y >= TB_SCREEN_HEIGHT) {
        return;
    }
    uint16_t* display = tinybit_memory->display;
    blend(&display[y * TB_SCREEN_WIDTH + x], fillColor);
}

// Set a pixel at specified coordinates to a specific color
void pset(int x, int y, uint16_t color) {
    if (x < 0 || x >= TB_SCREEN_WIDTH || y < 0 || y >= TB_SCREEN_HEIGHT) {
        return;
    }
    uint16_t* display = tinybit_memory->display;
    display[y * TB_SCREEN_WIDTH + x] = color;
}

// Get the color of a pixel at specified coordinates
uint16_t pget(int x, int y) {
    if (x < 0 || x >= TB_SCREEN_WIDTH || y < 0 || y >= TB_SCREEN_HEIGHT) {
        return 0;
    }
    uint16_t* display = tinybit_memory->display;
    return display[y * TB_SCREEN_WIDTH + x];
}

// Set a spritesheet pixel at specified coordinates to a specific color
void sset(int x, int y, uint16_t color) {
    if (x < 0 || x >= TB_SCREEN_WIDTH || y < 0 || y >= TB_SCREEN_HEIGHT) {
        return;
    }
    uint16_t* display = tinybit_memory->spritesheet;
    display[y * TB_SCREEN_WIDTH + x] = color;
}

// Get the color of a pixel at specified coordinates from the spritesheet
uint16_t sget(int x, int y) {
    if (x < 0 || x >= TB_SCREEN_WIDTH || y < 0 || y >= TB_SCREEN_HEIGHT) {
        return 0;
    }
    uint16_t* display = tinybit_memory->spritesheet;
    return display[y * TB_SCREEN_WIDTH + x];
}

// Draw a line between two points using Bresenham's algorithm
void draw_line(int x1, int y1, int x2, int y2) {
    if (strokeWidth <= 0) return;

    uint16_t* display = tinybit_memory->display;

    int dx = abs(x2 - x1);
    int dy = abs(y2 - y1);
    int sx = x1 < x2 ? 1 : -1;
    int sy = y1 < y2 ? 1 : -1;
    int err = dx - dy;

    int x = x1;
    int y = y1;

    while (1) {
        if (strokeWidth == 1) {
            if (x >= 0 && x < TB_SCREEN_WIDTH && y >= 0 && y < TB_SCREEN_HEIGHT) {
                blend(&display[y * TB_SCREEN_WIDTH + x], strokeColor);
            }
        } else {
            int radius = strokeWidth >> 1;
            for (int dy = -radius; dy <= radius; dy++) {
                for (int dx = -radius; dx <= radius; dx++) {
                    int px = x + dx;
                    int py = y + dy;
                    if (px >= 0 && px < TB_SCREEN_WIDTH && py >= 0 && py < TB_SCREEN_HEIGHT) {
                        blend(&display[py * TB_SCREEN_WIDTH + px], strokeColor);
                    }
                }
            }
        }

        if (x == x2 && y == y2) break;

        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x += sx;
        }
        if (e2 < dx) {
            err += dx;
            y += sy;
        }
    }
}

// Clear the display buffer (set all pixels to black/transparent)
void draw_cls() {
    memset(tinybit_memory->display, 0, sizeof(tinybit_memory->display));
}

// Add a point to the polygon vertex list
void poly_add(int x, int y) {
    if (polygon_point_count < MAX_POLYGON_POINTS) {
        polygon_points[polygon_point_count].x = x;
        polygon_points[polygon_point_count].y = y;
        polygon_point_count++;
    }
}

// Clear the polygon vertex list
void poly_clear() {
    polygon_point_count = 0;
}

// Draw a filled polygon using the current vertex list with optional stroke
void draw_polygon() {
    if (polygon_point_count < 3) return;

    uint16_t* display = tinybit_memory->display;

    int minY = polygon_points[0].y;
    int maxY = polygon_points[0].y;

    for (int i = 1; i < polygon_point_count; i++) {
        if (polygon_points[i].y < minY) minY = polygon_points[i].y;
        if (polygon_points[i].y > maxY) maxY = polygon_points[i].y;
    }

    if (minY >= TB_SCREEN_HEIGHT || maxY < 0) return;

    minY = minY < 0 ? 0 : minY;
    maxY = maxY >= TB_SCREEN_HEIGHT ? TB_SCREEN_HEIGHT - 1 : maxY;

    // A fully transparent fill draws nothing: skip the scanline pass and only stroke
    int fillVisible = (fillColor & 0x0F00) != 0;

    for (int y = minY; fillVisible && y <= maxY; y++) {
        int intersections[MAX_POLYGON_POINTS];
        int intersectionCount = 0;

        for (int i = 0; i < polygon_point_count; i++) {
            int j = (i + 1) % polygon_point_count;
            int y1 = polygon_points[i].y;
            int y2 = polygon_points[j].y;

            if ((y1 <= y && y2 > y) || (y2 <= y && y1 > y)) {
                int x1 = polygon_points[i].x;
                int x2 = polygon_points[j].x;
                int x = x1 + ((y - y1) * (x2 - x1)) / (y2 - y1);
                intersections[intersectionCount++] = x;
            }
        }

        for (int i = 0; i < intersectionCount - 1; i++) {
            for (int j = i + 1; j < intersectionCount; j++) {
                if (intersections[i] > intersections[j]) {
                    int temp = intersections[i];
                    intersections[i] = intersections[j];
                    intersections[j] = temp;
                }
            }
        }

        for (int i = 0; i < intersectionCount; i += 2) {
            if (i + 1 < intersectionCount) {
                int x1 = intersections[i];
                int x2 = intersections[i + 1];

                x1 = x1 < 0 ? 0 : x1;
                x2 = x2 >= TB_SCREEN_WIDTH ? TB_SCREEN_WIDTH - 1 : x2;

                for (int x = x1; x <= x2; x++) {
                    blend(&display[y * TB_SCREEN_WIDTH + x], fillColor);
                }
            }
        }
    }

    if (strokeWidth > 0) {
        for (int i = 0; i < polygon_point_count; i++) {
            int j = (i + 1) % polygon_point_count;
            draw_line(polygon_points[i].x, polygon_points[i].y,
                     polygon_points[j].x, polygon_points[j].y);
        }
    }
}
