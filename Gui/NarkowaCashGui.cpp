#include <windows.h>
#include <psapi.h>
#include <string>
#include <thread>
#include <tchar.h>
#include <d3d11.h>
#include <cstdio>
#include <shellapi.h>
#include <dwmapi.h>
#include "../resource.h"

#pragma comment(lib, "dwmapi.lib")

#include "imgui/imgui.h"
#include "imgui/imgui_impl_win32.h"
#include "imgui/imgui_impl_dx11.h"

#define BYTES_TO_MB(bytes) (bytes / 1024.0 / 1024.0)

#define WM_APP_TRAY_MSG (WM_APP + 1)
#define ID_TRAY_SHOW    1001
#define ID_TRAY_CLEAN   1002
#define ID_TRAY_EXIT    1003

NOTIFYICONDATA nid = {};
bool g_isDragging = false;
POINT g_lastMousePos;

struct MemoryInfo {
    DWORD Load = 0;
    double TotalPhysMB = 0.0;
    double AvailPhysMB = 0.0;
};

MemoryInfo GetCurrentMemoryStatus() {
    MemoryInfo info = {};
    MEMORYSTATUSEX statex;
    statex.dwLength = sizeof(statex);
    if (GlobalMemoryStatusEx(&statex)) {
        info.Load = statex.dwMemoryLoad;
        info.TotalPhysMB = BYTES_TO_MB(statex.ullTotalPhys);
        info.AvailPhysMB = BYTES_TO_MB(statex.ullAvailPhys);
    }
    return info;
}

std::string SendCommandToService(const char* command) {
    HANDLE hPipe;
    const WCHAR* pipeName = L"\\\\.\\pipe\\NarkowaCashPipe";
    char buffer[64] = {0};
    DWORD bytesRead = 0;
    hPipe = CreateFileW(pipeName, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (hPipe == INVALID_HANDLE_VALUE) {
        return "Ошибка: Служба не запущена.";
    }
    DWORD bytesWritten = 0;
    if (!WriteFile(hPipe, command, strlen(command), &bytesWritten, NULL)) {
        CloseHandle(hPipe);
        return "Ошибка: Не удалось отправить команду.";
    }

    if (ReadFile(hPipe, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0) {
        CloseHandle(hPipe);
        return std::string(buffer);
    } else {
        CloseHandle(hPipe);
        if (strncmp(command, "SHUTDOWN", 8) == 0) return "OK";
        return "Ошибка: Не получен ответ от службы.";
    }
}

bool CheckServiceStatus() {
    SC_HANDLE hSCManager = OpenSCManager(NULL, NULL, SC_MANAGER_CONNECT);
    if (!hSCManager) return false;

    SC_HANDLE hService = OpenServiceA(hSCManager, "NarkowaCashSvc", SERVICE_QUERY_STATUS);
    if (!hService) {
        CloseServiceHandle(hSCManager);
        return false;
    }

    SERVICE_STATUS_PROCESS ssp;
    DWORD bytesNeeded;
    if (!QueryServiceStatusEx(hService, SC_STATUS_PROCESS_INFO, (LPBYTE)&ssp, sizeof(ssp), &bytesNeeded)) {
        CloseServiceHandle(hService);
        CloseServiceHandle(hSCManager);
        return false;
    }
    
    bool isRunning = (ssp.dwCurrentState == SERVICE_RUNNING);
    CloseServiceHandle(hService);
    CloseServiceHandle(hSCManager);
    return isRunning;
}

bool InstallAndStartService() {
    SC_HANDLE hSCManager = OpenSCManager(NULL, NULL, SC_MANAGER_CREATE_SERVICE);
    if (!hSCManager) return false;

    char servicePath[MAX_PATH];
    GetModuleFileNameA(NULL, servicePath, MAX_PATH);
    std::string pathStr(servicePath);
    size_t last_slash_idx = pathStr.rfind('\\');
    if (std::string::npos != last_slash_idx) {
        pathStr.replace(last_slash_idx + 1, pathStr.length(), "NarkowaCashSvc.exe");
    }

    SC_HANDLE hService = CreateServiceA(
        hSCManager, "NarkowaCashSvc", "NarkowaCash Service",
        SERVICE_ALL_ACCESS, SERVICE_WIN32_OWN_PROCESS,
        SERVICE_AUTO_START, SERVICE_ERROR_NORMAL,
        pathStr.c_str(), NULL, NULL, NULL, NULL, NULL);
        
    if (!hService) {
        if (GetLastError() != ERROR_SERVICE_EXISTS) {
            CloseServiceHandle(hSCManager);
            return false;
        }
        hService = OpenServiceA(hSCManager, "NarkowaCashSvc", SERVICE_START);
        if (!hService) {
            CloseServiceHandle(hSCManager);
            return false;
        }
    }

    bool result = StartService(hService, 0, NULL);
    CloseServiceHandle(hService);
    CloseServiceHandle(hSCManager);
    return result;
}

void AddTrayIcon(HWND hWnd, HINSTANCE hInstance) {
    nid.cbSize = sizeof(NOTIFYICONDATA);
    nid.hWnd = hWnd;
    nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_APP_TRAY_MSG;
    nid.hIcon = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(IDI_APPICON), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
    strcpy_s(nid.szTip, "NarkowaCash");
    Shell_NotifyIcon(NIM_ADD, &nid);
}

void RemoveTrayIcon() {
    Shell_NotifyIcon(NIM_DELETE, &nid);
}

void ShowTrayMenu(HWND hWnd) {
    POINT pt;
    GetCursorPos(&pt);
    HMENU hMenu = CreatePopupMenu();
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_SHOW, L"Показать");
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_CLEAN, L"Очистить память");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_EXIT, L"Выход");
    
    SetForegroundWindow(hWnd);
    TrackPopupMenu(hMenu, TPM_BOTTOMALIGN | TPM_LEFTALIGN, pt.x, pt.y, 0, hWnd, NULL);
    DestroyMenu(hMenu);
}


