"""MU's texture wrappers and the standard images they hold, read the way the game reads them.

OZJ: a JPEG behind a 24-byte header (MuJpeg, Render/Sprites/GlobalBitmapLoad.cpp). OZT: a 32-bit TGA behind a 4-byte
header, the pixels right after the TGA header, BGRA, bottom row first, whatever the TGA descriptor says
(Render/Textures/OztFile.cpp). An upscaled file starts with 'M' 'U' 'X' and its scale in place of the wrapper header's
first 4 bytes; a standard image says the scale in its metadata instead, a JPEG comment "MU-Scale=2" or a PNG text chunk
"MU-Scale" "2" before the image data (Render/Textures/UpscaleMarker.h).
The game asks for "X.jpg" (stored as X.jpg or X.OZJ) and "X.tga" (X.png or X.OZT): Render/Textures/TextureForms.h.
"""
import struct
import zlib

OZJ_HEADER_SIZE = 24
OZT_HEADER_SIZE = 4
TGA_HEADER_SIZE = 18
UPSCALE_MARKER = b'MUX'
UPSCALE_SCALES = (2, 4)
SCALE_KEY = b'MU-Scale'
JPEG_COMMENT = b'\xff\xfe'
JPEG_FIRST_APP, JPEG_LAST_APP = 0xE0, 0xEF
JPEG_START = b'\xff\xd8\xff'
# The only OZT depth the game reads (OztFile.cpp ReadableBitsPerPixel).
OZT_BITS_PER_PIXEL = 32
TGA_UNCOMPRESSED_TRUE_COLOR = 2
# zlib's strongest level: the files are written once and read many times.
PNG_COMPRESSION_LEVEL = 9

# A wrapper's extension -> the standard file's (lower case, as TextureForms names them).
STANDARD_OF = {'.ozj': '.jpg', '.ozt': '.png'}


class Unreadable(ValueError):
    """A wrapper the game does not read as an image: converting it would change what the game shows."""


def png(width, height, rgba, scale=1):
    """An 8-bit RGBA PNG of `rgba` (rows top first), with a scale text chunk when upscaled."""
    stride = width * 4
    rows = b''.join(b'\0' + rgba[y * stride:(y + 1) * stride] for y in range(height))
    chunk = lambda tag, data: struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data))
    text = chunk(b'tEXt', SCALE_KEY + b'\0' + str(scale).encode()) if scale != 1 else b''
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 6, 0, 0, 0)) + text
            + chunk(b'IDAT', zlib.compress(rows, PNG_COMPRESSION_LEVEL)) + chunk(b'IEND', b''))


def marked_scale(data):
    """The scale of a wrapper's upscale marker: 2 or 4, else 1 (UpscaleMarker.cpp ReadMarkedScale)."""
    if data[:len(UPSCALE_MARKER)] == UPSCALE_MARKER and len(data) > len(UPSCALE_MARKER):
        scale = data[len(UPSCALE_MARKER)]
        return scale if scale in UPSCALE_SCALES else 1
    return 1


def jpeg_with_scale(jpeg, scale):
    """The JPEG with a comment segment saying its scale after the application segments that lead it (JFIF's APP0
    must follow SOI), or as it is at scale 1."""
    if scale == 1:
        return jpeg
    at = 2
    while at + 4 <= len(jpeg) and jpeg[at] == 0xFF and JPEG_FIRST_APP <= jpeg[at + 1] <= JPEG_LAST_APP:
        at += 2 + struct.unpack_from('>H', jpeg, at + 2)[0]
    comment = SCALE_KEY + b'=' + str(scale).encode()
    return jpeg[:at] + JPEG_COMMENT + struct.pack('>H', len(comment) + 2) + comment + jpeg[at:]


def png_rgba(data):
    """(width, height, rgba) of a PNG this module wrote (8-bit RGBA, no interlace); for checking a conversion."""
    width, height, depth, colour, _, _, interlace = struct.unpack_from('>IIBBBBB', data, 16)
    if (depth, colour, interlace) != (8, 6, 0):
        raise ValueError('not an 8-bit RGBA PNG')
    idat, p = b'', 8
    while p < len(data):
        length, tag = struct.unpack_from('>I4s', data, p)
        if tag == b'IDAT':
            idat += data[p + 8:p + 8 + length]
        p += 12 + length
    raw, stride = zlib.decompress(idat), width * 4
    if any(raw[y * (stride + 1)] for y in range(height)):
        raise ValueError('filtered rows')
    return width, height, b''.join(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)] for y in range(height))


