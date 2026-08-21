#include "shisei/brain.hpp"

#include <array>
#include <cmath>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <system_error>
#include <type_traits>

namespace shisei {
namespace {

constexpr std::array<char, 8> kMagicV8{'S','H','I','S','E','I','0','8'};
constexpr std::array<char, 8> kMagicV9{'S','H','I','S','E','I','0','9'};
constexpr std::array<char, 8> kMagicV10{'S','H','I','S','E','I','1','0'};
constexpr std::array<char, 8> kMagicV11{'S','H','I','S','E','I','1','1'};
constexpr std::array<char, 8> kMagicV12{'S','H','I','S','E','I','1','2'};
constexpr std::uint32_t kVersionV8 = 8;
constexpr std::uint32_t kVersionV9 = 9;
constexpr std::uint32_t kVersionV10 = 10;
constexpr std::uint32_t kVersionV11 = 11;
constexpr std::uint32_t kVersionV12 = 12;

template <class T>
void wp(std::ostream& o, const T& v) {
    static_assert(std::is_trivially_copyable_v<T>);
    o.write(reinterpret_cast<const char*>(&v), sizeof(T));
    if (!o) throw std::runtime_error("checkpoint write failed");
}

template <class T>
T rp(std::istream& i) {
    static_assert(std::is_trivially_copyable_v<T>);
    T v{};
    i.read(reinterpret_cast<char*>(&v), sizeof(T));
    if (!i) throw std::runtime_error("checkpoint read failed");
    return v;
}

template <class T>
void wv(std::ostream& o, const std::vector<T>& v) {
    static_assert(std::is_trivially_copyable_v<T>);
    wp(o, static_cast<std::uint64_t>(v.size()));
    if (!v.empty()) {
        o.write(reinterpret_cast<const char*>(v.data()),
                static_cast<std::streamsize>(v.size() * sizeof(T)));
        if (!o) throw std::runtime_error("checkpoint vector write failed");
    }
}

template <class T>
std::vector<T> rv(std::istream& i,
                  std::uint64_t max,
                  std::uint64_t exact = std::numeric_limits<std::uint64_t>::max()) {
    static_assert(std::is_trivially_copyable_v<T>);
    const auto n = rp<std::uint64_t>(i);
    if (n > max || (exact != std::numeric_limits<std::uint64_t>::max() && n != exact)) {
        throw std::runtime_error("checkpoint vector size invalid");
    }
    if (n > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max())) {
        throw std::runtime_error("checkpoint vector too large");
    }
    std::vector<T> v(static_cast<std::size_t>(n));
    if (!v.empty()) {
        i.read(reinterpret_cast<char*>(v.data()),
               static_cast<std::streamsize>(v.size() * sizeof(T)));
        if (!i) throw std::runtime_error("checkpoint vector read failed");
    }
    return v;
}

void ws(std::ostream& o, const std::string& s) {
    wp(o, static_cast<std::uint64_t>(s.size()));
    if (!s.empty()) {
        o.write(s.data(), static_cast<std::streamsize>(s.size()));
        if (!o) throw std::runtime_error("checkpoint string write failed");
    }
}

std::string rs(std::istream& i, std::uint64_t max) {
    const auto n = rp<std::uint64_t>(i);
    if (n > max) throw std::runtime_error("checkpoint string too large");
    std::string s(static_cast<std::size_t>(n), '\0');
    if (!s.empty()) {
        i.read(s.data(), static_cast<std::streamsize>(s.size()));
        if (!i) throw std::runtime_error("checkpoint string read failed");
    }
    return s;
}

void wc(std::ostream& o, const BrainConfig& c) {
    wp(o, c.neurons);
    wp(o, c.fanout);
    wp(o, c.dendrites_per_neuron);
    wp(o, c.sensory_neurons);
    wp(o, c.text_sensory_neurons);
    wp(o, c.motor_neurons);
    wp(o, c.max_delay_ms);
    wp(o, c.seed);
    wp(o, c.local_connectivity_percent);
    wp(o, c.local_radius_neurons);
    wp(o, c.memory_max_episodes);
    wp(o, c.memory_engram_neurons);
    wp(o, c.sleep_replay_batch);
    wp(o, c.structural_maintenance_samples);
    wp(o, c.structural_regrowth_attempts);
    wp(o, c.coactivity_window_ms);
    wp(o, c.coactivity_capacity);
    wp(o, c.association_samples_per_pass);
    wp(o, c.association_period_ms);
    wp(o, c.motor_exploration_permille);
}

BrainConfig rc(std::istream& i) {
    BrainConfig c;
    c.neurons = rp<std::uint32_t>(i);
    c.fanout = rp<std::uint32_t>(i);
    c.dendrites_per_neuron = rp<std::uint16_t>(i);
    c.sensory_neurons = rp<std::uint32_t>(i);
    c.text_sensory_neurons = rp<std::uint32_t>(i);
    c.motor_neurons = rp<std::uint32_t>(i);
    c.max_delay_ms = rp<std::uint8_t>(i);
    c.seed = rp<std::uint64_t>(i);
    c.local_connectivity_percent = rp<std::uint8_t>(i);
    c.local_radius_neurons = rp<std::uint32_t>(i);
    c.memory_max_episodes = rp<std::uint32_t>(i);
    c.memory_engram_neurons = rp<std::uint16_t>(i);
    c.sleep_replay_batch = rp<std::uint16_t>(i);
    c.structural_maintenance_samples = rp<std::uint32_t>(i);
    c.structural_regrowth_attempts = rp<std::uint32_t>(i);
    c.coactivity_window_ms = rp<std::uint16_t>(i);
    c.coactivity_capacity = rp<std::uint16_t>(i);
    c.association_samples_per_pass = rp<std::uint16_t>(i);
    c.association_period_ms = rp<std::uint16_t>(i);
    c.motor_exploration_permille = rp<std::uint16_t>(i);

    if (c.neurons == 0 || c.fanout == 0 || c.dendrites_per_neuron == 0 ||
        c.dendrites_per_neuron > 32 || c.max_delay_ms == 0 ||
        c.local_connectivity_percent > 100 || c.sensory_neurons > c.neurons ||
        c.text_sensory_neurons > c.sensory_neurons || c.motor_neurons > c.neurons ||
        c.coactivity_window_ms == 0 || c.coactivity_capacity == 0 ||
        c.association_period_ms == 0 || c.motor_exploration_permille > 1000) {
        throw std::runtime_error("checkpoint config invalid");
    }
    return c;
}

void wstats(std::ostream& o, const BrainStats& s) {
    wp(o, s.subjective_ms);
    wp(o, s.total_spikes);
    wp(o, s.total_synaptic_events);
    wp(o, s.memory_replays);
    wp(o, s.pruned_synapses);
    wp(o, s.regrown_synapses);
    wp(o, s.temporal_associations);
    wp(o, s.motor_explorations);
    wp(o, s.active_neurons);
    wp(o, s.episodic_memories);
}

BrainStats rstats(std::istream& i) {
    BrainStats s;
    s.subjective_ms = rp<std::uint64_t>(i);
    s.total_spikes = rp<std::uint64_t>(i);
    s.total_synaptic_events = rp<std::uint64_t>(i);
    s.memory_replays = rp<std::uint64_t>(i);
    s.pruned_synapses = rp<std::uint64_t>(i);
    s.regrown_synapses = rp<std::uint64_t>(i);
    s.temporal_associations = rp<std::uint64_t>(i);
    s.motor_explorations = rp<std::uint64_t>(i);
    s.active_neurons = rp<std::uint32_t>(i);
    s.episodic_memories = rp<std::uint32_t>(i);
    return s;
}

void validate_packed_synapse(const PackedSynapse& syn, const BrainConfig& c) {
    if (syn.target >= c.neurons || syn.delay_ms == 0 || syn.delay_ms > c.max_delay_ms ||
        syn.compartment() >= c.dendrites_per_neuron) {
        throw std::runtime_error("bad delta synapse");
    }
}

} // namespace