void ApplySharinganStyle() {
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* colors = style.Colors;

    style.WindowRounding    = 8.0f;
    style.FrameRounding     = 6.0f;
    style.GrabRounding      = 6.0f;
    style.PopupRounding     = 6.0f;
    style.ScrollbarRounding = 8.0f;
    style.ChildRounding     = 8.0f;
    style.WindowPadding     = ImVec2(15.0f, 15.0f);
    style.FramePadding      = ImVec2(8.0f, 6.0f);
    style.ItemSpacing       = ImVec2(10.0f, 8.0f);
    style.ItemInnerSpacing  = ImVec2(8.0f, 6.0f);
    style.WindowTitleAlign  = ImVec2(0.5f, 0.5f);
    style.WindowBorderSize  = 0.0f;
    style.FrameBorderSize   = 0.0f;

    ImVec4 red_accent = ImVec4(0.8f, 0.1f, 0.1f, 1.0f);
    ImVec4 light_grey = ImVec4(0.8f, 0.8f, 0.8f, 1.0f);
    ImVec4 dark_bg = ImVec4(0.06f, 0.06f, 0.06f, 1.0f);
    ImVec4 dark_element = ImVec4(0.12f, 0.12f, 0.12f, 1.0f);
    ImVec4 hover_color = ImVec4(0.9f, 0.9f, 0.9f, 1.0f);

    colors[ImGuiCol_Text]             = light_grey;
    colors[ImGuiCol_TextDisabled]     = ImVec4(0.5f, 0.5f, 0.5f, 1.0f);
    colors[ImGuiCol_WindowBg]         = dark_bg;
    colors[ImGuiCol_ChildBg]          = dark_element;
    colors[ImGuiCol_PopupBg]          = dark_bg;
    colors[ImGuiCol_Border]           = red_accent;
    colors[ImGuiCol_FrameBg]          = dark_element;
    colors[ImGuiCol_FrameBgHovered]   = ImVec4(0.18f, 0.18f, 0.18f, 1.0f);
    colors[ImGuiCol_FrameBgActive]    = ImVec4(0.18f, 0.18f, 0.18f, 1.0f);
    colors[ImGuiCol_TitleBg]          = dark_bg;
    colors[ImGuiCol_TitleBgActive]    = dark_bg;
    colors[ImGuiCol_TitleBgCollapsed] = dark_bg;
    colors[ImGuiCol_CheckMark]        = red_accent;
    colors[ImGuiCol_SliderGrab]       = light_grey;
    colors[ImGuiCol_SliderGrabActive] = red_accent;
    colors[ImGuiCol_Button]           = dark_element;
    colors[ImGuiCol_ButtonHovered]    = hover_color;
    colors[ImGuiCol_ButtonActive]     = red_accent;
    colors[ImGuiCol_Header]           = dark_element;
    colors[ImGuiCol_HeaderHovered]    = red_accent;
    colors[ImGuiCol_HeaderActive]     = red_accent;
    colors[ImGuiCol_Separator]        = ImVec4(0.18f, 0.18f, 0.18f, 1.0f);
    colors[ImGuiCol_SeparatorHovered] = red_accent;
    colors[ImGuiCol_SeparatorActive]  = red_accent;
    colors[ImGuiCol_PlotHistogram]    = light_grey;
}

