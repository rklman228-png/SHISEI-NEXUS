from pathlib import Path
p=Path('src/checkpoint.cpp')
s=p.read_text()
s=s.replace('if (is_v11) {','if (is_v11 || is_v12) {')
s=s.replace('if (is_v11 && !retinal_adaptation.empty()) {','if ((is_v11 || is_v12) && !retinal_adaptation.empty()) {')
p.write_text(s)
