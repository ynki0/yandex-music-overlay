#include <windows.h>
#include <d3d11.h>
#include <algorithm>
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include "music.h"
#include "settings.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

bool menu = true;
double preview = -100;

LRESULT CALLBACK procedure(HWND window, UINT msg, WPARAM key, LPARAM value) {
    if (msg == WM_HOTKEY || (msg == WM_CLOSE && menu)) {
        menu = !menu;
        preview = ImGui::GetTime();
        auto style = WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
        if (!menu) style |= WS_EX_TRANSPARENT | WS_EX_NOACTIVATE;
        SetWindowLongPtrW(window, GWL_EXSTYLE, style);
        if (menu) SetForegroundWindow(window);
        return 0;
    }
    if (msg == WM_DESTROY) PostQuitMessage(0);
    if (ImGui_ImplWin32_WndProcHandler(window, msg, key, value)) return 1;
    return DefWindowProcW(window, msg, key, value);
}

struct Renderer {
    com_ptr<ID3D11Device> device;
    com_ptr<ID3D11DeviceContext> context;
    com_ptr<IDXGISwapChain> swap;
    com_ptr<ID3D11RenderTargetView> target;
    com_ptr<ID3D11ShaderResourceView> image;

    Renderer(HWND window) {
        DXGI_SWAP_CHAIN_DESC desc{};
        desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount = 2;
        desc.OutputWindow = window;
        desc.Windowed = TRUE;
        check_hresult(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE,
            nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &desc, swap.put(), device.put(), nullptr, context.put()));
        com_ptr<ID3D11Texture2D> buffer;
        check_hresult(swap->GetBuffer(0, IID_PPV_ARGS(buffer.put())));
        check_hresult(device->CreateRenderTargetView(buffer.get(), nullptr, target.put()));
        ImGui_ImplDX11_Init(device.get(), context.get());
    }

    void upload(const Music& music) {
        image = nullptr;
        if (music.pixels.size() != 128 * 128 * 4) return;
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = desc.Height = 128;
        desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA data{music.pixels.data(), 512, 0};
        com_ptr<ID3D11Texture2D> texture;
        check_hresult(device->CreateTexture2D(&desc, &data, texture.put()));
        check_hresult(device->CreateShaderResourceView(texture.get(), nullptr, image.put()));
    }

    void present() {
        ImGui::Render();
        float clear[]{1, 0, 1, 1};
        auto view = target.get();
        context->OMSetRenderTargets(1, &view, nullptr);
        context->ClearRenderTargetView(view, clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        swap->Present(1, 0);
    }
};

constexpr float arrowX = 282;
constexpr float arrowY = 22;
constexpr float arrowSize = 34;
constexpr float arrowStep = 38;

bool hoverArrows(int x, int y) {
    POINT point{};
    GetCursorPos(&point);
    int dx = point.x - x - int(arrowX);
    int dy = point.y - y - int(arrowY);
    return dy >= 0 && dy < arrowSize && ((dx >= 0 && dx < arrowSize) ||
        (dx >= arrowStep && dx < arrowStep + arrowSize));
}

void drawArrow(Music& music, float y, bool forward) {
    float x = arrowX + (forward ? arrowStep : 0);
    ImGui::SetCursorPos({x, y + arrowY});
    if (ImGui::InvisibleButton(forward ? "next" : "previous", {arrowSize, arrowSize}))
        music.skip(forward);

    bool hovered = ImGui::IsItemHovered();
    if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

    auto list = ImGui::GetWindowDrawList();
    float cx = x + arrowSize / 2;
    float cy = y + arrowY + arrowSize / 2;
    float d = forward ? 1.f : -1.f;
    auto ink = hovered ? 0xff211d1b : 0xff42dfff;
    list->AddCircleFilled({cx, cy}, 17, hovered ? 0xff42dfff : 0xff383433);
    list->AddTriangleFilled({cx-6*d,cy-7}, {cx-6*d,cy+7}, {cx+4*d,cy}, ink);
    list->AddLine({cx+6*d,cy-7}, {cx+6*d,cy+7}, ink, 2);
}

