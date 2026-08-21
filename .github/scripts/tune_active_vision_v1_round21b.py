from pathlib import Path

# Round 21 diagnostic follow-up: round14 telemetry assertions described the old
# 8x8 grid (64 luminance tiles). Round21 uses 12x12 = 144 tiles. This changes
# test expectations only; no brain or retinal state is modified.

p = Path('tests/active_vision.cpp')
s = p.read_text()
s = s.replace('luma_contrast.size() == 64U', 'luma_contrast.size() == 144U')
s = s.replace('luma_gradient.size() == 64U', 'luma_gradient.size() == 144U')
p.write_text(s)
