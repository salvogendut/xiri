"""Independent pixel-centre coverage for the IP30 GE11 diagnostic."""
from PIL import Image, ImageChops

BACKGROUND = (0x21, 0x35, 0x4b)
BLUE, RED, GREEN = (0, 0, 255), (255, 0, 0), (0, 255, 0)
NEAR = ((50, 50), (250, 50), (150, 250))
FAR = ((100, 40), (350, 40), (225, 260))


def contains(vertices, x, y):
    """Test a pixel centre with exact integer edge equations."""
    return all((bx-ax)*(2*y+1-2*ay) >= (by-ay)*(2*x+1-2*ax)
               for (ax, ay), (bx, by) in zip(vertices, vertices[1:] + vertices[:1]))


def expected():
    frame = Image.new('RGB', (1280, 1024), BACKGROUND)
    px = frame.load()
    for y in range(300):
        for x in range(400):
            front = contains(NEAR, x, y)
            back = contains(FAR, x, y)
            px[200+x, 661-y] = RED if back else BLUE if front else GREEN
            px[680+x, 661-y] = BLUE if front else RED if back else GREEN
    return frame


def check(path):
    with Image.open(path) as png:
        frame = png.convert('RGB')
    ref = expected()
    if frame.size != ref.size:
        raise ValueError(f'unexpected scanout size {frame.size}')
    diff = ImageChops.difference(frame, ref)
    count = lambda im: im.width * im.height - im.histogram()[0]
    channels = diff.split()
    mask = ImageChops.lighter(ImageChops.lighter(*channels[:2]), channels[2])
    left, right = (200, 362, 600, 662), (680, 362, 1080, 662)
    inside = count(mask.crop(left)) + count(mask.crop(right))
    red = frame.crop(left).getchannel('R')
    blue = frame.crop(right).getchannel('B')
    return dict(size=frame.size, inside_errors=inside, outside_errors=count(mask)-inside,
                depth_wins=ImageChops.darker(red, blue).histogram()[255])
