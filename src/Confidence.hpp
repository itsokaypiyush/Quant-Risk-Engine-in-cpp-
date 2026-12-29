#pragma once

#include <cmath>
#include <stdexcept>

namespace qre::detail {

inline double normalizeConfidence(double confidence) {
    if (confidence > 1.0) {
        if (confidence < 1.5) {
            throw std::invalid_argument("confidence must be between 0 and 1");
        }
        confidence /= 100.0;
    }
    if (!std::isfinite(confidence) || confidence <= 0.0 || confidence >= 1.0) {
        throw std::invalid_argument("confidence must be between 0 and 1");
    }
    return confidence;
}

}  // namespace qre::detail
