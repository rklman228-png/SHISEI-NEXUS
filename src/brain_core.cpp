#include "shisei/brain.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace shisei {
namespace {

// Human Eye v4 keeps the 48x48 x 8 x 2 optic nerve outside the recurrent
// cortical graph. The first cortical visual stage is binocular: corresponding
// left/right ganglion afferents converge onto the same retinotopic V1 cell but
// arrive on eye-specific dendritic branches. This preserves 48x48 spatial
// detail and binocular difference without making every optic-nerve fibre a
// generic 1000-fanout recurrent neuron.
constexpr std::uint32_t kV1Plane =
    static_cast<std::uint32_t>(VisionSystem::kHighResGanglionSide) *
    VisionSystem::kHighResGanglionSide;
constexpr std::uint32_t kV1Cells = kV1Plane * VisionSystem::kRetinalPathways;
constexpr std::uint32_t kSimpleOrientations = 4U;
constexpr std::uint32_t kSimpleCells = kV1Plane * kSimpleOrientations;
constexpr std::uint32_t kComplexSide = VisionSystem::kHighResGanglionSide / 2U;
constexpr std::uint32_t kComplexPlane = kComplexSide * kComplexSide;
constexpr std::uint32_t kComplexCells = kComplexPlane * kSimpleOrientations;
constexpr std::uint32_t kDisparityBins = 9U;
constexpr std::uint32_t kDisparityCells = kComplexPlane * kDisparityBins;
constexpr std::uint64_t kV1SparseRecurrentFanout = 8ULL;
constexpr std::uint64_t kEarlyVisualSparseFanout = 64ULL;
constexpr std::uint32_t kEyeMotorReserve = 64U;
constexpr std::uint32_t kNoVisualSpike = std::numeric_limits<std::uint32_t>::max();

std::uint32_t v1_begin(const BrainConfig& cfg) noexcept {
    return std::min(cfg.sensory_neurons, cfg.neurons);
}

std::uint32_t v1_limit(const BrainConfig& cfg) noexcept {
    const auto motor_count = std::min(cfg.motor_neurons, cfg.neurons);
    const auto motor_begin = cfg.neurons - motor_count;
    return motor_begin > kEyeMotorReserve ? motor_begin - kEyeMotorReserve : motor_begin;
}

std::uint32_t v1_end(const BrainConfig& cfg) noexcept {
    const auto begin = v1_begin(cfg);
    const auto limit = v1_limit(cfg);
    if (limit <= begin) return begin;
    return begin + std::min<std::uint32_t>(kV1Cells, limit - begin);
}

bool is_v1_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {
    return neuron >= v1_begin(cfg) && neuron < v1_end(cfg);
}

std::uint32_t simple_begin(const BrainConfig& cfg) noexcept { return v1_end(cfg); }
std::uint32_t simple_end(const BrainConfig& cfg) noexcept {
    const auto begin = simple_begin(cfg);
    const auto limit = v1_limit(cfg);
    if (limit <= begin) return begin;
    return begin + std::min<std::uint32_t>(kSimpleCells, limit - begin);
}
std::uint32_t complex_begin(const BrainConfig& cfg) noexcept { return simple_end(cfg); }
std::uint32_t complex_end(const BrainConfig& cfg) noexcept {
    const auto begin = complex_begin(cfg);
    const auto limit = v1_limit(cfg);
    if (limit <= begin) return begin;
    return begin + std::min<std::uint32_t>(kComplexCells, limit - begin);
}
std::uint32_t disparity_begin(const BrainConfig& cfg) noexcept { return complex_end(cfg); }
std::uint32_t disparity_end(const BrainConfig& cfg) noexcept {
    const auto begin = disparity_begin(cfg);
    const auto limit = v1_limit(cfg);
    if (limit <= begin) return begin;
    return begin + std::min<std::uint32_t>(kDisparityCells, limit - begin);
}
bool early_visual_complete(const BrainConfig& cfg) noexcept {
    return v1_end(cfg) - v1_begin(cfg) == kV1Cells &&
           simple_end(cfg) - simple_begin(cfg) == kSimpleCells &&
           complex_end(cfg) - complex_begin(cfg) == kComplexCells &&
           disparity_end(cfg) - disparity_begin(cfg) == kDisparityCells;
}
bool is_simple_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {
    return neuron >= simple_begin(cfg) && neuron < simple_end(cfg);
}
bool is_complex_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {
    return neuron >= complex_begin(cfg) && neuron < complex_end(cfg);
}
bool is_disparity_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {
    return neuron >= disparity_begin(cfg) && neuron < disparity_end(cfg);
}
bool is_early_visual_neuron(const BrainConfig& cfg, std::uint32_t neuron) noexcept {
    return is_v1_neuron(cfg, neuron) || is_simple_neuron(cfg, neuron) ||
           is_complex_neuron(cfg, neuron) || is_disparity_neuron(cfg, neuron);
}

} // namespace

