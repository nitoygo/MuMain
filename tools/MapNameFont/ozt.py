"""Read the client's images (PNG, or MU's .ozt: 4 junk bytes + 32-bit TGA), write RGBA PNGs and simple PNG sheets."""
import struct
import zlib
from pathlib import Path

import numpy as np


def read_ozt(path):
    """RGBA uint8 array, top row first."""
    data = Path(path).read_bytes()[4:]
    id_len, image_type = data[0], data[2]
    width, height, bpp, descriptor = struct.unpack_from("<HHBB", data, 12)
    if image_type != 2 or bpp not in (24, 32):
        raise ValueError(f"{path}: TGA type {image_type}, {bpp} bpp not handled")
    step = bpp // 8
    pixels = np.frombuffer(data, np.uint8, width * height * step, 18 + id_len).reshape(height, width, step)
    if not descriptor & 0x20:
        pixels = pixels[::-1]
    rgba = np.empty((height, width, 4), np.uint8)
    rgba[..., 0], rgba[..., 1], rgba[..., 2] = pixels[..., 2], pixels[..., 1], pixels[..., 0]
    rgba[..., 3] = pixels[..., 3] if step == 4 else 255
    return rgba


def read_png(path):
    """RGBA uint8 array, top row first, of an 8-bit RGB or RGBA PNG (any filter, no interlace)."""
    data = Path(path).read_bytes()
    width, height, depth, colour, _, _, interlace = struct.unpack_from(">IIBBBBB", data, 16)
    if depth != 8 or colour not in (2, 6) or interlace:
        raise ValueError(f"{path}: PNG depth {depth}, colour type {colour}, interlace {interlace} not handled")
    idat, at = b"", 8
    while at < len(data):
        length, tag = struct.unpack_from(">I4s", data, at)
        if tag == b"IDAT":
            idat += data[at + 8:at + 8 + length]
        at += 12 + length
    step = 4 if colour == 6 else 3
    stride = width * step
    raw = zlib.decompress(idat)
    rows = np.zeros((height, stride), np.int32)
    previous = np.zeros(stride, np.int32)
    for y in range(height):
        kind = raw[y * (stride + 1)]
        line = np.frombuffer(raw, np.uint8, stride, y * (stride + 1) + 1).astype(np.int32)
        if kind == 2:
            line = (line + previous) & 0xFF
        elif kind in (1, 3, 4):
            out = line.copy()
            for x in range(stride):
                left = out[x - step] if x >= step else 0
                up = previous[x]
                if kind == 1:
                    guess = left
                elif kind == 3:
                    guess = (left + up) // 2
                else:
                    corner = previous[x - step] if x >= step else 0
                    p = left + up - corner
                    pa, pb, pc = abs(p - left), abs(p - up), abs(p - corner)
                    guess = left if pa <= pb and pa <= pc else up if pb <= pc else corner
                out[x] = (out[x] + guess) & 0xFF
            line = out
        rows[y] = previous = line
    pixels = rows.astype(np.uint8).reshape(height, width, step)
    if step == 4:
        return pixels
    rgba = np.empty((height, width, 4), np.uint8)
    rgba[..., :3] = pixels
    rgba[..., 3] = 255
    return rgba


def read_image(path):
    """RGBA uint8 array, top row first, of a .png or .ozt image."""
    return read_png(path) if Path(path).suffix.lower() == ".png" else read_ozt(path)


def write_png_rgba(path, rgba):
    """Write RGBA uint8 (top row first) as an 8-bit RGBA PNG."""
    rgba = np.ascontiguousarray(rgba, np.uint8)
    height, width = rgba.shape[:2]
    raw = b"".join(b"\x00" + rgba[y].tobytes() for y in range(height))
    png = b"\x89PNG\r\n\x1a\n"
    for tag, body in ((b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)),
                      (b"IDAT", zlib.compress(raw, 9)), (b"IEND", b"")):
        png += struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)
    Path(path).write_bytes(png)


def write_png(path, rgb):
    rgb = np.ascontiguousarray(rgb, np.uint8)
    height, width = rgb.shape[:2]
    if rgb.ndim == 2:
        rgb = np.repeat(rgb[..., None], 3, axis=2)
    raw = b"".join(b"\x00" + rgb[y].tobytes() for y in range(height))
    png = b"\x89PNG\r\n\x1a\n"
    for tag, body in ((b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)),
                      (b"IDAT", zlib.compress(raw, 9)), (b"IEND", b"")):
        png += struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)
    Path(path).write_bytes(png)


def over(rgba, background=(40, 44, 52)):
    alpha = rgba[..., 3:4].astype(np.float32) / 255.0
    return (rgba[..., :3] * alpha + np.array(background, np.float32) * (1 - alpha)).astype(np.uint8)


def sheet(images, columns, scale=1, gap=4, background=(40, 44, 52)):
    """Grid of RGB images."""
    cell_h = max(i.shape[0] for i in images) * scale + gap
    cell_w = max(i.shape[1] for i in images) * scale + gap
    rows = (len(images) + columns - 1) // columns
    out = np.empty((rows * cell_h + gap, columns * cell_w + gap, 3), np.uint8)
    out[:] = background
    for index, image in enumerate(images):
        image = np.kron(image, np.ones((scale, scale, 1), np.uint8)) if scale > 1 else image
        y = gap + (index // columns) * cell_h
        x = gap + (index % columns) * cell_w
        out[y:y + image.shape[0], x:x + image.shape[1]] = image
    return out
