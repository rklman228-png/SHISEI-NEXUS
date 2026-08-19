#pragma once

#include "shisei/config.hpp"
#include "shisei/event_queue.hpp"
#include "shisei/memory.hpp"
#include "shisei/network.hpp"
#include "shisei/subjective_clock.hpp"
#include "shisei/text_codec.hpp"
#include "shisei/tiering.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace shisei {

struct BrainStats {
    std::uint64_t subjective_ms = 0;
    std::uint64_t total_spikes = 0;
    std::uint64_t total_synaptic_events = 0;
    std::uint64_t memory_replays = 0;
    std::uint64_t pruned_synapses = 0;
    std::uint64_t regrown_synapses = 0;
    std::uint32_t active_neurons = 0;
    std::uint32_t episodic_memories = 0;
};

class Brain {
public:
    explicit Brain(BrainConfig cfg);

    void initialize();
    void tick();
    void stimulate(std::uint32_t neuron, float amplitude);
    void present_text(std::string_view utf8, std::uint32_t frame_ms = 5);
    void think(std::uint32_t subjective_ms);
    void teach_response(std::string_view prompt,
                        std::string_view response,
                        std::uint32_t repetitions = 1);

    // Developmental imitation scaffold. It teaches a reusable sensorimotor
    // circuit, but does not store the emitted text in a lookup table.
    void teach_chunk(std::string_view cue,
                     std::string_view utterance,
                     std::uint32_t repetitions = 1);