Brain::Brain(BrainConfig cfg)
    : cfg_(cfg),
      queue_(static_cast<std::uint32_t>(cfg.max_delay_ms) + 2U),
      text_(0, std::min({cfg.text_sensory_neurons, cfg.sensory_neurons, cfg.neurons})),
      tiers_(std::max<std::uint32_t>(1, (cfg.neurons + 255U) / 256U)),
      memory_(cfg.memory_max_episodes, cfg.memory_engram_neurons),
      maintenance_rng_(cfg.seed ^ 0x534C454550ULL) {}

bool Brain::high_res_vision_enabled() const noexcept {
    if (cfg_.neurons == 0 || cfg_.dendrites_per_neuron == 0) return false;
    return v1_end(cfg_) - v1_begin(cfg_) == kV1Cells;
}

void Brain::configure_vision_anatomy() {
    const auto sensory_end = std::min(cfg_.sensory_neurons, cfg_.neurons);
    const auto text_end = std::min({cfg_.text_sensory_neurons, cfg_.sensory_neurons, cfg_.neurons});
    const auto legacy_capacity = sensory_end > text_end ? sensory_end - text_end : 0U;
    legacy_vision_.configure(text_end, legacy_capacity);
    if (high_res_vision_enabled()) {
        vision_.configure(VisionSystem::kHighResAfferentBase, VisionSystem::kHighResAfferentCount);
    } else {
        vision_.configure(text_end, legacy_capacity);
    }
    legacy_vision_.set_gaze(vision_.gaze_x(), vision_.gaze_y());
    if (high_res_vision_enabled()) {
        visual_last_afferent_ms_.assign(VisionSystem::kHighResAfferentCount, kNoVisualSpike);
        visual_last_afferent_response_.assign(VisionSystem::kHighResAfferentCount, 0.0F);
    } else {
        visual_last_afferent_ms_.clear();
        visual_last_afferent_response_.clear();
    }
    configure_visual_detail_cortex();
    reset_early_vision_telemetry();
}

void Brain::reset_early_vision_telemetry() {
    early_vision_telemetry_ = {};
    early_vision_telemetry_.frame_started_ms = clock_.now_ms();
    reset_visual_detail_frame();
}

void Brain::record_early_visual_spike(std::uint32_t neuron) {
    if (is_v1_neuron(cfg_, neuron)) {
        early_vision_telemetry_.v1_cells.push_back(neuron);
        return;
    }
    if (is_simple_neuron(cfg_, neuron)) {
        early_vision_telemetry_.simple_cells.push_back(neuron);
        const auto rel = neuron - simple_begin(cfg_);
        const auto ori = std::min<std::uint32_t>(kSimpleOrientations - 1U, rel / kV1Plane);
        ++early_vision_telemetry_.orientation_spikes[ori];
        return;
    }
    if (is_complex_neuron(cfg_, neuron)) {
        early_vision_telemetry_.complex_cells.push_back(neuron);
        return;
    }
    if (is_disparity_neuron(cfg_, neuron)) {
        early_vision_telemetry_.disparity_cells.push_back(neuron);
        const auto rel = neuron - disparity_begin(cfg_);
        const auto bin = std::min<std::uint32_t>(kDisparityBins - 1U, rel / kComplexPlane);
        ++early_vision_telemetry_.disparity_spikes[bin];
    }
}

void Brain::propagate_v1_to_simple(std::uint32_t neuron) {
    if (!early_visual_complete(cfg_) || !is_v1_neuron(cfg_, neuron)) return;
    const auto rel = neuron - v1_begin(cfg_);
    const auto channel = rel / kV1Plane;
    if (channel >= 6U) return;
    const auto cell = rel % kV1Plane;
    const int x = static_cast<int>(cell % VisionSystem::kHighResGanglionSide);
    const int y = static_cast<int>(cell / VisionSystem::kHighResGanglionSide);
    static constexpr std::array<int, 4> dx{1, 1, 0, 1};
    static constexpr std::array<int, 4> dy{0, 1, 1, -1};
    const auto now = static_cast<std::uint32_t>(clock_.now_ms());

    // Simple-cell orientation preference is a local spatiotemporal coincidence:
    // a V1 spike becomes strong evidence only when nearby V1 cells on the same
    // axis fired within a few milliseconds. This is low-level anatomy, not a
    // fixed object/shape classifier; no unit knows what a line or object is.
    for (std::uint32_t ori = 0; ori < kSimpleOrientations; ++ori) {
        std::uint32_t support = 1U;
        for (int radius = 1; radius <= 2; ++radius) {
            for (int sign : {-1, 1}) {
                const int nx = x + sign * radius * dx[ori];
                const int ny = y + sign * radius * dy[ori];
                if (nx < 0 || ny < 0 ||
                    nx >= static_cast<int>(VisionSystem::kHighResGanglionSide) ||
                    ny >= static_cast<int>(VisionSystem::kHighResGanglionSide)) continue;
                const auto neighbour = v1_begin(cfg_) + channel * kV1Plane +
                    static_cast<std::uint32_t>(ny) * VisionSystem::kHighResGanglionSide +
                    static_cast<std::uint32_t>(nx);
                const auto last = last_spike_ms_[neighbour];
                if (last == std::numeric_limits<std::uint32_t>::max() || last > now || now - last > 5U)
                    continue;
                support += radius == 1 ? 2U : 1U;
            }
        }
        if (support < 3U) continue;

        const auto target = simple_begin(cfg_) + ori * kV1Plane + cell;
        const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;
        const auto branch = static_cast<std::uint16_t>(
            (channel * 5U + ori * 7U) % cfg_.dendrites_per_neuron);
        dendrite_v_[base + branch] += 0.88F + 0.13F * static_cast<float>(std::min(5U, support));
        activate(target);
    }
}

