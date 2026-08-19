#include "shisei/brain.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace shisei {

Brain::Brain(BrainConfig cfg)
    : cfg_(cfg),
      queue_(static_cast<std::uint32_t>(cfg.max_delay_ms) + 2U),
      text_(0, std::min(cfg.sensory_neurons, cfg.neurons)),
      tiers_(std::max<std::uint32_t>(1, (cfg.neurons + 255U) / 256U)),
      memory_(cfg.memory_max_episodes, cfg.memory_engram_neurons),
      maintenance_rng_(cfg.seed ^ 0x534C454550ULL) {}

void Brain::initialize() {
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
    queue_.clear();
    memory_.clear();
    stats_ = {};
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
    ++experience_epoch_;
    if (experience_epoch_ == 0) {
        std::fill(experience_stamp_.begin(), experience_stamp_.end(), 0);
        experience_epoch_ = 1;
    }
}

void Brain::record_recent_input(std::uint32_t target, std::uint32_t edge_index_lo) {
    const auto head = recent_head_[target]++ % kRecentSlots;
    auto& slot = recent_inputs_[static_cast<std::size_t>(target) * kRecentSlots + head];
    slot.edge_index_lo = edge_index_lo;
    slot.time_ms_lo = static_cast<std::uint32_t>(clock_.now_ms());
}

void Brain::apply_due_events() {
    auto events = queue_.take(clock_.now_ms());
    stats_.total_synaptic_events += events.size();
    for (const auto& ev : events) {
        if (ev.target >= cfg_.neurons) continue;
        const auto branch = static_cast<std::uint16_t>(ev.compartment % cfg_.dendrites_per_neuron);
        dendrite_v_[static_cast<std::size_t>(ev.target) * cfg_.dendrites_per_neuron + branch] += ev.amplitude;
        record_recent_input(ev.target, ev.edge_index_lo);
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
        if (age > 20 || r.edge_index_lo >= edges.size()) continue;
        auto& syn = edges[r.edge_index_lo];
        if (!syn.plastic() || syn.dormant()) continue;
        const float window = std::exp(-static_cast<float>(age) / 10.0F);
        const float sleep_gain = sleeping_ ? 1.35F : 1.0F;
        syn.add_weight((0.0025F + 0.004F * std::max(0.0F, modulator_)) * window * sleep_gain);
    }
}

void Brain::emit_spike(std::uint32_t neuron) {
    ++stats_.total_spikes;
    potentiate_recent_inputs(neuron);
    last_spike_ms_[neuron] = static_cast<std::uint32_t>(clock_.now_ms());
    calcium_[neuron] = std::min(4.0F, calcium_[neuron] + 0.12F);
    adaptation_[neuron] += 1.4F;

    if (recording_experience_ && experience_stamp_[neuron] != experience_epoch_) {
        experience_stamp_[neuron] = experience_epoch_;
        experience_spikes_.push_back(neuron);
    }

    const auto begin = network_.edge_begin(neuron);
    const auto end = network_.edge_end(neuron);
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
                }
            }
        }
        SynapticEvent ev;
        ev.target = syn.target;
        ev.edge_index_lo = static_cast<std::uint32_t>(idx);
        ev.amplitude = syn.weight();
        ev.compartment = syn.compartment();
        queue_.schedule(clock_.now_ms(), syn.delay_ms, ev);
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
        calcium_[neuron] *= sleeping_ ? 0.992F : 0.997F;
        const float leak = (-65.0F - soma_v_[neuron]) * (sleeping_ ? 0.060F : 0.045F);
        const float nonlinear = branch_spike ? 2.0F : 0.0F;
        soma_v_[neuron] += leak + dendritic_drive + nonlinear - adaptation_[neuron] * 0.035F;

        const float dynamic_threshold = -50.0F + calcium_[neuron] * 0.8F;
        if (soma_v_[neuron] >= dynamic_threshold) {
            soma_v_[neuron] = -68.0F;
            emit_spike(neuron);
        }

        bool still_active = std::abs(soma_v_[neuron] + 65.0F) > 0.05F;
        for (std::uint16_t b = 0; b < cfg_.dendrites_per_neuron && !still_active; ++b)
            still_active = std::abs(dendrite_v_[base + b]) > 0.01F;
        if (still_active) activate(neuron);
    }
    stats_.active_neurons = static_cast<std::uint32_t>(active_.size());
}

