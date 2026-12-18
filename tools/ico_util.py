"""Small dependency-free (except Pillow) ICO writer.

Small frames are stored as 32-bit BMP/DIB entries so they load on Windows XP
and Windows 7, while the 256x256 frame is stored as PNG (Vista+ standard).
Pillow's own ICO writer always uses PNG for every size.
"""
import struct


def bmp_frame(image, size):
    img = image.resize((size, size), 1).convert("RGBA")  # 1 == LANCZOS
    pixels = img.load()
    xor = bytearray()
    for y in range(size - 1, -1, -1):
        for x in range(size):
            r, g, b, a = pixels[x, y]
            xor += bytes((b, g, r, a))
    row_bytes = ((size + 31) // 32) * 4
    mask = bytearray()
    for y in range(size - 1, -1, -1):
        row = bytearray(row_bytes)
        for x in range(size):
            if pixels[x, y][3] == 0:
                row[x // 8] |= 0x80 >> (x % 8)
        mask += row
    header = struct.pack(
        "<IiiHHIIiiII",
        40,          # biSize
        size,        # biWidth
        size * 2,    # biHeight (XOR + AND)
        1,           # biPlanes
        32,          # biBitCount
        0,           # biCompression = BI_RGB
        len(xor) + len(mask),
        0, 0, 0, 0,
    )
    return header + bytes(xor) + bytes(mask)


def png_frame(image, size):
    import io
    img = image.resize((size, size), 1).convert("RGBA")
    buf = io.BytesIO()
    img.save(buf, format="PNG", optimize=True)
    return buf.getvalue()


def save_ico(path, image, sizes):
    frames = []
    for size in sizes:
        if size >= 256:
            frames.append((size, png_frame(image, size)))
        else:
            frames.append((size, bmp_frame(image, size)))
    count = len(frames)
    offset = 6 + 16 * count
    directory = bytearray()
    data = bytearray()
    for size, payload in frames:
        width = 0 if size >= 256 else size
        height = 0 if size >= 256 else size
        directory += struct.pack("<BBBBHHII", width, height, 0, 0, 1, 32,
                                 len(payload), offset)
        data += payload
        offset += len(payload)
    with open(path, "wb") as handle:
        handle.write(struct.pack("<HHH", 0, 1, count))
        handle.write(directory)
        handle.write(data)