void Brain::propagate_simple_to_complex(std::uint32_t neuron) {
    if (!early_visual_complete(cfg_) || !is_simple_neuron(cfg_, neuron)) return;
    const auto rel = neuron - simple_begin(cfg_);
    const auto ori = rel / kV1Plane;
    const auto cell = rel % kV1Plane;
    const auto x = static_cast<std::uint32_t>(cell % VisionSystem::kHighResGanglionSide);
    const auto y = static_cast<std::uint32_t>(cell / VisionSystem::kHighResGanglionSide);
    const int cx = static_cast<int>(x / 2U);
    const int cy = static_cast<int>(y / 2U);

    // The 48x48 -> 24x24 reduction already pools a local 2x2 group of
    // same-orientation simple cells into one complex cell. That is the compact
    // model's phase/position tolerance. Do not dilate each event into another
    // 3x3 complex neighbourhood: that second pooling stage destroys fine
    // retinotopic differences in dense scenes.
    const auto target = complex_begin(cfg_) + ori * kComplexPlane +
        static_cast<std::uint32_t>(cy) * kComplexSide + static_cast<std::uint32_t>(cx);
    const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;
    const auto branch = static_cast<std::uint16_t>((ori * 7U) % cfg_.dendrites_per_neuron);
    dendrite_v_[base + branch] += 0.62F;
    activate(target);
}

void Brain::project_visual_afferent(const RetinalSpike& spike) {
    if (!VisionSystem::is_high_res_afferent(spike.sensory_neuron)) {
        stimulate(spike.sensory_neuron, 16.0F + 5.0F * spike.response);
        return;
    }

    // The grown detail cortex receives an eye-specific copy before the legacy
    // binocular V1 convergence below. Thus no information has to be recovered
    // from an already fused 48x48 representation.
    project_visual_detail_afferent(spike);

    constexpr std::uint32_t plane = kV1Plane;
    constexpr std::uint32_t eye_stride = plane * VisionSystem::kRetinalPathways;
    const auto relative = spike.sensory_neuron - VisionSystem::kHighResAfferentBase;
    const auto eye = std::min<std::uint32_t>(1U, relative / eye_stride);
    const auto within_eye = relative % eye_stride;
    const auto channel = std::min<std::uint32_t>(
        VisionSystem::kRetinalPathways - 1U, within_eye / plane);
    const auto retinal_cell = within_eye % plane;

    if (early_visual_complete(cfg_) &&
        visual_last_afferent_ms_.size() == VisionSystem::kHighResAfferentCount &&
        visual_last_afferent_response_.size() == VisionSystem::kHighResAfferentCount) {
        const auto now = static_cast<std::uint32_t>(clock_.now_ms());
        const auto local_index = eye * eye_stride + within_eye;
        const auto x = static_cast<int>(spike.x);
        const auto y = static_cast<int>(spike.y);
        const auto other_eye = 1U - eye;

        // One ganglion event votes for one best binocular correspondence, not
        // every nearby candidate. This local winner-take-best rule suppresses
        // the false broad disparity cloud that identical images produced.
        int best_d = 99;
        float best_score = std::numeric_limits<float>::max();
        if (channel <= 1U) { // luminance ON/OFF carry the most reliable geometry
            for (int d = -4; d <= 4; ++d) {
                const int ox = x + d;
                if (ox < 0 || ox >= static_cast<int>(VisionSystem::kHighResGanglionSide)) continue;
                const auto other_cell = static_cast<std::uint32_t>(y) *
                    VisionSystem::kHighResGanglionSide + static_cast<std::uint32_t>(ox);
                const auto other_index = other_eye * eye_stride + channel * plane + other_cell;
                const auto last = visual_last_afferent_ms_[other_index];
                if (last == kNoVisualSpike || last > now || now - last > 7U) continue;
                const float response_error = std::abs(
                    spike.response - visual_last_afferent_response_[other_index]);
                const float timing_error = 0.065F * static_cast<float>(now - last);
                const float foveal_prior = 0.012F * static_cast<float>(std::abs(d));
                const float score = response_error + timing_error + foveal_prior;
                if (score < best_score) { best_score = score; best_d = d; }
            }
        }

        if (best_d != 99 && best_score < 0.58F) {
            const int signed_d = eye == 0U ? best_d : -best_d;
            const auto bin = static_cast<std::uint32_t>(std::clamp(signed_d + 4, 0, 8));
            const auto coarse_x = static_cast<std::uint32_t>(x) / 2U;
            const auto coarse_y = static_cast<std::uint32_t>(y) / 2U;
            const auto target = disparity_begin(cfg_) + bin * kComplexPlane +
                coarse_y * kComplexSide + coarse_x;
            if (target < disparity_end(cfg_)) {
                const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;
                const auto branch = static_cast<std::uint16_t>(
                    (channel * 3U + eye * 13U) % cfg_.dendrites_per_neuron);
                dendrite_v_[base + branch] += 0.72F;
                activate(target);
            }
        }

        visual_last_afferent_ms_[local_index] = now;
        visual_last_afferent_response_[local_index] = spike.response;
    }

    // Binocular convergence happens here rather than in the retina. The same
    // retinotopic/channel cell receives both eyes, while separate dendritic
    // branches retain eye-of-origin for later disparity/vergence learning.
    const auto target = v1_begin(cfg_) + channel * plane + retinal_cell;
    if (target >= v1_end(cfg_)) return;

    const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;
    const auto eye_phase = eye * 8U +
        ((static_cast<std::uint32_t>(spike.x) & 1U) << 2U) +
        (static_cast<std::uint32_t>(spike.y) & 3U);
    const auto b0 = static_cast<std::uint16_t>(eye_phase % cfg_.dendrites_per_neuron);
    const auto b1 = static_cast<std::uint16_t>((eye_phase + 16U) % cfg_.dendrites_per_neuron);
    const float drive = 0.34F + 0.56F * std::clamp(spike.response, 0.0F, 1.0F);
    dendrite_v_[base + b0] += drive;
    dendrite_v_[base + b1] += drive * 0.72F;
    activate(target);
}

