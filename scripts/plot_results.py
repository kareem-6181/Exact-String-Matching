from pathlib import Path
import pandas as pd
import matplotlib.pyplot as plt

results = Path("results")

files = [
    ("scaling.csv", "TextLength", "MedianMs"),
    ("ablation.csv", "PatternCount", "MedianMs")
]

algorithms = [
    "KMP",
    "BMH",
    "std_search",
    "Aho_Total"
]

for filename, x_column, y_column in files:
    path = results / filename

    if not path.exists():
        print(f"Missing {filename}")
        continue

    data = pd.read_csv(path)

    data = data[data["Algorithm"].isin(algorithms)]

    for (dataset, mode), group in data.groupby(["Dataset", "Mode"]):
        plt.figure()

        for algorithm, part in group.groupby("Algorithm"):
            plt.plot(
                part[x_column],
                part[y_column],
                marker="o",
                label=algorithm
            )

        plt.xscale("log")
        plt.yscale("log")

        plt.xlabel(x_column)
        plt.ylabel("Median Runtime (ms)")

        plt.title(f"{filename}: {dataset} - {mode}")

        plt.legend()
        plt.tight_layout()

        output = results / f"{filename[:-4]}_{dataset}_{mode}.png"

        plt.savefig(output, dpi=180)
        plt.close()

        print(f"Saved {output}")