void Brain::tick() {
    apply_due_events();
    update_active_neurons();
    if ((clock_.now_ms() % 100U) == 0U) {
        const auto ensembles = tiers_.states().size();
        const auto hot = std::max<std::size_t>(1, ensembles / 32);
        const auto warm = std::max<std::size_t>(1, ensembles / 8);
        tiers_.decay_and_rebalance(hot, warm);
    }
    clock_.advance_one_ms();
    stats_.subjective_ms = clock_.now_ms();
    stats_.episodic_memories = static_cast<std::uint32_t>(memory_.size());
}

void Brain::replay_episode(const Episode& episode, float amplitude) {
    if (episode.engram.empty()) return;
    for (const auto neuron : episode.engram) {
        if (neuron < cfg_.neurons) stimulate(neuron, amplitude);
    }
    ++stats_.memory_replays;
}

void Brain::remember_experience(const std::vector<std::uint32_t>& cue) {
    const float salience = std::clamp(0.20F + 0.65F * std::abs(modulator_) +
                                      0.15F * std::min(1.0F, static_cast<float>(experience_spikes_.size()) / 256.0F),
                                      0.0F, 1.0F);
    memory_.record(clock_.now_ms(), cue, experience_spikes_, salience);
    stats_.episodic_memories = static_cast<std::uint32_t>(memory_.size());
}

void Brain::present_text(std::string_view utf8, std::uint32_t frame_ms) {
    std::vector<std::uint32_t> cue;
    cue.reserve(utf8.size() * 12U);
    begin_experience();

    text_.for_each_frame(utf8, [&](const std::vector<std::uint32_t>& pattern) {
        cue.insert(cue.end(), pattern.begin(), pattern.end());
        for (const auto n : pattern) stimulate(n, 20.0F);
        for (std::uint32_t t = 0; t < frame_ms; ++t) tick();
    });

    // Associative recall happens from the neural cue; no word->meaning lookup table exists.
    const auto recalled = memory_.recall(clock_.now_ms(), cue);
    if (recalled.episode) {
        replay_episode(*recalled.episode, 3.0F);
        for (std::uint32_t t = 0; t < 8; ++t) tick();
    }
    remember_experience(cue);
    recording_experience_ = false;
}

void Brain::sleep_maintenance() {
    auto& edges = network_.edges_mut();
    if (edges.empty()) return;

    // Sampled synaptic homeostasis keeps 100M-edge maintenance bounded.
    constexpr std::uint32_t kSamples = 4096;
    for (std::uint32_t i = 0; i < kSamples; ++i) {
        auto& syn = edges[static_cast<std::size_t>(maintenance_rng_.next() % edges.size())];
        if (!syn.plastic() || syn.dormant()) continue;
        const float w = std::abs(syn.weight());
        if (w > 2.5F) syn.add_weight(syn.weight() > 0 ? -0.002F : 0.002F);
        if (w < 0.010F) syn.set_dormant(true);
    }
    memory_.decay_and_forget(clock_.now_ms());
}

void Brain::sleep(std::uint32_t subjective_ms) {
    sleeping_ = true;
    recording_experience_ = false;
    const auto end = clock_.now_ms() + subjective_ms;
    std::uint64_t next_replay = clock_.now_ms();
    std::uint64_t next_maintenance = clock_.now_ms();

    while (clock_.now_ms() < end) {
        if (clock_.now_ms() >= next_replay) {
            for (const auto* episode : memory_.replay_batch(clock_.now_ms(), cfg_.sleep_replay_batch)) {
                if (episode) replay_episode(*episode, 2.25F);
            }
            next_replay += 250U;
        }
        if (clock_.now_ms() >= next_maintenance) {
            sleep_maintenance();
            next_maintenance += 1000U;
        }
        tick();
    }
    sleeping_ = false;
}

} // namespace shisei
