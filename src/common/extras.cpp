#include "common/extras.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <string>

#include "app/app.h"
#include "app/panel.h"

namespace extras {

uint32_t fov = kFov;
uint32_t shadow_resolution = 0;
uint32_t shadow_distance = 1;
uint32_t shadow_filter = 0;
uint32_t ambient_occlusion = 0;
uint32_t shader_model = 1;

namespace {

constexpr uint32_t kResolutions[] = {0, 512, 1024, 2048, 4096};
constexpr uint32_t kDistances[] = {1, 2, 4, 8};

template <size_t N>
int IndexOf(const uint32_t (&values)[N], uint32_t value) {  // the largest that is not above it
    int i = int(N) - 1;
    while (i > 0 && values[i] > value) --i;
    return i;
}

template <size_t N>
void ListRow(const char* label, uint32_t& value, const uint32_t (&values)[N], const std::string& text) {
    const int step = app::panel::OptionRow(label, text.c_str());
    if (!step) return;
    value = values[app::panel::Wrap(IndexOf(values, value), step, int(N))];
    app::Save();
}

void FovRow() {
    const std::string text = std::to_string(Fov()) + (Fov() == kFov ? " (DEFAULT)" : "");
    if (const int step = app::panel::OptionRow("FIELD OF VIEW", text.c_str())) {
        fov = uint32_t(app::panel::StepRange(int(Fov()), int(kMinFov), int(kMaxFov), 5, step));
        app::Save();
    }
}

void GraphicsRows() {
    const uint32_t size = ShadowResolution();
    ListRow("SHADOW RESOLUTION", shadow_resolution, kResolutions,
            !size ? "AUTOMATIC" : std::to_string(2 * size) + " X " + std::to_string(size) + (size == 512 ? " (CONSOLE)" : ""));
    ListRow("SHADOW DISTANCE", shadow_distance, kDistances, std::to_string(ShadowDistance()) + "X");
    ListRow("SHADOW FILTER", shadow_filter, {0u, 1u}, shadow_filter ? "SOFT" : "CONSOLE");
    ListRow("AMBIENT OCCLUSION", ambient_occlusion, {0u, 1u, 2u},
            ambient_occlusion >= 2 ? "GTAO" : ambient_occlusion ? "SSAO" : "OFF");
    ListRow("SHADER MODEL", shader_model, {1u, 3u}, shader_model >= 3 ? "3.0" : "1.1");
}

}  // namespace

uint32_t Fov() { return std::clamp(fov, kMinFov, kMaxFov); }
uint32_t ShadowResolution() { return kResolutions[IndexOf(kResolutions, shadow_resolution)]; }
uint32_t ShadowDistance() { return kDistances[IndexOf(kDistances, shadow_distance)]; }

float FovScale() {
    constexpr float kHalf = 3.14159265f / 360.0f;
    return std::tan(float(Fov()) * kHalf) / std::tan(float(kFov) * kHalf);
}

void AddRows() {
    app::panel::AddRows({"RESOLUTION", FovRow, [] { fov = kFov; }});
    app::panel::AddRows({"ANISOTROPIC FILTERING", GraphicsRows, [] {
                             shadow_resolution = shadow_filter = ambient_occlusion = 0;
                             shadow_distance = shader_model = 1;
                         }});
}

}  // namespace extras
