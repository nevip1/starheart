#!/usr/bin/env python3
"""Convert a custom video to Starheart's optional /boot.raw (RGB565 LE)."""
import argparse
import pathlib
import subprocess
import tempfile

FRAME = 224 * 224 * 2
MAX_FRAMES = 60

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=pathlib.Path)
    parser.add_argument("output", type=pathlib.Path, nargs="?", default=pathlib.Path("boot.raw"))
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        raw = pathlib.Path(directory) / "boot.raw"
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(args.input),
                        "-an", "-vf", "fps=15,scale=224:224:force_original_aspect_ratio=decrease,pad=224:224:(ow-iw)/2:(oh-ih)/2:black",
                        "-frames:v", str(MAX_FRAMES), "-pix_fmt", "rgb565le",
                        "-f", "rawvideo", str(raw)], check=True)
        data = raw.read_bytes()
        if not (FRAME <= len(data) <= MAX_FRAMES * FRAME and len(data) % FRAME == 0):
            parser.error("No valid frames produced")
        args.output.write_bytes(data)
        print(f"{args.output}: {len(data)//FRAME} frames, {len(data)/FRAME/15:.2f} seconds")

if __name__ == "__main__":
    main()