void Brain::save_checkpoint(const std::filesystem::path& path) const {
    const auto tmp = path.string() + ".tmp";
    std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
    if (!o) throw std::runtime_error("cannot open checkpoint temp");

    o.write(kMagicV12.data(), static_cast<std::streamsize>(kMagicV12.size()));
    wp(o, kVersionV12);
    wc(o, cfg_);
    const auto saved_motor_begin = motor_begin();
    wp(o, saved_motor_begin);
    wp(o, growth_base_neurons_ ? growth_base_neurons_ : cfg_.neurons);
    wp(o, static_cast<std::uint32_t>(growth_stages_.size()));
    for (const auto& stage : growth_stages_) {
        wp(o, stage.from_neurons); wp(o, stage.to_neurons); wp(o, stage.seed);
    }
    wp(o, clock_.now_ms());
    wp(o, clock_.training_speed());
    wstats(o, stats_);
    wp(o, stamp_);
    wp(o, experience_epoch_);
    wp(o, recording_experience_);
    wp(o, sleeping_);
    wp(o, modulator_);
    wp(o, maintenance_rng_.state());
    wp(o, coactivity_head_);
    wp(o, coactivity_count_);
    wp(o, next_association_ms_);

    wp(o, static_cast<std::uint64_t>(dirty_edges_.size()));
    const auto& edges = network_.edges();
    for (const auto index : dirty_edges_) {
        if (index >= edges.size()) throw std::runtime_error("dirty edge index invalid");
        wp(o, index);
        wp(o, edges[static_cast<std::size_t>(index)]);
    }

    wv(o, soma_v_);
    wv(o, adaptation_);
    wv(o, calcium_);
    wv(o, dendrite_v_);
    wv(o, last_spike_ms_);
    wv(o, active_);
    wv(o, active_stamp_);
    wv(o, recent_head_);
    wv(o, experience_spikes_);
    wv(o, experience_offsets_ms_);
    wp(o, experience_started_ms_);
    wv(o, experience_stamp_);
    wv(o, coactivity_);

    wp(o, motor_votes_);
    wp(o, motor_channel_suppress_until_ms_);
    wp(o, motor_channel_command_until_ms_);
    ws(o, motor_output_);
    wp(o, next_motor_decode_ms_);
    wp(o, motor_suppress_until_ms_);
    wp(o, last_motor_emit_ms_);
    wp(o, last_motor_byte_);
    wp(o, have_last_motor_byte_);

    wp(o, static_cast<std::uint64_t>(recent_inputs_.size()));
    for (const auto& r : recent_inputs_) {
        wp(o, r.edge_index);
        wp(o, r.time_ms_lo);
    }

    const auto& slots = queue_.slots();
    wp(o, static_cast<std::uint64_t>(slots.size()));
    for (const auto& slot : slots) {
        wp(o, static_cast<std::uint64_t>(slot.size()));
        for (const auto& e : slot) {
            wp(o, e.target);
            wp(o, e.edge_index);
            wp(o, e.amplitude);
            wp(o, e.compartment);
        }
    }

    const auto& heat = tiers_.states();
    wp(o, static_cast<std::uint64_t>(heat.size()));
    for (const auto& h : heat) {
        wp(o, h.id);
        wp(o, h.score);
        wp(o, static_cast<std::uint8_t>(h.tier));
    }

    const auto& eps = memory_.episodes();
    wp(o, static_cast<std::uint64_t>(eps.size()));
    for (const auto& e : eps) {
        wp(o, e.born_ms);
        wp(o, e.ended_ms);
        wp(o, e.last_recalled_ms);
        wp(o, e.strength);
        wp(o, e.salience);
        wp(o, e.recalls);
        wv(o, e.cue);
        wv(o, e.cue_trace);
        wv(o, e.engram);
        wv(o, e.trace);
    }

    // V11 adds the peripheral visual organ and its independent effector state.
    // These values are physiology, not learned semantic state: they preserve
    // where the eyes were looking and how each receptor was light-adapted.
    wp(o, eye_motor_votes_);
    wp(o, eye_motor_suppress_until_ms_);
    wp(o, eye_motor_command_until_ms_);
    wp(o, next_eye_motor_decode_ms_);
    wp(o, vision_.gaze_x());
    wp(o, vision_.gaze_y());
    wv(o, vision_.adaptation());
    wv(o, vision_.previous_luminance());

    o.flush();
    if (!o) throw std::runtime_error("checkpoint flush failed");
    o.close();

    std::error_code ec;
    std::filesystem::remove(path, ec);
    ec.clear();
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(tmp);
        throw std::runtime_error("checkpoint rename failed: " + ec.message());
    }
}

