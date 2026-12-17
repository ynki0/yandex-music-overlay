#pragma once

struct Settings {
    std::wstring path;
    int position;
    int opacity;
    int seconds;
    bool permanent;

    int read(const wchar_t* key, int fallback, int low, int high) {
        return std::clamp(int(GetPrivateProfileIntW(L"overlay", key, fallback, path.c_str())), low, high);
    }

    Settings() {
        wchar_t file[MAX_PATH]{};
        GetModuleFileNameW(nullptr, file, MAX_PATH);
        path = std::wstring(file) + L".ini";
        position = read(L"position", 2, 0, 5);
        opacity = read(L"opacity", 90, 20, 100);
        seconds = read(L"seconds", 5, 1, 30);
        permanent = read(L"permanent", 0, 0, 1);
    }

    void save() {
        auto write = [&](const wchar_t* key, int value) {
            WritePrivateProfileStringW(L"overlay", key, std::to_wstring(value).c_str(), path.c_str());
        };
        write(L"position", position);
        write(L"opacity", opacity);
        write(L"seconds", seconds);
        write(L"permanent", permanent);
    }

    void draw() {
        ImGui::SetCursorPos({20, 118});
        ImGui::BeginGroup();
        bool dirty = ImGui::Checkbox("Показывать постоянно", &permanent);
        ImGui::SetNextItemWidth(200);
        dirty |= ImGui::Combo("Положение", &position,
            "Слева внизу\0По центру внизу\0Справа внизу\0Слева вверху\0По центру вверху\0Справа вверху\0");
        ImGui::SetNextItemWidth(200);
        dirty |= ImGui::SliderInt("Непрозрачность", &opacity, 20, 100, "%d%%");
        ImGui::BeginDisabled(permanent);
        ImGui::SetNextItemWidth(200);
        dirty |= ImGui::SliderInt("Длительность", &seconds, 1, 30, "%d с");
        ImGui::EndDisabled();
        if (dirty) save();
        if (ImGui::Button("Закрыть  [Ins]")) PostMessageW(GetActiveWindow(), WM_HOTKEY, 1, 0);
        ImGui::SameLine();
        if (ImGui::Button("Выход")) PostQuitMessage(0);
        ImGui::EndGroup();
    }
};
