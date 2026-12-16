# Exact String Matching on Arabic and English Text

## Overview

This project experimentally compares exact string-matching algorithms on Arabic and English text.

The evaluated algorithms are:

- Knuth–Morris–Pratt (KMP)
- Boyer–Moore–Horspool (BMH)
- Aho–Corasick
- C++ Standard Library `std::search`

Each dataset is evaluated using two text representations:

- UTF-8 bytes
- Unicode code points

## Research Question

Do KMP, Boyer–Moore–Horspool, and Aho–Corasick rank differently on Arabic UTF-8 text than on English text? Does working on bytes versus code points affect their performance?

## Project Structure

```text
src/
tests/
datasets/
results/
scripts/
```

## Requirements

- C++17 compiler
- Python 3
- pandas
- matplotlib

## Build and Run

Compile and run the correctness tests:

```bash
g++ -std=c++17 -O2 -DNDEBUG -Wall -Wextra tests/test_matching.cpp -o test
./test
```

Run the main benchmark:

```bash
g++ -std=c++17 -O2 -DNDEBUG src/main.cpp -o benchmark
./benchmark
```

Run scaling:

```bash
g++ -std=c++17 -O2 -DNDEBUG src/scaling.cpp -o scaling
./scaling
```

Run ablation:

```bash
g++ -std=c++17 -O2 -DNDEBUG src/ablation.cpp -o ablation
./ablation
```

Generate plots:

```bash
python scripts/plot_results.py
```

## Evaluation Metrics

- Median execution time
- Match count
- Estimated auxiliary memory

## Reproducibility

The benchmark uses repeated measurements and a warm-up run. Results are saved as CSV files in the `results/` directory.

Dataset provenance, licensing, compiler version, operating system, and hardware configuration should be documented with the released experiment.

## Limitations

The reported results are specific to the tested datasets, patterns, compiler, and hardware. The initial benchmark uses a small pattern set, which limits conclusions about multi-pattern algorithms.

## AI Usage

AI tools were used for programming assistance, debugging, and language editing. The project team is responsible for verifying the implementation and experimental results.