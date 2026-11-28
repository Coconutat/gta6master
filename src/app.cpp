#include "ipc.hpp"
#include "game_features.hpp"
#include "i18n.hpp"
#include "logger.hpp"
#include "lua_scripts.hpp"
#include "native_invoker.hpp"

#include <d3d11.h>
#include <wrl/client.h>
#include <algorithm>
#include <thread>
#if defined(GTA6MASTER_TESTING)
#include <atomic>
#endif

#include <imgui.h>
#include <backends/imgui_impl_dx11.h>
#include <backends/imgui_impl_win32.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace {

using Microsoft::WRL::ComPtr;
using i18n::Text;

std::string utf8(const std::wstring& text) {
    if (text.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1) return {};
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, result.data(), size, nullptr, nullptr);
    result.resize(static_cast<std::size_t>(size - 1));
    return result;
}

#if defined(GTA6MASTER_TESTING)
std::atomic<bool> test_visibility_override{};
#endif

LRESULT CALLBACK menu_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
#if defined(GTA6MASTER_TESTING)
    // Let the desktop smoke test toggle visibility without stealing the user's focus.
    if (message == WM_APP + 1) {
        const bool visible = !test_visibility_override.load();
        test_visibility_override.store(visible);
        ShowWindow(window, visible ? SW_SHOW : SW_HIDE);
        lua_scripts::emit_event(visible ? "menu.open" : "menu.close");
        return 0;
    }