def jpeg_of_ozj(data):
    """The JPEG an OZJ holds; an upscaled OZJ's scale goes into a comment segment."""
    if data[:len(UPSCALE_MARKER)] == UPSCALE_MARKER and marked_scale(data) == 1:
        raise Unreadable('upscale marker with a scale the game does not read')
    jpeg = data[OZJ_HEADER_SIZE:]
    if jpeg[:len(JPEG_START)] != JPEG_START:
        raise Unreadable('no JPEG after the 24-byte header')
    return jpeg_with_scale(jpeg, marked_scale(data))


def ozt_rgba(data):
    """(width, height, rgba rows top first) of an OZT, as OztFile.cpp reads it."""
    if data[:len(UPSCALE_MARKER)] == UPSCALE_MARKER and marked_scale(data) == 1:
        raise Unreadable('upscale marker with a scale the game does not read')
    if len(data) < OZT_HEADER_SIZE + TGA_HEADER_SIZE:
        raise Unreadable('file too small')
    tga = data[OZT_HEADER_SIZE:]
    id_length, colour_map, kind = tga[0], tga[1], tga[2]
    width, height, depth = struct.unpack_from('<HHB', tga, 12)
    if depth != OZT_BITS_PER_PIXEL:
        raise Unreadable(f'{depth} bits per pixel; the game reads {OZT_BITS_PER_PIXEL}')
    if width == 0 or height == 0:
        raise Unreadable('empty image')
    # The game reads the bytes after the header as raw pixels whatever the TGA says; a file where that differs from
    # the TGA's own meaning would convert to something else than either shows.
    if id_length or colour_map or kind != TGA_UNCOMPRESSED_TRUE_COLOR:
        raise Unreadable(f'TGA id {id_length}, colour map {colour_map}, type {kind}: not raw pixels after the header')
    size = width * height * 4
    pixels = tga[TGA_HEADER_SIZE:TGA_HEADER_SIZE + size]
    if len(pixels) < size:
        raise Unreadable('pixels cut off')
    bgra = bytearray(pixels)
    rgba = bytearray(bgra)
    rgba[0::4], rgba[2::4] = bgra[2::4], bgra[0::4]
    stride = width * 4
    top_first = b''.join(bytes(rgba[y * stride:(y + 1) * stride]) for y in reversed(range(height)))
    return width, height, top_first


def png_of_ozt(data):
    """The PNG of an OZT's image, checked to decode to the pixels the game reads; an upscaled OZT's scale goes into a
    text chunk."""
    width, height, rgba = ozt_rgba(data)
    out = png(width, height, rgba, marked_scale(data))
    if png_rgba(out) != (width, height, rgba):
        raise AssertionError('PNG does not decode to the OZT pixels')
    return out


def tga_to_png(data):
    """A PNG of a plain TGA (types 2 and 10, 24 or 32 bits, either row order), for model viewers."""
    id_length, colour_map, kind = data[0], data[1], data[2]
    width, height, depth, descriptor = struct.unpack_from('<HHBB', data, 12)
    if colour_map or kind not in (2, 10) or depth not in (24, 32):
        raise ValueError(f'TGA type {kind}/{depth} bpp is not handled')
    n, p, px = depth // 8, TGA_HEADER_SIZE + id_length, bytearray()
    while len(px) < width * height * n:
        if kind == 2:
            px += data[p:p + width * height * n]
            break
        head = data[p]
        p += 1
        count = (head & 0x7f) + 1
        if head & 0x80:
            px += data[p:p + n] * count
            p += n
        else:
            px += data[p:p + n * count]
            p += n * count
    px = px[:width * height * n]
    rgba = bytearray(b'\xff' * (width * height * 4))
    rgba[0::4], rgba[1::4], rgba[2::4] = px[2::n], px[1::n], px[0::n]
    if n == 4:
        rgba[3::4] = px[3::4]
    if not descriptor & 0x20:  # bottom-up rows
        stride = width * 4
        rgba = b''.join(rgba[y * stride:(y + 1) * stride] for y in reversed(range(height)))
    return png(width, height, bytes(rgba))