void CenterText(const char* text) {
    float windowWidth = ImGui::GetWindowSize().x;
    float textWidth   = ImGui::CalcTextSize(text).x;
    ImGui::SetCursorPosX((windowWidth - textWidth) * 0.5f);
    ImGui::Text("%s", text);
}

void CenterTextKeyValue(const char* label, const char* value, const ImVec4& value_color = ImVec4(0,0,0,0)) {
    float windowWidth = ImGui::GetWindowSize().x;
    float labelWidth  = ImGui::CalcTextSize(label).x;
    float valueWidth  = ImGui::CalcTextSize(value).x;
    float totalWidth = labelWidth + valueWidth + ImGui::GetStyle().ItemInnerSpacing.x;

    ImGui::SetCursorPosX((windowWidth - totalWidth) * 0.5f);
    ImGui::Text("%s", label);
    ImGui::SameLine();
    if (value_color.w > 0) {
        ImGui::TextColored(value_color, "%s", value);
    } else {
        ImGui::Text("%s", value);
    }
}

static ID3D11Device* g_pd3dDevice = nullptr;
static ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
static IDXGISwapChain* g_pSwapChain = nullptr;
static ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return true;
    switch (msg) {
        case WM_LBUTTONUP:
            g_isDragging = false;
            ReleaseCapture();
            return 0;

        case WM_MOUSEMOVE:
            if (g_isDragging) {
                POINT currentMousePos;
                GetCursorPos(&currentMousePos);
                int deltaX = currentMousePos.x - g_lastMousePos.x;
                int deltaY = currentMousePos.y - g_lastMousePos.y;
                RECT rect;
                GetWindowRect(hWnd, &rect);
                SetWindowPos(hWnd, NULL, rect.left + deltaX, rect.top + deltaY, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
                g_lastMousePos = currentMousePos;
            }
            return 0;

        case WM_APP_TRAY_MSG:
            switch (lParam) {
                case WM_LBUTTONUP:
                    ShowWindow(hWnd, SW_RESTORE);
                    SetForegroundWindow(hWnd);
                    break;
                case WM_RBUTTONUP:
                    ShowTrayMenu(hWnd);
                    break;
            }
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case ID_TRAY_SHOW:
                    ShowWindow(hWnd, SW_RESTORE);
                    SetForegroundWindow(hWnd);
                    break;
                case ID_TRAY_CLEAN:
                    SendCommandToService("CLEAN");
                    nid.uFlags = NIF_INFO;
                    strcpy_s(nid.szInfoTitle, "NarkowaCash");
                    strcpy_s(nid.szInfo, "Очистка системного кэша выполнена.");
                    nid.dwInfoFlags = NIIF_INFO;
                    Shell_NotifyIcon(NIM_MODIFY, &nid);
                    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
                    break;
                case ID_TRAY_EXIT:
                    DestroyWindow(hWnd);
                    break;
            }
            return 0;
        
        case WM_CLOSE:
            ShowWindow(hWnd, SW_HIDE);
            return 0;

        case WM_SIZE:
            if (g_pd3dDevice != nullptr && wParam != SIZE_MINIMIZED) {
                if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
                g_pSwapChain->ResizeBuffers(0, (UINT)LOWORD(lParam), (UINT)HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
                ID3D11Resource* pBackBuffer = nullptr;
                g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
                g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
                pBackBuffer->Release();
            }
            return 0;
        case WM_SYSCOMMAND: if ((wParam & 0xfff0) == SC_KEYMENU) return 0; break;
        
        case WM_DESTROY:
            RemoveTrayIcon();
            SendCommandToService("SHUTDOWN");
            PostQuitMessage(0); 
            return 0;
    }
    return DefWindowProc(hWnd, msg, wParam, lParam);
}