void Brain::initialize() {
    if (cfg_.text_sensory_neurons > cfg_.sensory_neurons ||
        cfg_.sensory_neurons > cfg_.neurons ||
        cfg_.motor_neurons > cfg_.neurons ||
        cfg_.coactivity_window_ms == 0 ||
        cfg_.association_period_ms == 0) {
        throw std::invalid_argument("invalid Shisei brain configuration");
    }

    motor_begin_anchor_ = cfg_.neurons - std::min(cfg_.motor_neurons, cfg_.neurons);
    growth_base_neurons_ = cfg_.neurons;
    growth_stages_.clear();

    configure_vision_anatomy();
    network_.initialize(cfg_);
    soma_v_.assign(cfg_.neurons, -65.0F);
    adaptation_.assign(cfg_.neurons, 0.0F);
    calcium_.assign(cfg_.neurons, 0.0F);
    dendrite_v_.assign(static_cast<std::size_t>(cfg_.neurons) * cfg_.dendrites_per_neuron, 0.0F);
    last_spike_ms_.assign(cfg_.neurons, std::numeric_limits<std::uint32_t>::max());
    active_stamp_.assign(cfg_.neurons, 0);
    recent_inputs_.assign(static_cast<std::size_t>(cfg_.neurons) * kRecentSlots, {});
    recent_head_.assign(cfg_.neurons, 0);
    experience_stamp_.assign(cfg_.neurons, 0);

    active_.clear();
    experience_spikes_.clear();
    experience_offsets_ms_.clear();
    experience_started_ms_ = 0;
    queue_.clear();
    memory_.clear();

    coactivity_.assign(std::max<std::uint16_t>(1U, cfg_.coactivity_capacity), {});
    coactivity_head_ = 0;
    coactivity_count_ = 0;
    next_association_ms_ = cfg_.association_period_ms;

    const auto edge_count = network_.edges().size();
    dirty_edge_bits_.assign((edge_count + 7U) / 8U, 0);
    dirty_edges_.clear();

    motor_votes_.fill(0);
    motor_channel_suppress_until_ms_.fill(0);
    motor_channel_command_until_ms_.fill(0);
    motor_output_.clear();
    next_motor_decode_ms_ = 0;
    motor_suppress_until_ms_ = 0;
    next_motor_exploration_ms_ = 0;
    last_motor_emit_ms_ = 0;
    last_motor_byte_ = 0;
    have_last_motor_byte_ = false;

    stamp_ = 1;
    experience_epoch_ = 1;
    recording_experience_ = false;
    sleeping_ = false;
    modulator_ = 0.0F;
    stats_ = {};
}

