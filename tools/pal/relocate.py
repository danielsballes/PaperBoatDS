"""Find where each US asset lives in the PAL ROM by looking for its bytes.

The PAL release recompiled the code, so assets inside code segments move by
amounts that change from one segment to the next and even inside one segment.
Arithmetic on the splat segment table can't follow that, but the asset bytes
themselves rarely changed: a texture, a vertex list or a map file is the same
data at a new address. So for each asset this module takes its bytes from the
US ROM and searches for them in the PAL ROM, close to where the previous asset
landed. A hit both relocates and verifies the asset.

Display lists hold addresses, which differ between the two builds, so they are
matched with those address words masked out.
"""

from __future__ import annotations

import bisect
import re
from dataclasses import dataclass, field

# Bytes per texel for each texture format.
TEXEL_BYTES = {
    "I4": 0.5,
    "IA4": 0.5,
    "CI4": 0.5,
    "I8": 1,
    "IA8": 1,
    "CI8": 1,
    "RGBA16": 2,
    "IA16": 2,
    "RGBA32": 4,
}

# F3DEX2 commands whose second word is an address: G_VTX, G_MTX, G_MOVEWORD,
# G_MOVEMEM, G_DL, G_RDPHALF_1, G_SETTIMG, G_SETZIMG and G_SETCIMG.
ADDRESS_COMMANDS = frozenset({0x01, 0xDA, 0xDB, 0xDC, 0xDE, 0xE1, 0xFD, 0xFE, 0xFF})
G_ENDDL = 0xDF
YAY0_MAGIC = b"Yay0"

# Assets with no size in the YAML and no size rule are fingerprinted with the
# bytes up to the next asset, capped here, then with shorter prefixes if the
# full window doesn't match (it may run past the end of a file into bytes that
# differ between the two ROMs).
GUESSED_SIZES = (0x400, 0x100, 0x40)
# Below this, a short pattern can match by chance far from where it belongs.
MIN_FAR_SEARCH = 32
NEAR_WINDOW = 0x40000
# Every asset found in PAL kept its address modulo 8; 4 is enough to reject
# chance matches at odd places.
ALIGNMENT = 4


def asset_size(entry: dict, rom: bytes, start: int) -> int | None:
    """The asset's size in bytes, when the YAML or its type defines it."""
    kind = entry.get("type")
    if rom[start : start + 4] == YAY0_MAGIC:
        # Compressed: the YAML's size is the decompressed one.
        return None
    if isinstance(entry.get("size"), int):
        return entry["size"]
    if kind == "TEXTURE":
        if entry.get("format") == "TLUT":
            return entry["colors"] * 2
        texel = TEXEL_BYTES.get(str(entry.get("format")))
        if texel is None or "width" not in entry or "height" not in entry:
            return None
        return int(entry["width"] * entry["height"] * texel)
    if kind == "VTX":
        return entry["count"] * 16
    if kind == "VEC3S":
        return entry["count"] * 6
    if kind == "MTX":
        return 64
    if kind == "GFX":
        return display_list_size(rom, start)
    return None


def display_list_size(rom: bytes, start: int, limit: int = 0x10000) -> int | None:
    """Bytes up to and including the first G_ENDDL, or None if there is none."""
    pos = start
    while pos + 8 <= len(rom) and pos - start < limit:
        if rom[pos] == G_ENDDL:
            return pos + 8 - start
        pos += 8
    return None


def display_list_pattern(data: bytes) -> re.Pattern:
    """A pattern for a display list that ignores the addresses it holds."""
    parts = []
    for pos in range(0, len(data) - len(data) % 8, 8):
        command = data[pos : pos + 8]
        if command[0] in ADDRESS_COMMANDS:
            parts.append(re.escape(command[:4]) + b"[\\s\\S]{4}")
        else:
            parts.append(re.escape(command))
    parts.append(re.escape(data[len(data) - len(data) % 8 :]))
    return re.compile(b"".join(parts))


def address_words(us: bytes, pal: bytes) -> list[tuple[int, int]]:
    """(US address, PAL address) for each address command of a matched display list."""
    pairs = []
    for pos in range(0, min(len(us), len(pal)) - 7, 8):
        if us[pos] in ADDRESS_COMMANDS:
            pairs.append((int.from_bytes(us[pos + 4 : pos + 8], "big"), int.from_bytes(pal[pos + 4 : pos + 8], "big")))
    return pairs


