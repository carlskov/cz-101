#!/usr/bin/env python3
"""Compare MAME's 16-preset capture with renders from the current engine.

The MAME capture uses capture_all16.lua: preset i has a note-on hint at
2.6 + 3.2*i seconds. Engine renders start at t=0 and use the same 40 kHz rate.
Only Python's standard library is required.

Usage:
    python3 tools/mame/compare_all16.py MAME_WAV OURS_DIR [--only N] [--search N]

OURS_DIR must contain our_p0.wav through our_p15.wav. --only is zero-based and
may be repeated for a quick subset. Correlation is a diagnostic, not a pass/fail
test; known deviations are recorded in docs/HANDOFF.md.
"""

import argparse
import math
from pathlib import Path
import struct
import wave

SR = 40000
NAMES = [
    "Brass Ens 1", "Trumpet", "Fantastic Piano", "String Ens 1", "Elec. Piano",
    "Elec. Organ", "Fantastic Sound", "Synth. Bass", "Brass Ens 2", "Vibraphone",
    "Crispy Xylophone", "Synth. Strings", "Funky Clavi.", "Carillon",
    "Fantastic Sound 2", "Steel Drum",
]


def read_wav(path):
    with wave.open(str(path), "rb") as wav:
        frames = wav.getnframes()
        data = wav.readframes(frames)
        sample_rate = wav.getframerate()
        channels = wav.getnchannels()
        sample_width = wav.getsampwidth()

    if sample_width == 2:
        values = struct.unpack("<%dh" % (frames * channels), data)
    elif sample_width == 4:
        values = struct.unpack("<%di" % (frames * channels), data)
    else:
        raise ValueError(f"{path}: expected 16- or 32-bit PCM, got {sample_width * 8}-bit")

    if channels > 1:
        values = values[::channels]

    return list(values), sample_rate


def find_onset(values, sample_rate, t_hint, window=0.6):
    """Find the first sample exceeding 5% of the local peak near t_hint."""
    start = max(0, int((t_hint - window) * sample_rate))
    end = min(len(values), int((t_hint + window) * sample_rate))
    segment = values[start:end]
    if not segment:
        return None

    peak = max(abs(value) for value in segment)
    if peak < 50:
        return None

    threshold = peak * 0.05
    for index, value in enumerate(segment):
        if abs(value) > threshold:
            return (start + index) / sample_rate

    return None


def autocorr_pitch(values, sample_rate, t0, dur=0.3):
    """Estimate pitch via autocorrelation over a sustain window."""
    start = int(t0 * sample_rate)
    segment = values[start:start + int(dur * sample_rate)]
    if len(segment) < 1024:
        return 0.0

    mean = sum(segment) / len(segment)
    segment = [value - mean for value in segment]
    best_lag, best_correlation = 0, -1

    # Search 50..2000 Hz.
    for lag in range(int(sample_rate / 2000), int(sample_rate / 50)):
        correlation = sum(
            segment[i] * segment[i + lag] for i in range(len(segment) - lag)
        )
        if correlation > best_correlation:
            best_correlation, best_lag = correlation, lag

    if best_lag == 0:
        return 0.0

    # Parabolic interpolation around the best lag.
    c0 = sum(
        segment[i] * segment[i + best_lag - 1]
        for i in range(len(segment) - best_lag - 1)
    )
    c2 = sum(
        segment[i] * segment[i + best_lag + 1]
        for i in range(len(segment) - best_lag - 1)
    )
    denominator = c0 - 2 * best_correlation + c2
    fraction = 0.5 * (c0 - c2) / denominator if denominator != 0 else 0
    return sample_rate / (best_lag + fraction)


def best_correlation(a, b, sample_rate, t_a, t_b, search=400):
    """Return the best Pearson correlation, offset, and window start.

    All 0.25s windows where both signals have >5% of peak RMS are considered,
    which handles sustained and fast-decaying presets.
    """
    def rms_profile(values, t0):
        profile = []
        for k in range(12):
            start = int((t0 + k * 0.1) * sample_rate)
            segment = values[start:start + int(0.1 * sample_rate)]
            rms = (sum(value * value for value in segment) / max(1, len(segment))) ** 0.5
            profile.append(rms if segment else 0.0)
        return profile

    profile_a = rms_profile(a, t_a)
    profile_b = rms_profile(b, t_b)
    peak_a = max(profile_a) or 1.0
    peak_b = max(profile_b) or 1.0

    duration = 0.25
    count = int(duration * sample_rate)
    overall = (-2.0, 0, 0.0)

    for k in range(10):
        if profile_a[k] <= 0.05 * peak_a or profile_b[k] <= 0.05 * peak_b:
            continue

        start_a = int((t_a + k * 0.1 + 0.02) * sample_rate)
        start_b = int((t_b + k * 0.1 + 0.02) * sample_rate)
        segment_a = a[start_a:start_a + count]
        if len(segment_a) < count:
            continue

        mean_a = sum(segment_a) / count
        segment_a = [value - mean_a for value in segment_a]
        sum_aa = sum(value * value for value in segment_a)
        if sum_aa == 0:
            continue

        best = (-2.0, 0)
        for offset in range(-search, search + 1):
            start = start_b + offset
            if start < 0 or start + count > len(b):
                continue

            segment_b = b[start:start + count]
            mean_b = sum(segment_b) / count
            segment_b = [value - mean_b for value in segment_b]
            sum_bb = sum(value * value for value in segment_b)
            if sum_bb == 0:
                continue

            sum_ab = sum(segment_a[i] * segment_b[i] for i in range(count))
            correlation = sum_ab / math.sqrt(sum_aa * sum_bb)
            if correlation > best[0]:
                best = (correlation, offset)

        if best[0] > overall[0]:
            overall = (best[0], best[1], k * 0.1 + 0.02)

    return overall