void Brain::grow_to(std::uint32_t target_neurons) {
    if (target_neurons <= cfg_.neurons) return;
    if (cfg_.fanout == 0 || cfg_.dendrites_per_neuron == 0) {
        throw std::runtime_error("cannot grow an uninitialized brain");
    }

    const auto old_neurons = cfg_.neurons;
    if (motor_begin_anchor_ == std::numeric_limits<std::uint32_t>::max()) {
        motor_begin_anchor_ = old_neurons - std::min(cfg_.motor_neurons, old_neurons);
    }
    if (growth_base_neurons_ == 0) growth_base_neurons_ = old_neurons;

    BrainConfig next = cfg_;
    next.neurons = target_neurons;
    constexpr std::uint32_t kDevelopedEngramCeiling = 1536U;
    const auto developmental_engram = std::min<std::uint32_t>(
        kDevelopedEngramCeiling,
        std::max<std::uint32_t>(cfg_.memory_engram_neurons, target_neurons / 160U));
    next.memory_engram_neurons = static_cast<std::uint16_t>(developmental_engram);
    const std::uint64_t seed = maintenance_rng_.next() ^
        (static_cast<std::uint64_t>(old_neurons) << 32U) ^ target_neurons ^ 0x47524F575448ULL;
    network_.grow_to(next, seed);
    cfg_ = next;
    memory_.expand_engram_limit(cfg_.memory_engram_neurons);

    soma_v_.resize(cfg_.neurons, -65.0F);
    adaptation_.resize(cfg_.neurons, 0.0F);
    calcium_.resize(cfg_.neurons, 0.0F);
    dendrite_v_.resize(static_cast<std::size_t>(cfg_.neurons) * cfg_.dendrites_per_neuron, 0.0F);
    last_spike_ms_.resize(cfg_.neurons, std::numeric_limits<std::uint32_t>::max());
    active_stamp_.resize(cfg_.neurons, 0U);
    recent_inputs_.resize(static_cast<std::size_t>(cfg_.neurons) * kRecentSlots);
    recent_head_.resize(cfg_.neurons, 0U);
    experience_stamp_.resize(cfg_.neurons, 0U);

    dirty_edge_bits_.resize((network_.edges().size() + 7U) / 8U, 0U);

    auto heat = tiers_.states();
    const auto ensembles = std::max<std::uint32_t>(1U, (cfg_.neurons + 255U) / 256U);
    const auto old_heat = static_cast<std::uint32_t>(heat.size());
    heat.resize(ensembles);
    for (std::uint32_t id = old_heat; id < ensembles; ++id) heat[id].id = id;
    tiers_.restore_states(std::move(heat));

    growth_stages_.push_back(GrowthStage{old_neurons, cfg_.neurons, seed});
    configure_visual_detail_cortex();
    stats_.active_neurons = static_cast<std::uint32_t>(active_.size());
}

void Brain::mark_edge_dirty(std::uint64_t edge_index) {
    if (edge_index >= network_.edges().size()) return;
    const auto byte = static_cast<std::size_t>(edge_index >> 3U);
    const auto mask = static_cast<std::uint8_t>(1U << (edge_index & 7U));
    if ((dirty_edge_bits_[byte] & mask) != 0) return;
    dirty_edge_bits_[byte] |= mask;
    dirty_edges_.push_back(edge_index);
}

void Brain::activate(std::uint32_t neuron) {
    if (neuron >= cfg_.neurons) return;
    if (active_stamp_[neuron] != stamp_) {
        active_stamp_[neuron] = stamp_;
        active_.push_back(neuron);
    }
}

void Brain::stimulate(std::uint32_t neuron, float amplitude) {
    if (neuron >= cfg_.neurons) return;
    const auto base = static_cast<std::size_t>(neuron) * cfg_.dendrites_per_neuron;
    dendrite_v_[base + (neuron % cfg_.dendrites_per_neuron)] += amplitude;
    activate(neuron);
}

void Brain::set_modulatory_signal(float value) noexcept {
    modulator_ = std::clamp(value, -1.0F, 1.0F);
}

void Brain::begin_experience() {
    recording_experience_ = true;
    experience_spikes_.clear();
    experience_offsets_ms_.clear();
    experience_started_ms_ = clock_.now_ms();
    ++experience_epoch_;
    if (experience_epoch_ == 0) {
        std::fill(experience_stamp_.begin(), experience_stamp_.end(), 0);
        experience_epoch_ = 1;
    }
}

void Brain::record_recent_input(std::uint32_t target, std::uint64_t edge_index) {
    const auto head = recent_head_[target]++ % kRecentSlots;
    auto& slot = recent_inputs_[static_cast<std::size_t>(target) * kRecentSlots + head];
    slot.edge_index = edge_index;
    slot.time_ms_lo = static_cast<std::uint32_t>(clock_.now_ms());
}