void Brain::load_checkpoint(const std::filesystem::path& path) {
    std::ifstream i(path, std::ios::binary);
    if (!i) throw std::runtime_error("cannot open checkpoint");

    std::array<char, 8> magic{};
    i.read(magic.data(), static_cast<std::streamsize>(magic.size()));
    if (!i) throw std::runtime_error("not a Shisei checkpoint");
    const auto version = rp<std::uint32_t>(i);
    const bool is_v8 = magic == kMagicV8 && version == kVersionV8;
    const bool is_v9 = magic == kMagicV9 && version == kVersionV9;
    const bool is_v10 = magic == kMagicV10 && version == kVersionV10;
    const bool is_v11 = magic == kMagicV11 && version == kVersionV11;
    const bool is_v12 = magic == kMagicV12 && version == kVersionV12;
    const bool has_temporal_state = is_v9 || is_v10 || is_v11 || is_v12;
    if (!is_v8 && !is_v9 && !is_v10 && !is_v11 && !is_v12) {
        throw std::runtime_error("unsupported Shisei checkpoint version");
    }

    const auto c = rc(i);
    std::uint32_t saved_motor_begin = c.neurons - std::min(c.motor_neurons, c.neurons);
    std::uint32_t growth_base = c.neurons;
    std::vector<GrowthStage> growth_stages;
    if (is_v12) {
        saved_motor_begin = rp<std::uint32_t>(i);
        growth_base = rp<std::uint32_t>(i);
        const auto gn = rp<std::uint32_t>(i);
        if (gn > 1024U || growth_base == 0U || growth_base > c.neurons ||
            saved_motor_begin >= c.neurons || saved_motor_begin + c.motor_neurons > c.neurons) {
            throw std::runtime_error("checkpoint growth anatomy invalid");
        }
        growth_stages.reserve(gn);
        auto expected_from = growth_base;
        for (std::uint32_t g = 0; g < gn; ++g) {
            GrowthStage stage;
            stage.from_neurons = rp<std::uint32_t>(i);
            stage.to_neurons = rp<std::uint32_t>(i);
            stage.seed = rp<std::uint64_t>(i);
            if (stage.from_neurons != expected_from || stage.to_neurons <= stage.from_neurons ||
                stage.to_neurons > c.neurons) throw std::runtime_error("bad growth lineage");
            expected_from = stage.to_neurons;
            growth_stages.push_back(stage);
        }
        if ((!growth_stages.empty() && growth_stages.back().to_neurons != c.neurons) ||
            (growth_stages.empty() && growth_base != c.neurons)) {
            throw std::runtime_error("incomplete growth lineage");
        }
    }
    const auto t = rp<std::uint64_t>(i);
    const auto speed = rp<double>(i);
    const auto st = rstats(i);
    const auto stamp = rp<std::uint32_t>(i);
    const auto exp_epoch = rp<std::uint32_t>(i);
    const auto recording = rp<bool>(i);
    const auto sleeping = rp<bool>(i);
    const auto mod = rp<float>(i);
    const auto rng = rp<std::uint64_t>(i);
    const auto co_head = rp<std::uint32_t>(i);
    const auto co_count = rp<std::uint32_t>(i);
    const auto next_assoc = rp<std::uint64_t>(i);

    const auto n64 = static_cast<std::uint64_t>(c.neurons);
    const auto d64 = n64 * c.dendrites_per_neuron;
    const auto e64 = c.synapse_count();

    const auto dirty_count = rp<std::uint64_t>(i);
    if (dirty_count > e64) throw std::runtime_error("too many delta synapses");
    std::vector<std::pair<std::uint64_t, PackedSynapse>> deltas;
    deltas.reserve(static_cast<std::size_t>(dirty_count));
    for (std::uint64_t x = 0; x < dirty_count; ++x) {
        const auto index = rp<std::uint64_t>(i);
        const auto syn = rp<PackedSynapse>(i);
        if (index >= e64) throw std::runtime_error("bad delta edge index");
        validate_packed_synapse(syn, c);
        deltas.emplace_back(index, syn);
    }

    auto soma = rv<float>(i, n64, n64);
    auto adapt = rv<float>(i, n64, n64);
    auto calcium = rv<float>(i, n64, n64);
    auto dend = rv<float>(i, d64, d64);
    auto last = rv<std::uint32_t>(i, n64, n64);
    auto active = rv<std::uint32_t>(i, n64);
    auto astamp = rv<std::uint32_t>(i, n64, n64);
    auto rhead = rv<std::uint8_t>(i, n64, n64);
    auto espikes = rv<std::uint32_t>(i, n64);
    std::vector<std::uint16_t> eoffsets;
    std::uint64_t exp_started = t;
    if (has_temporal_state) {
        eoffsets = rv<std::uint16_t>(i, n64);
        if (eoffsets.size() != espikes.size()) {
            throw std::runtime_error("experience timing size invalid");
        }
        exp_started = rp<std::uint64_t>(i);
    } else {
        eoffsets.assign(espikes.size(), 0U);
    }
    auto estamp = rv<std::uint32_t>(i, n64, n64);
    auto coactivity = rv<CoactivityTrace>(i, c.coactivity_capacity, c.coactivity_capacity);

    for (const auto q : active) if (q >= c.neurons) throw std::runtime_error("bad active neuron");
    for (const auto q : espikes) if (q >= c.neurons) throw std::runtime_error("bad experience neuron");
    for (const auto& q : coactivity) if (q.neuron >= c.neurons) throw std::runtime_error("bad coactivity neuron");
    if (co_head >= c.coactivity_capacity || co_count > c.coactivity_capacity) {
        throw std::runtime_error("bad coactivity ring state");
    }

    const auto mvotes = rp<std::array<std::uint16_t, 256>>(i);
    const auto msuppress = rp<std::array<std::uint64_t, 256>>(i);
    const auto mcommand = rp<std::array<std::uint64_t, 256>>(i);
    auto mout = rs(i, 16ULL * 1024ULL * 1024ULL);
    const auto nextdecode = rp<std::uint64_t>(i);
    const auto globalsuppress = rp<std::uint64_t>(i);
    const auto lastemit = rp<std::uint64_t>(i);
    const auto lastbyte = rp<std::uint8_t>(i);
    const auto havelast = rp<bool>(i);

    const auto rn = rp<std::uint64_t>(i);
    if (rn != n64 * kRecentSlots) throw std::runtime_error("recent-input size invalid");
    std::vector<RecentInput> recent(static_cast<std::size_t>(rn));
    for (auto& r : recent) {
        r.edge_index = rp<std::uint64_t>(i);
        r.time_ms_lo = rp<std::uint32_t>(i);
        if (r.edge_index >= e64 && r.time_ms_lo != 0) throw std::runtime_error("bad synapse ref");
    }

    const auto sn = rp<std::uint64_t>(i);
    if (sn != static_cast<std::uint64_t>(c.max_delay_ms) + 2U) {
        throw std::runtime_error("event queue size invalid");
    }
    std::vector<std::vector<SynapticEvent>> slots(static_cast<std::size_t>(sn));
    std::uint64_t pending = 0;
    for (auto& slot : slots) {
        const auto count = rp<std::uint64_t>(i);
        pending += count;
        if (pending > 50'000'000ULL) throw std::runtime_error("too many pending events");
        slot.resize(static_cast<std::size_t>(count));
        for (auto& e : slot) {
            e.target = rp<std::uint32_t>(i);
            e.edge_index = rp<std::uint64_t>(i);
            e.amplitude = rp<float>(i);
            e.compartment = rp<std::uint8_t>(i);
            if (e.target >= c.neurons || e.edge_index >= e64 || e.compartment >= c.dendrites_per_neuron) {
                throw std::runtime_error("bad event");
            }
        }
    }

    const auto hn = rp<std::uint64_t>(i);
    const auto expected_heat = static_cast<std::uint64_t>((c.neurons + 255U) / 256U);
    if (hn != expected_heat) throw std::runtime_error("tier size invalid");
    std::vector<EnsembleHeat> heat(static_cast<std::size_t>(hn));
    for (auto& h : heat) {
        h.id = rp<std::uint32_t>(i);
        h.score = rp<float>(i);
        const auto tt = rp<std::uint8_t>(i);
        if (tt > static_cast<std::uint8_t>(Tier::Hot)) throw std::runtime_error("bad tier");
        h.tier = static_cast<Tier>(tt);
    }

    const auto en = rp<std::uint64_t>(i);
    if (en > c.memory_max_episodes) throw std::runtime_error("too many memories");
    std::vector<Episode> eps;
    eps.reserve(static_cast<std::size_t>(en));
    for (std::uint64_t x = 0; x < en; ++x) {
        Episode e;
        e.born_ms = rp<std::uint64_t>(i);
        if (has_temporal_state) {
            e.ended_ms = rp<std::uint64_t>(i);
            e.last_recalled_ms = rp<std::uint64_t>(i);
        } else {
            e.ended_ms = e.born_ms;
            e.last_recalled_ms = rp<std::uint64_t>(i);
        }
        e.strength = rp<float>(i);
        e.salience = rp<float>(i);
        e.recalls = rp<std::uint32_t>(i);
        e.cue = rv<std::uint32_t>(i, c.memory_engram_neurons);
        if (is_v10 || is_v11 || is_v12) {
            e.cue_trace = rv<TimedEngramNode>(
                i, static_cast<std::uint64_t>(c.memory_engram_neurons) * 4ULL);
        } else {
            // Older checkpoints never stored later sensory phases. Preserve
            // only the opening cue that was actually recorded; do not invent
            // missing mid-scene observations during migration.
            e.cue_trace.reserve(e.cue.size());
            for (const auto q : e.cue) e.cue_trace.push_back(TimedEngramNode{q, 0U});
        }
        e.engram = rv<std::uint32_t>(i, c.memory_engram_neurons);
        if (has_temporal_state) {
            e.trace = rv<TimedEngramNode>(
                i, static_cast<std::uint64_t>(c.memory_engram_neurons) * 2ULL);
        }
        for (const auto q : e.cue)
            if (q >= c.neurons && !VisionSystem::is_high_res_afferent(q))
                throw std::runtime_error("bad memory cue");
        for (const auto& q : e.cue_trace)
            if (q.neuron >= c.neurons && !VisionSystem::is_high_res_afferent(q.neuron))
                throw std::runtime_error("bad memory cue trace");
        for (const auto q : e.engram) if (q >= c.neurons) throw std::runtime_error("bad memory engram");
        for (const auto& q : e.trace) if (q.neuron >= c.neurons) throw std::runtime_error("bad memory trace");
        if (e.ended_ms < e.born_ms) throw std::runtime_error("bad memory interval");
        eps.push_back(std::move(e));
    }

    std::array<std::uint16_t, 4> eye_votes{};
    std::array<std::uint64_t, 4> eye_suppress{};
    std::array<std::uint64_t, 4> eye_command{};
    std::uint64_t next_eye_decode = t;
    float gaze_x = 0.5F;
    float gaze_y = 0.5F;
    std::vector<float> retinal_adaptation;
    std::vector<float> retinal_previous;
    if (is_v11 || is_v12) {
        eye_votes = rp<std::array<std::uint16_t, 4>>(i);
        eye_suppress = rp<std::array<std::uint64_t, 4>>(i);
        eye_command = rp<std::array<std::uint64_t, 4>>(i);
        next_eye_decode = rp<std::uint64_t>(i);
        gaze_x = rp<float>(i);
        gaze_y = rp<float>(i);
        if (!std::isfinite(gaze_x) || !std::isfinite(gaze_y)) {
            throw std::runtime_error("bad gaze state");
        }
        retinal_adaptation = rv<float>(i, 1'000'000ULL);
        retinal_previous = rv<float>(i, 1'000'000ULL);
    }

    cfg_ = c;
    if (is_v12 && !growth_stages.empty()) {
        BrainConfig base_cfg = c;
        base_cfg.neurons = growth_base;
        network_.initialize(base_cfg);
        for (const auto& stage : growth_stages) {
            BrainConfig stage_cfg = c;
            stage_cfg.neurons = stage.to_neurons;
            network_.grow_to(stage_cfg, stage.seed);
        }
    } else {
        network_.initialize(cfg_);
    }
    dirty_edge_bits_.assign((network_.edges().size() + 7U) / 8U, 0);
    dirty_edges_.clear();
    auto& rebuilt_edges = network_.edges_mut();
    for (const auto& [index, syn] : deltas) {
        rebuilt_edges[static_cast<std::size_t>(index)] = syn;
        const auto byte = static_cast<std::size_t>(index >> 3U);
        const auto mask = static_cast<std::uint8_t>(1U << (index & 7U));
        if ((dirty_edge_bits_[byte] & mask) == 0) {
            dirty_edge_bits_[byte] |= mask;
            dirty_edges_.push_back(index);
        }
    }

    motor_begin_anchor_ = saved_motor_begin;
    growth_base_neurons_ = growth_base;
    growth_stages_ = growth_stages;

    clock_.restore(t);
    clock_.set_training_speed(speed);
    queue_ = EventQueue(static_cast<std::uint32_t>(sn));
    queue_.restore_slots(std::move(slots));
    text_ = TextCodec(0, std::min({cfg_.text_sensory_neurons, cfg_.sensory_neurons, cfg_.neurons}));
    configure_vision_anatomy();
    if ((is_v11 || is_v12) && !retinal_adaptation.empty()) {
        auto legacy_adaptation = retinal_adaptation;
        auto legacy_previous = retinal_previous;
        vision_.restore_state(gaze_x, gaze_y, std::move(retinal_adaptation), std::move(retinal_previous));
        if (high_res_vision_enabled()) {
            legacy_vision_.restore_state(gaze_x, gaze_y, std::move(legacy_adaptation), std::move(legacy_previous));
        }
    } else {
        set_gaze(gaze_x, gaze_y);
    }
    tiers_ = TierManager(static_cast<std::uint32_t>(expected_heat));
    tiers_.restore_states(std::move(heat));
    memory_ = MemorySystem(cfg_.memory_max_episodes, cfg_.memory_engram_neurons);
    memory_.restore(std::move(eps));
    maintenance_rng_.restore(rng);

    soma_v_ = std::move(soma);
    adaptation_ = std::move(adapt);
    calcium_ = std::move(calcium);
    dendrite_v_ = std::move(dend);
    last_spike_ms_ = std::move(last);
    active_ = std::move(active);
    active_stamp_ = std::move(astamp);
    recent_inputs_ = std::move(recent);
    recent_head_ = std::move(rhead);
    experience_spikes_ = std::move(espikes);
    experience_offsets_ms_ = std::move(eoffsets);
    experience_started_ms_ = exp_started;
    experience_stamp_ = std::move(estamp);
    coactivity_ = std::move(coactivity);
    coactivity_head_ = co_head;
    coactivity_count_ = co_count;
    next_association_ms_ = next_assoc;

    motor_votes_ = mvotes;
    motor_channel_suppress_until_ms_ = msuppress;
    motor_channel_command_until_ms_ = mcommand;
    motor_output_ = std::move(mout);
    next_motor_decode_ms_ = nextdecode;
    motor_suppress_until_ms_ = globalsuppress;
    last_motor_emit_ms_ = lastemit;
    last_motor_byte_ = lastbyte;
    have_last_motor_byte_ = havelast;

    eye_motor_votes_ = eye_votes;
    eye_motor_suppress_until_ms_ = eye_suppress;
    eye_motor_command_until_ms_ = eye_command;
    next_eye_motor_decode_ms_ = next_eye_decode;
    eye_motor_telemetry_ = {};
    eye_motor_telemetry_.gaze_x_before = vision_.gaze_x();
    eye_motor_telemetry_.gaze_y_before = vision_.gaze_y();
    eye_motor_telemetry_.gaze_x_after = vision_.gaze_x();
    eye_motor_telemetry_.gaze_y_after = vision_.gaze_y();

    stamp_ = stamp ? stamp : 1;
    experience_epoch_ = exp_epoch ? exp_epoch : 1;
    recording_experience_ = recording;
    sleeping_ = sleeping;
    modulator_ = mod;
    stats_ = st;
    stats_.subjective_ms = clock_.now_ms();
    stats_.active_neurons = static_cast<std::uint32_t>(active_.size());
    stats_.episodic_memories = static_cast<std::uint32_t>(memory_.size());
}

} // namespace shisei
