#pragma once

#include <stdexcept>
#include <string>

namespace qre {

using Real = double;

enum class OptionType {
    Call,
    Put
};

enum class ExerciseType {
    European,
    American
};

enum class BarrierType {
    UpAndOut,
    DownAndOut
};

class DomainError : public std::invalid_argument {
public:
    explicit DomainError(const std::string& message)
        : std::invalid_argument(message)
    {
    }
};

} // namespace qre
