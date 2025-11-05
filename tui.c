// Build with: gcc -std=c11 -O2 -Wall -Wextra tui.c -o tui.exe
#include <windows.h>
#include <stdio.h>
#include <time.h>
#include <stdbool.h>

static HANDLE hOut;
static CONSOLE_CURSOR_INFO origCCI;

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

static BOOL WINAPI ctrl_handler(DWORD ctrlType) {
    switch (ctrlType) {
        case CTRL_C_EVENT:
        case CTRL_CLOSE_EVENT:
        case CTRL_BREAK_EVENT:
        case CTRL_LOGOFF_EVENT:
        case CTRL_SHUTDOWN_EVENT: {
            // Restore cursor visibility before exiting
            SetConsoleCursorInfo(hOut, &origCCI);
            set_cursor(0, 4);
            printf("\nExiting...\n");
            fflush(stdout);
            return FALSE; // Let default handler terminate the process
        }
        default:
            return FALSE;
    }
}

int main(void) {
    hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut == INVALID_HANDLE_VALUE) {
        fprintf(stderr, "Failed to get console handle.\n");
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

    // Ensure cleanup on CTRL+C, closing, etc.
    SetConsoleCtrlHandler(ctrl_handler, TRUE);

    clear_screen();

    // Static layout
    printf("===== MY TUI APP =====\n");
    printf("Time= \n");
    printf("Data= \n");
    fflush(stdout);

    // Positions after the fixed labels ("Time= " and "Data= ")
    const short time_col = 6, time_row = 1;
    const short data_col = 6, data_row = 2;

    // Demo data source (incrementing counter)
    unsigned long counter = 0;

    // Main loop: refresh every 100 ms
    for (;;) {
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

        // Data (example: a counter)
        char dbuf[64];
        _snprintf(dbuf, sizeof(dbuf), "%lu", counter++);

        // Draw
        set_cursor(time_col, time_row);
        // Pad to clear leftovers if new string is shorter than old
        printf("%-30s", tbuf);

        set_cursor(data_col, data_row);
        printf("%-30s", dbuf);

        fflush(stdout);
        Sleep(100);
    }

    // Not reached, but restore cursor if it ever does
    SetConsoleCursorInfo(hOut, &origCCI);
    return 0;
}
