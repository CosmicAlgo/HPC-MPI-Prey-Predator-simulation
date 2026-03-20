#!/usr/bin/env python3
import csv
import re
import sys
from pathlib import Path


def parse_slurm_output(path: Path):
    data = []
    with path.open("r", encoding="utf-8", errors="replace") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("Day,Prey,Predators"):
                continue
            if re.match(r"^\d+,\d+,\d+$", line):
                day_s, prey_s, pred_s = line.split(",")
                data.append((int(day_s), int(prey_s), int(pred_s)))
    return data


def write_csv(path: Path, rows):
    with path.open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["Day", "Prey", "Predators"])
        w.writerows(rows)


def make_plot(rows, out_png: Path, title: str):
    try:
        import matplotlib.pyplot as plt
    except Exception:
        return False

    days = [r[0] for r in rows]
    prey = [r[1] for r in rows]
    preds = [r[2] for r in rows]

    plt.figure(figsize=(9, 5))
    plt.plot(days, prey, marker="o", linewidth=2, label="Prey")
    plt.plot(days, preds, marker="s", linewidth=2, label="Predators")
    plt.xlabel("Day")
    plt.ylabel("Population")
    plt.title(title)
    plt.grid(True, linestyle="--", alpha=0.35)
    plt.legend()
    plt.tight_layout()
    plt.savefig(out_png, dpi=180)
    plt.close()
    return True


def main():
    if len(sys.argv) < 2:
        print("Usage: python plot_population.py <slurm_output_file> [label]")
        sys.exit(1)

    input_path = Path(sys.argv[1])
    label = sys.argv[2] if len(sys.argv) > 2 else input_path.stem

    rows = parse_slurm_output(input_path)
    if not rows:
        print(f"No Day,Prey,Predators rows found in {input_path}")
        sys.exit(2)

    csv_path = input_path.with_suffix(".csv")
    png_path = input_path.with_suffix(".png")

    write_csv(csv_path, rows)
    ok = make_plot(rows, png_path, f"Predator-Prey Population ({label})")

    print(f"CSV written: {csv_path}")
    if ok:
        print(f"Plot written: {png_path}")
    else:
        print("matplotlib not available, PNG not generated.")
        print("Install with: pip install matplotlib")


if __name__ == "__main__":
    main()
