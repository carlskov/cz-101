#!/usr/bin/env python3
"""CZ-101 sysex patch decoder — validates format understanding against factory presets."""

import sys
import os

# Vibrato table lookups (from CiZ-synth CzTone.h)
VIB_WAVE_BYTES = {0x08: 1, 0x04: 2, 0x20: 3, 0x02: 4}  # byte -> wave number (1-4)
WAVE_NAMES = ["SAW", "SQR", "PLS", "DBL", "S/P", "RES1", "RES2", "RES3"]
LINE_SELECT_NAMES = ["1", "2", "1+1'", "1+2'"]
OCTAVE_NAMES = ["0", "+1", "-1"]

def decode_syx(filepath):
    """Decode a 264-byte CZ-101 sysex file into 128 bytes of patch data."""
    with open(filepath, 'rb') as f:
        raw = f.read()
    
    if len(raw) != 264:
        raise ValueError(f"Expected 264 bytes, got {len(raw)}")
    if raw[0] != 0xF0 or raw[-1] != 0xF7:
        raise ValueError("Invalid sysex framing")
    
    # 7-byte header, then 256 nibbles (low first), then F7
    body = raw[7:7+256]
    data = []
    for i in range(0, 256, 2):
        lo = body[i] & 0x0F
        hi = body[i+1] & 0x0F
        data.append(lo | (hi << 4))
    
    return data

def decode_rate(kind, b):
    """Decode envelope rate byte to 0-99."""
    import math
    if kind == 'dca':
        return math.ceil(b * 99.0 / 119.0)
    elif kind == 'dcw':
        return math.ceil(max(0, b - 8) * 99.0 / 119.0)
    else:  # dco
        return math.ceil(b * 99.0 / 127.0)

def decode_level(kind, b):
    """Decode envelope level byte to 0-99."""
    import math
    if kind == 'dca':
        return 0 if b == 0 else max(0, b - 28)
    elif kind == 'dcw':
        return math.ceil(b * 99.0 / 127.0)
    else:  # dco
        return b if b <= 63 else b - 4

def decode_envelope(data, kind, line):
    """Decode an 8-step envelope."""
    base = {'dca': 20, 'dcw': 37, 'dco': 54}[kind] + 57 * line
    end = data[base] & 0x0F
    if end > 7:
        end = 7
    
    steps = []
    sustain = -1
    for i in range(8):
        rate_byte = data[base + 1 + 2*i]
        level_byte = data[base + 2 + 2*i]
        rate = decode_rate(kind, rate_byte & 0x7F)
        level = decode_level(kind, level_byte & 0x7F)
        direction_down = bool(rate_byte & 0x80)
        if (level_byte & 0x80) and i <= end and sustain < 0:
            sustain = i
        steps.append({
            'rate': rate,
            'level': level,
            'down': direction_down,
            'sustain': bool(level_byte & 0x80),
        })
    
    return {'end': end, 'sustain': sustain, 'steps': steps}

def decode_waveform(data, line):
    """Decode waveform bytes for a line."""
    offset = 14 + 57 * line
    b14 = data[offset]
    b15 = data[offset + 1]
    
    # byte14 bits 7-5: first wave code
    first_code = (b14 >> 5) & 0x07
    # byte14 bit 1: second wave present
    second_present = bool(b14 & 0x02)
    # byte14 bits 4-2: second wave code
    second_code = (b14 >> 2) & 0x07
    # byte15 bits 7-6: resonance variant
    reso_variant = (b15 >> 6) & 0x03
    # byte15 bits 0-2: modulation (from sysex.md)
    modulation = b15 & 0x07
    
    # Map wave codes to 0-7 indices
    # Codes 0,1,2,4,5 = waves 1-5 (SAW,SQR,PLS,DBL,S/P)
    # Code 6 = resonance waves 6-8 (variant in byte15 bits 7-6)
    code_to_wave = {0: 0, 1: 1, 2: 2, 4: 3, 5: 4, 6: 5}  # 6 = reso base
    first_wave = code_to_wave.get(first_code, 0)
    if first_code == 6:
        first_wave = 4 + reso_variant  # RES1/2/3 = indices 5,6,7
    
    second_wave = code_to_wave.get(second_code, 0) if second_present else first_wave
    if second_present and second_code == 6:
        second_wave = 4 + reso_variant
    
    return {
        'first': first_wave,
        'second': second_wave,
        'second_present': second_present,
        'reso_variant': reso_variant,
        'modulation': modulation,
        'raw_b14': b14,
        'raw_b15': b15,
    }

