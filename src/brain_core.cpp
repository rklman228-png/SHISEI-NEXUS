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
    teacher_clamped_neurons_.assign(cfg_.neurons, 0);
    sequence_context_neurons_.assign(cfg_.neurons, 0);
    active_.clear();
    experience_spikes_.clear();
    queue_.clear();
    memory_.clear();
    motor_votes_.fill(0);
    motor_armed_.fill(true);
    motor_last_channel_emit_ms_.fill(0);
    motor_channel_suppress_until_ms_.fill(0);
    motor_channel_command_until_ms_.fill(0);
    motor_output_.clear();
    motor_teacher_forcing_ = false;
    next_motor_decode_ms_ = 0;
    motor_suppress_until_ms_ = 0;
    last_motor_emit_ms_ = 0;
    last_motor_byte_ = 0;
    have_last_motor_byte_ = false;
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

        // A text motor action requires fresh strong premotor drive. Random
        // recurrent residue inside the actuator is not itself a command.
        const auto mbegin = motor_begin();
        if (ev.target >= mbegin && ev.amplitude >= 0.50F && cfg_.fanout != 0) {
            const auto source = static_cast<std::uint32_t>(ev.edge_index / cfg_.fanout);
            if (source < mbegin) {
                const auto count = std::min(cfg_.motor_neurons, cfg_.neurons);
                const auto relative = ev.target - mbegin;
                const auto byte = count < 256U
                    ? (relative & 0xFFU)
                    : std::min<std::uint32_t>(255U, (relative * 256U) / count);
                if (clock_.now_ms() >= motor_channel_suppress_until_ms_[byte]) {
                    motor_channel_command_until_ms_[byte] = clock_.now_ms() + 18U;
                }
            }
        }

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
    }
}

void Brain::emit_spike(std::uint32_t neuron) {
    ++stats_.total_spikes;
    potentiate_recent_inputs(neuron);
    observe_motor_spike(neuron);
    last_spike_ms_[neuron] = static_cast<std::uint32_t>(clock_.now_ms());

    // Slow calcium trace is also a short-lived excitability trace. It is not a
    // symbolic "thought"; it only makes a recently active ensemble easier to reactivate.
    const bool sequence_context =
        neuron < sequence_context_neurons_.size() && sequence_context_neurons_[neuron] != 0;
    calcium_[neuron] = std::min(4.0F, calcium_[neuron] + (sequence_context ? 0.045F : 0.18F));
    adaptation_[neuron] += sequence_context ? 3.8F : 1.4F;

    if (recording_experience_ && experience_stamp_[neuron] != experience_epoch_) {
        experience_stamp_[neuron] = experience_epoch_;
        experience_spikes_.push_back(neuron);
    }

    // During guided imitation the motor cortex is clamped: the forced motor
    // act is experienced and plasticity can update incoming synapses, but its
    // outgoing sequence is not allowed to auto-run underneath the teacher.
    // Autonomous propagation is restored immediately outside teacher forcing.
    if (motor_teacher_forcing_ &&
        (neuron >= motor_begin() ||
         (neuron < teacher_clamped_neurons_.size() && teacher_clamped_neurons_[neuron] != 0))) {
        return;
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
        ev.edge_index = idx;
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

    const bool population_busy =
        current.size() > std::max<std::size_t>(256U, static_cast<std::size_t>(cfg_.neurons) / 8U);

    for (const auto neuron : current) {
        const auto base = static_cast<std::size_t>(neuron) * cfg_.dendrites_per_neuron;
        const bool sequence_context =
            neuron < sequence_context_neurons_.size() && sequence_context_neurons_[neuron] != 0;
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
        calcium_[neuron] *= sleeping_ ? 0.992F : (sequence_context ? 0.985F : 0.9988F);

        // Sparse reverberation: recently active cells get a tiny phase-shifted
        // dendritic nudge. When too much of the network is active, homeostatic
        // gating suppresses it to avoid a global seizure-like attractor.
        if (!sleeping_ && !sequence_context && !population_busy && calcium_[neuron] > 0.06F &&
            ((clock_.now_ms() + neuron) % 11U) == 0U) {
            const auto branch = static_cast<std::uint16_t>(
                (neuron + static_cast<std::uint32_t>(clock_.now_ms() / 11U)) %
                cfg_.dendrites_per_neuron);
            dendrite_v_[base + branch] += 0.22F + 0.55F * std::min(1.0F, calcium_[neuron]);
        }

        const float leak = (-65.0F - soma_v_[neuron]) * (sleeping_ ? 0.060F : 0.045F);
        const float working_bias = (sleeping_ || sequence_context)
            ? 0.0F : std::min(0.45F, calcium_[neuron] * 0.12F);
        soma_v_[neuron] += leak + dendritic_drive + (branch_spike ? 2.0F : 0.0F) +
                           working_bias - adaptation_[neuron] * 0.035F;

        const float dynamic_threshold = -50.0F + calcium_[neuron] * 0.8F;
        bool sequence_refractory = false;
        if (sequence_context && last_spike_ms_[neuron] != std::numeric_limits<std::uint32_t>::max()) {
            const auto age = static_cast<std::uint32_t>(clock_.now_ms()) - last_spike_ms_[neuron];
            sequence_refractory = age < 80U;
        }
        if (sequence_refractory) {
            // Do not let one premotor command fire twice from the same packet.
            // Residual dendritic energy is actively discharged during refractory.
            soma_v_[neuron] = std::min(soma_v_[neuron], -68.0F);
            for (std::uint16_t b = 0; b < cfg_.dendrites_per_neuron; ++b) {
                dendrite_v_[base + b] *= 0.45F;
            }
        } else if (soma_v_[neuron] >= dynamic_threshold) {
            soma_v_[neuron] = -68.0F;
            emit_spike(neuron);
        }

        bool still_active = std::abs(soma_v_[neuron] + 65.0F) > 0.05F ||
                            (!sleeping_ && !sequence_context && calcium_[neuron] > 0.015F);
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
    decode_motor_window();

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
