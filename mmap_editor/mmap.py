from __future__ import annotations

import configparser
import math
import os
import struct
import sys
import tkinter as tk
from tkinter import Canvas, Frame, Label, Spinbox, filedialog, messagebox, ttk
import numpy as np

class Material:
    __slots__ = ("id", "name", "color", "mat_class", "pressure", "lam", "density", "c", "emissivity")
    def __init__(self, mid: int, name: str, color: str, mat_class: str,
                 pressure: float = 0.0, lam: float = 0.0, density: float = 0.0, c: float = 0.0,
                 emissivity: float = 0.0):
        self.id = mid
        self.name = name
        self.color = color
        self.mat_class = mat_class
        self.pressure = pressure
        self.lam = lam
        self.density = density
        self.c = c
        self.emissivity = emissivity

def load_materials(ini_path: str) -> dict[int, Material]:
    cfg = configparser.ConfigParser()
    cfg.read(ini_path)
    materials: dict[int, Material] = {}
    for section in cfg.sections():
        mid = int(cfg[section]["id"])
        name = cfg[section]["name"]
        color = cfg[section]["color"]
        mat_class = cfg[section]["class"].strip().lower()
        pressure = float(cfg[section].get("pressure", 0.0))
        lam = float(cfg[section].get("lambda", 0.0))
        density = float(cfg[section].get("density", 0.0))
        c = float(cfg[section].get("c", 0.0))
        emissivity = float(cfg[section].get("emissivity", 0.0))
        materials[mid] = Material(mid, name, color, mat_class, pressure, lam, density, c, emissivity)
    return materials

class GridData:
    def __init__(self, n: int, cell_size: float = 0.01):
        self.n = n
        self.cell_size = cell_size
        self.material_ids = np.zeros((n, n), dtype=np.uint8)
        self.temperatures = np.zeros((n, n), dtype=np.float16)
        self.heat_source = np.zeros((n, n), dtype=np.bool_)
        self.heat_power = np.zeros((n, n), dtype=np.float32)  # W per cell

    MAGIC = b"MMAP"
    HEADER_FMT = "<4sHHd"
    HEADER_SIZE = struct.calcsize(HEADER_FMT)
    CELL_FMT = "<BHBf"        # material, temperature, flags, power [W]
    CELL_SIZE = struct.calcsize(CELL_FMT)

    def save(self, path: str):
        with open(path, "wb") as f:
            f.write(struct.pack(self.HEADER_FMT, self.MAGIC, self.n, self.n, self.cell_size))
            for r in range(self.n):
                for c in range(self.n):
                    mid = int(self.material_ids[r, c])
                    temp_bits = int(np.float16(self.temperatures[r, c]).view(np.uint16))
                    flags = int(self.heat_source[r, c]) & 1
                    f.write(struct.pack(self.CELL_FMT, mid, temp_bits, flags,
                                        float(self.heat_power[r, c])))

    @classmethod
    def load(cls, path: str) -> GridData:
        with open(path, "rb") as f:
            header = f.read(cls.HEADER_SIZE)
            if len(header) < cls.HEADER_SIZE:
                raise ValueError("File too short for header")
            magic, w, h, cell_size = struct.unpack(cls.HEADER_FMT, header)
            if magic != cls.MAGIC:
                raise ValueError("Not a valid .matmap file")
            if w != h:
                raise ValueError("Only square grids are supported")
            g = cls(w, cell_size)
            for r in range(w):
                for c in range(w):
                    data = f.read(cls.CELL_SIZE)
                    if len(data) < cls.CELL_SIZE:
                        raise ValueError("File is truncated")
                    mid, temp_bits, flags, power = struct.unpack(cls.CELL_FMT, data)
                    g.material_ids[r, c] = mid
                    g.temperatures[r, c] = np.uint16(temp_bits).view(np.float16)
                    g.heat_source[r, c] = bool(flags & 1)
                    g.heat_power[r, c] = power
            return g