@dataclass
class Needle:
    """What to look for: plain bytes, or a pattern when some words may differ."""

    data: bytes
    pattern: re.Pattern | None = None
    # Address modulo ALIGNMENT a match must have: assets keep their alignment.
    phase: int | None = None

    @staticmethod
    def for_asset(kind: str | None, data: bytes, us: int | None = None) -> Needle:
        phase = None if us is None else us % ALIGNMENT
        if kind == "GFX":
            return Needle(data, display_list_pattern(data), phase)
        return Needle(data, None, phase)

    def _aligned(self, pos: int) -> bool:
        return self.phase is None or pos % ALIGNMENT == self.phase

    def matches_at(self, rom: bytes, pos: int) -> bool:
        if pos < 0 or pos + len(self.data) > len(rom) or not self._aligned(pos):
            return False
        if self.pattern is None:
            return rom[pos : pos + len(self.data)] == self.data
        return self.pattern.match(rom, pos) is not None

    def find_all(self, rom: bytes, lo: int, hi: int, limit: int = 256) -> list[int]:
        """Match starts in [lo, hi], up to `limit` of them."""
        lo, end = max(0, lo), min(len(rom), hi + len(self.data))
        found: list[int] = []
        if self.pattern is not None:
            pos = lo
            while len(found) < limit:
                match = self.pattern.search(rom, pos, end)
                if match is None:
                    break
                if self._aligned(match.start()):
                    found.append(match.start())
                pos = match.start() + 1
            return found
        pos = rom.find(self.data, lo, end)
        while pos >= 0 and len(found) < limit:
            if self._aligned(pos):
                found.append(pos)
            pos = rom.find(self.data, pos + 1, end)
        return found

    def nearest_between(self, rom: bytes, lo: int, hi: int, predicted: int) -> int | None:
        """The match in [lo, hi] closest to `predicted`, searching outwards."""
        reach = 0x100
        while True:
            start, end = max(lo, predicted - reach), min(hi, predicted + reach)
            hits = self.find_all(rom, start, end, limit=1 << 16)
            if hits:
                return min(hits, key=lambda pos: abs(pos - predicted))
            if start <= lo and end >= hi:
                return None
            reach *= 16

    def count(self, rom: bytes, expected: int, window: int, limit: int = 2) -> int:
        """How many matches there are within `window` bytes of `expected`, up to `limit`."""
        return len(self.find_all(rom, expected - window, expected + window, limit))

    def find_nearest(self, rom: bytes, expected: int, window: int) -> int | None:
        """The match closest to `expected` within `window` bytes either side."""
        return self.nearest_between(rom, expected - window, expected + window, expected)


class Status:
    FOUND = "found"  # identical bytes (or display list with only addresses changed)
    CHANGED = "changed"  # bytes differ, placed by its neighbours
    MISSING = "missing"  # not found and no way to place it


@dataclass
class Asset:
    """One asset to relocate, identified by its file and YAML key."""

    file: str
    key: str
    entry: dict
    us: int  # ROM address in the US ROM
    size: int | None = None  # None: guessed from the next asset
    pal: int | None = None
    status: str | None = None
    size_used: int = 0
    needles: list = field(default_factory=list, repr=False)

    @property
    def at(self) -> int:
        """`pal`, for an asset known to be placed."""
        assert self.pal is not None, f"{self.file}: {self.key} isn't placed"
        return self.pal


