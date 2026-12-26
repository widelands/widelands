#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["numpy", "pillow", "imagequant"]
# ///
"""Bakes the frames of animations into one small paletted atlas per scale.

usage: bake_animations.py <spec.toml> [--out DIR] [--jobs N] [--tolerance N]

The canvas of an animation is cut into cells. A cell that looks the same in
several frames (or in several animations of the same atlas) is stored once, an
empty cell is not stored at all. The cells are then joined to few, big
rectangles. So a building becomes one static picture plus small patches, and a
ship, where everything moves, becomes tightly cut frames.

Guarantees the engine relies on:
- The rectangles of a frame are drawn in order. Where one covers another one it
  is opaque, so it replaces what is below. This way the static picture needs no
  holes for the patches.
- Every stored rectangle has a border of 1 pixel with its real neighbours, and
  cells are only shared if their neighbours agree too. So bilinear filtering
  shows no seams at any zoom. The bake fails if a border is off by more than
  three times the tolerance.

The mean of all frames that share a cell is stored. It is never further from any
of them than the tolerance.

For each atlas and scale this writes <atlas>_<scale>.png, a paletted image, and
<atlas>_<scale>.lua with the player color strength of each palette entry and
the rectangles of each frame as {atlas x, atlas y, width, height, x, y, ...}.

Spec:
    directory = "where to write, relative to the spec"
    [atlas.<name>.<animation>]
    images = "path/{scale}.png"       # A sprite sheet, or frames if it has a *
    images_4 = "..."                  # Optional, instead of images for scale 4
    columns = 8                       # For sprite sheets
    frames = 60
    hotspot = [48, 70]

"""

import argparse
import glob
import math
import tomllib
from concurrent.futures import ProcessPoolExecutor
from dataclasses import dataclass, field
from pathlib import Path

import imagequant
import numpy as np
from PIL import Image

Image.MAX_IMAGE_PIXELS = None

SCALES = ('0.5', '1', '2', '4')
# Palette entries for the pixels that show the player color, fewest and most.
MASK_COLORS = (16, 96)
# Index of the static picture that all frames of an atlas are compared with.
BASE = 0
# How many frames are tried as the start of a group
SEEDS = 6


@dataclass
class Animation:
    name: str
    pixels: np.ndarray  # frames, height, width, RGBA
    mask: np.ndarray  # frames, height, width
    hotspot: tuple[int, int]


@dataclass
class Stored:
    """A rectangle of one source picture in canvas coordinates."""

    source: int
    x: int
    y: int
    w: int
    h: int
    atlas_x: int = 0
    atlas_y: int = 0


@dataclass
class Layout:
    stored: list[Stored] = field(default_factory=list)
    # For each frame (index into stored, x, y, w, h) in canvas coordinates
    quads: list[list[tuple[int, int, int, int, int]]] = field(default_factory=list)

    def area(self):
        return sum((s.w + 2) * (s.h + 2) for s in self.stored)

    def mean_quads(self):
        return sum(map(len, self.quads)) / len(self.quads)


# Loading


def load_rgba(path):
    pixels = np.asarray(Image.open(path).convert('RGBA')).copy()
    pixels[pixels[..., 3] == 0] = 0
    return pixels


