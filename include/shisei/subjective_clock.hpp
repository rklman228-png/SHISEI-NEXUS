#pragma once

#include <cstdint>

namespace shisei {

class SubjectiveClock {
public:
    [[nodiscard]] std::uint64_t now_ms() const noexcept { return subjective_ms_; }
    [[nodiscard]] double training_speed() const noexcept { return training_speed_; }

    // Affects how fast an external orchestrator may advance us; neural dynamics still use subjective milliseconds.
    void set_training_speed(double factor) noexcept { training_speed_ = factor > 0.0 ? factor : 1.0; }
    void advance_one_ms() noexcept { ++subjective_ms_; }
    void restore(std::uint64_t ms) noexcept { subjective_ms_ = ms; }

private:
    std::uint64_t subjective_ms_ = 0;
    double training_speed_ = 1.0;
};

} // namespace shisei
