#include "qre/math/normal.hpp"

#include <cmath>

namespace qre::math {

Real standard_normal_pdf(Real x)
{
    static constexpr Real inv_sqrt_2pi = 0.3989422804014327;
    return inv_sqrt_2pi * std::exp(-0.5 * x * x);
}

Real standard_normal_cdf(Real x)
{
    return 0.5 * std::erfc(-x / std::sqrt(2.0));
}

} // namespace qre::math

