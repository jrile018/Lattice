#include <gm-core/date.hpp>
#include <gm-geometry/relationship_change.hpp>
#include <gm-io/csv.hpp>

#include <CLI/CLI.hpp>

#include <charconv>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <set>

namespace {

gm::VoidResult write_regimes(const gm::io::CsvTable& table, const std::size_t window) {
    auto invalid = [](std::string message, std::string context = {}) {
        return tl::unexpected(gm::Error::make(gm::ErrorCode::kValidationFailure, std::move(message), std::move(context)));
    };
    if (table.header.size() < 3 || table.header.front() != "date") {
        return invalid("expected a date column followed by at least two assets");
    }
    std::set<std::string> symbols;
    for (std::size_t i = 1; i < table.header.size(); ++i) {
        const auto& symbol = table.header[i];
        if (symbol.empty() || symbol.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") !=
                                  std::string::npos || !symbols.insert(symbol).second) {
            return invalid("invalid or duplicate asset column", symbol);
        }
    }
    if (table.rows.empty() || window > (table.rows.size() - 1) / 2) {
        return invalid("panel must have at least 2 * window + 1 price rows");
    }
    const auto assets = static_cast<Eigen::Index>(table.header.size() - 1);
    const auto width = static_cast<Eigen::Index>(window);
    Eigen::MatrixXd log_prices(static_cast<Eigen::Index>(table.rows.size()), assets);
    std::optional<gm::Date> previous_date;
    for (std::size_t i = 0; i < table.rows.size(); ++i) {
        const auto& row = table.rows[i];
        const auto date = gm::Date::parse_iso(row.front());
        if (!date || (previous_date && *date <= *previous_date)) {
            return invalid("dates must be valid ISO dates in strictly increasing order", row.front());
        }
        previous_date = date;
        for (Eigen::Index j = 0; j < assets; ++j) {
            const auto column = static_cast<std::size_t>(j) + 1;
            const auto& field = row[column];
            double price = 0.0;
            const auto end = field.data() + field.size();
            const auto parsed = std::from_chars(field.data(), end, price);
            if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(price) || price <= 0.0) {
                return invalid("expected finite positive prices in a synchronized panel",
                               row.front() + " " + table.header[column]);
            }
            log_prices(static_cast<Eigen::Index>(i), j) = std::log(price);
        }
    }

    const Eigen::Index returns_count = log_prices.rows() - 1;
    const Eigen::MatrixXd returns = log_prices.bottomRows(returns_count) - log_prices.topRows(returns_count);
    // Buffer results until all windows pass validation so a failed run cannot emit a partial panel.
    std::vector<gm::geometry::RelationshipChange> results;
    for (Eigen::Index end = 2 * width; end <= returns_count; ++end) {
        const auto drift = gm::geometry::relationship_change(returns.middleRows(end - 2 * width, width),
                                                             returns.middleRows(end - width, width));
        if (!drift) {
            return invalid(drift.error().to_string(), table.rows[static_cast<std::size_t>(end)].front());
        }
        results.push_back(*drift);
    }

    std::cout.imbue(std::locale::classic());
    std::cout << std::setprecision(std::numeric_limits<double>::max_digits10);
    std::cout << "date,window_rows,mean_distance,mean_distance_change,distance_rms_change,largest_pair,largest_pair_change\n";
    for (std::size_t i = 0; i < results.size(); ++i) {
        const auto& drift = results[i];
        std::cout << table.rows[2 * window + i].front() << ',' << window << ',' << drift.mean_distance << ','
                  << drift.mean_distance_change << ',' << drift.distance_rms_change << ','
                  << table.header[static_cast<std::size_t>(drift.largest_i) + 1] << '|'
                  << table.header[static_cast<std::size_t>(drift.largest_j) + 1] << ',' << drift.largest_pair_change << '\n';
    }
    if (!std::cout) return tl::unexpected(gm::Error::make(gm::ErrorCode::kIoFailure, "failed writing regime CSV"));
    return {};
}

} // namespace

int main(int argc, char** argv) {
    CLI::App app{"Measure changes in FX relationships across adjacent observed return windows"};
    std::string input;
    std::size_t window = 40;
    app.add_option("panel", input, "Sorted CSV with date followed by synchronized prices")->required();
    app.add_option("--window", window, "Returns in each of the two adjacent windows")->check(CLI::Number);
    CLI11_PARSE(app, argc, argv);
    if (window < 2) {
        std::cerr << "window must be at least 2\n";
        return 1;
    }
    const auto table = gm::io::read_csv_file(input);
    if (!table) {
        std::cerr << table.error().to_string() << '\n';
        return 1;
    }
    const auto result = write_regimes(*table, window);
    if (!result) {
        std::cerr << result.error().to_string() << '\n';
        return 1;
    }
    return 0;
}
