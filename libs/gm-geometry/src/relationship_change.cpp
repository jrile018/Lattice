#include <gm-geometry/relationship_change.hpp>

#include <gm-geometry/correlation.hpp>
#include <gm-geometry/distance.hpp>

#include <cmath>

namespace gm::geometry {

Result<RelationshipChange> relationship_change(const Eigen::MatrixXd& prior, const Eigen::MatrixXd& current) {
    if (prior.rows() < 2 || prior.cols() < 2 || prior.rows() != current.rows() || prior.cols() != current.cols() ||
        !prior.allFinite() || !current.allFinite()) {
        return tl::unexpected(Error::make(ErrorCode::kInvalidArgument,
                                          "expected equal-sized finite return windows with at least two assets"));
    }
    for (Eigen::Index i = 0; i < prior.cols(); ++i) {
        if (prior.col(i).minCoeff() == prior.col(i).maxCoeff() ||
            current.col(i).minCoeff() == current.col(i).maxCoeff()) {
            return tl::unexpected(Error::make(ErrorCode::kInvalidArgument, "constant return column",
                                              "column " + std::to_string(i + 1)));
        }
    }
    const auto prior_correlation = sample_correlation(prior);
    if (!prior_correlation) return tl::unexpected(prior_correlation.error());
    const auto current_correlation = sample_correlation(current);
    if (!current_correlation) return tl::unexpected(current_correlation.error());
    const auto prior_distance = mantegna_distance(*prior_correlation);
    if (!prior_distance) return tl::unexpected(prior_distance.error());
    const auto current_distance = mantegna_distance(*current_correlation);
    if (!current_distance) return tl::unexpected(current_distance.error());
    if (!prior_distance->allFinite() || !current_distance->allFinite()) {
        return tl::unexpected(Error::make(ErrorCode::kNumericFailure, "nonfinite pair distance"));
    }

    RelationshipChange result{0.0, 0.0, 0.0, 0, 1, 0.0};
    double squared_change = 0.0;
    double pairs = 0.0;
    for (Eigen::Index i = 0; i < prior.cols(); ++i) {
        for (Eigen::Index j = i + 1; j < prior.cols(); ++j) {
            const double distance = (*current_distance)(i, j);
            const double change = distance - (*prior_distance)(i, j);
            result.mean_distance += distance;
            result.mean_distance_change += change;
            squared_change += change * change;
            pairs += 1.0;
            if (std::abs(change) > std::abs(result.largest_pair_change)) {
                result.largest_i = i;
                result.largest_j = j;
                result.largest_pair_change = change;
            }
        }
    }
    result.mean_distance /= pairs;
    result.mean_distance_change /= pairs;
    result.distance_rms_change = std::sqrt(squared_change / pairs);
    return result;
}

} // namespace gm::geometry