void Brain::apply_due_events() {
    auto events = queue_.take(clock_.now_ms());
    stats_.total_synaptic_events += events.size();

    for (const auto& ev : events) {
        if (ev.target >= cfg_.neurons) continue;
        // The append-only early detail cortex has explicit retinal/binocular/
        // remapping anatomy. Random birth-graph edges are allowed to carry its
        // output into generic cortex, but they must not inject arbitrary noise
        // back into the retinotopic sheet. Learned feedback can be added later
        // as its own structured pathway.
        if (is_visual_detail_neuron(ev.target)) continue;
        const auto branch = static_cast<std::uint16_t>(ev.compartment % cfg_.dendrites_per_neuron);
        dendrite_v_[static_cast<std::size_t>(ev.target) * cfg_.dendrites_per_neuron + branch] += ev.amplitude;
        record_recent_input(ev.target, ev.edge_index);
        activate(ev.target);
        tiers_.touch(ev.target / 256U, std::abs(ev.amplitude));
    }
}

void Brain::potentiate_recent_inputs(std::uint32_t neuron) {
    auto& edges = network_.edges_mut();
    const auto now = static_cast<std::uint32_t>(clock_.now_ms());
    const auto base = static_cast<std::size_t>(neuron) * kRecentSlots;

    for (std::uint32_t i = 0; i < kRecentSlots; ++i) {
        const auto& r = recent_inputs_[base + i];
        const auto age = now - r.time_ms_lo;
        if (age > 20 || r.edge_index >= edges.size()) continue;
        auto& syn = edges[static_cast<std::size_t>(r.edge_index)];
        if (!syn.plastic() || syn.dormant()) continue;
        const float window = std::exp(-static_cast<float>(age) / 10.0F);
        const float sleep_gain = sleeping_ ? 1.35F : 1.0F;
        syn.add_weight((0.0025F + 0.004F * std::max(0.0F, modulator_)) * window * sleep_gain);
        mark_edge_dirty(r.edge_index);
    }
}

void Brain::record_coactivity(std::uint32_t neuron) {
    if (coactivity_.empty()) return;
    coactivity_[coactivity_head_] = CoactivityTrace{
        neuron,
        static_cast<std::uint32_t>(clock_.now_ms())
    };
    coactivity_head_ = (coactivity_head_ + 1U) % static_cast<std::uint32_t>(coactivity_.size());
    coactivity_count_ = std::min<std::uint32_t>(
        coactivity_count_ + 1U,
        static_cast<std::uint32_t>(coactivity_.size()));
}

void Brain::emit_spike(std::uint32_t neuron) {
    ++stats_.total_spikes;
    record_early_visual_spike(neuron);
    if (is_v1_neuron(cfg_, neuron)) propagate_v1_to_simple(neuron);
    else if (is_simple_neuron(cfg_, neuron)) propagate_simple_to_complex(neuron);
    propagate_visual_detail_spike(neuron);
    potentiate_recent_inputs(neuron);
    record_coactivity(neuron);
    observe_motor_spike(neuron);
    last_spike_ms_[neuron] = static_cast<std::uint32_t>(clock_.now_ms());

    if (is_visual_detail_neuron(neuron)) {
        // Retina already performs strong adaptation. Keep only mild cortical
        // accommodation here so repeated fixations do not turn the same fine
        // structure into a different code purely through generic dynamics.
        calcium_[neuron] = std::min(2.0F, calcium_[neuron] + 0.07F);
        adaptation_[neuron] += 0.32F;
    } else {
        calcium_[neuron] = std::min(4.0F, calcium_[neuron] + 0.18F);
        adaptation_[neuron] += 1.4F;
    }

    if (recording_experience_ && experience_stamp_[neuron] != experience_epoch_) {
        experience_stamp_[neuron] = experience_epoch_;
        experience_spikes_.push_back(neuron);
        const auto dt = clock_.now_ms() >= experience_started_ms_
            ? clock_.now_ms() - experience_started_ms_
            : 0ULL;
        experience_offsets_ms_.push_back(static_cast<std::uint16_t>(
            std::min<std::uint64_t>(std::numeric_limits<std::uint16_t>::max(), dt)));
    }

    const auto begin = network_.edge_begin(neuron);
    auto end = network_.edge_end(neuron);
    // Early visual cortex is locally wired and sparse. Its anatomical direct
    // projections above carry retinotopy; only a small plastic recurrent tail
    // enters the generic cortex.
    if (is_visual_detail_neuron(neuron)) {
        // Direct retinotopic projections carry the dense visual stream. Keep
        // only a small plastic tail into generic cortex so 250M random edges do
        // not all fire for every retinal event.
        end = std::min<std::uint64_t>(end, begin + 24ULL);
    } else if (is_v1_neuron(cfg_, neuron)) {
        end = std::min<std::uint64_t>(end, begin + kV1SparseRecurrentFanout);
    } else if (is_early_visual_neuron(cfg_, neuron)) {
        end = std::min<std::uint64_t>(end, begin + kEarlyVisualSparseFanout);
    }
    auto& edges = network_.edges_mut();
    const auto now = static_cast<std::uint32_t>(clock_.now_ms());

    for (std::uint64_t idx = begin; idx < end; ++idx) {
        auto& syn = edges[static_cast<std::size_t>(idx)];
        if (syn.dormant()) continue;

        if (syn.plastic() && syn.target < last_spike_ms_.size()) {
            const auto last_post = last_spike_ms_[syn.target];
            if (last_post != std::numeric_limits<std::uint32_t>::max()) {
                const auto age = now - last_post;
                if (age <= 20) {
                    const float window = std::exp(-static_cast<float>(age) / 10.0F);
                    syn.add_weight(-0.0020F * window * (sleeping_ ? 1.15F : 1.0F));
                    mark_edge_dirty(idx);
                }
            }
        }

        queue_.schedule(clock_.now_ms(), syn.delay_ms, SynapticEvent{
            syn.target,
            idx,
            syn.weight(),
            syn.compartment()
        });
    }
}

