# Data behind the Xcrcind preprint

`data/raw/` holds the outputs every table and figure of the preprint is computed from:
NEORV32 v1.13.7.6 simulation logs (GHDL 4.1.0; single-core no-cache and dual-core cached
configurations) and Yosys/nextpnr-ecp5 results (LFE5U-45F, three seeds per variant).

    python3 make_data.py   # data/raw/* -> data/*.csv
    python3 figs.py        # data/*.csv -> figs/*.pdf (needs matplotlib)
