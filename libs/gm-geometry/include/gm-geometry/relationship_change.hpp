#pragma once

#include <gm-core/error.hpp>

#include <Eigen/Dense>

namespace gm::geometry {

struct RelationshipChange {
    double mean_distance;
    double mean_distance_change;
    double distance_rms_change;
    Eigen::Index largest_i;
    Eigen::Index largest_j;
    double largest_pair_change;
};

/// Compare whole Mantegna distance matrices for two equal-sized, synchronized
/// return windows. Column identity and ordering must match between windows.
[[nodiscard]] Result<RelationshipChange> relationship_change(const Eigen::MatrixXd& prior,
                                                            const Eigen::MatrixXd& current);

} // namespace gm::geometry
