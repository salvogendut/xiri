"""Check the IndyCam NTSC test pattern in native video(4) frames."""

WIDTH, HEIGHT = 640, 480
STRIDE = WIDTH * 2
FRAME_BYTES = HEIGHT * STRIDE

# Each four-byte UYVY group describes two pixels. Each bar is 80 pixels wide.
BARS = ((128, 235, 128, 235), (16, 210, 146, 210), (166, 170, 16, 170),
        (54, 145, 34, 145), (202, 106, 222, 106), (90, 81, 240, 81),
        (240, 41, 110, 41), (128, 16, 128, 16))
BAR_ROW = b''.join(bytes(group) * (WIDTH // 16) for group in BARS)


def verify_frames(frames):
    """Check both fields, the full bar order, and motion in the active ramp."""
    if len(frames) < 2:
        raise ValueError('At least two IndyCam frames are required')
    bar_rows, changes = [], []
    previous = None
    for frame in frames:
        if len(frame) != FRAME_BYTES:
            raise ValueError(f'Short VINO frame: {len(frame)} of {FRAME_BYTES} bytes')
        count = sum(frame[y * STRIDE:(y + 1) * STRIDE] == BAR_ROW for y in range(320))
        if count != 320:
            raise ValueError(f'Only {count} of 320 rows contain the expected IndyCam colour bars')
        bar_rows.append(count)
        # The two fields cross the bar/ramp boundary on different lines.
        # Check the common ramp region, above the clipped bottom lines.
        ramp = frame[322 * STRIDE:476 * STRIDE]
        if ramp[::2] != bytes([128]) * (len(ramp) // 2):
            raise ValueError('The IndyCam luma ramp contains invalid chroma')
        luma = ramp[1::2]
        if any(len(set(luma[y:y + WIDTH])) < 200 for y in range(0, len(luma), WIDTH)):
            raise ValueError('The IndyCam ramp is missing from one or more lines')
        if previous is not None:
            changed = sum(a != b for a, b in zip(luma, previous))
            if not changed:
                raise ValueError('The IndyCam ramp did not move between captures')
            changes.append(changed)
        previous = luma
    return dict(frame_bytes=FRAME_BYTES, colour_bar_rows=bar_rows, changed_ramp_pixels=changes)
