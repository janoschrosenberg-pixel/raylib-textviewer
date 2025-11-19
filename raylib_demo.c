// Raylib example: read `test.txt` into memory and render it with scrolling.
// Build: `cc raylib_demo.c -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -O2 -o raylib_demo`

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "raylib.h"

typedef struct { const char *start; size_t len; } Line;

static char *LoadFileToBuffer(const char *path, long *out_size) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long size = ftell(f);
    if (size < 0) { fclose(f); return NULL; }
    rewind(f);
    char *buf = (char*)malloc((size_t)size + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t read = fread(buf, 1, (size_t)size, f);
    fclose(f);
    if ((long)read != size) { free(buf); return NULL; }
    buf[size] = '\0';
    if (out_size) *out_size = size;
    return buf;
}

int main(int argc, char **argv) {
    const int screenWidth = 1024;
    const int screenHeight = 600;

    // Load file into memory (filename from argv or fallback to test.txt)
    const char *path = (argc > 1 && argv[1] && argv[1][0] != '\0') ? argv[1] : "test.txt";
    long file_size = 0;
    char *text = LoadFileToBuffer(path, &file_size);
    if (!text) {
        fprintf(stderr, "Failed to open '%s'. Usage: %s <file>\n", path, (argc > 0 && argv[0]) ? argv[0] : "raylib_demo");
        return 1;
    }

    InitWindow(screenWidth, screenHeight, "raylib Text File Viewer");
    SetTargetFPS(60);

    Font font = GetFontDefault();
    const float fontSize = 20.0f;
    const float spacing = 1.0f;

    Rectangle textRec = { 20.0f, 20.0f, (float)screenWidth - 40.0f, (float)screenHeight - 100.0f };
    int byteOffset = 0; // scroll offset in bytes/characters
    const int pageStep = 2000; // chars per page

    // Cursor state (start at top-left of text area)
    const float lineHeight = fontSize + 4;
    Vector2 charSz = MeasureTextEx(font, "M", fontSize, spacing);
    float charWidth = charSz.x > 1.0f ? charSz.x : fontSize * 0.5f;

    // Layout/cache buffers (allocated once)
    const int MAX_LINES = 2048;
    const size_t TMP_SZ = 8192;
    Line *lines = (Line*)malloc(sizeof(Line) * MAX_LINES);
    char *tmp = (char*)malloc(TMP_SZ);
    int line_count = 0;
    int prev_byteOffset = -1;
    int prev_text_width = 0;

    // Cursor and repeat state
    int cursor_line = 0;
    int cursor_col = 0;
    double hold_time_left = 0.0;
    double hold_time_right = 0.0;
    double hold_time_up = 0.0;
    double hold_time_down = 0.0;
    const double initial_delay = 0.35;
    const double repeat_rate = 0.06;

    while (!WindowShouldClose()) {
        // Controls: mouse wheel and PageUp/PageDown, Up/Down
        float wheel = GetMouseWheelMove();
        if (wheel != 0) {
            byteOffset -= (int)(wheel * 400); // adjust sensitivity
        }
        if (IsKeyPressed(KEY_PAGE_DOWN)) byteOffset += pageStep;
        if (IsKeyPressed(KEY_PAGE_UP)) byteOffset -= pageStep;
        if (IsKeyDown(KEY_DOWN)) byteOffset += 100;
        if (IsKeyDown(KEY_UP)) byteOffset -= 100;

        if (byteOffset < 0) byteOffset = 0;
        if (byteOffset > file_size - 1) byteOffset = (int) (file_size > 1 ? file_size - 1 : 0);

        BeginDrawing();
        ClearBackground(RAYWHITE);

        const char *visible = text + byteOffset;

        // Performance: only recompute layout when offset or width changed
        const float maxY = textRec.y + textRec.height;
        const float maxWidth = textRec.width;

        double dt = GetFrameTime();

        if (byteOffset != prev_byteOffset || (int)textRec.width != prev_text_width) {
            line_count = 0;
            float ly = textRec.y;
            const char *p = visible;
            while (*p && ly + lineHeight <= maxY && line_count < MAX_LINES) {
                size_t take = 0;
                size_t last_space = (size_t)-1;
                for (;;) {
                    if (p[take] == '\0' || p[take] == '\n') break;
                    if (p[take] == ' ' || p[take] == '\t') last_space = take;
                    if (take + 1 >= TMP_SZ) break;
                    tmp[take] = p[take];
                    tmp[take+1] = '\0';
                    Vector2 m = MeasureTextEx(font, tmp, fontSize, spacing);
                    if (m.x > maxWidth) break;
                    take += 1;
                }
                if (take == 0) {
                    if (p[0] == '\n') {
                        lines[line_count].start = p;
                        lines[line_count].len = 0;
                        line_count++;
                        p += 1;
                        ly += lineHeight;
                        continue;
                    }
                    lines[line_count].start = p;
                    lines[line_count].len = 1;
                    p += 1;
                    line_count++;
                    ly += lineHeight;
                    continue;
                }

                size_t draw_len = take;
                if (p[draw_len] != '\0' && p[draw_len] != '\n' && last_space != (size_t)-1 && last_space + 1 < draw_len) {
                    draw_len = last_space;
                }

                lines[line_count].start = p;
                lines[line_count].len = draw_len;
                line_count++;

                p += draw_len;
                while (*p == ' ' || *p == '\t') p++;
                if (*p == '\n') p++;
                ly += lineHeight;
            }

            prev_byteOffset = byteOffset;
            prev_text_width = (int)textRec.width;

            // Keep cursor within visible area
            if (cursor_line < 0) cursor_line = 0;
            if (cursor_col < 0) cursor_col = 0;
            if (cursor_line >= line_count) cursor_line = line_count - 1 < 0 ? 0 : line_count - 1;
            if (cursor_col > (int)lines[cursor_line].len) cursor_col = (int)lines[cursor_line].len;
        }

        // Handle continuous key-hold for cursor movement
        // Left
        if (IsKeyPressed(KEY_LEFT)) {
            if (cursor_col > 0) cursor_col -= 1;
            else if (cursor_line > 0) { cursor_line -= 1; cursor_col = (int)lines[cursor_line].len; }
            hold_time_left = 0.0;
        }
        if (IsKeyDown(KEY_LEFT)) {
            hold_time_left += dt;
            if (hold_time_left > initial_delay) {
                int repeats = (int)((hold_time_left - initial_delay) / repeat_rate);
                static int last_rep_left = 0;
                while (repeats > last_rep_left) {
                    if (cursor_col > 0) cursor_col -= 1;
                    else if (cursor_line > 0) { cursor_line -= 1; cursor_col = (int)lines[cursor_line].len; }
                    last_rep_left++;
                }
            }
        } else { hold_time_left = 0.0; }

        // Right
        if (IsKeyPressed(KEY_RIGHT)) {
            if (cursor_line < line_count) {
                if (cursor_col < (int)lines[cursor_line].len) cursor_col += 1;
                else if (cursor_line + 1 < line_count) { cursor_line += 1; cursor_col = 0; }
            }
            hold_time_right = 0.0;
        }
        if (IsKeyDown(KEY_RIGHT)) {
            hold_time_right += dt;
            if (hold_time_right > initial_delay) {
                int repeats = (int)((hold_time_right - initial_delay) / repeat_rate);
                static int last_rep_right = 0;
                while (repeats > last_rep_right) {
                    if (cursor_line < line_count) {
                        if (cursor_col < (int)lines[cursor_line].len) cursor_col += 1;
                        else if (cursor_line + 1 < line_count) { cursor_line += 1; cursor_col = 0; }
                    }
                    last_rep_right++;
                }
            }
        } else { hold_time_right = 0.0; }

        // Up
        if (IsKeyPressed(KEY_UP)) {
            if (cursor_line > 0) { cursor_line -= 1; if (cursor_col > (int)lines[cursor_line].len) cursor_col = (int)lines[cursor_line].len; }
            hold_time_up = 0.0;
        }
        if (IsKeyDown(KEY_UP)) {
            hold_time_up += dt;
            if (hold_time_up > initial_delay) {
                int repeats = (int)((hold_time_up - initial_delay) / repeat_rate);
                static int last_rep_up = 0;
                while (repeats > last_rep_up) {
                    if (cursor_line > 0) { cursor_line -= 1; if (cursor_col > (int)lines[cursor_line].len) cursor_col = (int)lines[cursor_line].len; }
                    last_rep_up++;
                }
            }
        } else { hold_time_up = 0.0; }

        // Down
        if (IsKeyPressed(KEY_DOWN)) {
            if (cursor_line + 1 < line_count) { cursor_line += 1; if (cursor_col > (int)lines[cursor_line].len) cursor_col = (int)lines[cursor_line].len; }
            hold_time_down = 0.0;
        }
        if (IsKeyDown(KEY_DOWN)) {
            hold_time_down += dt;
            if (hold_time_down > initial_delay) {
                int repeats = (int)((hold_time_down - initial_delay) / repeat_rate);
                static int last_rep_down = 0;
                while (repeats > last_rep_down) {
                    if (cursor_line + 1 < line_count) { cursor_line += 1; if (cursor_col > (int)lines[cursor_line].len) cursor_col = (int)lines[cursor_line].len; }
                    last_rep_down++;
                }
            }
        } else { hold_time_down = 0.0; }

        // Clamp cursor (safety)
        if (cursor_line < 0) cursor_line = 0;
        if (cursor_line >= line_count) cursor_line = line_count - 1 < 0 ? 0 : line_count - 1;
        if (cursor_col < 0) cursor_col = 0;
        if (line_count > 0 && cursor_col > (int)lines[cursor_line].len) cursor_col = (int)lines[cursor_line].len;

        // Drawing pass: iterate recorded lines and draw
        float drawY = textRec.y;
        for (int i = 0; i < line_count; ++i) {
            size_t draw_len = lines[i].len;
            if (draw_len >= TMP_SZ) draw_len = TMP_SZ - 1;
            memcpy(tmp, lines[i].start, draw_len);
            tmp[draw_len] = '\0';
            DrawTextEx(font, tmp, (Vector2){ textRec.x, drawY }, fontSize, spacing, BLACK);
            drawY += lineHeight;
        }

        // Draw cursor as block on the character (like vim) with blinking
        if (cursor_line >= 0 && cursor_line < line_count) {
            int ccol = cursor_col;
            if (ccol > (int)lines[cursor_line].len) ccol = (int)lines[cursor_line].len;
            size_t pfx_len = (size_t)ccol;
            if (pfx_len >= TMP_SZ) pfx_len = TMP_SZ - 1;
            memcpy(tmp, lines[cursor_line].start, pfx_len);
            tmp[pfx_len] = '\0';
            Vector2 prefix_size = MeasureTextEx(font, tmp, fontSize, spacing);
            float caretX = textRec.x + prefix_size.x;
            float caretY = textRec.y + (cursor_line * lineHeight);

            float char_w = charWidth;
            if (ccol < (int)lines[cursor_line].len) {
                char chtmp[4];
                chtmp[0] = lines[cursor_line].start[ccol];
                chtmp[1] = '\0';
                Vector2 cwv = MeasureTextEx(font, chtmp, fontSize, spacing);
                if (cwv.x > 0) char_w = cwv.x;
            }

            if (fmod(GetTime(), 1.0) < 0.5) {
                DrawRectangle((int)caretX, (int)caretY, (int)ceilf(char_w), (int)ceilf(lineHeight), BLACK);
                if (ccol < (int)lines[cursor_line].len) {
                    char chbuf[4];
                    chbuf[0] = lines[cursor_line].start[ccol];
                    chbuf[1] = '\0';
                    DrawTextEx(font, chbuf, (Vector2){ caretX, caretY }, fontSize, spacing, WHITE);
                }
            }
        }

        // Overlay: file info and controls
        DrawRectangle(0, screenHeight - 80, screenWidth, 80, Fade(LIGHTGRAY, 0.15f));
        char info[256];
        snprintf(info, sizeof(info), "Offset: %d / %ld bytes    PageUp/PageDown: scroll    Mouse wheel / Up/Down: fine scroll", byteOffset, file_size);
        DrawText(info, 24, screenHeight - 60, 14, DARKGRAY);

        EndDrawing();
    }

    // Cleanup
    if (lines) free(lines);
    if (tmp) free(tmp);

    CloseWindow();
    free(text);
    return 0;
}


