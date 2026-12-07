#pragma once
#include "model.hpp"
#include <optional>
#include <stop_token>

namespace al {
struct BodyStats {
    std::uint32_t id{};
    unsigned patches{}, boundary{};
    float totalEnergy{}, minEnergy=1, maxEnergy{}, activity{}, speed{}, density{}, activator{}, inhibitor{};
    float biomass{};
    float feeding{}, movement{}, feedingVariance{}, movementVariance{}, meanAbsFlux{};
    float radius{}, intake{}, growth{}, food{};
};
struct InspectionResult { Particle particle; BodyStats body; std::uint64_t tick{}; };
class Inspection {
public:
    void update(std::vector<Particle> particles, std::uint64_t tick, float connectionRadius, std::stop_token stop = {},bool structural=false);
    void clear();
    std::optional<InspectionResult> hover(float worldX, float worldY, float radius) const;
    std::uint64_t tick() const { return tick_; }
private:
    std::vector<Particle> particles_;
    std::vector<unsigned> roots_;
    std::vector<BodyStats> bodies_;
    std::vector<int> heads_,next_;
    unsigned nx_{},ny_{};
    std::uint64_t tick_{};
};
} // namespace al
