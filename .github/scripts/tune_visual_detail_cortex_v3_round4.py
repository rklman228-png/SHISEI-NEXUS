from pathlib import Path

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
old = '''                const float weight = ch < 6U ? 1.0F : 0.45F;\n                position_error[q] += excess * weight;\n                if (ch < 6U) position_fine_error[q] += excess;\n'''
new = '''                // The first six pathways encode static luminance/opponent\n                // structure used for fine spatial discrimination. Motion ON/OFF\n                // are temporal transients and can remain active neural channels,\n                // but they must not dominate a static scene prediction mismatch.\n                const float weight = ch < 6U ? 1.0F : 0.08F;\n                position_error[q] += excess * weight;\n                if (ch < 6U) position_fine_error[q] += excess;\n'''
if old not in s: raise SystemExit('static mismatch channel-weight anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)
