#pragma once

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Storage.Streams.h>
#include <chrono>
#include <vector>

using namespace winrt;
using namespace Windows::Media::Control;
using namespace Windows::Graphics::Imaging;
using namespace std::chrono_literals;

struct Music {
    GlobalSystemMediaTransportControlsSessionManager manager{nullptr};
    std::string title;
    std::string artist;
    std::vector<uint8_t> pixels;
    float progress = 0;
    double changed = -100;
    double next = 0;

    void cover(Windows::Storage::Streams::IRandomAccessStreamReference ref) {
        pixels.clear();
        if (!ref) return;

        auto stream = ref.OpenReadAsync().get();
        auto decoder = BitmapDecoder::CreateAsync(stream).get();
        BitmapTransform transform;
        transform.ScaledWidth(128);
        transform.ScaledHeight(128);
        auto data = decoder.GetPixelDataAsync(
            BitmapPixelFormat::Rgba8, BitmapAlphaMode::Straight, transform,
            ExifOrientationMode::IgnoreExifOrientation, ColorManagementMode::DoNotColorManage
        ).get().DetachPixelData();
        pixels.assign(data.begin(), data.end());
    }

    GlobalSystemMediaTransportControlsSession active{nullptr};
    Windows::Foundation::IAsyncOperation<bool> command{nullptr};

    void skip(bool forward) {
        try {
            if (!active || (command && command.Status() == Windows::Foundation::AsyncStatus::Started)) return;
            command = forward ? active.TrySkipNextAsync() : active.TrySkipPreviousAsync();
            next = 0;
        } catch (hresult_error const&) {
            active = nullptr;
        }
    }

    void update(double now) {
        if (now < next) return;
        next = now + 0.65;

        try {
            if (!manager) manager = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
            for (auto session : manager.GetSessions()) {
                if (session.SourceAppUserModelId() != L"ru.yandex.desktop.music") continue;

                auto meta = session.TryGetMediaPropertiesAsync().get();
                auto name = to_string(meta.Title());
                auto author = to_string(meta.Artist());
                if (name.empty()) continue;

                active = session;
                auto time = session.GetTimelineProperties();
                auto duration = (time.EndTime() - time.StartTime()).count();
                auto elapsed = time.Position() - time.StartTime();
                if (session.GetPlaybackInfo().PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing)
                    elapsed += winrt::clock::now() - time.LastUpdatedTime();

                progress = duration > 0 ? std::clamp(float(elapsed.count()) / duration, 0.f, 1.f) : 0;
                if (title != name || artist != author) {
                    title = name;
                    artist = author;
                    changed = now;
                    cover(meta.Thumbnail());
                }
                return;
            }
            active = nullptr;
            title.clear();
            artist.clear();
            pixels.clear();
            progress = 0;
        } catch (hresult_error const&) {
            active = nullptr;
            manager = nullptr;
        }
    }
};