    // Feed one uninterrupted sensory stream. There are deliberately no word
    // delimiters, token boundaries, grammar rules, or explicit left-to-right
    // chunk scheduler here. Recognized procedural assemblies are linked only by
    // short-lived temporal bindings caused by their order of activation.
    [[nodiscard]] std::string compose_from_sensory_stream(
        std::string_view sensory_stream,
        std::uint32_t frame_ms = 2,
        std::uint32_t max_think_ms = 6'000);

    [[nodiscard]] std::string take_text_output();

    void sleep(std::uint32_t subjective_ms);
    void set_modulatory_signal(float value) noexcept;

    void save_checkpoint(const std::filesystem::path& path) const;
    void load_checkpoint(const std::filesystem::path& path);

    [[nodiscard]] const BrainStats& stats() const noexcept { return stats_; }
    [[nodiscard]] const Network& network() const noexcept { return network_; }
    [[nodiscard]] Network& network_mut() noexcept { return network_; }
    [[nodiscard]] const SubjectiveClock& clock() const noexcept { return clock_; }
    [[nodiscard]] const MemorySystem& memory() const noexcept { return memory_; }

private:
    struct RecentInput {
        std::uint64_t edge_index = 0;
        std::uint32_t time_ms_lo = 0;
    };

    // Hippocampal/procedural index. It stores a sparse sensory trace plus
    // neural circuit endpoints. The learned motor sequence itself lives in the
    // synaptic graph.
    struct ProceduralChunk {
        std::vector<std::uint32_t> cue;
        std::vector<std::uint32_t> entry;
        std::vector<std::uint32_t> tail;
        float strength = 1.0F;
        std::uint32_t rehearsals = 0;
    };

    // Short-term synaptic bridge for one current plan. It contains no bytes,
    // words, token IDs, or grammatical roles. Tail spikes accumulate until the
    // bridge releases the target assembly after a conduction-like delay.
    struct CompositionBinding {
        std::vector<std::uint32_t> source;
        std::vector<std::uint32_t> target;
        std::uint32_t votes = 0;
        std::uint32_t threshold = 1;
        std::uint64_t release_at_ms = 0;
        std::uint64_t expires_at_ms = 0;
        bool delivered = false;
    };

    void activate(std::uint32_t neuron);
    void apply_due_events();
    void update_active_neurons();
    void emit_spike(std::uint32_t neuron);
    void record_recent_input(std::uint32_t target, std::uint64_t edge_index);
    void potentiate_recent_inputs(std::uint32_t neuron);
    void begin_experience();
    void remember_experience(const std::vector<std::uint32_t>& cue);
    void replay_episode(const Episode& episode, float amplitude);
    void sleep_maintenance();

    [[nodiscard]] std::uint32_t motor_begin() const noexcept;
    [[nodiscard]] std::pair<std::uint32_t, std::uint32_t>
    motor_channel(unsigned char byte) const noexcept;
    void observe_motor_spike(std::uint32_t neuron);
    void decode_motor_window();
    void force_motor_byte(unsigned char byte, std::uint64_t phase);
    void bind_ensembles_sparse(const std::vector<std::uint32_t>& presynaptic,
                               const std::vector<std::uint32_t>& postsynaptic,
                               float target_weight,
                               std::uint32_t edges_per_source,
                               std::uint8_t preferred_delay_ms);
    [[nodiscard]] std::vector<std::uint32_t> recruit_sequence_context(
        std::uint32_t count, std::vector<std::uint8_t>& reserved);
    [[nodiscard]] std::vector<std::vector<std::uint32_t>> train_response_circuit(
        std::string_view prompt, std::string_view response, std::uint32_t repetitions);

    [[nodiscard]] std::vector<std::uint32_t> sensory_signature(std::string_view utf8) const;
    [[nodiscard]] float procedural_overlap(const std::vector<std::uint32_t>& a,
                                           const std::vector<std::uint32_t>& b) const noexcept;
    [[nodiscard]] std::size_t find_procedural_chunk(
        const std::vector<std::uint32_t>& cue) const noexcept;
    void observe_composition_byte(unsigned char byte);
    void process_composition_bindings();
    void ignite_sequence_assembly(const std::vector<std::uint32_t>& neurons);
    void reset_composition_working_state();

    BrainConfig cfg_;
    Network network_;
    SubjectiveClock clock_;
    EventQueue queue_;
    TextCodec text_;
    TierManager tiers_;
    MemorySystem memory_;
    XorShift64 maintenance_rng_;

    std::vector<float> soma_v_;
    std::vector<float> adaptation_;
    std::vector<float> calcium_;
    std::vector<float> dendrite_v_;
    std::vector<std::uint32_t> last_spike_ms_;

    std::vector<std::uint32_t> active_;
    std::vector<std::uint32_t> active_stamp_;
    std::uint32_t stamp_ = 1;

    static constexpr std::uint32_t kRecentSlots = 8;
    std::vector<RecentInput> recent_inputs_;
    std::vector<std::uint8_t> recent_head_;

    std::vector<std::uint32_t> experience_spikes_;
    std::vector<std::uint32_t> experience_stamp_;
    std::vector<std::uint8_t> teacher_clamped_neurons_;
    std::vector<std::uint8_t> sequence_context_neurons_;
    std::vector<ProceduralChunk> procedural_chunks_;

    // Transient composition state exists only while one attended sensory stream
    // is being processed. It is not a lexicon or grammar table.
    std::vector<CompositionBinding> composition_bindings_;
    std::string composition_recent_bytes_;
    std::vector<std::uint64_t> composition_last_match_end_;
    std::vector<std::uint32_t> composition_root_entry_;
    std::vector<std::uint32_t> composition_previous_tail_;
    std::uint64_t composition_stream_position_ = 0;

    std::uint32_t experience_epoch_ = 1;
    bool recording_experience_ = false;
    bool sleeping_ = false;
    bool composition_listening_ = false;

    // Motor text cortex: byte channels are an output organ, not a vocabulary.
    std::array<std::uint16_t, 256> motor_votes_{};
    std::array<bool, 256> motor_armed_{};
    std::array<std::uint64_t, 256> motor_last_channel_emit_ms_{};
    std::array<std::uint64_t, 256> motor_channel_suppress_until_ms_{};
    std::array<std::uint64_t, 256> motor_channel_command_until_ms_{};
    std::string motor_output_;
    bool motor_teacher_forcing_ = false;
    std::uint64_t next_motor_decode_ms_ = 0;
    std::uint64_t motor_suppress_until_ms_ = 0;
    std::uint64_t last_motor_emit_ms_ = 0;
    std::uint8_t last_motor_byte_ = 0;
    bool have_last_motor_byte_ = false;

    float modulator_ = 0.0F;
    BrainStats stats_{};
};

} // namespace shisei
