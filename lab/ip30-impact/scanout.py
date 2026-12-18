"""Check all pixels of the native HQ4 fill and DMA diagnostics."""
from PIL import Image


def check(path, *, dma=False):
    background = (0x21, 0x35, 0x4b)
    foreground = (0xf4, 0xa1, 0x39)
    x, y, w, h = 117, 203, 413, 239
    with Image.open(path) as png:
        frame = png.convert('RGB')
    if frame.size != (1280, 1024):
        raise ValueError(f'unexpected scanout size {frame.size}')
    inside = frame.crop((x, y, x + w, y + h))
    # Exclude the interior from the border count even when the pattern
    # legitimately includes the background colour.
    def count(image, colour):
        return sum(n for n, rgb in image.getcolors(image.width * image.height)
                   if rgb == colour)
    if dma:
        rgb = inside.load()
        inside_errors = sum(
            rgb[col, row] != ((17 + col + 3*row) & 255,
                              (43 + 5*col + row) & 255,
                              (155 ^ col ^ row) & 255)
            for row in range(h) for col in range(w))
        foreground = 'HQ4 DMA pattern'
    else:
        inside_errors = w * h - count(inside, foreground)
    outside_errors = frame.width * frame.height - w * h - (
        count(frame, background) - count(inside, background))
    return dict(size=frame.size, xywh=[x, y, w, h], foreground=foreground,
                background=background, inside_errors=inside_errors,
                outside_errors=outside_errors)