@dataclass
class Locator:
    """Relocates assets in US ROM order, following the delta as it drifts.

    1. Each asset is searched for near where the previous one landed. It is
       placed by a match that moved exactly as much as the previous asset of
       its file, or by the only match in the search window.
    2. An asset whose bytes appear several times nearby (zeros, a repeated
       palette) is placed where its neighbours in the file say it should be,
       if its bytes are there.
    3. An asset whose bytes are nowhere keeps its place next to neighbours that
       moved together (a redrawn texture of the same size), or is missing.
    """

    us_rom: bytes
    pal_rom: bytes
    near_window: int = NEAR_WINDOW

    def _needles(self, asset: Asset, next_start: int | None) -> list[Needle]:
        kind = asset.entry.get("type")
        if asset.size is not None:
            sizes = [asset.size]
        else:
            room = (next_start - asset.us) if next_start else GUESSED_SIZES[0]
            sizes = sorted({min(room, size) for size in GUESSED_SIZES if min(room, size) > 0}, reverse=True)
        needles = [Needle.for_asset(kind, self.us_rom[asset.us : asset.us + size], asset.us) for size in sizes]
        return [needle for needle in needles if needle.data]

    def locate_all(self, assets: list[Asset]) -> None:
        assets.sort(key=lambda asset: asset.us)
        starts = sorted({asset.us for asset in assets})
        delta = 0
        file_delta: dict[str, int] = {}
        for asset in assets:
            if asset.pal is not None:
                # Already placed (by name, see mapfs.py).
                delta = file_delta[asset.file] = asset.pal - asset.us
                continue
            following = bisect.bisect_right(starts, asset.us)
            asset.needles = self._needles(asset, starts[following] if following < len(starts) else None)
            same = file_delta.get(asset.file)
            for needle in asset.needles:
                hit: int | None
                if same is not None and needle.matches_at(self.pal_rom, asset.us + same):
                    hit = asset.us + same
                else:
                    hit = self._search(needle, asset.us, delta)
                    if hit is None:
                        continue
                    if needle.count(self.pal_rom, hit, self.near_window) > 1:
                        break  # ambiguous: step 2
                self._place(asset, hit, needle)
                delta = file_delta[asset.file] = hit - asset.us
                break
        groups: dict[str, list[Asset]] = {}
        for asset in assets:
            groups.setdefault(asset.file, []).append(asset)
        for group in groups.values():
            self._place_by_neighbours(group, assets)
        for group in groups.values():
            _place_changed(group)

    def _search(self, needle: Needle, us: int, delta: int) -> int | None:
        expected = us + delta
        if needle.matches_at(self.pal_rom, expected):
            return expected
        hit = needle.find_nearest(self.pal_rom, expected, self.near_window)
        if hit is None and len(needle.data) >= MIN_FAR_SEARCH:
            hit = needle.find_nearest(self.pal_rom, expected, len(self.pal_rom))
        return hit

    @staticmethod
    def _place(asset: Asset, pal: int, needle: Needle) -> None:
        asset.pal = pal
        asset.status = Status.FOUND
        asset.size_used = len(needle.data)

    def _place_by_neighbours(self, group: list[Asset], everything: list[Asset]) -> None:
        """Step 2: the asset goes between the closest placed assets before and
        after it (in its file if it has them there), at the match closest to
        where the one before it predicts. Forwards then backwards, so that
        each placement helps the next."""
        for order in (group, list(reversed(group))):
            for asset in order:
                if asset.pal is not None or not asset.needles:
                    continue
                own_before = _closest(asset, group, before=True)
                own_after = _closest(asset, group, before=False)
                before = own_before or _closest(asset, everything, before=True)
                after = own_after or _closest(asset, everything, before=False)
                # Right where a neighbour in its own file says it should be.
                exact = [asset.us + (a.at - a.us) for a in (own_before, own_after) if a is not None]
                needle, pos = next(
                    ((n, p) for p in exact for n in asset.needles if n.matches_at(self.pal_rom, p)), (None, None)
                )
                if needle is not None and pos is not None:
                    self._place(asset, pos, needle)
                    continue
                # Otherwise the match closest to that, between the neighbours.
                anchor = own_before or own_after or before or after
                if anchor is None:
                    continue
                predicted = asset.us + (anchor.at - anchor.us)
                lo = before.at if before else predicted - self.near_window
                hi = after.at if after else predicted + self.near_window
                if lo > hi:
                    # The neighbours swapped places in PAL: no "between".
                    lo, hi = predicted - self.near_window, predicted + self.near_window
                for needle in asset.needles:
                    hit = needle.nearest_between(self.pal_rom, lo, hi, predicted)
                    if hit is not None:
                        self._place(asset, hit, needle)
                        break


def _closest(asset: Asset, group: list[Asset], before: bool) -> Asset | None:
    """The placed asset of `group` closest before (or after) `asset` in the US ROM."""
    best = None
    for other in group:
        if other is asset or other.pal is None:
            continue
        if (
            before
            and other.us <= asset.us
            and (best is None or other.us >= best.us)
            or not before
            and other.us > asset.us
            and (best is None or other.us < best.us)
        ):
            best = other
    return best


def _place_changed(group: list[Asset]) -> None:
    """Step 3: an asset whose bytes changed keeps its place next to its
    neighbours in its file: if both moved by the same amount, or if it is known
    to end right where the next one starts (or start where the previous one
    ends). That is a redrawn texture, or a glyph set with new letters, of the
    same size. It must not land on top of an asset that was found."""
    for index, asset in enumerate(group):
        if asset.pal is not None:
            continue
        before = next((a for a in reversed(group[:index]) if a.status == Status.FOUND), None)
        after = next((a for a in group[index + 1 :] if a.status == Status.FOUND), None)
        delta = None
        if before and after and before.at - before.us == after.at - after.us:
            delta = before.at - before.us
        elif after and asset.size is not None and asset.us + asset.size == after.us:
            delta = after.at - after.us
        elif before and before.size is not None and before.us + before.size == asset.us:
            delta = before.at - before.us
        if delta is not None and not _overlaps(asset.us + delta, asset.size or 1, group):
            asset.pal = asset.us + delta
            asset.status = Status.CHANGED
        else:
            asset.status = Status.MISSING


def _overlaps(start: int, size: int, group: list[Asset]) -> bool:
    """Whether [start, start + size) in the PAL ROM covers a found asset."""
    for other in group:
        if other.status != Status.FOUND or not other.size_used:
            continue
        if start < other.at + other.size_used and other.at < start + size:
            return True
    return False
