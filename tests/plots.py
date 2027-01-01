import csv
from pathlib import Path

from matplotlib import pyplot as plt
from PIL import Image, ImageOps

for bits in (2, 32):
    path = Path(f"evidence/envelope-{bits}")
    with path.with_suffix(".csv").open() as stream:
        rows = list(csv.DictReader(stream))
    fig, axes = plt.subplots(2, 1, sharex=True, figsize=(8, 4), layout="constrained")
    for voice, ax in enumerate(axes, 1):
        ax.step([int(r["ms"]) for r in rows], [int(r[f"cv{voice}"]) for r in rows],
                where="post", color=("#14776e", "#ac502b")[voice-1])
        ax.set_ylabel(f"CV {voice} (DAC)")
        ax.set_yticks([0, 1365, 2730, 4095])
        ax.grid(alpha=.2)
    axes[0].set_title(f"Overlapping gates · {bits} bits · 120 BPM")
    axes[1].set_xlabel("Time (ms)")
    fig.savefig(path.with_suffix(".png"), dpi=125)
    plt.close(fig)
    frame = Image.open(f"build/oled-{bits}.pbm").convert("L")
    ImageOps.invert(frame).save(f"evidence/oled-{bits}.png")
