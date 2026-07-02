#include "qre/instruments/vanilla_option.hpp"

#include <algorithm>

namespace qre {

VanillaOption::VanillaOption(
    OptionType type,
    Real strike,
    Real expiry_years,
    ExerciseType exercise_type)
    : type_(type)
    , exercise_type_(exercise_type)
    , strike_(strike)
    , expiry_years_(expiry_years)
{
    if (strike <= 0.0) {
        throw DomainError("option strike must be positive");
    } 
    if (expiry_years < 0.0) {
        throw DomainError("option expiry must be non-negative");
    }
}

OptionType VanillaOption::type() const noexcept
{
    return type_;
}

ExerciseType VanillaOption::exercise_type() const noexcept
{
    return exercise_type_;
}

Real VanillaOption::strike() const noexcept
{
    return strike_;
}

Real VanillaOption::expiry_years() const noexcept
{
    return expiry_years_;
}

Real VanillaOption::payoff(Real spot) const
{
    if (spot < 0.0) {
        throw DomainError("spot must be non-negative");
    }

    if (type_ == OptionType::Call) {
        return std::max(spot - strike_, 0.0);
    }

    return std::max(strike_ - spot, 0.0);
}

} // namespace qre