class MaterialGridEditor(tk.Tk):
    CELL_PX = 18
    GRID_LINE_COLOR = "#444444"
    HEAT_SRC_MARKER = "#FF0000"
    MAX_CANVAS = 1000

    RULER_THICKNESS = 28
    RULER_BG = "#303030"
    RULER_TEXT = "#DDDDDD"
    RULER_LINE = "#808080"
    RULER_TICK = "#BBBBBB"

    def __init__(self, ini_path: str = "materials.ini", grid_n: int = 32):
        super().__init__()
        self.title("Material Grid Editor")
        self.resizable(True, True)

        self.materials = load_materials(ini_path)
        if not self.materials:
            messagebox.showerror("Error", f"No materials found in {ini_path}")
            sys.exit(1)

        self.grid_data = GridData(grid_n)
        self.selected_material: Material = next(iter(self.materials.values()))
        self.draw_temperature: float = 293.0

        self._drag_start: tuple[int, int] | None = None
        self._drag_rect_id: int | None = None

        self._build_ui()
        self._refresh_canvas()

    def _build_ui(self):
        toolbar = Frame(self, bd=1, relief=tk.RAISED)
        toolbar.pack(side=tk.TOP, fill=tk.X)

        Label(toolbar, text="Grid N:").pack(side=tk.LEFT, padx=(6, 0))
        self._n_var = tk.IntVar(value=self.grid_data.n)
        Spinbox(toolbar, from_=2, to=256, width=5, textvariable=self._n_var).pack(side=tk.LEFT, padx=(0, 4))

        Label(toolbar, text="Cell size (m):").pack(side=tk.LEFT, padx=(6, 0))
        self._cs_var = tk.StringVar(value=str(self.grid_data.cell_size))
        tk.Entry(toolbar, textvariable=self._cs_var, width=10).pack(side=tk.LEFT, padx=(0, 4))

        ttk.Button(toolbar, text="Apply", command=self._apply_grid_size).pack(side=tk.LEFT, padx=(0, 16))
        ttk.Button(toolbar, text="Save", command=self._save).pack(side=tk.LEFT, padx=2)
        ttk.Button(toolbar, text="Load", command=self._load).pack(side=tk.LEFT, padx=2)
        ttk.Button(toolbar, text="Clear", command=self._clear).pack(side=tk.LEFT, padx=2)

        self._size_label_var = tk.StringVar()
        Label(toolbar, textvariable=self._size_label_var, font=("Consolas", 9)).pack(side=tk.LEFT, padx=(16, 6))
        self._update_size_label()

        sidebar = Frame(self, width=260, bd=1, relief=tk.SUNKEN)
        sidebar.pack(side=tk.LEFT, fill=tk.Y)
        sidebar.pack_propagate(False)

        Label(sidebar, text="Materials", font=("Arial", 11, "bold")).pack(pady=(8, 4))

        mat_canvas = Canvas(sidebar, highlightthickness=0)
        mat_scrollbar = ttk.Scrollbar(sidebar, orient=tk.VERTICAL, command=mat_canvas.yview)
        mat_inner = Frame(mat_canvas)
        mat_inner.bind("<Configure>", lambda e: mat_canvas.configure(scrollregion=mat_canvas.bbox("all")))
        mat_canvas.create_window((0, 0), window=mat_inner, anchor="nw")
        mat_canvas.configure(yscrollcommand=mat_scrollbar.set)
        mat_canvas.pack(side=tk.LEFT, fill=tk.BOTH, expand=True, padx=4)
        mat_scrollbar.pack(side=tk.RIGHT, fill=tk.Y)

        self._mat_buttons: list[tk.Button] = []
        for mat in self.materials.values():
            btn = tk.Button(mat_inner, text=self._mat_label(mat), bg=mat.color, fg=self._contrast(mat.color),
                            anchor="w", relief=tk.RAISED, padx=6, command=lambda m=mat: self._select_material(m))
            btn.pack(fill=tk.X, pady=1)
            self._mat_buttons.append(btn)

        bottom_panel = Frame(self, bd=1, relief=tk.SUNKEN)
        bottom_panel.pack(side=tk.BOTTOM, fill=tk.X)

        ttk.Separator(bottom_panel, orient=tk.HORIZONTAL).pack(fill=tk.X, pady=2)

        temp_frame = Frame(bottom_panel)
        temp_frame.pack(fill=tk.X, padx=6, pady=2)
        Label(temp_frame, text="Temperature (K):").pack(side=tk.LEFT)
        self._temp_var = tk.DoubleVar(value=self.draw_temperature)
        tk.Entry(temp_frame, textvariable=self._temp_var, width=10).pack(side=tk.LEFT, padx=4)

        self._hs_var = tk.BooleanVar(value=False)
        self._hs_check = tk.Checkbutton(bottom_panel, text="Heat source (solid only)", variable=self._hs_var)
        self._hs_check.pack(anchor="w", padx=6)

        power_frame = Frame(bottom_panel)
        power_frame.pack(fill=tk.X, padx=6, pady=2)
        Label(power_frame, text="Heat power (W / cell):").pack(side=tk.LEFT)
        self._power_var = tk.StringVar(value="0.0")
        self._power_entry = tk.Entry(power_frame, textvariable=self._power_var, width=10)
        self._power_entry.pack(side=tk.LEFT, padx=4)

        ttk.Separator(bottom_panel, orient=tk.HORIZONTAL).pack(fill=tk.X, pady=2)

        self._info_var = tk.StringVar(value="Hover over grid for info")
        Label(bottom_panel, textvariable=self._info_var, wraplength=600,
              justify=tk.LEFT, font=("Consolas", 9)).pack(anchor="w", padx=6, pady=4)

        self._canvas_frame = Frame(self)
        self._canvas_frame.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)

        self.canvas = Canvas(self._canvas_frame, bg="#222222", highlightthickness=0)
        self.canvas.pack(fill=tk.BOTH, expand=True)

        self.canvas.bind("<ButtonPress-1>", self._on_press)
        self.canvas.bind("<B1-Motion>", self._on_drag)
        self.canvas.bind("<ButtonRelease-1>", self._on_release)
        self.canvas.bind("<Motion>", self._on_hover)

        self._highlight_selected()

    @staticmethod
    def _contrast(hex_color: str) -> str:
        h = hex_color.lstrip("#")
        r, g, b = int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16)
        return "#000000" if (r * 0.299 + g * 0.587 + b * 0.114) > 140 else "#FFFFFF"

    def _mat_label(self, mat: Material) -> str:
        cls_tag = mat.mat_class.capitalize()
        extra = f"  P={mat.pressure:.0f}" if mat.mat_class == "gas" else ""
        return f"[{mat.id}] {mat.name} ({cls_tag}){extra}"

    def _cell_px(self) -> int:
        n = self.grid_data.n
        return max(2, min(self.CELL_PX, self.MAX_CANVAS // max(1, n)))

    def _grid_origin(self) -> tuple[int, int]:
        return self.RULER_THICKNESS, self.RULER_THICKNESS

    def _canvas_dimensions(self) -> tuple[int, int, int]:
        cpx = self._cell_px()
        size = cpx * self.grid_data.n
        ox, oy = self._grid_origin()
        return size + ox + 8, size + oy + 8, cpx

    def _format_length(self, metres: float) -> str:
        if metres >= 1.0:
            return f"{metres:.4g} m"
        elif metres >= 0.001:
            return f"{metres * 1000:.4g} mm"
        else:
            return f"{metres * 1e6:.4g} \u00b5m"

    def _update_size_label(self):
        n = self.grid_data.n
        cs = self.grid_data.cell_size
        total = n * cs
        self._size_label_var.set(f"Grid: {n}\u00d7{n}  |  Cell: {cs:.6g} m  |  Total: {total:.6g} \u00d7 {total:.6g} m")

    def _select_material(self, mat: Material):
        self.selected_material = mat
        self._highlight_selected()

    def _update_heat_controls(self):
        solid = self.selected_material.mat_class == "solid"
        if not solid:
            self._hs_var.set(False)
        state = tk.NORMAL if solid else tk.DISABLED
        self._hs_check.config(state=state)
        self._power_entry.config(state=state)

    def _highlight_selected(self):
        self._update_heat_controls()
        for btn in self._mat_buttons:
            btn.configure(relief=tk.RAISED, bd=1)
        idx = list(self.materials.keys()).index(self.selected_material.id)
        self._mat_buttons[idx].configure(relief=tk.SUNKEN, bd=3)

    def _apply_grid_size(self):
        n = self._n_var.get()
        if n < 2 or n > 256:
            messagebox.showwarning("Invalid", "N must be between 2 and 256")
            return
        try:
            cs = float(self._cs_var.get())
            if cs <= 0:
                raise ValueError
        except ValueError:
            messagebox.showwarning("Invalid", "Cell size must be a positive number (metres)")
            return
        self.grid_data = GridData(n, cs)
        self._update_size_label()
        self._refresh_canvas()

    def _clear(self):
        self.grid_data = GridData(self.grid_data.n, self.grid_data.cell_size)
        self._refresh_canvas()

    def _draw_rulers(self, cpx: int, size: int, ox: int, oy: int):
        # backgrounds
        self.canvas.create_rectangle(0, 0, ox + size, oy, fill=self.RULER_BG, outline="")
        self.canvas.create_rectangle(0, 0, ox, oy + size, fill=self.RULER_BG, outline="")

        n = self.grid_data.n
        cs = self.grid_data.cell_size

        # top ruler baseline and arrows (total length)
        y_top = oy - self.RULER_THICKNESS // 2
        self.canvas.create_line(ox, y_top, ox + size, y_top, fill=self.RULER_LINE, width=2, arrow="both")
        self.canvas.create_text(ox + size // 2, y_top - 10, fill=self.RULER_TEXT,
                                font=("Consolas", 9),
                                text=f"{self._format_length(n * cs)}")

        # left ruler baseline and arrows (total height)
        x_left = ox - self.RULER_THICKNESS // 2
        self.canvas.create_line(x_left, oy, x_left, oy + size, fill=self.RULER_LINE, width=2, arrow="both")
        self.canvas.create_text(x_left - 2, oy + size // 2, fill=self.RULER_TEXT,
                                font=("Consolas", 9), anchor="e",
                                text=f"{self._format_length(n * cs)}")

        # major tick step (aim ~8–12 ticks)
        step_cells = max(1, round(n / 10))
        # top ticks and labels
        for i in range(0, n + 1):
            x = ox + i * cpx
            tick_h = 6 if (i % step_cells == 0) else 3
            self.canvas.create_line(x, oy - tick_h, x, oy, fill=self.RULER_TICK)
            if i % step_cells == 0:
                self.canvas.create_text(x, oy - tick_h - 2, fill=self.RULER_TEXT,
                                        font=("Consolas", 8), anchor="s",
                                        text=self._format_length(i * cs))
        # left ticks and labels
        for i in range(0, n + 1):
            y = oy + i * cpx
            tick_w = 6 if (i % step_cells == 0) else 3
            self.canvas.create_line(ox - tick_w, y, ox, y, fill=self.RULER_TICK)
            if i % step_cells == 0:
                self.canvas.create_text(ox - tick_w - 2, y, fill=self.RULER_TEXT,
                                        font=("Consolas", 8), anchor="e",
                                        text=self._format_length(i * cs))

        # ruler borders
        self.canvas.create_line(ox, 0, ox, oy, fill=self.RULER_LINE)
        self.canvas.create_line(0, oy, ox, oy, fill=self.RULER_LINE)

    def _refresh_canvas(self):
        self.canvas.delete("all")
        n = self.grid_data.n
        ox, oy = self._grid_origin()
        width, height, cpx = self._canvas_dimensions()
        size = cpx * n

        self.canvas.configure(width=width, height=height)

        # rulers
        self._draw_rulers(cpx, size, ox, oy)

        # cells
        for r in range(n):
            for c in range(n):
                self._draw_cell(r, c, cpx, ox, oy)

        # grid lines
        for i in range(n + 1):
            coord = i * cpx
            self.canvas.create_line(ox + coord, oy, ox + coord, oy + size,
                                    fill=self.GRID_LINE_COLOR, width=1)
            self.canvas.create_line(ox, oy + coord, ox + size, oy + coord,
                                    fill=self.GRID_LINE_COLOR, width=1)

    def _draw_cell(self, r: int, c: int, cpx: int, ox: int, oy: int):
        mid = int(self.grid_data.material_ids[r, c])
        mat = self.materials.get(mid)
        color = mat.color if mat else "#000000"
        x0, y0 = ox + c * cpx, oy + r * cpx
        tag = f"cell_{r}_{c}"
        self.canvas.delete(tag)
        self.canvas.create_rectangle(x0, y0, x0 + cpx, y0 + cpx, fill=color, outline="", tags=(tag, "cells"))
        if self.grid_data.heat_source[r, c]:
            cx, cy = x0 + cpx // 2, y0 + cpx // 2
            d = max(2, cpx // 5)
            self.canvas.create_polygon(cx, cy - d, cx + d, cy, cx, cy + d, cx - d, cy,
                                       fill=self.HEAT_SRC_MARKER, outline="", tags=(tag,))

    def _px_to_cell(self, x: int, y: int) -> tuple[int, int] | None:
        ox, oy = self._grid_origin()
        n = self.grid_data.n
        cpx = self._cell_px()
        gx, gy = x - ox, y - oy
        if gx < 0 or gy < 0 or gx >= n * cpx or gy >= n * cpx:
            return None
        col = int(gx // cpx)
        row = int(gy // cpx)
        return row, col

    def _on_press(self, event):
        cell = self._px_to_cell(event.x, event.y)
        self._drag_start = cell

    def _on_drag(self, event):
        if self._drag_start is None:
            return
        cpx = self._cell_px()
        ox, oy = self._grid_origin()
        r0, c0 = self._drag_start
        cell = self._px_to_cell(event.x, event.y)
        if cell is None:
            return
        r1, c1 = cell
        rmin, rmax = sorted((r0, r1))
        cmin, cmax = sorted((c0, c1))
        if self._drag_rect_id:
            self.canvas.delete(self._drag_rect_id)
        self._drag_rect_id = self.canvas.create_rectangle(
            ox + cmin * cpx, oy + rmin * cpx,
            ox + (cmax + 1) * cpx, oy + (rmax + 1) * cpx,
            outline="#FFFFFF", width=2, dash=(4, 2)
        )

    def _on_release(self, event):
        if self._drag_start is None:
            return
        cell = self._px_to_cell(event.x, event.y)
        if cell is None:
            return
        r0, c0 = self._drag_start
        r1, c1 = cell
        rmin, rmax = sorted((r0, r1))
        cmin, cmax = sorted((c0, c1))

        mat = self.selected_material
        temp = self._temp_var.get()
        hs = self._hs_var.get() and mat.mat_class == "solid"

        power = 0.0
        if hs:
            try:
                power = float(self._power_var.get().replace(",", "."))
                if not math.isfinite(power) or not 0 <= power <= np.finfo(np.float32).max:
                    raise ValueError
            except ValueError:
                self._cancel_drag()
                messagebox.showwarning("Invalid", "Heat power must be a non-negative number (W)")
                return

        self.grid_data.material_ids[rmin:rmax + 1, cmin:cmax + 1] = mat.id
        self.grid_data.temperatures[rmin:rmax + 1, cmin:cmax + 1] = np.float16(temp)
        self.grid_data.heat_source[rmin:rmax + 1, cmin:cmax + 1] = hs
        self.grid_data.heat_power[rmin:rmax + 1, cmin:cmax + 1] = power

        self._cancel_drag()
        self._refresh_canvas()

    def _cancel_drag(self):
        if self._drag_rect_id:
            self.canvas.delete(self._drag_rect_id)
            self._drag_rect_id = None
        self._drag_start = None

    def _on_hover(self, event):
        cell = self._px_to_cell(event.x, event.y)
        if cell is None:
            self._info_var.set("Outside grid")
            return
        r, c = cell
        mid = int(self.grid_data.material_ids[r, c])
        mat = self.materials.get(mid)
        temp = float(self.grid_data.temperatures[r, c])
        hs = self.grid_data.heat_source[r, c]
        name = mat.name if mat else "?"
        cls = mat.mat_class if mat else "?"
        cs = self.grid_data.cell_size

        phys_x = (c + 0.5) * cs
        phys_y = (r + 0.5) * cs

        lines = [
            f"Cell ({r}, {c})  |  [{mid}] {name}  |  {cls.capitalize()}",
            f"Pos: ({self._format_length(phys_x)}, {self._format_length(phys_y)})  |  "
            f"T = {temp:.1f} K  |  Heat src: {f'{self.grid_data.heat_power[r, c]:.4g} W' if hs else 'no'}",
        ]
        if mat:
            lines.append(f"\u03bb = {mat.lam} W/(m\u00b7K)  |  \u03c1 = {mat.density} kg/m\u00b3  |  c = {mat.c} J/(kg\u00b7K)  |  \u03b5 = {mat.emissivity}")
            if mat.mat_class == "gas":
                lines.append(f"Pressure = {mat.pressure:.1f} Pa")

        self._info_var.set("\n".join(lines))

    def _save(self):
        path = filedialog.asksaveasfilename(defaultextension=".matmap",
                                            filetypes=[("Material Map", "*.matmap"), ("All files", "*.*")])
        if not path:
            return
        self.grid_data.save(path)
        messagebox.showinfo("Saved", f"Grid saved to\n{path}")

    def _load(self):
        path = filedialog.askopenfilename(filetypes=[("Material Map", "*.matmap"), ("All files", "*.*")])
        if not path:
            return
        try:
            self.grid_data = GridData.load(path)
        except Exception as e:
            messagebox.showerror("Load error", str(e))
            return
        solid_ids = [mid for mid, m in self.materials.items() if m.mat_class == "solid"]
        invalid = self.grid_data.heat_source & ~np.isin(self.grid_data.material_ids, solid_ids)
        if invalid.any():
            self.grid_data.heat_source[invalid] = False
            self.grid_data.heat_power[invalid] = 0.0
            messagebox.showwarning("Heat sources removed",
                                   f"Removed {int(invalid.sum())} heat source(s) on non-solid cells.")
        self._n_var.set(self.grid_data.n)
        self._cs_var.set(str(self.grid_data.cell_size))
        self._update_size_label()
        self._refresh_canvas()
        messagebox.showinfo("Loaded",
                            f"Grid loaded ({self.grid_data.n}\u00d7{self.grid_data.n})\n"
                            f"Cell size: {self.grid_data.cell_size:.6g} m")

if __name__ == "__main__":
    ini = "materials.ini"
    n = 32
    if len(sys.argv) >= 2:
        ini = sys.argv[1]
    if len(sys.argv) >= 3:
        n = int(sys.argv[2])
    if not os.path.isfile(ini):
        print(f"ERROR: INI file '{ini}' not found.")
        sys.exit(1)
    app = MaterialGridEditor(ini_path=ini, grid_n=n)
    app.mainloop()