#endif
    if (message == WM_NCHITTEST) {
        const LRESULT hit = DefWindowProcW(window, message, wparam, lparam);
        if (hit != HTCLIENT) return hit;
        POINT point{
            static_cast<short>(LOWORD(lparam)),
            static_cast<short>(HIWORD(lparam)),
        };
        if (!ScreenToClient(window, &point)) return hit;
        const int drag_height = MulDiv(48, static_cast<int>(GetDpiForWindow(window)),
            USER_DEFAULT_SCREEN_DPI);
        if (point.y >= 0 && point.y < drag_height) return HTCAPTION;
        return hit;
    }
    if (message == WM_SYSCOMMAND && (wparam & 0xfff0) == SC_KEYMENU) return 0;
    if (message == WM_CLOSE) {
        ShowWindow(window, SW_HIDE);
        return 0;
    }
    if (ImGui::GetCurrentContext() && ImGui_ImplWin32_WndProcHandler(window, message, wparam, lparam)) {
        return 1;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

class Menu {
public:
    explicit Menu(HINSTANCE instance) : instance_(instance) {}
    ~Menu() {
        if (dx11_ready_) ImGui_ImplDX11_Shutdown();
        if (win32_ready_) ImGui_ImplWin32_Shutdown();
        if (context_) ImGui::DestroyContext(context_);
        if (device_context_) device_context_->ClearState();
        if (window_) DestroyWindow(window_);
        if (class_registered_) UnregisterClassW(gta6master_window_class, instance_);
    }

    bool initialize(HWND game) {
        WNDCLASSW cls{};
        cls.lpfnWndProc = menu_proc;
        cls.hInstance = instance_;
        cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        cls.lpszClassName = gta6master_window_class;
        class_registered_ = RegisterClassW(&cls) != 0;
        if (!class_registered_) return false;

        dpi_scale_ = static_cast<float>(GetDpiForWindow(game)) / USER_DEFAULT_SCREEN_DPI;
        if (dpi_scale_ <= 0) dpi_scale_ = 1.0f;
        width_ = static_cast<int>(620 * dpi_scale_);
        height_ = static_cast<int>(520 * dpi_scale_);
        window_ = CreateWindowExW(WS_EX_TOOLWINDOW, gta6master_window_class,
            i18n::wide(language_, Text::AppTitle),
            WS_POPUP, 0, 0, width_, height_, game, nullptr, instance_, nullptr);
        if (!window_) return false;

        DXGI_SWAP_CHAIN_DESC desc{};
        desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount = 2;
        desc.OutputWindow = window_;
        desc.Windowed = TRUE;
        desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        HRESULT result = create_device(D3D_DRIVER_TYPE_HARDWARE, desc);
        if (FAILED(result)) result = create_device(D3D_DRIVER_TYPE_WARP, desc);
        if (FAILED(result)) return false;

        ComPtr<ID3D11Texture2D> buffer;
        if (FAILED(swap_chain_->GetBuffer(0, IID_PPV_ARGS(&buffer))) ||
            FAILED(device_->CreateRenderTargetView(buffer.Get(), nullptr, &target_))) return false;
        ComPtr<IDXGIFactory> factory;
        if (SUCCEEDED(swap_chain_->GetParent(IID_PPV_ARGS(&factory)))) {
            factory->MakeWindowAssociation(window_, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
        }

        IMGUI_CHECKVERSION();
        context_ = ImGui::CreateContext();
        auto& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        std::wstring windows_directory(MAX_PATH, L'\0');
        const UINT windows_directory_length = GetWindowsDirectoryW(
            windows_directory.data(), static_cast<UINT>(windows_directory.size()));
        if (windows_directory_length > 0 && windows_directory_length < windows_directory.size()) {
            windows_directory.resize(windows_directory_length);
            ImFontConfig font_config{};
            font_config.Flags |= ImFontFlags_NoLoadError;
            for (const auto* file : {L"msyh.ttc", L"simsun.ttc"}) {
                const auto font_path = utf8(windows_directory + L"\\Fonts\\" + file);
                if (io.Fonts->AddFontFromFileTTF(font_path.c_str(), 16.0f, &font_config)) {
                    chinese_font_available_ = true;
                    gta6master_log::write("Loaded menu font: " + utf8(file));
                    break;
                }
            }
        }
        if (!chinese_font_available_) {
            gta6master_log::write("No Chinese menu font was found. ImGui will use its default font and English labels.");
        }
        refresh_language();
        ImGui::StyleColorsDark();
        auto& style = ImGui::GetStyle();
        style.FontScaleDpi = dpi_scale_;
        style.FontSizeBase = 16.0f;
        style.WindowPadding = ImVec2(22, 18);
        style.ItemSpacing = ImVec2(10, 12);
        style.FramePadding = ImVec2(9, 6);
        style.FrameRounding = 4;
        style.WindowRounding = 0;
        style.WindowBorderSize = 0;
        style.Colors[ImGuiCol_WindowBg] = ImVec4(0.071f, 0.078f, 0.094f, 1.0f);
        style.Colors[ImGuiCol_Header] = ImVec4(0.25f, 0.21f, 0.33f, 1.0f);
        style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.34f, 0.26f, 0.46f, 1.0f);
        style.ScaleAllSizes(dpi_scale_);
        win32_ready_ = ImGui_ImplWin32_Init(window_);
        dx11_ready_ = win32_ready_ && ImGui_ImplDX11_Init(device_.Get(), device_context_.Get());
        return dx11_ready_;
    }

    void run(HWND game, HANDLE stop) {
        bool previous_insert = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
        bool previous_escape = false;
        while (true) {
            const bool visible = IsWindowVisible(window_) != FALSE;
            const auto timeout = visible ? 12u : 30u;
            const DWORD wait = MsgWaitForMultipleObjects(1, &stop, FALSE, timeout, QS_ALLINPUT);
            if (wait == WAIT_OBJECT_0 || wait == WAIT_FAILED || !IsWindow(game)) break;
            MSG message{};
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                if (message.message == WM_QUIT) return;
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
            const auto foreground = GetForegroundWindow();
            const bool insert = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
            const bool escape = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
            const bool insert_pressed = insert && !previous_insert;
            const bool escape_pressed = escape && !previous_escape;
            previous_insert = insert;
            previous_escape = escape;

            if (IsWindowVisible(window_)) {
#if defined(GTA6MASTER_TESTING)
                const bool test_override = test_visibility_override.load();
#else
                constexpr bool test_override = false;
#endif
                if ((insert_pressed && (foreground == window_ || foreground == game)) ||
                    (escape_pressed && foreground == window_)) {
                    close(game);
                } else if (!test_override &&
                           (IsIconic(game) || (foreground != window_ && foreground != game))) {
                    ShowWindow(window_, SW_HIDE);
                } else if (FAILED(draw())) {
                    break;
                }
            } else if (insert_pressed && foreground == game && !IsIconic(game)) {
                open(game);
            }
        }
        close(game);
    }

private:
    void refresh_language() {
        if (chinese_font_available_) language_ = i18n::resolve(i18n::load_preference());
    }

    HRESULT create_device(D3D_DRIVER_TYPE driver, const DXGI_SWAP_CHAIN_DESC& desc) {
        return D3D11CreateDeviceAndSwapChain(nullptr, driver, nullptr, 0, nullptr, 0,
            D3D11_SDK_VERSION, &desc, swap_chain_.ReleaseAndGetAddressOf(),
            device_.ReleaseAndGetAddressOf(), nullptr, device_context_.ReleaseAndGetAddressOf());
    }

    void open(HWND game) {
        const bool was_visible = IsWindowVisible(window_) != FALSE;
        RECT bounds{};
        if (!GetWindowRect(game, &bounds)) return;
        MONITORINFO monitor{sizeof(MONITORINFO)};
        if (!GetMonitorInfoW(MonitorFromWindow(game, MONITOR_DEFAULTTONEAREST), &monitor)) return;
        const auto& work = monitor.rcWork;
        const auto x = std::clamp((bounds.left + bounds.right - width_) / 2,
            work.left, std::max(work.left, work.right - width_));
        const auto y = std::clamp((bounds.top + bounds.bottom - height_) / 2,
            work.top, std::max(work.top, work.bottom - height_));
        SetWindowPos(window_, HWND_TOP, x, y, 0, 0, SWP_NOSIZE | SWP_SHOWWINDOW);
        SetForegroundWindow(window_);
        refresh_language();
        if (!was_visible) lua_scripts::emit_event("menu.open");
        draw();
    }

    void close(HWND game) {
        if (!IsWindowVisible(window_)) return;
        if (GetForegroundWindow() == window_ && IsWindow(game)) SetForegroundWindow(game);
        ShowWindow(window_, SW_HIDE);
        lua_scripts::emit_event("menu.close");
    }

    HRESULT draw() {
        const auto text = [this](Text key) { return i18n::utf8(language_, key); };
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
        constexpr auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoSavedSettings;
        ImGui::Begin("gta6master", nullptr, flags);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.88f, 0.78f, 1.0f, 1.0f));
        ImGui::TextUnformatted(text(Text::AppTitle));
        ImGui::PopStyleColor();
        ImGui::SameLine();
        ImGui::TextDisabled("  Insert / Esc");
        ImGui::Separator();
        if (ImGui::BeginTabBar("Sections")) {
            if (ImGui::BeginTabItem(text(Text::PlayerTab))) {
                ImGui::Spacing();
                const bool invincible = game_features::invincibility_enabled();
                ImGui::TextUnformatted(text(Text::Invincibility));
                ImGui::SameLine();
                ImGui::TextColored(invincible ? ImVec4(0.38f, 0.88f, 0.56f, 1.0f)
                                              : ImVec4(0.68f, 0.70f, 0.75f, 1.0f),
                    "%s", text(invincible ? Text::On : Text::Off));
                ImGui::BeginDisabled(!game_features::invincibility_available());
                if (ImGui::Button(text(invincible ? Text::DisableInvincibility : Text::EnableInvincibility))) {
                    game_features::toggle_invincibility();
                }
                ImGui::EndDisabled();
                ImGui::TextWrapped("%s", text(Text::InvincibilityHelp));
                ImGui::Spacing();
                ImGui::BeginDisabled(!game_features::stamina_available());
                if (ImGui::Button(text(Text::RestoreStamina))) game_features::restore_stamina();
                ImGui::EndDisabled();
                ImGui::BeginDisabled(!game_features::wanted_level_available());
                if (ImGui::Button(text(Text::ClearWantedLevel))) game_features::clear_wanted_level();
                ImGui::EndDisabled();
                ImGui::SliderInt(text(Text::WantedLevel), &wanted_level_, 0, 6);
                ImGui::BeginDisabled(!game_features::wanted_level_available());
                if (ImGui::Button(text(Text::SetWantedLevel))) {
                    game_features::set_wanted_level(wanted_level_);
                }
                ImGui::EndDisabled();
                ImGui::SliderInt(text(Text::MaxWantedLevel), &max_wanted_level_, 0, 6);
                ImGui::BeginDisabled(!game_features::wanted_level_available());
                if (ImGui::Button(text(Text::ApplyWantedLevel))) {
                    game_features::set_max_wanted_level(max_wanted_level_);
                }
                ImGui::EndDisabled();
                ImGui::Spacing();
                ImGui::BeginDisabled(!game_features::waypoint_teleport_available());
                if (ImGui::Button(text(Text::TeleportToWaypoint))) {
                    game_features::teleport_to_waypoint();
                }
                ImGui::EndDisabled();
                ImGui::Spacing();
                ImGui::SetNextItemWidth(220.0f * dpi_scale_);
                ImGui::InputScalar(text(Text::CashAmount), ImGuiDataType_S64, &cash_amount_);
                ImGui::BeginDisabled(!game_features::cash_available());
                if (ImGui::Button(text(Text::SetCash))) game_features::set_cash(cash_amount_);
                ImGui::EndDisabled();
                ImGui::TextDisabled("%s", text(game_features::status()));
                const auto runtime_status = utf8(native_invoker::status());
                ImGui::TextWrapped(text(Text::NativeRuntime), runtime_status.c_str());
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(text(Text::SessionTab))) {
                ImGui::Spacing();
                ImGui::TextUnformatted(text(Text::QqGroup));
                ImGui::Text("VIctory PID  %lu", GetCurrentProcessId());
                const auto path = gta6master_log::file_path();
                if (!path.empty()) {
                    ImGui::Spacing();
                    ImGui::TextUnformatted(text(Text::LogFile));
                    const auto log_path = utf8(path);
                    ImGui::TextWrapped("%s", log_path.c_str());
                }
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(text(Text::LogsTab))) {
                const auto lines = gta6master_log::recent();
                ImGui::BeginChild("Log output", ImVec2(0, 0), ImGuiChildFlags_Borders);
                for (const auto& line : lines) {
                    ImGui::TextWrapped("%s", line.c_str());
                }
                if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 8.0f) {
                    ImGui::SetScrollHereY(1.0f);
                }
                ImGui::EndChild();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(text(Text::ScriptsTab))) {
                lua_scripts::draw_manager_tab(language_);
                ImGui::EndTabItem();
            }
            lua_scripts::draw_registered_tabs();
            ImGui::EndTabBar();
        }
        ImGui::End();
        ImGui::Render();

        constexpr float background[] = {0.071f, 0.078f, 0.094f, 1.0f};
        device_context_->OMSetRenderTargets(1, target_.GetAddressOf(), nullptr);
        device_context_->ClearRenderTargetView(target_.Get(), background);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        return swap_chain_->Present(0, 0);
    }

    HINSTANCE instance_;
    HWND window_{};
    int wanted_level_{};
    int max_wanted_level_{5};
    std::int64_t cash_amount_{999999};
    bool class_registered_{};
    bool win32_ready_{};
    bool dx11_ready_{};
    bool chinese_font_available_{};
    i18n::Language language_{i18n::Language::English};
    int width_{};
    int height_{};
    float dpi_scale_{};
    ImGuiContext* context_{};
    ComPtr<IDXGISwapChain> swap_chain_;
    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> device_context_;
    ComPtr<ID3D11RenderTargetView> target_;
};

