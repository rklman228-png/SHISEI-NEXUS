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
constexpr std::uint64_t kV1SparseFanout = 64ULL;
constexpr std::uint32_t kEyeMotorReserve = 64U;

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
}

void Brain::project_visual_afferent(const RetinalSpike& spike) {
    if (!VisionSystem::is_high_res_afferent(spike.sensory_neuron)) {
        stimulate(spike.sensory_neuron, 16.0F + 5.0F * spike.response);
        return;
    }

    constexpr std::uint32_t plane = kV1Plane;
    constexpr std::uint32_t eye_stride = plane * VisionSystem::kRetinalPathways;
    const auto relative = spike.sensory_neuron - VisionSystem::kHighResAfferentBase;
    const auto eye = std::min<std::uint32_t>(1U, relative / eye_stride);
    const auto within_eye = relative % eye_stride;
    const auto channel = std::min<std::uint32_t>(
        VisionSystem::kRetinalPathways - 1U, within_eye / plane);
    const auto retinal_cell = within_eye % plane;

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
    potentiate_recent_inputs(neuron);
    record_coactivity(neuron);
    observe_motor_spike(neuron);
    last_spike_ms_[neuron] = static_cast<std::uint32_t>(clock_.now_ms());

    calcium_[neuron] = std::min(4.0F, calcium_[neuron] + 0.18F);
    adaptation_[neuron] += 1.4F;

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
    // V1 is a sparse early sensory projection. Allowing the generic 1000-edge
    // recurrent fanout here causes an artificial avalanche that biology avoids
    // through strongly local, sparse feed-forward/recurrent microcircuits.
    if (is_v1_neuron(cfg_, neuron)) {
        end = std::min<std::uint64_t>(end, begin + kV1SparseFanout);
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
    const auto end = network_.edge_end(source);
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

        if (!sleeping_ && !population_busy && calcium_[neuron] > 0.06F &&
            ((clock_.now_ms() + neuron) % 11U) == 0U) {
            const auto branch = static_cast<std::uint16_t>(
                (neuron + static_cast<std::uint32_t>(clock_.now_ms() / 11U)) %
                cfg_.dendrites_per_neuron);
            dendrite_v_[base + branch] += 0.22F + 0.55F * std::min(1.0F, calcium_[neuron]);
        }

        const float leak = (-65.0F - soma_v_[neuron]) * (sleeping_ ? 0.060F : 0.045F);
        const float working_bias = sleeping_ ? 0.0F : std::min(0.45F, calcium_[neuron] * 0.12F);
        soma_v_[neuron] += leak + dendritic_drive + (branch_spike ? 2.0F : 0.0F) +
                           working_bias - adaptation_[neuron] * 0.035F;

        const float dynamic_threshold = -50.0F + calcium_[neuron] * 0.8F;
        if (soma_v_[neuron] >= dynamic_threshold) {
            soma_v_[neuron] = -68.0F;
            emit_spike(neuron);
        }

        bool still_active = std::abs(soma_v_[neuron] + 65.0F) > 0.05F ||
                            (!sleeping_ && calcium_[neuron] > 0.015F);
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
