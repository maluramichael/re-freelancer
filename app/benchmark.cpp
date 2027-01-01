#include "benchmark.h"

#include <stdexcept>

#ifdef _WIN32
#include <iomanip>
#include <locale>
#include <sstream>
#include <vector>

#include "benchmark_scene.h"
#include "core/files.h"
#include "core/load_trace.h"
#include "game/front_end.h"
#include "platform/text.h"
#include "platform/window.h"
#include "render/d3d9_renderer.h"
#endif

namespace fl {
#ifdef _WIN32
namespace {

struct FrameSample {
    double frame_ms = 0;
    double simulation_ms = 0;
    double build_ms = 0;
    D3d9Timings graphics;
};

std::vector<FrameSample> record(const Install& install, BenchmarkScene scene, int width, int height) {
    constexpr bool kCreateHidden = true;
    Window window("re-freelancer benchmark", width, height, kCreateHidden);
    const UINT show = SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW;
    if (!SetWindowPos(window.handle(), nullptr, 0, 0, 0, 0, show))
        throw std::runtime_error("benchmark: cannot show the Direct3D window");
    std::string why;
    const auto renderer = D3d9Renderer::create(window.handle(), why);
    if (!renderer) throw std::runtime_error("benchmark: " + why);

    IniFile ini;
    ini.write("audio", "sound", "0");
    ini.write("audio", "music", "0");
    Mixer mixer;
    FrontEnd front(install, ini, mixer, [](const std::string& text, int text_height) {
        return render_text(text, text_height, "Agency FB");
    });
    front.allow_menu(false);
    {
        const LoadTimer loading("setup", "scene");
        prepare_benchmark(front, scene);
    }

    int generation = front.generation();
    const int count = benchmark_frames(scene);
    std::vector<FrameSample> samples;
    samples.reserve(static_cast<size_t>(count));
    // Draw the starting state to warm the renderer without consuming the scripted opening.
    for (int frame = -kBenchmarkWarmup; frame < count; ++frame) {
        if (!window.pump() || IsIconic(window.handle())) throw std::runtime_error("benchmark: window interrupted");
        window.take_events();
        FrameSample sample;
        const auto start = BenchmarkClock::now();
        if (frame >= 0) front.voyage()->advance(benchmark_step(scene));
        const auto simulated = BenchmarkClock::now();
        {
            Scene picture = front.frame(0, width, height);
            if (front.generation() != generation) renderer->forget_textures();
            generation = front.generation();
            sample.build_ms = elapsed_ms(simulated, BenchmarkClock::now());
            if (!renderer->draw_timed(picture, width, height, sample.graphics))
                throw std::runtime_error("benchmark: Direct3D frame failed");
        }
        sample.frame_ms = elapsed_ms(start, BenchmarkClock::now());
        sample.simulation_ms = elapsed_ms(start, simulated);
        if (frame >= 0) samples.push_back(sample);
    }
    check_benchmark(front, scene);
    return samples;
}

std::string field(std::string value) {
    for (size_t i = 0; (i = value.find('"', i)) != std::string::npos; i += 2) value.insert(i, 1, '"');
    return '"' + value + '"';
}

}  // namespace

int benchmark(const std::string& game, const std::string& selection) {
    const size_t split = selection.find('@');
    if (split == std::string::npos) throw std::runtime_error("benchmark: use scene@800x600 or scene@1024x768");
    const BenchmarkScene scene = benchmark_scene(selection.substr(0, split));
    const std::string resolution = selection.substr(split + 1);
    if (resolution != "800x600" && resolution != "1024x768")
        throw std::runtime_error("benchmark: use 800x600 or 1024x768");
    const bool is_800x600 = resolution == "800x600";
    LoadTrace trace;
    const auto samples = record(open_install(game), scene, is_800x600 ? 800 : 1024, is_800x600 ? 600 : 768);

    std::ostringstream csv;
    csv.imbue(std::locale::classic());
    csv << std::fixed << std::setprecision(6);
    csv << "kind,name,frame,total_ms,simulation_ms,build_ms,submit_ms,present_ms\n";
    for (size_t i = 0; i < samples.size(); ++i) {
        const FrameSample& row = samples[i];
        csv << "frame," << field(selection) << ',' << i << ',' << row.frame_ms << ',' << row.simulation_ms << ','
            << row.build_ms << ',' << row.graphics.submit_ms << ',' << row.graphics.present_ms << '\n';
    }
    for (const LoadSample& row : trace.finish())
        csv << row.kind << ',' << field(row.name) << ",," << row.ms << ",,,,\n";
    const std::string data = csv.str();
    if (!write_file("benchmark.csv", data.data(), data.size())) throw std::runtime_error("cannot write benchmark.csv");
    return 0;
}
#else
int benchmark(const std::string&, const std::string&) {
    throw std::runtime_error("benchmark requires Windows and Direct3D 9");
}
#endif
}  // namespace fl
