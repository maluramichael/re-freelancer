#ifdef _WIN32
#include "video/movie.h"

#include <windows.h>

#include <mmsystem.h>
#include <wmsdk.h>

#include <algorithm>
#include <cstring>

namespace fl {
namespace {

using CreateReader = HRESULT(STDMETHODCALLTYPE*)(IUnknown*, DWORD, IWMSyncReader**);

template <class T>
void release(T*& object) {
    if (object) object->Release();
    object = nullptr;
}

std::wstring widen(const std::string& text) {
    std::wstring wide(text.size() + 1, L'\0');
    MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, &wide[0], static_cast<int>(wide.size()));
    return wide;
}

// The media type of one output, in a buffer that holds what it points to.
bool media_type(IWMOutputMediaProps* props, std::vector<std::uint8_t>& buffer) {
    DWORD size = 0;
    if (FAILED(props->GetMediaType(nullptr, &size)) || size < sizeof(WM_MEDIA_TYPE)) return false;
    buffer.resize(size);
    return SUCCEEDED(props->GetMediaType(reinterpret_cast<WM_MEDIA_TYPE*>(buffer.data()), &size));
}

// Asks for pictures with 32 bit per pixel.
bool choose_rgb32(IWMSyncReader* reader, DWORD output, int& width, int& height) {
    DWORD formats = 0;
    if (FAILED(reader->GetOutputFormatCount(output, &formats))) return false;
    for (DWORD i = 0; i < formats; ++i) {
        IWMOutputMediaProps* props = nullptr;
        if (FAILED(reader->GetOutputFormat(output, i, &props))) continue;
        std::vector<std::uint8_t> buffer;
        bool chosen = false;
        if (media_type(props, buffer)) {
            const auto* type = reinterpret_cast<const WM_MEDIA_TYPE*>(buffer.data());
            if (IsEqualGUID(type->subtype, WMMEDIASUBTYPE_RGB32) && type->pbFormat) {
                const auto* info = reinterpret_cast<const WMVIDEOINFOHEADER*>(type->pbFormat);
                width = info->bmiHeader.biWidth;
                height = std::abs(info->bmiHeader.biHeight);
                chosen = SUCCEEDED(reader->SetOutputProps(output, props));
            }
        }
        release(props);
        if (chosen) return true;
    }
    return false;
}

bool sound_layout(IWMSyncReader* reader, DWORD output, int& rate, int& channels) {
    IWMOutputMediaProps* props = nullptr;
    if (FAILED(reader->GetOutputProps(output, &props))) return false;
    std::vector<std::uint8_t> buffer;
    bool ok = false;
    if (media_type(props, buffer)) {
        const auto* type = reinterpret_cast<const WM_MEDIA_TYPE*>(buffer.data());
        if (type->pbFormat) {
            const auto* format = reinterpret_cast<const WAVEFORMATEX*>(type->pbFormat);
            ok = format->wBitsPerSample == 16 && format->nChannels >= 1 && format->nChannels <= 2;
            rate = static_cast<int>(format->nSamplesPerSec);
            channels = format->nChannels;
        }
    }
    release(props);
    return ok;
}

}  // namespace

std::unique_ptr<Movie> Movie::open(const std::string& path, std::string& why) {
    std::unique_ptr<Movie> movie(new Movie);
    movie->com_ = SUCCEEDED(CoInitialize(nullptr));
    // Loaded at run time: Windows editions without the Media Player have no wmvcore.dll.
    const HMODULE library = LoadLibraryA("wmvcore.dll");  // stays loaded
    const auto create =
        library ? reinterpret_cast<CreateReader>(GetProcAddress(library, "WMCreateSyncReader")) : nullptr;
    if (!create || FAILED(create(nullptr, 0, &movie->reader_))) {
        why = "the Windows Media Format runtime is missing";
        return nullptr;
    }
    if (FAILED(movie->reader_->Open(widen(path).c_str()))) {
        why = "cannot open " + path;
        return nullptr;
    }
    if (!movie->set_up(why)) return nullptr;
    return movie;
}

bool Movie::set_up(std::string& why) {
    DWORD outputs = 0;
    reader_->GetOutputCount(&outputs);
    for (DWORD i = 0; i < outputs; ++i) {
        IWMOutputMediaProps* props = nullptr;
        if (FAILED(reader_->GetOutputProps(i, &props))) continue;
        GUID major{};
        props->GetType(&major);
        release(props);
        WORD stream = 0;
        reader_->GetStreamNumberForOutput(i, &stream);
        if (IsEqualGUID(major, WMMEDIATYPE_Video) && choose_rgb32(reader_, i, width_, height_)) video_stream_ = stream;
        if (IsEqualGUID(major, WMMEDIATYPE_Audio) && sound_layout(reader_, i, rate_, channels_)) sound_stream_ = stream;
        if (stream != video_stream_ && stream != sound_stream_) continue;
        reader_->SetReadStreamSamples(stream, FALSE);  // decoded, not as stored
    }
    if (!video_stream_ || width_ <= 0 || height_ <= 0) {
        why = "no picture that can be decoded";
        return false;
    }
    return true;
}

Movie::~Movie() {
    if (reader_) reader_->Close();
    release(reader_);
    if (com_) CoUninitialize();
}

// Windows pictures with 32 bit are stored bottom row first and have no alpha.
void Movie::take_picture(const std::uint8_t* data, size_t size, Image& picture) {
    const auto width = static_cast<size_t>(width_), height = static_cast<size_t>(height_);
    if (size < width * height * 4) return;
    picture.width = width_;
    picture.height = height_;
    picture.pixels.resize(width * height);
    for (size_t y = 0; y < height; ++y) {
        std::uint32_t* row = picture.pixels.data() + y * width;
        std::memcpy(row, data + (height - 1 - y) * width * 4, width * 4);
        for (size_t x = 0; x < width; ++x) row[x] |= 0xFF000000u;
    }
    ++picture.revision;
    ++frames_;
}

bool Movie::advance(double seconds, Image& picture, std::vector<std::int16_t>& sound) {
    while (!over_ && time_ <= seconds) {
        INSSBuffer* buffer = nullptr;
        QWORD time = 0, duration = 0;
        DWORD flags = 0, output = 0;
        WORD stream = 0;
        if (FAILED(reader_->GetNextSample(0, &buffer, &time, &duration, &flags, &output, &stream))) {
            over_ = true;  // NS_E_NO_MORE_SAMPLES, or a damaged file: the film ends here either way
            break;
        }
        BYTE* data = nullptr;
        DWORD size = 0;
        if (SUCCEEDED(buffer->GetBufferAndLength(&data, &size))) {
            if (stream == video_stream_) take_picture(data, size, picture);
            if (stream == sound_stream_) {
                const size_t old = sound.size();
                sound.resize(old + size / 2);
                std::memcpy(sound.data() + old, data, (size / 2) * 2);
            }
        }
        release(buffer);
        time_ = std::max(time_, static_cast<double>(time) / 1e7);
    }
    return !over_;
}

}  // namespace fl
#endif