bool Brain::associate_temporal_pair(std::uint32_t source,
                                    std::uint32_t target,
                                    std::uint32_t delay_ms,
                                    float gain) {
    if (source >= cfg_.neurons || target >= cfg_.neurons || source == target) return false;

    auto& edges = network_.edges_mut();
    const auto begin = network_.edge_begin(source);
    auto end = network_.edge_end(source);
    if (is_v1_neuron(cfg_, source)) {
        end = std::min<std::uint64_t>(end, begin + kV1SparseRecurrentFanout);
    } else if (is_early_visual_neuron(cfg_, source)) {
        end = std::min<std::uint64_t>(end, begin + kEarlyVisualSparseFanout);
    }
    if (begin >= end || edges[static_cast<std::size_t>(begin)].inhibitory()) return false;

    for (std::uint64_t idx = begin; idx < end; ++idx) {
        auto& syn = edges[static_cast<std::size_t>(idx)];
        if (syn.target == target && syn.plastic() && !syn.dormant()) {
            syn.add_weight(0.0035F * gain);
            mark_edge_dirty(idx);
            return true;
        }
    }

    std::uint64_t candidate = end;
    float weakest = std::numeric_limits<float>::max();
    const auto span = end - begin;
    const auto samples = std::min<std::uint64_t>(16U, span);
    for (std::uint64_t k = 0; k < samples; ++k) {
        const auto idx = begin + (maintenance_rng_.next() % span);
        const auto& syn = edges[static_cast<std::size_t>(idx)];
        if (!syn.plastic()) continue;
        if (syn.dormant()) {
            candidate = idx;
            break;
        }
        const float w = std::abs(syn.weight());
        if (w < weakest) {
            weakest = w;
            candidate = idx;
        }
    }

    if (candidate == end) return false;
    auto& syn = edges[static_cast<std::size_t>(candidate)];
    if (!syn.dormant() && std::abs(syn.weight()) > 0.115F) return false;

    syn.target = target;
    syn.weight_q = static_cast<std::int16_t>(
        std::clamp<int>(static_cast<int>((0.085F + 0.030F * gain) * 4096.0F), 1, 32767));
    syn.delay_ms = static_cast<std::uint8_t>(
        std::clamp<std::uint32_t>(delay_ms, 1U, cfg_.max_delay_ms));
    syn.meta = static_cast<std::uint8_t>((syn.meta & PackedSynapse::kCompartmentMask) |
                                         PackedSynapse::kPlastic);
    syn.set_dormant(false);
    mark_edge_dirty(candidate);
    return true;
}

void Brain::structural_association_pass() {
    if (sleeping_ || coactivity_count_ < 2 || coactivity_.empty()) return;

    const auto now = static_cast<std::uint32_t>(clock_.now_ms());
    const auto cap = static_cast<std::uint32_t>(coactivity_.size());
    const auto oldest = (coactivity_head_ + cap - coactivity_count_) % cap;
    const float gain = 1.0F + 0.5F * std::max(0.0F, modulator_);

    for (std::uint32_t sample = 0; sample < cfg_.association_samples_per_pass; ++sample) {
        const auto ia = static_cast<std::uint32_t>(maintenance_rng_.next() % coactivity_count_);
        const auto ib = static_cast<std::uint32_t>(maintenance_rng_.next() % coactivity_count_);
        if (ia == ib) continue;

        auto a = coactivity_[(oldest + ia) % cap];
        auto b = coactivity_[(oldest + ib) % cap];
        if (a.time_ms_lo > b.time_ms_lo) std::swap(a, b);
        const auto age = now - b.time_ms_lo;
        const auto dt = b.time_ms_lo - a.time_ms_lo;
        if (age > cfg_.coactivity_window_ms || dt > cfg_.coactivity_window_ms) continue;

        if (associate_temporal_pair(a.neuron, b.neuron, std::max<std::uint32_t>(1U, dt), gain)) {
            ++stats_.temporal_associations;
        }

        if (dt <= 12U && (maintenance_rng_.next() & 3ULL) == 0ULL) {
            if (associate_temporal_pair(b.neuron, a.neuron,
                                        std::max<std::uint32_t>(1U, dt), gain * 0.65F)) {
                ++stats_.temporal_associations;
            }
        }
    }
}