void drawCard(Music& music, ID3D11ShaderResourceView* image, float y) {
    auto list = ImGui::GetWindowDrawList();
    list->AddRectFilled({0,y}, {370,y+98}, 0xff211d1b, 16);
    if (image && !music.title.empty())
        list->AddImageRounded((ImTextureID)image, {14,y+14}, {84,y+84}, {0,0}, {1,1}, 0xffffffff, 10);
    else {
        list->AddRectFilled({14,y+14}, {84,y+84}, 0xff42dfff, 10);
        list->AddText({40,y+37}, 0xff211d1b, "YM");
    }
    list->PushClipRect({100,y}, {music.active ? 274.f : 354.f,y+98});
    list->AddText({100,y+15}, 0xffffffff, music.title.empty() ? "Яндекс Музыка" : music.title.c_str());
    list->AddText({100,y+41}, 0xffbfbabb, music.title.empty() ? "Включите трек" : music.artist.c_str());
    list->PopClipRect();
    if (music.active) {
        drawArrow(music, y, false);
        drawArrow(music, y, true);
    }
    list->AddRectFilled({100,y+73}, {354,y+77}, 0xff514b49, 2);
    if (music.progress > 0)
        list->AddRectFilled({100,y+73}, {100+254*music.progress,y+77}, 0xff42dfff, 2);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR args, int) try {
    init_apartment();
    SetProcessDPIAware();
    bool test = wcsncmp(args, L"--test", 6) == 0;
    WNDCLASSW wc{};
    wc.hInstance = instance;
    wc.lpfnWndProc = procedure;
    wc.lpszClassName = L"YandexOverlay";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    if (auto existing = FindWindowW(wc.lpszClassName, nullptr)) {
        PostMessageW(existing, WM_HOTKEY, 1, 0);
        return 0;
    }
    RegisterClassW(&wc);
    auto window = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        wc.lpszClassName, L"Yandex Overlay", WS_POPUP, 0, 0, 370, 310, nullptr, nullptr, instance, nullptr);
    if (!RegisterHotKey(window, 1, MOD_NOREPEAT, VK_INSERT) && !test)
        MessageBoxW(window, L"Insert занят. Для переключения запустите программу повторно.", wc.lpszClassName, MB_OK);

    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    auto& io = ImGui::GetIO();
    io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/segoeui.ttf", 18, nullptr, io.Fonts->GetGlyphRangesCyrillic());
    ImGui_ImplWin32_Init(window);
    Renderer renderer(window);
    auto& style = ImGui::GetStyle();
    style.FramePadding = {7, 5};
    style.ItemSpacing = {8, 8};
    style.FrameRounding = 6;
    style.AntiAliasedFill = false;
    style.Colors[ImGuiCol_SliderGrab] = {1,.84f,.2f,1};
    style.Colors[ImGuiCol_CheckMark] = style.Colors[ImGuiCol_SliderGrab];

    Settings settings;
    Music music;
    MSG msg{};
    while (true) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return 0;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        double now = ImGui::GetTime();
        auto previous = music.changed;
        music.update(now);
        if (previous != music.changed) renderer.upload(music);

        RECT area{};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
        int x = area.left + 20 + (area.right - area.left - 410) * (settings.position % 3) / 2;
        bool bottom = settings.position < 3;
        int y = bottom ? area.bottom - 330 : area.top + 20;
        double age = now - std::max(music.changed, preview);
        double fade = settings.permanent ? 1 : std::clamp(std::min(age, settings.seconds - age) * 4, 0., 1.);
        if (music.title.empty() && age > settings.seconds) fade = 0;
        int alpha = menu ? 255 : int(2.55 * settings.opacity * fade + .5);
        int cardOffset = bottom && !menu ? 212 : 0;
        bool hovering = alpha && music.active && hoverArrows(x, y + cardOffset);
        if (!menu) {
            auto style = GetWindowLongPtrW(window, GWL_EXSTYLE);
            auto desired = hovering || GetCapture() == window
                ? style & ~WS_EX_TRANSPARENT : style | WS_EX_TRANSPARENT;
            if (style != desired) SetWindowLongPtrW(window, GWL_EXSTYLE, desired);
        }
        SetLayeredWindowAttributes(window, RGB(255,0,255), BYTE(alpha), LWA_COLORKEY | LWA_ALPHA);
        SetWindowPos(window, HWND_TOPMOST, x, y, 370, 310, SWP_NOACTIVATE | (alpha ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
        ImGui::SetNextWindowPos({0,0});
        ImGui::SetNextWindowSize({370,310});
        ImGui::Begin("Overlay", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove);
        drawCard(music, renderer.image.get(), float(cardOffset));
        if (menu) {
            ImGui::GetWindowDrawList()->AddRectFilled({0,106}, {370,310}, 0xff211d1b, 14);
            settings.draw();
        }
        ImGui::End();
        renderer.present();
        if (test) return music.title.empty() ? 2 : renderer.image ? 0 : 3;
        Sleep(menu || hovering || (fade > 0 && fade < 1) ? 12 : alpha ? 24 : 100);
    }
} catch (hresult_error const& error) {
    MessageBoxW(nullptr, error.message().c_str(), L"Yandex Overlay", MB_OK);
    return 1;
}



