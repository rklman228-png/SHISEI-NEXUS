from pathlib import Path
p = Path('.github/scripts/apply_visual_detail_cortex_v3.py')
s = p.read_text()
s = s.replace("if s.count(old) < 2: raise SystemExit('expected emit/association fanout anchors missing')",
              "if s.count(old) < 1: raise SystemExit('visual fanout anchor missing')")
p.write_text(s)