void Brain::update_active_neurons() {
    const auto current = active_;
    active_.clear();
    ++stamp_;
    if (stamp_ == 0) {
        std::fill(active_stamp_.begin(), active_stamp_.end(), 0);
        stamp_ = 1;
    }

    const bool population_busy =
        current.size() > std::max<std::size_t>(256U, static_cast<std::size_t>(cfg_.neurons) / 8U);

    for (const auto neuron : current) {
        const auto base = static_cast<std::size_t>(neuron) * cfg_.dendrites_per_neuron;
        float dendritic_drive = 0.0F;
        bool branch_spike = false;

        for (std::uint16_t b = 0; b < cfg_.dendrites_per_neuron; ++b) {
            float& v = dendrite_v_[base + b];
            v *= sleeping_ ? 0.82F : 0.86F;
            if (v > 0.9F) {
                branch_spike = true;
                dendritic_drive += 4.0F + 0.50F * std::tanh(v);
                v *= 0.35F;
            } else {
                dendritic_drive += 0.035F * std::tanh(v);
            }
        }

        adaptation_[neuron] *= sleeping_ ? 0.975F : 0.985F;
        calcium_[neuron] *= sleeping_ ? 0.992F : 0.9988F;

        if (!sleeping_ && !population_busy && !is_visual_detail_neuron(neuron) &&
            calcium_[neuron] > 0.06F && ((clock_.now_ms() + neuron) % 11U) == 0U) {
            const auto branch = static_cast<std::uint16_t>(
                (neuron + static_cast<std::uint32_t>(clock_.now_ms() / 11U)) %
                cfg_.dendrites_per_neuron);
            dendrite_v_[base + branch] += 0.22F + 0.55F * std::min(1.0F, calcium_[neuron]);
        }

        const float leak = (-65.0F - soma_v_[neuron]) * (sleeping_ ? 0.060F : 0.045F);
        const float working_bias = (sleeping_ || is_visual_detail_neuron(neuron))
            ? 0.0F : std::min(0.45F, calcium_[neuron] * 0.12F);
        soma_v_[neuron] += leak + dendritic_drive + (branch_spike ? 2.0F : 0.0F) +
                           working_bias - adaptation_[neuron] * 0.035F;

        const float anatomical_threshold =
            is_visual_detail_neuron(neuron) ? -59.6F :
            is_disparity_neuron(cfg_, neuron) ? -60.0F :
            (is_simple_neuron(cfg_, neuron) || is_complex_neuron(cfg_, neuron)) ? -59.2F :
            -50.0F;
        const float dynamic_threshold = anatomical_threshold + calcium_[neuron] * 0.8F;
        if (soma_v_[neuron] >= dynamic_threshold) {
            soma_v_[neuron] = -68.0F;
            emit_spike(neuron);
        }

        bool still_active = std::abs(soma_v_[neuron] + 65.0F) > 0.05F ||
                            (!sleeping_ && !is_visual_detail_neuron(neuron) &&
                             calcium_[neuron] > 0.015F);
        for (std::uint16_t b = 0; b < cfg_.dendrites_per_neuron && !still_active; ++b) {
            still_active = std::abs(dendrite_v_[base + b]) > 0.01F;
        }
        if (still_active) activate(neuron);
    }

    stats_.active_neurons = static_cast<std::uint32_t>(active_.size());
}

void Brain::tick() {
    apply_due_events();
    update_active_neurons();
    maybe_motor_explore();
    decode_motor_window();

    if (clock_.now_ms() >= next_association_ms_) {
        structural_association_pass();
        next_association_ms_ = clock_.now_ms() + cfg_.association_period_ms;
    }

    if ((clock_.now_ms() % 100U) == 0U) {
        const auto ensembles = tiers_.states().size();
        tiers_.decay_and_rebalance(std::max<std::size_t>(1, ensembles / 32),
                                   std::max<std::size_t>(1, ensembles / 8));
    }

    clock_.advance_one_ms();
    stats_.subjective_ms = clock_.now_ms();
    stats_.episodic_memories = static_cast<std::uint32_t>(memory_.size());
}

void Brain::think(std::uint32_t subjective_ms) {
    for (std::uint32_t i = 0; i < subjective_ms; ++i) tick();
}

} // namespace shisei