def harmonics(values, sample_rate, t0, f0, dur=0.4):
    """Return relative harmonic magnitudes 1..6 at multiples of f0."""
    start = int(t0 * sample_rate)
    count = int(dur * sample_rate)
    segment = values[start:start + count]
    if len(segment) < count:
        return []

    mean = sum(segment) / count
    segment = [value - mean for value in segment]
    magnitudes = []

    for harmonic in range(1, 7):
        frequency = f0 * harmonic
        if frequency > sample_rate / 2:
            magnitudes.append(0.0)
            continue

        real = sum(
            segment[i] * math.cos(2 * math.pi * frequency * i / sample_rate)
            for i in range(count)
        )
        imaginary = sum(
            segment[i] * math.sin(2 * math.pi * frequency * i / sample_rate)
            for i in range(count)
        )
        magnitudes.append(math.hypot(real, imaginary) / count)

    base = magnitudes[0] if magnitudes[0] > 0 else 1.0
    return [magnitude / base for magnitude in magnitudes]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mame_wav", type=Path, help="55-second capture from capture_all16.lua")
    parser.add_argument("ours_dir", type=Path, help="directory containing our_p0.wav ... our_p15.wav")
    parser.add_argument("--only", type=int, action="append", choices=range(16), metavar="N",
                        help="compare only zero-based preset N; repeat for multiple presets")
    parser.add_argument("--search", type=int, default=400,
                        help="sample-offset search radius (default: 400)")
    args = parser.parse_args()

    if args.search < 0:
        parser.error("--search must be non-negative")

    mame, mame_rate = read_wav(args.mame_wav)
    print(f"MAME capture: {args.mame_wav}")
    print(f"  {len(mame)} samples @ {mame_rate} Hz ({len(mame) / mame_rate:.1f}s)")
    print(f"Engine renders: {args.ours_dir}")
    print()
    print("%-15s %8s %8s %8s %8s  %s" %
          ("Preset", "MAME Hz", "Ours Hz", "Corr", "Offset", "Harmonics (MAME vs ours)"))

    results = []
    indices = args.only if args.only is not None else range(16)

    for index in indices:
        t_hint = 2.6 + 3.2 * index
        t_on = find_onset(mame, mame_rate, t_hint)
        if t_on is None:
            print("%-15s ONSET NOT FOUND near %.1fs" % (NAMES[index], t_hint))
            continue

        our_path = args.ours_dir / f"our_p{index}.wav"
        if not our_path.is_file():
            raise FileNotFoundError(f"missing engine render: {our_path}")

        ours, our_rate = read_wav(our_path)
        if our_rate != mame_rate:
            raise ValueError(
                f"{our_path}: sample rate {our_rate} does not match MAME rate {mame_rate}"
            )

        t_ours = find_onset(ours, our_rate, 0.05, window=0.05) or 0.0
        correlation, offset, window = best_correlation(
            mame, ours, mame_rate, t_on, t_ours, search=args.search
        )
        t_mame = t_on + window
        t_ours_window = t_ours + window
        f_mame = autocorr_pitch(mame, mame_rate, t_mame, dur=0.25)
        f_ours = autocorr_pitch(ours, our_rate, t_ours_window, dur=0.25)
        h_mame = harmonics(mame, mame_rate, t_mame, f_mame, dur=0.25)
        h_ours = harmonics(ours, our_rate, t_ours_window, f_ours, dur=0.25)
        harmonic_text = " ".join(
            "%.2f/%.2f" % (h_mame[k], h_ours[k])
            for k in range(1, min(5, len(h_mame), len(h_ours)))
        )
        print("%-15s %8.1f %8.1f %8.4f %8d  %s" %
              (NAMES[index], f_mame, f_ours, correlation, offset, harmonic_text))
        results.append((NAMES[index], correlation, f_mame, f_ours))

    print()
    print("Sorted by correlation:")
    for name, correlation, f_mame, f_ours in sorted(results, key=lambda result: result[1]):
        flag = "  <-- LOW" if correlation < 0.9 else ""
        print("  %-15s corr=%.4f  pitch %7.1f vs %7.1f Hz%s" %
              (name, correlation, f_mame, f_ours, flag))


if __name__ == "__main__":
    main()
