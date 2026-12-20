# pkrbots

External-sampling Monte Carlo CFR for heads-up no-limit hold'em.

The pipeline has two stages:

1. **Card abstraction:** hands are clustered into buckets per street with the potential-aware
   scheme from [this paper](https://www.cs.cmu.edu/~sandholm/potential-aware_imperfect-recall.aaai14.pdf):
   river by equity, turn by distribution over river buckets, flop by EMD over turn buckets.
   Hands are first reduced to isomorphism classes with
   [kdub0's hand-isomorphism](https://github.com/kdub0/hand-isomorphism)
   ([paper](https://www.cs.cmu.edu/~kwaugh/publications/isomorphism13.pdf)), vendored in `external/`.
2. **Training:** ES-CFR with periodic discounting, parallelized with OpenMP, over a betting tree
   built from configurable pot-fraction bet sizes.

`analysis/` has notebooks for visualizing the clusters and the trained preflop ranges.

## Usage

Build with `make` (produces `build/abstraction`, `build/train` and `build/arena`), then run from the repo root:

```
# 1. build a card abstraction (a directory of bucket assignments)
build/abstraction data/abstractions/<name> configs/abstraction.toml
build/abstraction data/abstractions/<name>      # resume: finished stages are skipped

# 2. train: point `abstraction` in the config at that directory
build/train data/runs/<name> configs/train.toml   # new run
build/train data/runs/<name>                      # continue it

# 3. play
build/arena data/runs/<name>                          # you vs the bot
build/arena data/runs/<name> data/runs/<other>        # bot vs bot
```

Each output directory carries a copy of the config it was built with (`config.toml`), so a
run dir is self-describing: resuming rebuilds the exact game tree its checkpoint belongs to,
and refuses to load if they don't match.

Code layout (each folder depends only on the ones above it; headers sit next to their .cpp):

```
common/       evaluator, hand indexer, matrix file format, output-dir layout (layout.h),
              config (the only code that reads TOML)
games/        game rules: hold'em (holdem.h: Deal = the cards, Betting = the public betting)
              and Kuhn poker (kuhn.h, a tiny game CFR can also solve)
abstraction/  AbstractGame = betting tree (action_tree: allowed bet sizes) + card buckets + infoset indexing,
              the card clustering pipeline (stage list in main.cpp) -> build/abstraction
solver/       ES-CFR (a template over any game), checkpoints, build/train;
              policy.h is the trained strategy (also used by arena)
arena/        Player interface + match loop, PolicyBot, HumanPlayer -> build/arena
```
