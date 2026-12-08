#pragma once
#include "gpu.hpp"
#include "inspection.hpp"
#include <optional>
#include <string_view>

namespace al {
enum class Action { Pause, Step, Reset, Membranes, Pursuit, Symbiosis, Protocells, Filaments, Ecosystem, Tissue, Structure, Neural, Budding, Microscope, Particles, Density, Regulation, Energy, Nutrients, Roles, Plants, Chasing, Info, Inspection, Feeding, Theme, Slower, Faster, Capture };
struct UiState {
    Parameters parameters;
    Preset preset{};
    std::uint32_t count{}, seed{};
    std::uint64_t tick{};
    bool paused{};
    float speed = 1, fps = 0, zoom = 1;
    int mode{};
    std::optional<InspectionResult> inspection{};
    Camera camera{};
    bool darkMode=true;
    bool infoOpen=false;
    EcologyStats ecology{};
    unsigned capacity=0;
    bool inspectionEnabled=true;
    bool plantsVisible=true;
};
class Overlay {
public:
    void build(int width, int height, const UiState& state, float mouseX, float mouseY);
    std::optional<Action> hit(float x, float y) const;
    const std::vector<UiVertex>& vertices() const { return vertices_; }
    static Rect canvas(int width, int height);
    bool needsLayout(int width,int height) const { return width!=width_ || height!=height_; }
private:
    struct Color { float r,g,b,a = 1; };
    struct Button { Rect rect; Action action; };
    std::vector<UiVertex> vertices_;
    std::vector<Button> buttons_;
    int width_{}, height_{};
    float mouseX_{}, mouseY_{};
    void rect(Rect rect, Color color);
    void quad(Rect rect, Color color, float u0,float v0,float u1,float v1);
    void text(float x, float y, std::string_view text, Color color, float scale = 1.5f);
    void button(Rect bounds, std::string_view label, Action action, bool active = false, float scale = 1.5f);
    void checkbox(Rect bounds,std::string_view label,Action action,bool checked);
    float wrappedText(float x, float y, float width, std::string_view label, Color color, float scale);
    void information(const UiState& state);
};
} // namespace al
