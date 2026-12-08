#include <gm-geometry/relationship_change.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>

using Catch::Approx;

TEST_CASE("relationship change attributes a broken pair in the full distance matrix") {
    Eigen::MatrixXd prior(4, 3);
    prior << -1.0, -1.0, -1.0,
              1.0,  1.0, -1.0,
             -1.0, -1.0,  1.0,
              1.0,  1.0,  1.0;
    Eigen::MatrixXd current = prior;
    current.col(1) *= -1.0;

    const auto result = gm::geometry::relationship_change(prior, current);
    REQUIRE(result);
    CHECK(result->distance_rms_change == Approx(2.0 / std::sqrt(3.0)));
    CHECK(result->mean_distance_change == Approx(2.0 / 3.0));
    CHECK(result->largest_i == 0);
    CHECK(result->largest_j == 1);
    CHECK(result->largest_pair_change == Approx(2.0));

    const auto reversed = gm::geometry::relationship_change(current, prior);
    REQUIRE(reversed);
    CHECK(reversed->largest_pair_change == Approx(-2.0));
    CHECK(reversed->distance_rms_change == Approx(result->distance_rms_change));
}

TEST_CASE("relationship change ignores scale and rejects missing or degenerate returns") {
    Eigen::MatrixXd prior(4, 2);
    prior << -1.0, -1.0,
              1.0, -1.0,
             -1.0,  1.0,
              1.0,  1.0;
    Eigen::MatrixXd current = prior;
    current.col(0) *= 3.0;
    current.col(1) *= 0.25;
    const auto result = gm::geometry::relationship_change(prior, current);
    REQUIRE(result);
    CHECK(result->distance_rms_change == Approx(0.0).margin(1e-12));
    CHECK_FALSE(gm::geometry::relationship_change(prior, current.topRows(3)));

    current.col(1).setZero();
    CHECK_FALSE(gm::geometry::relationship_change(prior, current));
    current(0, 0) = std::numeric_limits<double>::quiet_NaN();
    CHECK_FALSE(gm::geometry::relationship_change(prior, current));
}

TEST_CASE("relationship change rejects nonzero constant returns before demeaning") {
    Eigen::MatrixXd prior(3, 2);
    prior << -0.1, 0.3, 0.0, -0.1, 0.1, 0.0;
    Eigen::MatrixXd current = prior;
    current.col(1).setConstant(0.1);
    CHECK_FALSE(gm::geometry::relationship_change(prior, current));
}
