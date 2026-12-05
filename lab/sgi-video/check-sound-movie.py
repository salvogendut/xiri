#!/usr/bin/env python3
"""Measure a stereo IndyCam test-pattern movie exported by SGI Media Recorder."""
import argparse
import json
from pathlib import Path
import subprocess
import sys


def measure(path):
    streams = json.loads(subprocess.check_output([
        'ffprobe', '-v', 'error', '-show_streams', '-of', 'json', path,
    ]))['streams']
    video = next((s for s in streams if s['codec_type'] == 'video'), None)
    audio = next((s for s in streams if s['codec_type'] == 'audio'), None)
    if not video or not audio or audio['channels'] != 2:
        raise ValueError('expected video and stereo audio tracks')
    duration = float(video['duration'])
    if duration <= 0:
        raise ValueError('empty video track')

    # Passthrough preserves the sparse samples in a variable-frame-rate movie.
    # A default constant-rate decode can synthesize duplicates across long gaps.
    checksums = subprocess.check_output([
        'ffmpeg', '-nostdin', '-v', 'error', '-xerror', '-i', path,
        '-map', '0:v:0', '-map', '0:a:0', '-fps_mode:v', 'passthrough',
        '-c:a', 'pcm_s16le', '-f', 'framemd5', '-',
    ], text=True)
    hashes = []
    audio_bytes = 0
    for line in checksums.splitlines():
        if line.startswith('#'):
            continue
        stream, _, _, _, size, digest = (s.strip() for s in line.split(','))
        if stream == '0':
            hashes.append(digest)
        elif stream == '1':
            audio_bytes += int(size)
    distinct = len(set(hashes))
    if not audio_bytes or distinct < 2:
        raise ValueError('expected decoded stereo samples and a changing test pattern')
    return {
        'video_seconds': duration, 'video_frames': len(hashes),
        'distinct_frames': distinct, 'decoded_fps': len(hashes) / duration,
        'audio_rate_hz': int(audio['sample_rate']), 'stereo_frames': audio_bytes // 4,
    }


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('movie', type=Path)
    parser.add_argument('--min-fps', type=float, help='fail below this decoded video rate')
    args = parser.parse_args()
    try:
        result = measure(args.movie)
    except (ValueError, KeyError, OSError, subprocess.CalledProcessError) as error:
        sys.exit(f'{args.movie}: {error}')
    print(json.dumps(result, indent=2))
    if args.min_fps is not None and result['decoded_fps'] < args.min_fps:
        sys.exit(f"{args.movie}: {result['decoded_fps']:.2f} decoded frames/s is below {args.min_fps:g}")
