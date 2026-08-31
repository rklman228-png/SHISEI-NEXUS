from pathlib import Path

p = Path('tests/visual_attention.cpp')
s = p.read_text()

anchor = '''Outcome run_patch(int patch_x) {\n'''
insert = r'''struct StableOutcome {
    float before_x = 0.5F;
    float after_x = 0.5F;
    float peak = 0.0F;
    float energy = 0.0F;
    std::array<float,4> drive{};
    bool target_valid = false;
    bool recruited = false;
};

StableOutcome run_stable() {
    shisei::Brain b(cfg());
    b.initialize();
    b.grow_to(250'000U);
    b.grow_to(259'216U);
    b.set_gaze(0.5F, 0.5F);

    const auto base = neutral_scene();
    b.present_visual_frame(base, 48U, false);
    b.present_visual_frame(base, 48U, false);
    const float before = b.vision().gaze_x();
    b.present_visual_frame(base, 48U, false);
    const auto t = b.early_vision_telemetry();
    b.think(24U);
    return {before, b.vision().gaze_x(), t.orienting_peak_innovation,
            t.orienting_novelty_energy, t.orienting_direction_drive,
            t.orienting_target_valid, t.orienting_motor_recruited};
}

Outcome run_patch(int patch_x) {
'''
if 'StableOutcome run_stable()' not in s:
    if anchor not in s: raise SystemExit('run_patch anchor missing')
    s = s.replace(anchor, insert, 1)

main_anchor = '''int main() {\n    const auto right = run_patch(146);\n'''
main_repl = '''int main() {\n    const auto stable = run_stable();\n    const auto right = run_patch(146);\n'''
if 'const auto stable = run_stable();' not in s:
    if main_anchor not in s: raise SystemExit('main anchor missing')
    s = s.replace(main_anchor, main_repl, 1)

print_anchor = '''    std::cout << "orient_right before=" << right.before_x\n'''
print_repl = r'''    std::cout << "orient_stable before=" << stable.before_x
              << " after=" << stable.after_x
              << " peak=" << stable.peak
              << " energy=" << stable.energy
              << " drive_l=" << stable.drive[0]
              << " drive_r=" << stable.drive[1]
              << " drive_u=" << stable.drive[2]
              << " drive_d=" << stable.drive[3]
              << " target_valid=" << stable.target_valid
              << " recruited=" << stable.recruited << '\n';
    std::cout << "orient_right before=" << right.before_x
'''
if 'orient_stable before=' not in s:
    if print_anchor not in s: raise SystemExit('print anchor missing')
    s = s.replace(print_anchor, print_repl, 1)

p.write_text(s)