def decode_keyfollow(data, line, kind):
    """Decode key follow. kind is 'dca' or 'dcw'."""
    offset = (16 if kind == 'dca' else 18) + 57 * line
    range_val = data[offset] & 0x0F
    table_val = data[offset + 1]
    return {'range': min(9, range_val), 'table': table_val}

def decode_detune(data):
    """Decode detune parameters."""
    polarity = data[1] & 1  # 0=+, 1=-
    fine_raw = data[2] >> 2
    # Fine: byte = 4*(f+(f-1)/15), so f = byte/4 adjusted for gaps
    # Simplified: fine ≈ fine_raw (0-60 range)
    oct_note = data[3]
    octave = min(3, oct_note // 12)
    note = min(11, oct_note % 12)
    return {
        'polarity': '-' if polarity else '+',
        'fine_raw': fine_raw,
        'octave': octave,
        'note': note,
    }

def decode_vibrato(data):
    """Decode vibrato parameters."""
    wave_byte = data[4]
    wave = VIB_WAVE_BYTES.get(wave_byte, 1)
    # Delay/rate/depth use 3-byte table lookups — simplified for now
    return {
        'wave': wave,
        'delay_bytes': [data[5], data[6], data[7]],
        'rate_bytes': [data[8], data[9], data[10]],
        'depth_bytes': [data[11], data[12], data[13]],
    }

def print_preset(filepath):
    """Decode and print all parameters of a preset."""
    data = decode_syx(filepath)
    name = os.path.basename(filepath)
    
    print(f"\n{'='*60}")
    print(f"  {name}")
    print(f"{'='*60}")
    
    # PFLAG
    pflag = data[0]
    line_sel = pflag & 3
    octave = (pflag >> 2) & 3
    print(f"\nPFLAG=0x{pflag:02x}: Line={LINE_SELECT_NAMES[line_sel]} Octave={OCTAVE_NAMES[octave] if octave < 3 else '?'}")
    
    # Detune
    det = decode_detune(data)
    print(f"Detune: {det['polarity']} OCT={det['octave']} NOTE={det['note']} FINE_raw={det['fine_raw']}")
    
    # Vibrato
    vib = decode_vibrato(data)
    print(f"Vibrato: wave={vib['wave']} delay_bytes={vib['delay_bytes']} rate_bytes={vib['rate_bytes']} depth_bytes={vib['depth_bytes']}")
    
    # Both lines
    for line in range(2):
        print(f"\n--- Line {line + 1} ---")
        
        wf = decode_waveform(data, line)
        print(f"Wave: {WAVE_NAMES[wf['first']]} (code={wf['raw_b14']>>5})"
              + (f" + {WAVE_NAMES[wf['second']]}" if wf['second_present'] else "")
              + f" mod={wf['modulation']} reso_var={wf['reso_variant']}")
        
        kf_dca = decode_keyfollow(data, line, 'dca')
        kf_dcw = decode_keyfollow(data, line, 'dcw')
        print(f"KeyFollow: DCA={kf_dca['range']} DCW={kf_dcw['range']}")
        
        for env_kind in ['dca', 'dcw', 'dco']:
            env = decode_envelope(data, env_kind, line)
            sustain_str = f"sustain@{env['sustain']}" if env['sustain'] >= 0 else "no sustain"
            print(f"  {env_kind.upper()} env: end={env['end']} {sustain_str}")
            for i, s in enumerate(env['steps'][:env['end'] + 1]):
                dir_str = "v" if s['down'] else "^"
                sus_str = "*" if s['sustain'] else " "
                print(f"    [{i}] rate={s['rate']:3d} level={s['level']:3d} {dir_str}{sus_str}")

if __name__ == '__main__':
    script_dir = os.path.dirname(os.path.abspath(__file__))
    if len(sys.argv) > 1:
        for f in sys.argv[1:]:
            print_preset(f)
    else:
        # Decode all factory presets
        for i in range(1, 17):
            f = os.path.join(script_dir, f'Internal{i:02d}.syx')
            if os.path.exists(f):
                print_preset(f)
