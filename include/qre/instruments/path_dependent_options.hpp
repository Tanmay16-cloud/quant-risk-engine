#pragma once

#include "qre/core/types.hpp"

namespace qre {

class ArithmeticAsianOption {
public:
    ArithmeticAsianOption(OptionType type, Real strike, Real expiry_years);

    [[nodiscard]] OptionType type() const noexcept;
    [[nodiscard]] Real strike() const noexcept;
    [[nodiscard]] Real expiry_years() const noexcept;
    [[nodiscard]] Real payoff(Real average_spot) const;

private:
    OptionType type_;
    Real strike_;
    Real expiry_years_;
};

class BarrierOption {
public:
    BarrierOption(
        OptionType type,
        Real strike,
        Real expiry_years,
        Real barrier,
        BarrierType barrier_type);

    [[nodiscard]] OptionType type() const noexcept;
    [[nodiscard]] BarrierType barrier_type() const noexcept;
    [[nodiscard]] Real strike() const noexcept;
    [[nodiscard]] Real expiry_years() const noexcept;
    [[nodiscard]] Real barrier() const noexcept;
    [[nodiscard]] bool is_knocked_out(Real spot) const;
    [[nodiscard]] Real payoff(Real terminal_spot, bool knocked_out) const;

private:
    OptionType type_;
    BarrierType barrier_type_;
    Real strike_;
    Real expiry_years_;
    Real barrier_;
};

class DigitalOption {
public:
    DigitalOption(
        OptionType type,
        Real strike,
        Real expiry_years,
        Real cash_payout = 1.0);

    [[nodiscard]] OptionType type() const noexcept;
    [[nodiscard]] Real strike() const noexcept;
    [[nodiscard]] Real expiry_years() const noexcept;
    [[nodiscard]] Real cash_payout() const noexcept;
    [[nodiscard]] Real payoff(Real terminal_spot) const;

private:
    OptionType type_;
    Real strike_;
    Real expiry_years_;
    Real cash_payout_;
};

} // namespace qre