DWORD run_session(HINSTANCE instance) {
    gta6master_log::initialize();
    gta6master_log::write("gta6master session started in VIctory PID " +
        std::to_string(GetCurrentProcessId()) + ".");
    const auto pid = GetCurrentProcessId();
    Handle map(OpenFileMappingW(FILE_MAP_WRITE, FALSE, ipc_name(pid, L".state").c_str()));
    Handle ready(OpenEventW(EVENT_MODIFY_STATE, FALSE, ipc_name(pid, L".ready").c_str()));
    Handle stop(OpenEventW(SYNCHRONIZE, FALSE, ipc_name(pid, L".stop").c_str()));
    if (!map || !ready || !stop) {
        gta6master_log::write("Startup failed: loader IPC objects could not be opened.");
        gta6master_log::shutdown();
        return 1;
    }
    SessionView session(map.value, FILE_MAP_WRITE);
    if (!session.data) {
        gta6master_log::write("Startup failed: loader IPC memory could not be mapped.");
        gta6master_log::shutdown();
        return 1;
    }

    const auto report = [&](Startup status) {
        InterlockedExchange(&session.data->startup, static_cast<LONG>(status));
        SetEvent(ready.value);
    };
    const auto game = reinterpret_cast<HWND>(session.data->game_window);
    DWORD owner{};
    GetWindowThreadProcessId(game, &owner);
    if (owner != pid) {
        gta6master_log::write("Startup failed: game window owner does not match the VIctory PID.");
        report(Startup::InvalidWindow);
        gta6master_log::shutdown();
        return 1;
    }
    Menu menu(instance);
    if (!menu.initialize(game)) {
        gta6master_log::write("Startup failed: menu renderer initialization failed.");
        report(Startup::GraphicsError);
        gta6master_log::shutdown();
        return 1;
    }
    gta6master_log::write("gta6master menu initialized.");
    lua_scripts::initialize();
    report(Startup::Ready);
    std::thread runtime_thread([] { native_invoker::initialize(); });
    menu.run(game, stop.value);
    lua_scripts::shutdown();
    if (runtime_thread.joinable()) runtime_thread.join();
    gta6master_log::write("gta6master menu session is stopping.");
    const bool stopped = native_invoker::shutdown();
    if (!stopped) gta6master_log::write("Native hook shutdown failed; the DLL remains pinned.");
    gta6master_log::shutdown();
    return stopped ? 0 : 2;
}

DWORD WINAPI session_thread(void* instance) {
    const auto module = static_cast<HINSTANCE>(instance);
    const auto result = run_session(module);
    if (result == 2) {
        HMODULE pinned{};
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&session_thread), &pinned);
    }
    FreeLibraryAndExitThread(module, result);
}

} // namespace

BOOL APIENTRY DllMain(HINSTANCE instance, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) {
        // Windows calls the worker after DLL_PROCESS_ATTACH returns. Keep all
        // window, graphics and session initialization outside the loader lock.
        const HANDLE thread = CreateThread(nullptr, 0, session_thread, instance, 0, nullptr);
        if (!thread) return FALSE;
        CloseHandle(thread);
    }
    return TRUE;
}
