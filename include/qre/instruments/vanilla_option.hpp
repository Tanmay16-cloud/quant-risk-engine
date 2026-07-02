#pragma once

#include "qre/core/types.hpp"

namespace qre {

class VanillaOption {
public:
    VanillaOption(
        OptionType type,
        Real strike,
        Real expiry_years,
        ExerciseType exercise_type = ExerciseType::European);

    [[nodiscard]] OptionType type() const noexcept;
    [[nodiscard]] ExerciseType exercise_type() const noexcept;
    [[nodiscard]] Real strike() const noexcept;
    [[nodiscard]] Real expiry_years() const noexcept;
    [[nodiscard]] Real payoff(Real spot) const;

private:
    OptionType type_;
    ExerciseType exercise_type_;
    Real strike_;
    Real expiry_years_;
};

} // namespace qre
