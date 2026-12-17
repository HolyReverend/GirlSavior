"""Recreate a disposable study workspace without running any archived scripts."""
import argparse
from pathlib import Path
import shutil

archive = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("study", choices=["SurfaceAudit15", "RingStone15", "ChestLab",
                                      "ChestAudit15", "WallLab17", "ClothLab17"])
study = parser.parse_args().study
destination = archive.parents[1] / "Saved" / study
content = archive / "Results" / study / "Lab" / "Content"
if study == "WallLab17" and not content.is_dir():
    parser.error("Restore the wall lab's local Content fixtures before staging.")
if destination.exists():
    parser.error(f"Existing workspace left untouched at {destination}")
shutil.copytree(archive / study, destination)
if content.is_dir():
    shutil.copytree(content, destination / "Lab" / "Content")
print(destination)
