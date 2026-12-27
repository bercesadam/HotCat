from __future__ import annotations

import argparse
import configparser
import os
from pathlib import Path
import struct
import sys
from matplotlib.cbook import sanitize_sequence
import numpy as np

try:
    from matplotlib.animation import FFMpegWriter, FuncAnimation
    from matplotlib.figure import Figure
except ImportError:
    print("ERROR: matplotlib is required for MP4 export (pip install matplotlib).", file=sys.stderr)
    sys.exit(1)


MMAP_MAGIC = b"MMAP"
MMAP_HEADER_FMT = "<4sHHd"
MMAP_HEADER_SIZE = struct.calcsize(MMAP_HEADER_FMT)
MMAP_CELL_FMT = "<BHBf"   # material, temperature, flags, power [W]
MMAP_CELL_SIZE = struct.calcsize(MMAP_CELL_FMT)

HOUT_MAGIC = b"HOUT"
HOUT_HEADER_FMT = "<4sHHd"
HOUT_HEADER_SIZE = struct.calcsize(HOUT_HEADER_FMT)
HOUT_STEP_FMT = "<Qd"
HOUT_STEP_SIZE = struct.calcsize(HOUT_STEP_FMT)


def get_script_materials_ini() -> Path:
    return Path(__file__).resolve().parent / "materials.ini"


def load_material_names(ini_path: Path) -> dict[int, str]:
    if not ini_path.is_file():
        raise FileNotFoundError(f"Required materials file not found next to script: {ini_path}")

    cfg = configparser.ConfigParser()
    cfg.read(ini_path, encoding="utf-8")
    names: dict[int, str] = {}
    for section in cfg.sections():
        sec = cfg[section]
        if "id" in sec and "name" in sec:
            names[int(sec["id"])] = sec["name"].strip()
    return names


def read_mmap_header_and_materials(matmap_path: str) -> tuple[int, int, float, np.ndarray]:
    with open(matmap_path, "rb") as f:
        hdr = f.read(MMAP_HEADER_SIZE)
        if len(hdr) < MMAP_HEADER_SIZE:
            raise ValueError("Invalid .matmap file: header too short.")
        magic, w, h, cell_size = struct.unpack(MMAP_HEADER_FMT, hdr)
        if magic != MMAP_MAGIC:
            raise ValueError(f"Invalid .matmap magic bytes: {magic!r}")
        if w != h:
            raise ValueError("Only square .matmap grids are supported.")

        mids = np.zeros((h, w), dtype=np.uint8)
        for r in range(h):
            for c in range(w):
                raw = f.read(MMAP_CELL_SIZE)
                if len(raw) < MMAP_CELL_SIZE:
                    raise ValueError("Unexpected EOF while reading .matmap cells.")
                mid, _, _, _ = struct.unpack(MMAP_CELL_FMT, raw)
                mids[r, c] = mid
    return w, h, cell_size, mids


def extract_boundary_segments_and_captions(
    material_ids: np.ndarray,
    cell_size: float,
    material_names: dict[int, str],
) -> tuple[list[tuple[tuple[float, float], tuple[float, float]]], list[tuple[float, float, str]]]:
    h, w = material_ids.shape
    segments: list[tuple[tuple[float, float], tuple[float, float]]] = []

    for r in range(h - 1):
        y = (r + 1) * cell_size
        for c in range(w):
            if material_ids[r, c] != material_ids[r + 1, c]:
                x0 = c * cell_size
                x1 = (c + 1) * cell_size
                segments.append(((x0, y), (x1, y)))

    for r in range(h):
        for c in range(w - 1):
            if material_ids[r, c] != material_ids[r, c + 1]:
                x = (c + 1) * cell_size
                y0 = r * cell_size
                y1 = (r + 1) * cell_size
                segments.append(((x, y0), (x, y1)))

    visited = np.zeros((h, w), dtype=bool)
    captions: list[tuple[float, float, str]] = []

    for r in range(h):
        for c in range(w):
            if visited[r, c]:
                continue
            mid = int(material_ids[r, c])
            stack = [(r, c)]
            visited[r, c] = True
            coords: list[tuple[int, int]] = []

            while stack:
                cr, cc = stack.pop()
                coords.append((cr, cc))
                for dr, dc in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                    nr, nc = cr + dr, cc + dc
                    if 0 <= nr < h and 0 <= nc < w and not visited[nr, nc]:
                        if int(material_ids[nr, nc]) == mid:
                            visited[nr, nc] = True
                            stack.append((nr, nc))

            if len(coords) >= 2:
                mean_r = sum(p[0] for p in coords) / len(coords)
                mean_c = sum(p[1] for p in coords) / len(coords)
                cx = (mean_c + 0.5) * cell_size
                cy = (mean_r + 0.5) * cell_size
                label = material_names.get(mid, f"Mat #{mid}")
                captions.append((cx, cy, label))

    return segments, captions


