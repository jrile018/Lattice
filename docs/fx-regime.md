# FX relationship change

Use [`gm-market-regime`](market-regime.md) to see when a fixed set of currency pairs stops moving together in the usual way. It uses Lattice's existing sample correlation and Mantegna distance functions on synchronized log returns. The diagnostic works directly with pair distances, independent of the displayed embedding's orientation or dimension.

## Run

After configuring Lattice with its normal preset, build the command and point it at a synchronized daily panel.

```sh
cmake --build --preset linux-gcc-release --target gm-market-regime
build/linux-gcc-release/bin/gm-market-regime ecb-usd-crosses.csv --values price --window 40 > fx-regime.csv
```

The input has a `date` column followed by one column per consistently oriented pair, for example `date,USDEUR,USDGBP,USDJPY,USDCHF,USDCAD,USDAUD`. Prices must be finite and positive. Dates must be strictly increasing. The research input should be reconciled to the source calendar before export. A window counts source observations, including returns across weekends or holidays. Missing scheduled sessions and substitutions belong in the source audit. Keep the panel, quote directions, market calendar, source version and checksums with the output.

At each report date, the tool compares the most recent `--window` returns with the immediately preceding, nonoverlapping window of the same length. The first report needs `2 × window + 1` prices. Successive report dates share data and cannot be counted as independent trials. A date identifies the final fixing used, and the metric becomes usable when that fixing is observed. [ECB daily publication rules](https://www.ecb.europa.eu/stats/policy_and_exchange_rates/euro_reference_exchange_rates/html/index.en.html)

| Output | Interpretation |
| --- | --- |
| `mean_distance` | Average pairwise distance in the current window. Lower values mean more coherent movement in the chosen quote direction. |
| `mean_distance_change` | Signed change in the average distance. A negative value means broad convergence. |
| `distance_rms_change` | Root mean square of all pairwise distance changes. It measures the size of the shift and avoids cancellation between widening and narrowing pairs. |
| `largest_pair`, `largest_pair_change` | The largest absolute contributor and its signed change. The first pair in column order resolves ties. |

Keep the common currency direction fixed when comparing runs. A common USD numerator creates shared exposure by construction. Use the metric to investigate concentration, attribute changes in a portfolio or segment strategy performance. For a proposed risk filter, freeze the cutoff on earlier data, compare with both the ungated rule and a simple realized-volatility filter, and evaluate paired costs over independent time blocks. An ECB reference rate supplies a research benchmark. Trading results require an eligible quote and execution evidence from the intended venue. [Mantegna on correlation distance](https://arxiv.org/abs/cond-mat/9802256)
