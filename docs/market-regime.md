# Market relationship change

`gm-market-regime` measures the change between two adjacent, equal-length windows of pairwise relationships. It uses each series' changes to calculate correlations and Mantegna distances. The execution clock, settlement rule, probability anchor, currency orientation and spread construction belong in the study's input specification.

## Choose the observation

Give each column a stable research identity. A new token for a recurring prediction-market contract belongs to its existing family only when the horizon, payoff, source and decision clock are comparable. Keep the exact native market or release identifier in the source receipts. Keep the sign consistent across columns. Differences of probability residuals can describe how exchange forecasts moved relative to a point-in-time anchor. Absolute stock prices, dated event outcomes and probabilities have different meanings and require separate preparation.

| Mode | Panel levels | Change calculated by Lattice |
| --- | --- | --- |
| `price` | Positive FX fixes, spot or contemporaneously aligned futures price series | Log difference |
| `signed` | Signed price spreads, equivalent-contract discrepancies, or observed probability minus a frozen fair-probability anchor | Ordinary difference |

For dated events, form a stable panel on a shared decision grid or use separate event-relative studies with a comparable fixed lead time. Missing receipt evidence, an undefined feature, or an incomplete roster can stop the panel. Keep that failure and the useful data on the original research record. Study fills, costs and dated labels separately from geometry.

## Require known timing for receipt-based panels

Freeze these inputs before evaluation.

- The specification is a JSON object with `values` (`price` or `signed`), a `calendar` and `decision_rule` description, and an ordered `series` array. Each series has `id`, `source`, `feature` and a nonnegative `max_age_ms`. Document source versions, units, sign, settlement and any anchor or roll in the descriptions or the study record.
- The roster CSV contains `decision_ms` for each required decision. List UTC epoch milliseconds in strictly increasing order.
- The receipt CSV columns are `decision_ms,series_id,source_ms,received_ms,source_ref,value`. Supply one selected row per decision and series. For a derived value, the receiver time is the latest receipt among its inputs and the source clock is the oldest relevant observation used to check freshness. `source_ref` identifies the exact source receipt or a provenance record linking its market, snapshot and any anchor inputs. Keep the original selected receipts with the study so the manifest's hash can be checked.

```sh
python tools/assemble_market_panel.py spec.json roster.csv receipts.csv runs/market-panel
cmake --build --preset linux-gcc-release --target gm-market-regime
build/linux-gcc-release/bin/gm-market-regime runs/market-panel/panel.csv --values signed --window 40 > market-regime.csv
```

The assembler rejects stale, late, duplicate, unexpected and missing observations. It creates a new directory containing the completed panel and a manifest that pins the input and output hashes. Select the CLI mode from the manifest. Archive-only research can feed a separately audited CSV with `date` followed by the series columns. A date-only panel supports reference-rate or descriptive work. Keep its clock limitations with the result.

## Interpret one row

A row requires `2 × window + 1` levels and is keyed to the last level used. `distance_rms_change` measures the size of relationship change across all pairs. `mean_distance_change` distinguishes broad convergence from broad divergence. `largest_pair` and `largest_pair_change` identify the pair with the largest absolute contribution and its direction. Earlier rows use only earlier panel observations. Consecutive assessments share data, so use block evidence to evaluate any trading use. See the [forex example](fx-regime.md) for a concrete input and interpretation.
