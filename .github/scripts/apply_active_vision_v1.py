from pathlib import Path
import runpy

# Canonical Active Vision v1 materializer.
#
# The feature branch was developed in small, measured rounds. Keep one ordered
# entry point for the final validated implementation so CI, PR validation and
# source materialization cannot silently drift onto different versions.
#
# Deliberately excluded:
#   - round29 / round31: measured regressions / no useful effect
#   - diagnose round30 / round32: temporary localization experiments only
#
# No object, face, identity, landmark or task label is introduced anywhere in
# this pipeline; all cues remain generic retinal/cortical population activity.

ROOT = Path(__file__).resolve().parent

PIPELINE = (
    "tune_active_vision_v1_round8.py",
    "tune_active_vision_v1_round9.py",
    "tune_active_vision_v1_round11.py",
    "tune_active_vision_v1_round12.py",
    "tune_active_vision_v1_round13.py",
    "tune_active_vision_v1_round17.py",
    "tune_active_vision_v1_round18.py",
    "tune_active_vision_v1_round19.py",
    "diagnose_active_vision_v1_round14.py",
    "diagnose_active_vision_v1_round16.py",
    "tune_active_vision_v1_round20.py",
    "tune_active_vision_v1_round21.py",
    "tune_active_vision_v1_round21b.py",
    "tune_active_vision_v1_round22.py",
    "tune_active_vision_v1_round23.py",
    "tune_active_vision_v1_round24.py",
    "tune_active_vision_v1_round25.py",
    "tune_active_vision_v1_round26.py",
    "tune_active_vision_v1_round27.py",
    "tune_active_vision_v1_round28.py",
    "tune_active_vision_v1_round33.py",
)

for script_name in PIPELINE:
    script = ROOT / script_name
    if not script.is_file():
        raise SystemExit(f"Active Vision v1 materializer missing {script_name}")
    print(f"[active-vision-v1] apply {script_name}")
    runpy.run_path(
        str(script),
        run_name=f"__active_vision_v1_{script_name.replace('.', '_')}",
    )
