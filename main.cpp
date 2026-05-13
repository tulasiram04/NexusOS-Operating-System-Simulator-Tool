#include "nexus_os/core/kernel.hpp"
#include "nexus_os/shell/shell.hpp"
#include "nexus_os/ui/gdi_controls.hpp"
#include "nexus_os/ui/terminal_widget.hpp"
#include "nexus_os/ui/layout_manager.hpp"
#include "nexus_os/ui/dashboard.hpp"
#include "nexus_os/utils/gui_io.hpp"
#include <vector>
#include <cstdlib>
#include <cstdio>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <windows.h>

// Global input queue and synchronization
static std::queue<int> g_key_queue;
static std::mutex g_key_mutex;
static std::condition_variable g_key_cv;

namespace nexus_os::utils::gui {
    bool kbhit() {
        std::lock_guard<std::mutex> lock(g_key_mutex);
        return !g_key_queue.empty();
    }
    
    int getch() {
        std::unique_lock<std::mutex> lock(g_key_mutex);
        g_key_cv.wait(lock, [] { return !g_key_queue.empty(); });
        int key = g_key_queue.front();
        g_key_queue.pop();
        return key;
    }
}

// Global visual window handle
HWND g_hwnd = NULL;

// Component instances
static nexus_os::ui::MenuBar g_menu_bar;
static nexus_os::ui::ToolBar g_tool_bar;
static nexus_os::ui::StatusBar g_status_bar;
static nexus_os::ui::TerminalWidget g_terminal_widget;

// Thread-safe keyboard queue pushes
static void push_key(int key) {
    std::lock_guard<std::mutex> lock(g_key_mutex);
    g_key_queue.push(key);
    g_key_cv.notify_one();
}

// Window Event Procedure
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CHAR: {
            int ch = static_cast<int>(wParam);
            if (ch >= 32 && ch <= 126) {
                push_key(ch);
            }
            break;
        }
        case WM_KEYDOWN: {
            int vk = static_cast<int>(wParam);
            
            // Clipboard Copy: Ctrl+C
            if (vk == 'C' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                auto* shell = nexus_os::shell::Shell::get_instance();
                if (shell) {
                    std::string all_text = "";
                    {
                        std::lock_guard<std::mutex> lock(shell->get_tui_mutex());
                        for (const auto& line : shell->get_console_lines()) {
                            // Strip ANSI sequences
                            std::string clean_line = "";
                            bool inside_ansi = false;
                            for (size_t i = 0; i < line.length(); ++i) {
                                if (line[i] == '\033') {
                                    inside_ansi = true;
                                } else if (inside_ansi && line[i] == 'm') {
                                    inside_ansi = false;
                                } else if (!inside_ansi) {
                                    clean_line += line[i];
                                }
                            }
                            all_text += clean_line + "\r\n";
                        }
                    }
                    if (OpenClipboard(hwnd)) {
                        EmptyClipboard();
                        HGLOBAL hGlob = GlobalAlloc(GMEM_MOVEABLE, all_text.length() + 1);
                        if (hGlob) {
                            char* pMem = static_cast<char*>(GlobalLock(hGlob));
                            if (pMem) {
                                memcpy(pMem, all_text.c_str(), all_text.length() + 1);
                                GlobalUnlock(hGlob);
                                SetClipboardData(CF_TEXT, hGlob);
                            }
                        }
                        CloseClipboard();
                    }
                }
                break;
            }
            
            // Clipboard Paste: Ctrl+V
            if (vk == 'V' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                if (OpenClipboard(hwnd)) {
                    HANDLE hData = GetClipboardData(CF_TEXT);
                    if (hData) {
                        char* pszText = static_cast<char*>(GlobalLock(hData));
                        if (pszText) {
                            std::string text(pszText);
                            for (char c : text) {
                                if (c >= 32 && c <= 126) {
                                    push_key(c);
                                }
                            }
                            GlobalUnlock(hData);
                        }
                    }
                    CloseClipboard();
                }
                break;
            }
            
            switch (vk) {
                case VK_BACK: push_key(8); break;
                case VK_RETURN: push_key(13); break;
                case VK_TAB: push_key(9); break;
                case VK_ESCAPE: push_key(27); break;
                
                // Navigation Arrow Keys
                case VK_UP: push_key(224); push_key(72); break;
                case VK_DOWN: push_key(224); push_key(80); break;
                case VK_LEFT: push_key(224); push_key(75); break;
                case VK_RIGHT: push_key(224); push_key(77); break;
                
                // Scroll Keys
                case VK_PRIOR: push_key(224); push_key(73); break; // Page Up
                case VK_NEXT: push_key(224); push_key(81); break;  // Page Down
                
                // Hotkey Function mappings
                case VK_F1: push_key(0); push_key(59); break;
                case VK_F2: push_key(0); push_key(60); break;
                case VK_F3: push_key(0); push_key(61); break;
                case VK_F4: push_key(0); push_key(62); break;
                case VK_F5: push_key(0); push_key(63); break;
                case VK_F6: push_key(0); push_key(64); break;
                case VK_F10: push_key(0); push_key(68); break;
            }
            break;
        }
        case WM_MOUSEWHEEL: {
            short delta = GET_WHEEL_DELTA_WPARAM(wParam);
            if (delta > 0) {
                push_key(224); push_key(73); // Scroll Up (Page Up)
            } else if (delta < 0) {
                push_key(224); push_key(81); // Scroll Down (Page Down)
            }
            break;
        }
        case WM_SIZE: {
            int w = LOWORD(lParam);
            int h = HIWORD(lParam);
            nexus_os::ui::LayoutManager::get_instance().update_layout(w, h);
            g_terminal_widget.layout();
            break;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            
            RECT rect;
            GetClientRect(hwnd, &rect);
            int win_w = rect.right - rect.left;
            int win_h = rect.bottom - rect.top;
            
            // Double buffer paint (prevents visual flickering)
            HDC hMemDC = CreateCompatibleDC(hdc);
            HBITMAP hMemBmp = CreateCompatibleBitmap(hdc, win_w, win_h);
            SelectObject(hMemDC, hMemBmp);
            
            // Background fill
            HBRUSH hBgBrush = CreateSolidBrush(RGB(16, 20, 24)); // modern dark slate background
            FillRect(hMemDC, &rect, hBgBrush);
            DeleteObject(hBgBrush);
            
            // 1. Menu Bar render
            RECT menuRc = nexus_os::ui::LayoutManager::get_instance().get_panel_rect("menu_bar").to_rect();
            g_menu_bar.render(hMemDC, menuRc);
            
            // 2. Toolbar render
            RECT toolRc = nexus_os::ui::LayoutManager::get_instance().get_panel_rect("toolbar").to_rect();
            g_tool_bar.render(hMemDC, toolRc);
            
            // 3. Dashboard container render
            nexus_os::ui::Dashboard::get_instance().render_to_dc(hMemDC, win_w, win_h);
            
            // 4. Terminal Widget render
            auto* shell = nexus_os::shell::Shell::get_instance();
            if (shell) {
                std::vector<std::string> lines;
                std::string current_input;
                int cursor_pos = 0;
                {
                    std::lock_guard<std::mutex> lock(shell->get_tui_mutex());
                    lines = shell->get_console_lines();
                    current_input = shell->get_current_input();
                    cursor_pos = shell->get_cursor_pos();
                }
                g_terminal_widget.render(hMemDC, lines, current_input, cursor_pos);
            }
            
            // 5. Status Bar render
            RECT statusRc = nexus_os::ui::LayoutManager::get_instance().get_panel_rect("status_bar").to_rect();
            g_status_bar.render(hMemDC, statusRc);
            
            // Swap offscreen buffer onto display DC
            BitBlt(hdc, 0, 0, win_w, win_h, hMemDC, 0, 0, SRCCOPY);
            
            DeleteObject(hMemBmp);
            DeleteDC(hMemDC);
            
            EndPaint(hwnd, &ps);
            break;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            break;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    return 0;
}

