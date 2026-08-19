#include "shisei/brain.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace shisei {

Brain::Brain(BrainConfig cfg)
    : cfg_(cfg),
      queue_(static_cast<std::uint32_t>(cfg.max_delay_ms) + 2U),
      text_(0, std::min(cfg.sensory_neurons, cfg.neurons)),
      tiers_(std::max<std::uint32_t>(1, (cfg.neurons + 255U) / 256U)) {}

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
    active_.clear();
    queue_.clear();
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
        if (!syn.plastic()) continue;
        const float window = std::exp(-static_cast<float>(age) / 10.0F);
        syn.add_weight((0.0025F + 0.004F * std::max(0.0F, modulator_)) * window);
    }
}

void Brain::emit_spike(std::uint32_t neuron) {
    ++stats_.total_spikes;
    potentiate_recent_inputs(neuron);
    last_spike_ms_[neuron] = static_cast<std::uint32_t>(clock_.now_ms());
    calcium_[neuron] = std::min(4.0F, calcium_[neuron] + 0.12F);
    adaptation_[neuron] += 1.4F;

    const auto begin = network_.edge_begin(neuron);
    const auto end = network_.edge_end(neuron);
    auto& edges = network_.edges_mut();
    const auto now = static_cast<std::uint32_t>(clock_.now_ms());

    for (std::uint64_t idx = begin; idx < end; ++idx) {
        auto& syn = edges[static_cast<std::size_t>(idx)];
        if (syn.plastic() && syn.target < last_spike_ms_.size()) {
            const auto last_post = last_spike_ms_[syn.target];
            if (last_post != std::numeric_limits<std::uint32_t>::max()) {
                const auto age = now - last_post;
                if (age <= 20) {
                    const float window = std::exp(-static_cast<float>(age) / 10.0F);
                    syn.add_weight(-0.0020F * window);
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
            v *= 0.86F;
            if (v > 0.9F) {
                branch_spike = true;
                dendritic_drive += 4.0F + 0.50F * std::tanh(v);
                v *= 0.35F;
            } else {
                dendritic_drive += 0.035F * std::tanh(v);
            }
        }

        adaptation_[neuron] *= 0.985F;
        calcium_[neuron] *= 0.997F;
        const float leak = (-65.0F - soma_v_[neuron]) * 0.045F;
        const float nonlinear = branch_spike ? 2.0F : 0.0F;
        soma_v_[neuron] += leak + dendritic_drive + nonlinear - adaptation_[neuron] * 0.035F;

        const float dynamic_threshold = -50.0F + calcium_[neuron] * 0.8F;
        if (soma_v_[neuron] >= dynamic_threshold) {
            soma_v_[neuron] = -68.0F;
            emit_spike(neuron);
        }

        bool still_active = std::abs(soma_v_[neuron] + 65.0F) > 0.05F;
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
    if ((clock_.now_ms() % 100U) == 0U) {
        const auto ensembles = tiers_.states().size();
        const auto hot = std::max<std::size_t>(1, ensembles / 32);
        const auto warm = std::max<std::size_t>(1, ensembles / 8);
        tiers_.decay_and_rebalance(hot, warm);
    }
    clock_.advance_one_ms();
    stats_.subjective_ms = clock_.now_ms();
}

void Brain::present_text(std::string_view utf8, std::uint32_t frame_ms) {
    text_.for_each_frame(utf8, [&](const std::vector<std::uint32_t>& pattern) {
        for (const auto n : pattern) stimulate(n, 20.0F);
        for (std::uint32_t t = 0; t < frame_ms; ++t) tick();
    });
}

} // namespace shisei
