## Requirements

- macOS with Apple clang (Xcode command line tools)
- OpenMP: `brew install libomp` (the Makefile expects `/opt/homebrew/opt/libomp`)
- Notebooks: Python 3 with `numpy`, `pandas`, `matplotlib`, `jupyter`
- Disk: ~1 GB per abstraction, ~100 MB per training run
- Clustering takes hours
- Linux is untested

## Usage

Run everything from the repo root.

```
make    # builds build/clustering, build/train, build/arena
```

Card abstraction:

```
build/clustering data/abstractions/<name> configs/clustering.toml   # new
build/clustering data/abstractions/<name>                           # resume
```

Training (set `abstraction` in the config to the abstraction folder):

```
build/train data/runs/<name> configs/train.toml   # new
build/train data/runs/<name>                      # resume
```

`precision = "fp64" | "fp32"` in `configs/train.toml` sets the storage type of the regret and strategy sums.

Playing:

```
build/arena data/runs/<name>                  # you vs the bot
build/arena data/runs/<a> data/runs/<b>       # bot vs bot
```

Keys: `f` fold, `k` check, `c` call, `r <amt>` raise to `<amt>`, `q` quit.

Notebooks: `analysis/clustering.ipynb` (set `ABSTRACTION`) and `analysis/trained_preflops.ipynb` (set `RUN`).
