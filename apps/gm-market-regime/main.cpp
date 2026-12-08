#include <gm-core/date.hpp>
#include <gm-geometry/relationship_change.hpp>
#include <gm-io/csv.hpp>

#include <CLI/CLI.hpp>

#include <charconv>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <set>

namespace {

[[nodiscard]] std::optional<std::int64_t> observation_key(const std::string& text, const bool intraday) {
    if (!intraday) {
        const auto date = gm::Date::parse_iso(text);
        if (!date) return std::nullopt;
        return static_cast<std::int64_t>(date->sys_days().time_since_epoch().count());
    }
    std::int64_t ms = 0;
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, ms);
    if (parsed.ec != std::errc{} || parsed.ptr != end || ms < 0) return std::nullopt;
    return ms;
}

gm::VoidResult write_regimes(const gm::io::CsvTable& table, const std::size_t window, const bool log_changes) {
    auto invalid = [](std::string message, std::string context = {}) {
        return tl::unexpected(gm::Error::make(gm::ErrorCode::kValidationFailure, std::move(message), std::move(context)));
    };
    if (table.header.size() < 3 || (table.header.front() != "date" && table.header.front() != "decision_ms")) {
        return invalid("expected date or decision_ms followed by at least two series");
    }
    const bool intraday = table.header.front() == "decision_ms";
    std::set<std::string> symbols;
    for (std::size_t i = 1; i < table.header.size(); ++i) {
        const auto& symbol = table.header[i];
        if (symbol.empty() || symbol.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") !=
                                  std::string::npos || !symbols.insert(symbol).second) {
            return invalid("invalid or duplicate asset column", symbol);
        }
    }
    if (table.rows.empty() || window > (table.rows.size() - 1) / 2) {
        return invalid("panel must have at least 2 * window + 1 observed rows");
    }
    const auto assets = static_cast<Eigen::Index>(table.header.size() - 1);
    const auto width = static_cast<Eigen::Index>(window);
    Eigen::MatrixXd levels(static_cast<Eigen::Index>(table.rows.size()), assets);
    std::optional<std::int64_t> previous_key;
    for (std::size_t i = 0; i < table.rows.size(); ++i) {
        const auto& row = table.rows[i];
        const auto key = observation_key(row.front(), intraday);
        if (!key || (previous_key && *key <= *previous_key)) {
            return invalid("observation keys must be valid and in strictly increasing order", row.front());
        }
        previous_key = key;
        for (Eigen::Index j = 0; j < assets; ++j) {
            const auto column = static_cast<std::size_t>(j) + 1;
            const auto& field = row[column];
            double value = 0.0;
            const auto end = field.data() + field.size();
            const auto parsed = std::from_chars(field.data(), end, value);
            if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(value) ||
                (log_changes && value <= 0.0)) {
                return invalid(log_changes ? "expected finite positive prices" : "expected finite signed levels",
                               row.front() + " " + table.header[column]);
            }
            levels(static_cast<Eigen::Index>(i), j) = log_changes ? std::log(value) : value;
        }
    }

    const Eigen::Index returns_count = levels.rows() - 1;
    const Eigen::MatrixXd returns = levels.bottomRows(returns_count) - levels.topRows(returns_count);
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
    std::cout << table.header.front()
              << ",window_rows,mean_distance,mean_distance_change,distance_rms_change,largest_pair,largest_pair_change\n";
    for (std::size_t i = 0; i < results.size(); ++i) {
        const auto& drift = results[i];
        std::cout << table.rows[2 * window + i].front() << ',' << window << ',' << drift.mean_distance << ','
                  << drift.mean_distance_change << ',' << drift.distance_rms_change << ','
                  << table.header[static_cast<std::size_t>(drift.largest_i) + 1] << '|'
                  << table.header[static_cast<std::size_t>(drift.largest_j) + 1] << ',' << drift.largest_pair_change << '\n';
    }
    std::cout.flush();
    if (!std::cout) return tl::unexpected(gm::Error::make(gm::ErrorCode::kIoFailure, "failed writing regime CSV"));
    return {};
}

} // namespace

int main(int argc, char** argv) {
    CLI::App app{"Measure changes in market relationships across adjacent observation windows"};
    std::string input;
    std::string values = "price";
    std::size_t window = 40;
    app.add_option("panel", input, "Sorted CSV with date or UTC decision_ms followed by synchronized series")->required();
    app.add_option("--window", window, "Changes in each of the two adjacent windows")->check(CLI::Number);
    app.add_option("--values", values, "price for log changes or signed for ordinary differences")
        ->check(CLI::IsMember({"price", "signed"}));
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
    const auto result = write_regimes(*table, window, values == "price");
    if (!result) {
        std::cerr << result.error().to_string() << '\n';
        return 1;
    }
    return 0;
}
