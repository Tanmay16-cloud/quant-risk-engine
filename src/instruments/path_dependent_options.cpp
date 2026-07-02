#include "qre/instruments/path_dependent_options.hpp"

#include <algorithm>

namespace qre {

ArithmeticAsianOption::ArithmeticAsianOption(OptionType type, Real strike, Real expiry_years)
    : type_(type)
    , strike_(strike)
    , expiry_years_(expiry_years)
{
    if (strike <= 0.0) {
        throw DomainError("Asian option strike must be positive");
    }
    if (expiry_years < 0.0) {
        throw DomainError("Asian option expiry must be non-negative");
    }
}

OptionType ArithmeticAsianOption::type() const noexcept
{
    return type_;
}

Real ArithmeticAsianOption::strike() const noexcept
{
    return strike_;
}

Real ArithmeticAsianOption::expiry_years() const noexcept
{
    return expiry_years_;
}

Real ArithmeticAsianOption::payoff(Real average_spot) const
{
    if (average_spot < 0.0) {
        throw DomainError("average spot must be non-negative");
    }

    if (type_ == OptionType::Call) {
        return std::max(average_spot - strike_, 0.0);
    }

    return std::max(strike_ - average_spot, 0.0);
}

BarrierOption::BarrierOption(
    OptionType type,
    Real strike,
    Real expiry_years,
    Real barrier,
    BarrierType barrier_type)
    : type_(type)
    , barrier_type_(barrier_type)
    , strike_(strike)
    , expiry_years_(expiry_years)
    , barrier_(barrier)
{
    if (strike <= 0.0) {
        throw DomainError("barrier option strike must be positive");
    }
    if (expiry_years < 0.0) {
        throw DomainError("barrier option expiry must be non-negative");
    }
    if (barrier <= 0.0) {
        throw DomainError("barrier level must be positive");
    }
}

OptionType BarrierOption::type() const noexcept
{
    return type_;
}

BarrierType BarrierOption::barrier_type() const noexcept
{
    return barrier_type_;
}

Real BarrierOption::strike() const noexcept
{
    return strike_;
}

Real BarrierOption::expiry_years() const noexcept
{
    return expiry_years_;
}

Real BarrierOption::barrier() const noexcept
{
    return barrier_;
}

bool BarrierOption::is_knocked_out(Real spot) const
{
    if (spot < 0.0) {
        throw DomainError("spot must be non-negative");
    }

    if (barrier_type_ == BarrierType::UpAndOut) {
        return spot >= barrier_;
    }

    return spot <= barrier_;
}

Real BarrierOption::payoff(Real terminal_spot, bool knocked_out) const
{
    if (terminal_spot < 0.0) {
        throw DomainError("terminal spot must be non-negative");
    }
    if (knocked_out) {
        return 0.0;
    }

    if (type_ == OptionType::Call) {
        return std::max(terminal_spot - strike_, 0.0);
    }

    return std::max(strike_ - terminal_spot, 0.0);
}

DigitalOption::DigitalOption(
    OptionType type,
    Real strike,
    Real expiry_years,
    Real cash_payout)
    : type_(type)
    , strike_(strike)
    , expiry_years_(expiry_years)
    , cash_payout_(cash_payout)
{
    if (strike <= 0.0) {
        throw DomainError("digital option strike must be positive");
    }
    if (expiry_years < 0.0) {
        throw DomainError("digital option expiry must be non-negative");
    }
    if (cash_payout <= 0.0) {
        throw DomainError("digital option cash payout must be positive");
    }
}

OptionType DigitalOption::type() const noexcept
{
    return type_;
}

Real DigitalOption::strike() const noexcept
{
    return strike_;
}

Real DigitalOption::expiry_years() const noexcept
{
    return expiry_years_;
}

Real DigitalOption::cash_payout() const noexcept
{
    return cash_payout_;
}

Real DigitalOption::payoff(Real terminal_spot) const
{
    if (terminal_spot < 0.0) {
        throw DomainError("terminal spot must be non-negative");
    }

    if (type_ == OptionType::Call) {
        return terminal_spot >= strike_ ? cash_payout_ : 0.0;
    }

    return terminal_spot <= strike_ ? cash_payout_ : 0.0;
}

} // namespace qre
