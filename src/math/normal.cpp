#include "qre/math/normal.hpp"

#include <cmath>
#include <numbers>

namespace qre::math {

Real standard_normal_pdf(Real x)
{
    static constexpr Real inv_sqrt_2pi = 1.0 / std::sqrt(2.0 * std::numbers::pi);
    return inv_sqrt_2pi * std::exp(-0.5 * x * x);
}

Real standard_normal_cdf(Real x)
{
    return 0.5 * std::erfc(-x / std::sqrt(2.0));
}

} // namespace qre::math