bool CreateDeviceD3D(HWND hWnd) {
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0; sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    if (D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, nullptr, &g_pd3dDeviceContext) != S_OK) return false;
    ID3D11Resource* pBackBuffer = nullptr;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
    pBackBuffer->Release();
    return true;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    if (!CheckServiceStatus()) {
        if (!InstallAndStartService()) {
             MessageBoxW(NULL, L"Не удалось установить или запустить службу.", L"Ошибка NarkowaCash", MB_OK | MB_ICONERROR);
             return 1;
        }
    }

    WNDCLASSEX wc = { sizeof(WNDCLASSEX), CS_CLASSDC, WndProc, 0L, 0L, hInstance, nullptr, nullptr, nullptr, nullptr, _T("NarkowaCash"), nullptr };
    wc.hIcon = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(IDI_APPICON), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
    wc.hIconSm = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(IDI_APPICON), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
    ::RegisterClassEx(&wc);
    HWND hwnd = ::CreateWindow(wc.lpszClassName, _T("NarkowaCash"), WS_POPUP, 100, 100, 380, 320, nullptr, nullptr, wc.hInstance, nullptr);

    DWM_WINDOW_CORNER_PREFERENCE cornerPreference = DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &cornerPreference, sizeof(cornerPreference));

    if (!CreateDeviceD3D(hwnd)) { ::DestroyWindow(hwnd); ::UnregisterClass(wc.lpszClassName, wc.hInstance); return 1; }

    AddTrayIcon(hwnd, hInstance);
    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    ApplySharinganStyle();
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    static const ImWchar cyrillic_ranges[] = { 0x0020, 0x00FF, 0x0400, 0x04FF, 0, };
    ImFontConfig font_config;
    font_config.OversampleH = 1; font_config.OversampleV = 1; font_config.PixelSnapH = true;
    ImFont* mainFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 18.0f, &font_config, cyrillic_ranges);
    ImFont* titleFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\impact.ttf", 32.0f, &font_config, cyrillic_ranges);
    if (!mainFont) { mainFont = io.Fonts->AddFontDefault(); }
    if (!titleFont) { titleFont = mainFont; }
    io.Fonts->Build();

    static std::string freed_memory_message = "";
    ImVec4 bg_color = ImVec4(0.06f, 0.06f, 0.06f, 1.00f);

    bool app_running = true;
    MSG msg;
    ZeroMemory(&msg, sizeof(msg));
    while (app_running) {
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT) app_running = false;
        }
        if (!app_running) break;

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
        ImGui::Begin("Background", &app_running, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus);
        {
            if (ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered() && ImGui::IsMouseClicked(0)) {
                g_isDragging = true;
                GetCursorPos(&g_lastMousePos);
                SetCapture(hwnd);
            }

            MemoryInfo current_data = GetCurrentMemoryStatus();
            
            ImGui::SetCursorPos(ImVec2(ImGui::GetWindowWidth() - 65, 15));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6, 2));
            if (ImGui::Button("-", ImVec2(20, 20))) {
                ShowWindow(hwnd, SW_MINIMIZE);
            }
            ImGui::SameLine(0, 5);
            if (ImGui::Button("X", ImVec2(20, 20))) {
                ShowWindow(hwnd, SW_HIDE);
            }
            ImGui::PopStyleVar();

            ImGui::BeginChild("MainContent", ImVec2(0, ImGui::GetContentRegionAvail().y - 60), false, ImGuiWindowFlags_NoScrollbar);
            {
                ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 10);
                ImGui::PushFont(titleFont);
                CenterText("NARKOWACASH");
                ImGui::PopFont();
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                char buffer[64];
                snprintf(buffer, sizeof(buffer), "%.0f MB", current_data.TotalPhysMB);
                CenterTextKeyValue("Всего памяти:", buffer);

                snprintf(buffer, sizeof(buffer), "%.0f MB", current_data.AvailPhysMB);
                CenterTextKeyValue("Доступно:", buffer);
                
                ImGui::Spacing();
                
                ImVec4 mem_color;
                if (current_data.Load >= 90) mem_color = ImVec4(0.9f, 0.2f, 0.2f, 1.0f);
                else if (current_data.Load >= 70) mem_color = ImVec4(0.9f, 0.7f, 0.2f, 1.0f);
                else mem_color = ImVec4(0.8f, 0.8f, 0.8f, 1.0f);
                
                char load_text[16];
                snprintf(load_text, sizeof(load_text), "%d%%", current_data.Load);
                CenterTextKeyValue("Загрузка:", load_text, mem_color);
                
                ImGui::PushStyleColor(ImGuiCol_PlotHistogram, mem_color);
                ImGui::ProgressBar(current_data.Load / 100.0f, ImVec2(-1, 8), "");
                ImGui::PopStyleColor();

                ImVec2 bar_min = ImGui::GetItemRectMin();
                ImVec2 bar_max = ImGui::GetItemRectMax();
                ImDrawList* draw_list = ImGui::GetWindowDrawList();
                static float shimmer_offset = -50.0f;
                shimmer_offset += io.DeltaTime * 250.0f; 
                if (shimmer_offset > (bar_max.x - bar_min.x + 50.0f)) {
                    shimmer_offset = -50.0f;
                }
                ImVec2 shimmer_pos_min(bar_min.x + shimmer_offset, bar_min.y);
                ImVec2 shimmer_pos_max(bar_min.x + shimmer_offset + 30, bar_max.y);
                if (shimmer_pos_max.x > bar_min.x && shimmer_pos_min.x < bar_max.x) {
                    draw_list->AddRectFilledMultiColor(shimmer_pos_min, shimmer_pos_max,
                        IM_COL32(255, 255, 255, 0), IM_COL32(255, 255, 255, 50),
                        IM_COL32(255, 255, 255, 50), IM_COL32(255, 255, 255, 0));
                }

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();
                
                if (!freed_memory_message.empty()) {
                    CenterText(freed_memory_message.c_str());
                }
            }
            ImGui::EndChild();
            
            if (ImGui::Button("ОЧИСТИТЬ ПАМЯТЬ", ImVec2(-1, 40))) {
                MemoryInfo pre_clear_data = GetCurrentMemoryStatus();
                std::string service_response = SendCommandToService("CLEAN");
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                if (service_response == "OK") {
                    MemoryInfo post_clear_data = GetCurrentMemoryStatus();
                    double cleaned_mb_last = post_clear_data.AvailPhysMB - pre_clear_data.AvailPhysMB;
                    char cleaned_str[100];
                    if (cleaned_mb_last < 1.0) {
                        freed_memory_message = "Очищено < 1 MB";
                    } else {
                        snprintf(cleaned_str, sizeof(cleaned_str), "Освобождено: %d MB", (int)cleaned_mb_last);
                        freed_memory_message = cleaned_str;
                    }
                } else {
                   freed_memory_message = service_response;
                }
            }

            ImDrawList* window_draw_list = ImGui::GetForegroundDrawList();
            const ImVec2 p_min = ImGui::GetWindowPos();
            const ImVec2 p_max = ImVec2(p_min.x + ImGui::GetWindowSize().x, p_min.y + ImGui::GetWindowSize().y);
            const float width = ImGui::GetWindowSize().x;
            const float height = ImGui::GetWindowSize().y;
            const float perimeter = (width + height) * 2;
            const ImU32 shimmer_col = IM_COL32(220, 220, 220, 255);
            const float shimmer_size = 4.0f;

            static float shimmer_dist = 0.0f;
            shimmer_dist += io.DeltaTime * 500.0f;
            if (shimmer_dist > perimeter) shimmer_dist = 0.0f;

            ImVec2 shimmer_pos;
            float thickness = 1.0f;
            if (shimmer_dist < width) {
                shimmer_pos = ImVec2(p_min.x + shimmer_dist, p_min.y + thickness);
            } else if (shimmer_dist < width + height) {
                shimmer_pos = ImVec2(p_max.x - thickness, p_min.y + (shimmer_dist - width));
            } else if (shimmer_dist < width * 2 + height) {
                shimmer_pos = ImVec2(p_max.x - (shimmer_dist - (width + height)), p_max.y - thickness);
            } else {
                shimmer_pos = ImVec2(p_min.x + thickness, p_max.y - (shimmer_dist - (width * 2 + height)));
            }
            window_draw_list->AddRectFilled(ImVec2(shimmer_pos.x - shimmer_size / 2, shimmer_pos.y - shimmer_size/2), 
                                            ImVec2(shimmer_pos.x + shimmer_size / 2, shimmer_pos.y + shimmer_size/2), 
                                            shimmer_col);
        }
        ImGui::End();

        ImGui::Render();
        const float clear_color_with_alpha[4] = { bg_color.x * bg_color.w, bg_color.y * bg_color.w, bg_color.z * bg_color.w, bg_color.w };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color_with_alpha);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_pSwapChain->Present(1, 0);
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); }
    if (g_pSwapChain) { g_pSwapChain->Release(); }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); }
    ::UnregisterClass(wc.lpszClassName, wc.hInstance);

    return 0;
}

