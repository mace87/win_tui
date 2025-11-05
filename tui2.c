// Build with: gcc -std=c11 -O2 -Wall -Wextra tui.c -o tui.exe
#include <windows.h>
#include <stdio.h>
#include <stdbool.h>

static HANDLE hOut, hIn;
static CONSOLE_CURSOR_INFO origCCI;
static DWORD origInputMode;
static volatile BOOL running = TRUE;

static void set_cursor(short x, short y) {
    COORD c = { x, y };
    SetConsoleCursorPosition(hOut, c);
}

static void clear_screen(void) {
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    DWORD written;
    COORD home = {0, 0};

    if (!GetConsoleScreenBufferInfo(hOut, &csbi)) return;
    DWORD cellCount = (DWORD)csbi.dwSize.X * (DWORD)csbi.dwSize.Y;

    FillConsoleOutputCharacterA(hOut, ' ', cellCount, home, &written);
    FillConsoleOutputAttribute(hOut, csbi.wAttributes, cellCount, home, &written);
    SetConsoleCursorPosition(hOut, home);
}

static void restore_console(void) {
    if (hOut && hOut != INVALID_HANDLE_VALUE) {
        SetConsoleCursorInfo(hOut, &origCCI);
    }
    if (hIn && hIn != INVALID_HANDLE_VALUE) {
        SetConsoleMode(hIn, origInputMode);
    }
}

static BOOL WINAPI ctrl_handler(DWORD ctrlType) {
    switch (ctrlType) {
        case CTRL_C_EVENT:
        case CTRL_BREAK_EVENT:
        case CTRL_CLOSE_EVENT:
        case CTRL_LOGOFF_EVENT:
        case CTRL_SHUTDOWN_EVENT:
            // Best effort restore
            restore_console();
            running = FALSE;
            return TRUE; // We handled it
        default:
            return FALSE;
    }
}

static void draw_static_layout(void) {
    clear_screen();
    printf("===== MY TUI APP =====\n");
    printf("Time= \n");
    printf("Data= \n");
    printf("Controls: R=reset, Q=quit\n");
    fflush(stdout);
}

int main(void) {
    hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    hIn  = GetStdHandle(STD_INPUT_HANDLE);
    if (hOut == INVALID_HANDLE_VALUE || hIn == INVALID_HANDLE_VALUE) {
        fprintf(stderr, "Failed to get console handles.\n");
        return 1;
    }

    // Save and hide cursor
    if (!GetConsoleCursorInfo(hOut, &origCCI)) {
        fprintf(stderr, "Failed to get cursor info.\n");
        return 1;
    }
    CONSOLE_CURSOR_INFO hidden = origCCI;
    hidden.bVisible = FALSE;
    SetConsoleCursorInfo(hOut, &hidden);

    // Configure input: disable line buffering, echo, and Quick Edit (which can freeze the app)
    if (!GetConsoleMode(hIn, &origInputMode)) {
        fprintf(stderr, "Failed to get input mode.\n");
        restore_console();
        return 1;
    }
    DWORD newMode = origInputMode;
    newMode |= ENABLE_EXTENDED_FLAGS;                // Required to change Quick Edit
    newMode &= ~(ENABLE_QUICK_EDIT_MODE);            // Disable Quick Edit
    newMode &= ~(ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT); // No echo and no line buffering
    SetConsoleMode(hIn, newMode);

    // Ensure cleanup on CTRL+C, closing, etc.
    SetConsoleCtrlHandler(ctrl_handler, TRUE);

    draw_static_layout();

    // Positions after fixed labels
    const short time_col = 6, time_row = 1;
    const short data_col = 6, data_row = 2;

    unsigned long counter = 0;

    // Timing for ~100 ms refresh
    ULONGLONG last_draw = GetTickCount64();
    const DWORD refresh_ms = 100;

    while (running) {
        // Wait for input up to the remaining time until next refresh
        ULONGLONG now = GetTickCount64();
        DWORD waitTime = refresh_ms;
        ULONGLONG elapsed = now - last_draw;
        if (elapsed < refresh_ms) {
            waitTime = (DWORD)(refresh_ms - elapsed);
        } else {
            waitTime = 0;
        }

        DWORD waitRes = WaitForSingleObject(hIn, waitTime);
        if (waitRes == WAIT_OBJECT_0) {
            // There is input; process all queued events
            DWORD numEvents = 0;
            GetNumberOfConsoleInputEvents(hIn, &numEvents);
            if (numEvents > 0) {
                // Read and handle
                INPUT_RECORD records[128];
                DWORD toRead = numEvents > 128 ? 128 : numEvents;
                DWORD read = 0;
                if (ReadConsoleInput(hIn, records, toRead, &read)) {
                    for (DWORD i = 0; i < read; ++i) {
                        INPUT_RECORD *rec = &records[i];
                        if (rec->EventType == KEY_EVENT) {
                            KEY_EVENT_RECORD *kev = &rec->Event.KeyEvent;
                            if (kev->bKeyDown) {
                                WORD vk = kev->wVirtualKeyCode;
                                if (vk == 'R') {
                                    counter = 0;
                                } else if (vk == 'Q' || vk == VK_ESCAPE) {
                                    running = FALSE;
                                }
                            }
                        }
                    }
                }
                // If more events remain, drain them quickly
                // (avoid starvation if the buffer floods)
                while (running) {
                    GetNumberOfConsoleInputEvents(hIn, &numEvents);
                    if (numEvents == 0) break;
                    DWORD read2 = 0;
                    INPUT_RECORD rec2[128];
                    DWORD toRead2 = numEvents > 128 ? 128 : numEvents;
                    if (!ReadConsoleInput(hIn, rec2, toRead2, &read2)) break;
                    for (DWORD i = 0; i < read2; ++i) {
                        if (rec2[i].EventType == KEY_EVENT) {
                            KEY_EVENT_RECORD *kev = &rec2[i].Event.KeyEvent;
                            if (kev->bKeyDown) {
                                WORD vk = kev->wVirtualKeyCode;
                                if (vk == 'R') {
                                    counter = 0;
                                } else if (vk == 'Q' || vk == VK_ESCAPE) {
                                    running = FALSE;
                                }
                            }
                        }
                    }
                }
            }
        }

        // Time to refresh?
        now = GetTickCount64();
        if ((now - last_draw) >= refresh_ms) {
            // Time
            SYSTEMTIME st;
            GetLocalTime(&st);
            char tbuf[64];
            _snprintf(
                tbuf, sizeof(tbuf),
                "%04u-%02u-%02u %02u:%02u:%02u.%03u",
                (unsigned)st.wYear, (unsigned)st.wMonth, (unsigned)st.wDay,
                (unsigned)st.wHour, (unsigned)st.wMinute, (unsigned)st.wSecond, (unsigned)st.wMilliseconds
            );

            // Data (counter)
            char dbuf[64];
            _snprintf(dbuf, sizeof(dbuf), "%lu", counter++);

            // Draw
            set_cursor(time_col, time_row);
            printf("%-30s", tbuf);

            set_cursor(data_col, data_row);
            printf("%-30s", dbuf);

            fflush(stdout);
            last_draw = now;
        }
    }

    // Cleanup
    restore_console();
    set_cursor(0, 5);
    printf("\nExiting...\n");
    fflush(stdout);
    return 0;
}