// Windows GUI Subsystem Entry Point
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    const wchar_t CLASS_NAME[] = L"NexusOS_GUI_Class";
    
    WNDCLASSW wc = {};
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon         = LoadIcon(NULL, IDI_APPLICATION);
    
    RegisterClassW(&wc);
    
    // Exact Luna layout client area 960x742
    RECT wr = { 0, 0, 960, 742 };
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX, FALSE);
    
    g_hwnd = CreateWindowExW(
        0, CLASS_NAME, 
        L"NexusOS Control Center v3.0.0 - Windows XP Desktop Operating System Simulator",
        WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 
        wr.right - wr.left, wr.bottom - wr.top,
        NULL, NULL, hInstance, NULL
    );
    
    if (g_hwnd == NULL) {
        return 0;
    }
    
    ShowWindow(g_hwnd, nCmdShow);
    
    // Adjust client dimensions to match exactly 960x742
    RECT client_rect;
    GetClientRect(g_hwnd, &client_rect);
    int client_w = client_rect.right - client_rect.left;
    int client_h = client_rect.bottom - client_rect.top;
    
    if (client_w != 960 || client_h != 742) {
        RECT window_rect;
        GetWindowRect(g_hwnd, &window_rect);
        int win_w = window_rect.right - window_rect.left;
        int win_h = window_rect.bottom - window_rect.top;
        
        int diff_w = 960 - client_w;
        int diff_h = 742 - client_h;
        
        SetWindowPos(g_hwnd, NULL, 0, 0, win_w + diff_w, win_h + diff_h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    
    // Initialize layouts and controls
    nexus_os::ui::LayoutManager::get_instance().update_layout(960, 742);
    g_terminal_widget.layout();
    nexus_os::ui::Dashboard::get_instance().init();
    
    UpdateWindow(g_hwnd);
    
    // Start refresh thread inside Dashboard
    nexus_os::ui::Dashboard::get_instance().start_refresh_thread();
    
    // Spawn kernel and command CLI thread
    std::thread cli_thread([]() {
        nexus_os::core::Kernel::get_instance().boot();
        
        nexus_os::shell::Shell shell;
        shell.init();
        shell.run();
        
        nexus_os::core::Kernel::get_instance().shutdown();
    });
    cli_thread.detach();
    
    // GUI Message Loop
    MSG msg = {};
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    
    return 0;
}