def load_simulation_data(
    hout_path: str,
    matmap_path: str,
    material_names: dict[int, str],
) -> tuple[int, int, float, np.ndarray, np.ndarray, np.ndarray]:
    mw, mh, m_cell_size, mat_ids = read_mmap_header_and_materials(matmap_path)

    with open(hout_path, "rb") as f:
        hdr_bytes = f.read(HOUT_HEADER_SIZE)
        if len(hdr_bytes) < HOUT_HEADER_SIZE:
            raise ValueError("File too short for .hout header.")

        magic, width, height, cell_size = struct.unpack(HOUT_HEADER_FMT, hdr_bytes)
        if magic != HOUT_MAGIC:
            raise ValueError(f"Incompatible .hout magic {magic!r} (expected {HOUT_MAGIC!r}).")

        if (width, height) != (mw, mh):
            raise ValueError(
                f"Grid size mismatch between .hout ({width}x{height}) and .matmap ({mw}x{mh})."
            )
        if not np.isclose(cell_size, m_cell_size, rtol=1e-9, atol=1e-12):
            raise ValueError(
                f"Cell size mismatch between .hout ({cell_size}) and .matmap ({m_cell_size})."
            )

        step_bytes = width * height * 8
        record_bytes = HOUT_STEP_SIZE + step_bytes

        f.seek(0, os.SEEK_END)
        file_size = f.tell()
        payload_bytes = file_size - HOUT_HEADER_SIZE
        if payload_bytes < 0 or (payload_bytes % record_bytes) != 0:
            raise ValueError("Corrupted or truncated .hout payload.")

        num_steps = payload_bytes // record_bytes
        if num_steps == 0:
            raise ValueError(".hout file contains zero simulation frames.")

        f.seek(HOUT_HEADER_SIZE, os.SEEK_SET)
        frame_indices = np.empty(num_steps, dtype=np.uint64)
        simulation_timestamps = np.empty(num_steps, dtype=np.float64)
        frames = np.empty((num_steps, height, width), dtype=np.float64)

        for idx in range(num_steps):
            step_hdr = f.read(HOUT_STEP_SIZE)
            (step_id, simulation_time) = struct.unpack(HOUT_STEP_FMT, step_hdr)
            raw_grid = f.read(step_bytes)
            frames[idx] = np.frombuffer(raw_grid, dtype="<f8").reshape((height, width))
            frame_indices[idx] = step_id    
            simulation_timestamps[idx] = simulation_time

    return width, height, cell_size, frame_indices, simulation_timestamps, frames, mat_ids


def render_mp4(
    hout_path: str,
    matmap_path: str,
    mp4_path: str,
    fps: int = 20,
    cmap: str = "inferno",
) -> None:
    if not FFMpegWriter.isAvailable():
        raise RuntimeError(
            "FFmpeg not found on PATH. Install FFmpeg to export MP4 videos."
        )

    ini_path = get_script_materials_ini()
    material_names = load_material_names(ini_path)

    width, height, cell_size, frame_indices, simulation_timestamps, frames, mat_ids = load_simulation_data(
        hout_path=hout_path,
        matmap_path=matmap_path,
        material_names=material_names,
    )

    segments, captions = extract_boundary_segments_and_captions(mat_ids, cell_size, material_names)

    fig = Figure(figsize=(7.5, 5.8), dpi=120)
    ax = fig.add_subplot(111)

    vmin = float(np.nanmin(frames))
    vmax = float(np.nanmax(frames))
    if np.isclose(vmin, vmax):
        vmax = vmin + 1e-6

    extent = [0.0, width * cell_size, height * cell_size, 0.0]
    im = ax.imshow(
        frames[0],
        cmap=cmap,
        vmin=vmin,
        vmax=vmax,
        extent=extent,
        origin="upper",
        interpolation="nearest",
    )
    fig.colorbar(im, ax=ax, label="Temperature (K)")
    ax.set_xlabel("x (m)")
    ax.set_ylabel("y (m)")
    title_artist = ax.set_title(f"2D Temperature Heatmap — Step {int(frame_indices[0])}")

    for (x0, y0), (x1, y1) in segments:
        ax.plot([x0, x1], [y0, y1], color="#00FFFF", linewidth=1.4, solid_capstyle="round")

    for cx, cy, label in captions:
        ax.text(
            cx,
            cy,
            label,
            color="#FFFFFF",
            fontsize=8.5,
            fontweight="bold",
            ha="center",
            va="center",
            bbox=dict(boxstyle="round,pad=0.2", facecolor="#111111", edgecolor="#00FFFF", alpha=0.8),
        )

    def _update(frame_i: int):
        im.set_data(frames[frame_i])
        title_artist.set_text(f"2D Temperature Heatmap | t = {int(simulation_timestamps[frame_i])} s")
        return (im, title_artist)

    out_file = Path(mp4_path)
    out_file.parent.mkdir(parents=True, exist_ok=True)

    writer = FFMpegWriter(fps=fps, metadata={"title": "HotCat Heat Simulation"}, bitrate=2500)
    anim = FuncAnimation(fig, _update, frames=len(frames), interval=1000 / fps, blit=False)
    anim.save(str(out_file), writer=writer)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Headless exporter: render .hout heat simulation + .matmap boundaries to MP4."
    )
    parser.add_argument("--matmap", required=True, help="Path to input .matmap file")
    parser.add_argument("--hout", required=True, help="Path to input .hout simulation output file")
    parser.add_argument("--mp4", required=True, help="Path to output .mp4 video file")
    parser.add_argument("--fps", type=int, default=20, help="Output video frame rate (default: 20)")
    parser.add_argument("--cmap", type=str, default="jet", help="Matplotlib colormap (default: inferno)")
    return parser.parse_args()


def main() -> int:
    args = parse_args()

    if not os.path.isfile(args.matmap):
        print(f"ERROR: .matmap file not found: {args.matmap}", file=sys.stderr)
        return 1
    if not os.path.isfile(args.hout):
        print(f"ERROR: .hout file not found: {args.hout}", file=sys.stderr)
        return 1
    if args.fps < 1 or args.fps > 240:
        print("ERROR: --fps must be between 1 and 240.", file=sys.stderr)
        return 1

    try:
        render_mp4(
            hout_path=args.hout,
            matmap_path=args.matmap,
            mp4_path=args.mp4,
            fps=args.fps,
            cmap=args.cmap,
        )
    except Exception as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1

    print(f"Exported MP4 successfully: {args.mp4}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