def load_mask(path, shape):
    """The strength as the shader sees it, red * alpha."""
    if not Path(path).exists():
        return np.zeros(shape, np.uint8)
    pixels = np.asarray(Image.open(path).convert('RGBA')).astype(np.uint16)
    return ((pixels[..., 0] * pixels[..., 3] + 127) // 255).astype(np.uint8)


def load_animation(name, spec, scale, root):
    pattern = spec.get(f"images_{scale}", spec['images']).replace('{scale}', scale)
    path = str(root / pattern)
    count = spec['frames']
    if '*' in path:
        files = sorted(f for f in glob.glob(path) if not f.endswith('_pc.png'))
        if not files:
            return None
        if len(files) != count:
            raise ValueError(f"{path}: expected {count} frames, found {len(files)}")
        pixels = np.stack([load_rgba(f) for f in files])
        mask = np.stack([load_mask(f[:-4] + '_pc.png', pixels.shape[1:3]) for f in files])
    else:
        if not Path(path).exists():
            return None
        sheet = load_rgba(path)
        sheet_mask = load_mask(path[:-4] + '_pc.png', sheet.shape[:2])
        columns = spec.get('columns', 1)
        rows = math.ceil(count / columns)
        h, w = sheet.shape[0] // rows, sheet.shape[1] // columns
        if (h * rows, w * columns) != sheet.shape[:2]:
            raise ValueError(f"{path}: size {sheet.shape} does not fit {rows} x {columns}")

        def cut(image):
            cells = ((i // columns * h, i % columns * w) for i in range(count))
            return np.stack([image[y : y + h, x : x + w] for y, x in cells])

        pixels, mask = cut(sheet), cut(sheet_mask)
    mask[pixels[..., 3] == 0] = 0
    hotspot = tuple(math.floor(v * float(scale)) for v in spec['hotspot'])
    return Animation(name, pixels, mask, hotspot)


# Finding the rectangles


def premultiplied(pixels, mask):
    """Five channels in which a difference is as visible as it is big."""
    result = np.empty(pixels.shape[:-1] + (5,), np.int16)
    alpha = pixels[..., 3:].astype(np.uint16)
    result[..., :3] = (pixels[..., :3] * alpha + 127) // 255
    result[..., 3] = pixels[..., 3]
    result[..., 4] = mask
    return result


def most_frequent(frames):
    """For each pixel the value that most of the frames show."""
    key = np.zeros(frames.shape[:-1], np.uint64)
    for channel in range(frames.shape[-1]):
        key = key << np.uint64(8) | frames[..., channel].astype(np.uint64)
    order = np.argsort(key, axis=0)
    ranked = np.take_along_axis(key, order, 0)
    run = np.ones(ranked.shape[1:], np.int32)
    best = run.copy()
    winner = order[0].copy()
    for i in range(1, len(ranked)):
        run = np.where(ranked[i] == ranked[i - 1], run + 1, 1)
        better = run > best
        best[better] = run[better]
        winner[better] = order[i][better]
    return winner


def group(windows, weights, limit):
    """Splits the windows into few groups in which no value varies by more than
    the limit.

    Greedy: the group with the biggest weight first. Returns arrays of indices.

    """
    flat = windows.astype(np.int16)
    if (flat.max(0) - flat.min(0)).max() <= limit:
        return [np.arange(len(flat))]
    distance = np.stack([np.abs(flat - w).max(1) for w in flat])
    near = distance <= limit
    left = np.ones(len(flat), bool)
    groups = []
    while left.any():
        degree = np.where(left, (near & left) @ weights, -1)
        best = 0, None
        for seed in np.argsort(-degree, kind='stable')[:SEEDS]:
            if degree[seed] <= best[0]:
                break
            candidates = np.flatnonzero(near[seed] & left)
            candidates = candidates[np.argsort(distance[seed, candidates], kind='stable')]
            low, high, members = flat[seed], flat[seed], []
            for c in candidates:
                new_low, new_high = np.minimum(low, flat[c]), np.maximum(high, flat[c])
                if (new_high - new_low).max() <= limit:
                    low, high = new_low, new_high
                    members.append(c)
            if weights[members].sum() > best[0]:
                best = weights[members].sum(), np.array(members)
        groups.append(best[1])
        left[best[1]] = False
    return groups


def find_sources(windows, columns, tolerance):
    """For each picture and cell the picture that is shown there, -1 if it is empty.

    windows: pictures, cells, values. Picture BASE is the static picture, it gets the biggest group
    of each cell that fits to its neighbours. Also returns the frames of each group that has several,
    as (cell, source, frames).
    """
    count, cells = windows.shape[:2]
    source = np.full((count, cells), -1, np.int32)
    empty = windows.max(-1) <= tolerance
    empty[BASE] = True
    # Two values that are both this far from their middle can be twice as far apart. A bit less,
    # because the middle is rounded several times.
    limit = max(2 * tolerance - 3, 0)
    groups_of = {}
    for cell in range(cells):
        frames = np.flatnonzero(~empty[:, cell])
        if len(frames) == 0:
            continue
        unique = {}
        for i in frames:
            unique.setdefault(windows[i, cell].tobytes(), []).append(i)
        members = list(unique.values())
        weights = np.array([len(m) for m in members])
        groups = group(windows[[m[0] for m in members], cell], weights, limit)
        groups = [sorted(i for k in g for i in members[k]) for g in groups]
        groups_of[cell] = sorted(groups, key=len, reverse=True)

    shared = []
    static = {}
    for cell in sorted(groups_of, key=lambda c: -len(groups_of[c][0])):
        y, x = divmod(cell, columns)
        around = [
            static[ny * columns + nx]
            for ny in range(y - 1, y + 2)
            for nx in range(max(x - 1, 0), min(x + 2, columns))
            if ny * columns + nx in static
        ]
        for frames in groups_of[cell]:
            if len(frames) == 1:
                source[frames, cell] = frames
                continue
            leader = frames[0]
            # If a frame shows both a cell and its neighbour, then their pixels fit together.
            if cell not in static and all(not near.isdisjoint(frames) for near in around):
                static[cell] = set(frames)
                leader = BASE
            source[frames, cell] = leader
            source[leader, cell] = leader
            shared.append((cell, leader, frames))
    return source, shared


def partition(cells):
    """Splits a set of cells, a 2D bool array, into rectangles (y0, y1, x0,
    x1)."""

    def by_rows(grid):
        result, active = [], {}
        for y in range(len(grid) + 1):
            row = {}
            if y < len(grid):
                edges = np.flatnonzero(np.diff(np.r_[0, grid[y].astype(np.int8), 0]))
                for x0, x1 in zip(edges[::2], edges[1::2]):
                    row[int(x0), int(x1)] = active.get((int(x0), int(x1)), y)
            result += [(y0, y, *run) for run, y0 in active.items() if run not in row]
            active = row
        return result

    if not cells.any():
        return []
    rows = by_rows(cells)
    columns = [(y0, y1, x0, x1) for x0, x1, y0, y1 in by_rows(cells.T)]
    return min(rows, columns, key=len)


def cover(wanted, allowed):
    """Few rectangles (y0, y1, x0, x1) that cover all wanted cells and no cell
    that is not allowed."""
    wanted, allowed = wanted.copy(), allowed | wanted
    result = []
    while wanted.any():
        best = 0, None
        counts = wanted.astype(np.int32)
        for y0 in np.flatnonzero(wanted.any(1)):
            # For each y1 and x1: the wanted cells in the widest allowed rectangle that ends there.
            free = np.logical_and.accumulate(allowed[y0:])
            total = np.cumsum(np.cumsum(counts[y0:], 0) * free, 1)
            before = np.maximum.accumulate(np.where(free, 0, total), 1)
            covered = (total - before) * free
            top = int(covered.max())
            if top > best[0]:
                y, x1 = np.unravel_index(covered.argmax(), covered.shape)
                blocked = np.flatnonzero(~free[y, : x1 + 1])
                x0 = blocked[-1] + 1 if len(blocked) else 0
                best = top, (y0, y0 + y + 1, x0, x1 + 1)
        y0, y1, x0, x1 = best[1]
        inside = wanted[y0:y1, x0:x1]
        ys, xs = np.flatnonzero(inside.any(1)), np.flatnonzero(inside.any(0))
        rect = tuple(int(v) for v in (y0 + ys[0], y0 + ys[-1] + 1, x0 + xs[0], x0 + xs[-1] + 1))
        result.append(rect)
        wanted[rect[0] : rect[1], rect[2] : rect[3]] = False
        allowed[rect[0] : rect[1], rect[2] : rect[3]] = False
    return result


def join(rects, cell, quad_cost):
    """Joins rectangles where storing more pixels is cheaper than one more
    rectangle."""

    def cost(r):
        return ((r[1] - r[0]) * cell + 2) * ((r[3] - r[2]) * cell + 2) + quad_cost

    def union(a, b):
        return min(a[0], b[0]), max(a[1], b[1]), min(a[2], b[2]), max(a[3], b[3])

    def overlap(a, b):
        return a[0] < b[1] and b[0] < a[1] and a[2] < b[3] and b[2] < a[3]

    rects = list(rects)
    while True:
        best = None
        for i, a in enumerate(rects):
            for j in range(i):
                b = rects[j]
                gain = math.inf if overlap(a, b) else cost(a) + cost(b) - cost(union(a, b))
                if gain > 0 and (best is None or gain > best[0]):
                    best = gain, i, j
        if best is None:
            return rects
        _, i, j = best
        joined = union(rects[i], rects[j])
        rects = [r for k, r in enumerate(rects) if k not in (i, j)] + [joined]


def grow(area):
    """Adds the four neighbours of each pixel."""
    result = area.copy()
    result[1:] |= area[:-1]
    result[:-1] |= area[1:]
    result[:, 1:] |= area[:, :-1]
    result[:, :-1] |= area[:, 1:]
    return result


def average_groups(shared, pixels, mask, pictures, columns, cell, tolerance):
    """Stores the mean of each group in its source, so that it is close to all
    of its frames."""

    def store(index, source, frames, border):
        y, x = divmod(index, columns)
        region = np.s_[
            y * cell + 1 - border : (y + 1) * cell + 1 + border,
            x * cell + 1 - border : (x + 1) * cell + 1 + border,
        ]
        values = original[np.array(frames)][:, *region]
        margin = max(tolerance - 1, 0)
        mean = values.mean(0).round().astype(np.int32)
        mean = np.clip(mean, values.max(0) - margin, values.min(0) + margin).clip(0, 255)
        alpha = mean[..., 3:4]
        color = np.where(alpha > 0, (mean[..., :3] * 255 + alpha // 2) // np.maximum(alpha, 1), 0)
        pixels[source][region] = np.concatenate([color.clip(0, 255), alpha], -1).astype(np.uint8)
        mask[source][region] = np.where(alpha[..., 0] > 0, mean[..., 4], 0)
        pictures[source][region] = premultiplied(pixels[source][region], mask[source][region])

    original = pictures.copy()
    # The static picture is no real frame. Where a neighbour is not part of it, it still needs the
    # border that the frames have there.
    for index, source, frames in shared:
        if source == BASE:
            store(index, source, frames, 1)
    for index, source, frames in shared:
        store(index, source, frames, 0)
    return original


def make_layout(pixels, mask, cell, tolerance, quad_cost):
    """pixels: static picture and frames, padded by 1, size a multiple of cell. Changes them."""
    pictures = premultiplied(pixels, mask)
    count, height, width = pictures.shape[:3]
    rows, columns = (height - 2) // cell, (width - 2) // cell
    windows = np.empty((count, rows * columns, (cell + 2) ** 2 * 5), np.uint8)
    for y in range(rows):
        for x in range(columns):
            window = pictures[:, y * cell : (y + 1) * cell + 2, x * cell : (x + 1) * cell + 2]
            windows[:, y * columns + x] = window.reshape(count, -1)
    source, shared = find_sources(windows, columns, tolerance)
    transparent = (windows.max(-1) == 0).reshape(count, rows, columns)
    del windows
    original = average_groups(shared, pixels, mask, pictures, columns, cell, tolerance)
    source = source.reshape(count, rows, columns)
    for i in np.unique(source[source >= 0]):
        transparent[i] &= source[i] != i

    # Reusing scraps of other frames costs rectangles in every draw, an own copy only pixels.
    for i in range(1, count):
        for leader in np.unique(source[i]):
            if leader in (-1, BASE, i):
                continue
            for r in partition(source[i] == leader):
                if (r[1] - r[0]) * (r[3] - r[2]) * cell**2 < quad_cost:
                    source[i, r[0] : r[1], r[2] : r[3]] = i

    layout = Layout()
    # For each picture its rectangles in cells and their index in layout.stored
    rects_of = []
    static = source[BASE] == BASE
    below = np.zeros((height, width), bool)  # Where the static picture shows something

    def store(i, x0, y0, x1, y1):
        layout.stored.append(Stored(i, int(x0), int(y0), int(x1 - x0), int(y1 - y0)))
        return len(layout.stored) - 1

    # Cells of each picture that can be drawn over the static picture
    overlays = np.zeros((count, rows, columns), bool)
    for i in range(count):
        rects = []
        for r in join(partition(source[i] == i), cell, quad_cost):
            top, left = r[0] * cell, r[2] * cell
            region = np.s_[top : r[1] * cell + 2, left : r[3] * cell + 2]
            content = pictures[i][region]
            inner = np.s_[top + 1 : r[1] * cell + 1, left + 1 : r[3] * cell + 1]
            if i != BASE and (
                static[r[0] : r[1], r[2] : r[3]].any()
                and ((content[..., 3] == 255) | ~below[region]).all()
            ):
                # Opaque, or nothing is below: draw it over the static picture. So it only needs
                # the part that differs from it, in any of the frames that show it.
                users = np.flatnonzero((source[:, r[0] : r[1], r[2] : r[3]] == i).any((1, 2)))
                # Padded by 1 like the region
                changed = np.zeros(content.shape[:2], bool)
                for j in users:
                    where = (source[j, r[0] : r[1], r[2] : r[3]] == i) | (j == i)
                    where = grow(np.pad(where.repeat(cell, 0).repeat(cell, 1), 1))
                    differs = (
                        np.abs(original[j][region] - pictures[BASE][region]).max(-1) > tolerance
                    )
                    changed |= where & differs
                unknown = ~static[r[0] : r[1], r[2] : r[3]]
                unknown = np.pad(unknown.repeat(cell, 0).repeat(cell, 1), 1)
                changed |= unknown & (content[..., 3] > 0)
                # The pixels next to a change belong to the patch too, so that filtering gives the
                # same on both sides of its edge.
                changed = grow(changed)[1:-1, 1:-1]
                ys, xs = np.flatnonzero(changed.any(1)), np.flatnonzero(changed.any(0))
                if len(ys):
                    index = store(i, left + xs[0], top + ys[0], left + xs[-1] + 1, top + ys[-1] + 1)
                    rects.append((r, index))
                overlays[i, r[0] : r[1], r[2] : r[3]] = True
                continue
            ys = np.flatnonzero(content[..., 3].any(1))
            xs = np.flatnonzero(content[..., 3].any(0))
            if len(ys) == 0:
                continue
            # One transparent pixel around the content, for smooth edges.
            y0, y1 = max(ys[0] - 2, 0), min(ys[-1] + 1, (r[1] - r[0]) * cell)
            x0, x1 = max(xs[0] - 2, 0), min(xs[-1] + 1, (r[3] - r[2]) * cell)
            rects.append((r, store(i, left + x0, top + y0, left + x1, top + y1)))
            if i == BASE:
                below[region] |= content[..., 3] > 0
        rects_of.append(rects)

    def add_quad(quads, rect, index):
        s = layout.stored[index]
        y0, y1 = max(rect[0] * cell, s.y), min(rect[1] * cell, s.y + s.h)
        x0, x1 = max(rect[2] * cell, s.x), min(rect[3] * cell, s.x + s.w)
        if y0 < y1 and x0 < x1:
            quads.append((index, x0, y0, x1 - x0, y1 - y0))

    for i in range(1, count):
        patches = []
        todo = source[i] >= 0
        free = transparent[i].copy()
        over = np.zeros_like(todo)
        for r, index in rects_of[i]:
            add_quad(patches, r, index)
        # They cover all their cells, also those that belong to others, if they are not trimmed.
        own = overlays[i].copy()
        for r, _ in rects_of[i]:
            own[r[0] : r[1], r[2] : r[3]] = True
        todo &= ~own
        free &= ~own
        over |= overlays[i]
        for leader in np.unique(source[i][todo]):
            if leader == BASE:
                continue
            wanted = todo & (source[i] == leader)
            over |= wanted & overlays[leader]
            for r, index in rects_of[leader]:
                inside = np.zeros_like(wanted)
                inside[r[0] : r[1], r[2] : r[3]] = True
                allowed = free & transparent[leader] & inside
                for piece in cover(wanted & inside, allowed):
                    add_quad(patches, piece, index)
                    free[piece[0] : piece[1], piece[2] : piece[3]] = False
            todo &= ~wanted
        # What is drawn over the static picture hides it completely. So it needs no holes there.
        hidden = np.zeros((rows * cell, columns * cell), bool)
        for index, x, y, w, h in patches:
            hidden[y : y + h, x : x + w] = True
        hidden = hidden.reshape(rows, cell, columns, cell).all((1, 3))
        wanted = (todo & (source[i] == BASE)) | (over & static & ~hidden)
        quads = []
        for r, index in rects_of[BASE]:
            inside = np.zeros_like(wanted)
            inside[r[0] : r[1], r[2] : r[3]] = True
            allowed = inside & (over & (static | hidden) | free & transparent[BASE])
            for piece in cover(wanted & inside, allowed):
                add_quad(quads, piece, index)
        layout.quads.append(quads + patches)

    # The trimmed frames drop rectangles nobody uses.
    used = sorted({q[0] for quads in layout.quads for q in quads})
    index = {old: new for new, old in enumerate(used)}
    layout.stored = [layout.stored[i] for i in used]
    layout.quads = [[(index[q[0]], *q[1:]) for q in quads] for quads in layout.quads]
    return layout


# Writing the atlas


def pack(sizes):
    """Places rectangles, returns their positions and the size of the smallest
    atlas found."""
    order = sorted(range(len(sizes)), key=lambda i: (-sizes[i][1], -sizes[i][0]))
    total = sum(w * h for w, h in sizes)
    widest = max(w for w, _ in sizes)
    best = None
    for factor in np.linspace(0.8, 1.8, 21):
        limit = max(widest, int(math.sqrt(total) * factor))
        skyline = [(0, 0, limit)]  # x, y, width
        positions = [None] * len(sizes)
        height = 0
        for i in order:
            w, h = sizes[i]
            place = None
            for k, (x, _, _) in enumerate(skyline):
                if x + w > limit:
                    break
                y, j = 0, k
                while j < len(skyline) and skyline[j][0] < x + w:
                    y = max(y, skyline[j][1])
                    j += 1
                if place is None or y + h < place[0]:
                    place = y + h, x, y
            top, x, y = place
            positions[i] = x, y
            height = max(height, top)
            line = []
            for sx, sy, sw in skyline:
                if sx < x:
                    line.append((sx, sy, min(sw, x - sx)))
                if sx + sw > x + w:
                    start = max(sx, x + w)
                    line.append((start, sy, sx + sw - start))
            line.append((x, top, w))
            line.sort()
            skyline = [line[0]]
            for sx, sy, sw in line[1:]:
                px, py, pw = skyline[-1]
                if py == sy:
                    skyline[-1] = px, py, pw + sw
                else:
                    skyline.append((sx, sy, sw))
        width = max(p[0] + s[0] for p, s in zip(positions, sizes))
        if best is None or width * height < best[1] * best[2]:
            best = positions, width, height
    return best


def nearest_center(points, centers):
    result = np.empty(len(points), np.int64)
    for start in range(0, len(points), 1 << 16):
        chunk = points[start : start + (1 << 16)]
        # Squared distance without the part that is the same for all centers.
        distance = (centers**2).sum(1) - 2 * chunk @ centers.T
        result[start : start + len(chunk)] = distance.argmin(1)
    return result


def cluster(values, weights, count):
    """Weighted k-means."""
    if len(values) <= count:
        return values
    points = values.astype(np.float32)
    order = np.argsort(points @ np.array([0.3, 0.6, 0.1, 1, 1], np.float32))
    centers = points[order[np.linspace(0, len(order) - 1, count).astype(int)]]
    for _ in range(20):
        nearest = nearest_center(points, centers)
        for k in range(count):
            chosen = nearest == k
            if chosen.any():
                centers[k] = np.average(points[chosen], axis=0, weights=weights[chosen])
    return centers.round().astype(np.uint8)


def quantize_part(pixels, wanted, visible_often, colors, dithering):
    """Quantizes only the wanted pixels.

    Returns indices for the whole picture and the palette.

    """
    height, width = wanted.shape
    part = np.where(wanted[..., None], pixels, 0).astype(np.uint8)
    # What more frames show counts more for the choice of the colors.
    extra = [part[wanted & (visible_often >= n)] for n in range(2, visible_often.max() + 1)]
    extra = np.concatenate(extra or [np.zeros((0, 4), np.uint8)])
    rows = math.ceil(len(extra) / width)
    padded = np.zeros((rows * width, 4), np.uint8)
    padded[: len(extra)] = extra
    data, raw = imagequant.quantize_raw_rgba_bytes(
        part.tobytes() + padded.tobytes(),
        width,
        height + rows,
        dithering_level=dithering,
        max_colors=colors,
    )
    indices = np.frombuffer(data, np.uint8).reshape(-1, width)[:height]
    palette = np.array(raw, np.uint8).reshape(-1, 4)[: indices.max() + 1]
    return indices, palette


def quantize(pixels, mask, visible_often, dithering):
    """Returns indices, palette (n x RGBA) and the player color strength of
    each entry."""
    masked = mask > 0
    # imagequant knows nothing about strengths, so it only gets the pixels that have the full one.
    full = (mask == 255) & (pixels[..., 3] == 255)
    partial = masked & ~full
    share = masked.sum() / (pixels[..., 3] > 0).sum()
    count = max(
        int(np.clip(256 * share, *MASK_COLORS)),
        # Unused entries are free, for example if the input already has a palette.
        256 - len(np.unique(pixels[~masked].view(np.uint32))),
    )
    parts = []
    if partial.any():
        joint = np.concatenate([pixels[partial], mask[partial][:, None]], 1)
        values, weights = np.unique(joint, axis=0, return_counts=True)
        centers = cluster(values, weights, max(1, count // 3) if full.any() else count)
        nearest = nearest_center(joint.astype(np.float32), centers.astype(np.float32))
        parts.append((partial, nearest, centers[:, :4], np.maximum(centers[:, 4], 1)))
        count -= len(centers)
    if full.any():
        indices, palette = quantize_part(pixels, full, visible_often, count, dithering)
        parts.append((full, indices[full], palette, np.full(len(palette), 255, np.uint8)))
    colors = 256 - sum(len(p[2]) for p in parts)
    indices, palette = quantize_part(pixels, ~masked, visible_often, colors, dithering)
    indices, strength = indices.copy(), np.zeros(len(palette), np.uint8)
    for where, part, colors, strengths in parts:
        indices[where] = len(palette) + part
        palette = np.concatenate([palette, colors])
        strength = np.concatenate([strength, strengths])
    palette[palette[:, 3] >= 250, 3] = 255
    return indices, palette, strength


def write_lua(path, strength, animations, layout):
    lines = ['-- Generated by utils/bake/bake_animations.py, do not edit.', 'return {']
    if strength.any():
        lines.append(f"   playercolor = {{ {', '.join(map(str, strength))} }},")
    lines.append('   animations = {')
    frame = 0
    for animation, dx, dy in animations:
        count, height, width = animation.mask.shape
        lines += [
            f"      {animation.name} = {{",
            f"         width = {width},",
            f"         height = {height},",
            '         frames = {',
        ]
        for quads in layout.quads[frame : frame + count]:
            numbers = []
            for index, x, y, w, h in quads:
                s = layout.stored[index]
                numbers += [s.atlas_x + x - s.x, s.atlas_y + y - s.y, w, h, x - dx, y - dy]
            lines.append(f"            {{ {', '.join(map(str, numbers))} }},")
        frame += count
        lines += ['         },', '      },']
    lines += ['   },', '}', '']
    path.write_text('\n'.join(lines))


def rebuild(indices, palette, strength, layout, dx, dy, first, shape, exact):
    """The frames of one animation, the way the engine draws them."""
    pixels = np.zeros(shape + (4,), np.uint8)
    mask = np.zeros(shape, np.uint8)
    for i in range(shape[0]):
        for index, x, y, w, h in layout.quads[first + i]:
            s = layout.stored[index]
            ax, ay = s.atlas_x + x - s.x, s.atlas_y + y - s.y
            part = indices[ay : ay + h, ax : ax + w]
            # The padding of the canvas is outside of the frame.
            y0, x0 = max(y - dy, 0), max(x - dx, 0)
            y1, x1 = min(y - dy + h, shape[1]), min(x - dx + w, shape[2])
            part = part[y0 - y + dy : y1 - y + dy, x0 - x + dx : x1 - x + dx]
            new, below = palette[part], pixels[i, y0:y1, x0:x1]
            covers = (new[..., 3] < 255) & (below[..., 3] > 0)
            if exact and covers.any():
                raise AssertionError('A transparent rectangle covers another one')
            # Only the palette can make opaque pixels slightly transparent. What is below shines
            # through, it is opaque.
            alpha = new[..., 3:].astype(np.uint16)
            blended = (new * alpha + below * (255 - alpha) + 127) // 255
            blended[..., 3] = np.maximum(new[..., 3], below[..., 3])
            pixels[i, y0:y1, x0:x1] = np.where(covers[..., None], blended, new)
            mask[i, y0:y1, x0:x1] = strength[part]
    return pixels, mask


def worst_seam(atlas, atlas_mask, original, layout, dx, dy, first):
    """How far the pixels around each rectangle in the atlas are from the real
    neighbours."""
    worst = 0
    count, height, width = original.shape[:3]
    for i in range(count):
        frame = np.zeros((height + 2, width + 2, 5), np.int16)
        frame[1:-1, 1:-1] = original[i]
        quads = layout.quads[first + i]
        owner = np.full((height + 2, width + 2), -1, np.int32)
        for number, (_, x, y, w, h) in enumerate(quads):
            x0, y0 = max(x - dx + 1, 0), max(y - dy + 1, 0)
            owner[y0 : max(y - dy + 1 + h, 0), x0 : max(x - dx + 1 + w, 0)] = number
        for number, (index, x, y, w, h) in enumerate(quads):
            s = layout.stored[index]
            ax, ay = s.atlas_x + x - s.x, s.atlas_y + y - s.y
            fx, fy = x - dx + 1, y - dy + 1  # In the frame that is padded by 1
            for along_x, inner, outer in (
                (True, 0, -1),
                (True, h - 1, h),
                (False, 0, -1),
                (False, w - 1, w),
            ):
                along = np.arange(w if along_x else h)
                ix, iy = (along, np.full_like(along, inner))[:: 1 if along_x else -1]
                ox, oy = (along, np.full_like(along, outer))[:: 1 if along_x else -1]
                inside = (fx + ox >= 0) & (fx + ox < width + 2) & (fy + oy >= 0)
                inside &= (fy + oy < height + 2) & (fx + ix >= 0) & (fx + ix < width + 2)
                inside &= (fy + iy >= 0) & (fy + iy < height + 2)
                ix, iy, ox, oy = ix[inside], iy[inside], ox[inside], oy[inside]
                visible = owner[fy + iy, fx + ix] == number
                ix, iy, ox, oy = ix[visible], iy[visible], ox[visible], oy[visible]
                if len(ix):
                    there = premultiplied(atlas[ay + oy, ax + ox], atlas_mask[ay + oy, ax + ox])
                    worst = max(worst, int(np.abs(there - frame[fy + oy, fx + ox]).max()))
    return worst


def psnr(a, b, visible):
    error = ((a.astype(np.float32) - b)[visible] ** 2).mean() if visible.any() else 0
    return 10 * math.log10(255**2 / max(error, 1e-6))


def align(animations, positions, tolerance, reach):
    """Shifts animations by some pixels to where most of their pixels agree
    with another one.

    Hotspots are whole pixels of scale 1, so the same building can be at
    slightly different places.

    """
    order = sorted(range(len(animations)), key=lambda i: -len(animations[i].mask))
    pictures = [premultiplied(a.pixels[0], a.mask[0]) for a in animations]
    result = list(positions)
    random = np.random.default_rng(0)
    for number, i in enumerate(order[1:], 1):
        ys, xs = np.nonzero(pictures[i][..., 3] > tolerance)
        if len(ys) == 0:
            continue
        chosen = random.choice(len(ys), min(len(ys), 4000), replace=False)
        ys, xs = ys[chosen], xs[chosen]
        values = pictures[i][ys, xs]
        best = 0, positions[i]
        for j in order[:number]:
            other = pictures[j]
            for dy in range(-reach, reach + 1):
                for dx in range(-reach, reach + 1):
                    x, y = positions[i][0] + dx, positions[i][1] + dy
                    oy, ox = ys + y - result[j][1], xs + x - result[j][0]
                    valid = (oy >= 0) & (oy < other.shape[0]) & (ox >= 0) & (ox < other.shape[1])
                    same = np.abs(other[oy[valid], ox[valid]] - values[valid]).max(-1) <= tolerance
                    # No shift without a clear reason.
                    score = np.count_nonzero(same) - (abs(dx) + abs(dy)) * 0.01
                    if score > best[0]:
                        best = score, (x, y)
        result[i] = best[1]
    left, top = min(x for x, _ in result), min(y for _, y in result)
    return [(x - left, y - top) for x, y in result]


def bake(name, specs, scale, root, out, tolerance, dithering, quad_cost):
    animations = [load_animation(key, spec, scale, root) for key, spec in specs.items()]
    if any(a is None for a in animations):
        if all(a is None for a in animations):
            return None
        raise ValueError(f"{name}: some animations have no images for scale {scale}")
    quad_cost = quad_cost * float(scale) ** 2

    # One canvas for all, with the hotspots on top of each other, or close to that.
    left = max(a.hotspot[0] for a in animations)
    top = max(a.hotspot[1] for a in animations)
    positions = [(left - a.hotspot[0], top - a.hotspot[1]) for a in animations]
    positions = align(animations, positions, tolerance, math.ceil(4 * float(scale)))
    placed = [(a, *position) for a, position in zip(animations, positions)]
    width = max(dx + a.mask.shape[2] for a, dx, _ in placed)
    height = max(dy + a.mask.shape[1] for a, _, dy in placed)
    count = sum(len(a.mask) for a in animations)
    best = None
    for cell in {'0.5': (4, 8), '1': (4, 8, 16), '2': (8, 16, 32), '4': (8, 16, 32)}[scale]:
        # Padded by 1, a multiple of the cell inside of it.
        size = tuple(math.ceil(v / cell) * cell + 2 for v in (height, width))
        pixels = np.zeros((count + 1, *size, 4), np.uint8)
        mask = np.zeros((count + 1, *size), np.uint8)
        frame = 1
        for a, dx, dy in placed:
            n, h, w = a.mask.shape
            region = np.s_[frame : frame + n, dy + 1 : dy + 1 + h, dx + 1 : dx + 1 + w]
            pixels[region], mask[region] = a.pixels, a.mask
            frame += n
        winner = most_frequent(premultiplied(pixels[1:], mask[1:]))[None]
        pixels[BASE] = np.take_along_axis(pixels[1:], winner[..., None], 0)[0]
        mask[BASE] = np.take_along_axis(mask[1:], winner, 0)[0]
        layout = make_layout(pixels, mask, cell, tolerance, quad_cost)
        # A quad per frame may cost at most 1% more pixels.
        score = layout.area() * (1 + 0.01 * layout.mean_quads())
        if best is None or score < best[0]:
            best = score, cell, layout, pixels, mask
    _, cell, layout, pixels, mask = best

    positions, atlas_w, atlas_h = pack([(s.w + 2, s.h + 2) for s in layout.stored])
    atlas = np.zeros((atlas_h, atlas_w, 4), np.uint8)
    atlas_mask = np.zeros((atlas_h, atlas_w), np.uint8)
    drawn = np.zeros(len(layout.stored))
    for quads in layout.quads:
        for index, _, _, w, h in quads:
            drawn[index] += w * h
    visible_often = np.ones((atlas_h, atlas_w), np.int32)
    for s, (x, y), total in zip(layout.stored, positions, drawn):
        s.atlas_x, s.atlas_y = x + 1, y + 1
        source = np.s_[s.source, s.y : s.y + s.h + 2, s.x : s.x + s.w + 2]
        atlas[y : y + s.h + 2, x : x + s.w + 2] = pixels[source]
        atlas_mask[y : y + s.h + 2, x : x + s.w + 2] = mask[source]
        visible_often[y : y + s.h + 2, x : x + s.w + 2] = np.clip(round(total / (s.w * s.h)), 1, 8)
    indices, palette, strength = quantize(atlas, atlas_mask, visible_often, dithering)

    image = Image.fromarray(indices, 'P')
    image.putpalette(palette[:, :3].tobytes())
    target = out / f"{name}_{scale}.png"
    image.save(target, optimize=True, transparency=palette[:, 3].tobytes())
    write_lua(target.with_suffix('.lua'), strength, placed, layout)

    # How far is the result from the original, with and without the palette?
    exact, final, seams = [], [], []
    frame = 0
    numbers = np.arange(atlas_h * atlas_w).reshape(atlas_h, atlas_w)
    for a, dx, dy in placed:
        shape = a.mask.shape
        visible = a.pixels[..., 3] > 0
        original = premultiplied(a.pixels, a.mask)
        baked = premultiplied(
            *rebuild(
                numbers,
                atlas.reshape(-1, 4),
                atlas_mask.reshape(-1),
                layout,
                dx,
                dy,
                frame,
                shape,
                True,
            )
        )
        worst = int(np.abs(baked - original).max())
        if worst > tolerance:
            raise AssertionError(f"{a.name}: baked frames differ by {worst}")
        seam = worst_seam(atlas, atlas_mask, original, layout, dx, dy, frame)
        # A mean is this far from its frames at most, and they are twice as far from each other.
        if seam > 3 * tolerance:
            raise AssertionError(f"{a.name}: seams differ by {seam}")
        seams.append(seam)
        exact.append((psnr(baked[..., :4], original[..., :4], visible), worst))
        shown = premultiplied(
            *rebuild(indices, palette, strength, layout, dx, dy, frame, shape, False)
        )
        final.append(psnr(shown[..., :4], original[..., :4], visible))
        frame += len(a.mask)
    original_area = sum(a.mask.size for a in animations)
    return dict(
        atlas=name,
        scale=scale,
        cell=cell,
        frames=count,
        size=f"{atlas_w}x{atlas_h}",
        area=atlas_w * atlas_h,
        original=original_area,
        quads=layout.mean_quads(),
        most_quads=max(map(len, layout.quads)),
        baked=min(e[0] for e in exact),
        worst=max(e[1] for e in exact),
        seam=max(seams),
        final=min(final),
        bytes=target.stat().st_size + target.with_suffix('.lua').stat().st_size,
    )


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument('spec', type=Path)
    parser.add_argument('--out', type=Path, help='instead of the directory in the spec')
    parser.add_argument('--jobs', type=int, default=6)
    parser.add_argument(
        '--tolerance', type=int, default=6, help='difference (of 255) that counts as the same'
    )
    parser.add_argument('--dithering', type=float, default=1.0)
    parser.add_argument(
        '--quad-cost',
        type=float,
        default=64,
        help='pixels at scale 1 worth storing to draw one rectangle less',
    )
    args = parser.parse_args()

    spec = tomllib.loads(args.spec.read_text())
    root = args.spec.resolve().parent
    out = args.out or root / spec['directory']
    out.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor(args.jobs) as pool:
        jobs = [
            pool.submit(
                bake,
                name,
                specs,
                scale,
                root,
                out,
                args.tolerance,
                args.dithering,
                args.quad_cost,
            )
            for scale in reversed(SCALES)
            for name, specs in spec['atlas'].items()
        ]
        results = [r for r in (job.result() for job in jobs) if r]

    print(
        f"{'atlas':10} {'scale':>5} {'cell':>4} {'frames':>6} {'size':>10} {'area':>5} "
        f"{'rects/frame':>11} {'max':>3} {'baked dB':>8} {'worst':>5} {'seam':>4} {'palette dB':>10} "
        f"{'today MB':>8} {'baked MB':>8} {'disk kB':>7}"
    )
    for r in results:
        print(
            f"{r['atlas']:10} {r['scale']:>5} {r['cell']:4} {r['frames']:6} {r['size']:>10} "
            f"{r['area'] / r['original']:5.0%} {r['quads']:11.1f} {r['most_quads']:3} "
            f"{r['baked']:8.1f} {r['worst']:5} {r['seam']:4} {r['final']:10.1f} "
            f"{r['original'] * 8 / 1e6:8.1f} {r['area'] / 1e6:8.2f} {r['bytes'] / 1e3:7.0f}"
        )


if __name__ == '__main__':
    main()
