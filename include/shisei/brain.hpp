#pragma once

#include "shisei/config.hpp"
#include "shisei/event_queue.hpp"
#include "shisei/memory.hpp"
#include "shisei/network.hpp"
#include "shisei/subjective_clock.hpp"
#include "shisei/text_codec.hpp"
#include "shisei/tiering.hpp"
#include "shisei/vision.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <span>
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
    std::uint64_t temporal_associations = 0;
    std::uint64_t motor_explorations = 0;
    std::uint32_t active_neurons = 0;
    std::uint32_t episodic_memories = 0;
};

struct MotorWindowTelemetry {
    std::uint64_t decoded_at_ms = 0;
    std::uint16_t best_votes = 0;
    std::uint16_t runner_up_votes = 0;
    std::uint16_t threshold = 0;
    std::uint8_t winner = 0;
    bool emitted = false;
    std::array<std::uint16_t, 256> votes{};
};

struct GrowthStage {
    std::uint32_t from_neurons = 0;
    std::uint32_t to_neurons = 0;
    std::uint64_t seed = 0;
};

struct EyeMotorTelemetry {
    std::uint64_t decoded_at_ms = 0;
    std::uint16_t best_votes = 0;
    std::uint16_t runner_up_votes = 0;
    std::uint16_t threshold = 0;
    std::uint8_t winner = 0;
    bool moved = false;
    float gaze_x_before = 0.5F;
    float gaze_y_before = 0.5F;
    float gaze_x_after = 0.5F;
    float gaze_y_after = 0.5F;
    std::array<std::uint16_t, 4> votes{};
};

// Developer telemetry for the early visual pathway. These are neural spike
// populations only; no object/category labels exist here.
struct EarlyVisionTelemetry {
    std::uint64_t frame_started_ms = 0;
    std::vector<std::uint32_t> v1_cells;
    std::vector<std::uint32_t> simple_cells;
    std::vector<std::uint32_t> complex_cells;
    std::vector<std::uint32_t> disparity_cells;
    std::array<std::uint32_t, 4> orientation_spikes{};
    std::array<std::uint32_t, 9> disparity_spikes{};

    // Developer telemetry from the append-only high-detail pathway. Values are
    // neuron IDs except mismatch_world_cells, which are 96x96 retinotopic
    // positions. Nothing here carries an object/category/identity label.
    std::vector<std::uint32_t> eye_detail_cells;
    std::vector<std::uint32_t> binocular_detail_cells;
    std::vector<std::uint32_t> world_feature_cells;
    std::vector<std::uint32_t> prediction_error_cells;
    std::vector<std::uint32_t> mismatch_world_cells;
    float prediction_error_energy = 0.0F;
    float fine_prediction_error_energy = 0.0F;
    std::vector<float> prediction_error_field;
    std::vector<float> fine_prediction_error_field;
    std::vector<float> prediction_innovation_field;

    // Gaze-stable multi-fixation working trace. These are ordinary world-feature
    // neuron IDs selected from what the retina/cortex actually activated; no
    // object, face, identity or landmark label is stored here.
    std::vector<std::uint32_t> scan_cue_cells;
    std::uint32_t scan_fixations = 0;
    float scan_retained_energy = 0.0F;
    // Developer-only pre-quantization Active Vision diagnostics. One value per
    // 8x8 world tile; never checkpointed and never fed back into the brain.
    std::vector<float> scan_luma_tail_contrast;
    std::vector<float> scan_luma_tail_gradient;
    // Developer-only current-fixation world-space orientation distribution:
    // 8x8 retinotopic tiles x 4 unsigned gradient orientations.
    std::vector<float> frame_world_orientation_energy;
    bool visual_recall_hit = false;
    float visual_recall_similarity = 0.0F;
};

class Brain {
public:
    explicit Brain(BrainConfig cfg);

    void initialize();
    void tick();
    void stimulate(std::uint32_t neuron, float amplitude);

    void present_text(std::string_view utf8, std::uint32_t frame_ms = 5);
    void present_sensory_pattern(std::span<const std::uint32_t> sensory_neurons,
                                 float amplitude = 20.0F,
                                 std::uint32_t settle_ms = 5);
    VisionResult present_visual_frame(const RgbFrame& frame,
                                      std::uint32_t frame_ms = 40,
                                      bool collect_debug = false);
    VisionResult present_visual_stereo_frame(const RgbFrame& left,
                                             const RgbFrame& right,
                                             std::uint32_t frame_ms = 40,
                                             bool collect_debug = false);
    void set_gaze(float x, float y) noexcept {
        vision_.set_gaze(x, y);
        legacy_vision_.set_gaze(x, y);
    }

    void think(std::uint32_t subjective_ms);
    void sleep(std::uint32_t subjective_ms);
    void set_modulatory_signal(float value) noexcept;

    [[nodiscard]] std::string take_text_output();

    void save_checkpoint(const std::filesystem::path& path) const;
    void load_checkpoint(const std::filesystem::path& path);

    // Development is allowed to recruit genuinely new neurons. Existing IDs,
    // memories and synapses are never renumbered.
    void grow_to(std::uint32_t target_neurons);
    [[nodiscard]] std::uint32_t motor_begin_id() const noexcept { return motor_begin(); }
    [[nodiscard]] std::uint32_t growth_base_neurons() const noexcept { return growth_base_neurons_; }
    [[nodiscard]] const std::vector<GrowthStage>& growth_stages() const noexcept { return growth_stages_; }

    // Developer anatomy introspection. The detail cortex exists only when a
    // grown brain has enough appended neurons; it never steals cells from the
    // already-lived core.
    [[nodiscard]] bool visual_detail_cortex_enabled() const noexcept;
    [[nodiscard]] std::uint32_t visual_detail_cortex_begin() const noexcept;
    [[nodiscard]] std::uint32_t visual_detail_cortex_end() const noexcept;

    [[nodiscard]] const BrainStats& stats() const noexcept { return stats_; }
    [[nodiscard]] const BrainConfig& config() const noexcept { return cfg_; }
    [[nodiscard]] const Network& network() const noexcept { return network_; }
    [[nodiscard]] const SubjectiveClock& clock() const noexcept { return clock_; }
    [[nodiscard]] const MemorySystem& memory() const noexcept { return memory_; }
    [[nodiscard]] const VisionSystem& vision() const noexcept { return vision_; }
    [[nodiscard]] std::uint32_t vision_sensory_begin() const noexcept {
        return vision_.sensory_begin();
    }
    [[nodiscard]] const MotorWindowTelemetry& motor_telemetry() const noexcept {
        return motor_telemetry_;
    }
    [[nodiscard]] const EyeMotorTelemetry& eye_motor_telemetry() const noexcept {
        return eye_motor_telemetry_;
    }
    [[nodiscard]] const EarlyVisionTelemetry& early_vision_telemetry() const noexcept {
        return early_vision_telemetry_;
    }
    [[nodiscard]] std::size_t modified_synapse_count() const noexcept { return dirty_edges_.size(); }

private:
    struct RecentInput {
        std::uint64_t edge_index = 0;
        std::uint32_t time_ms_lo = 0;
    };

    struct CoactivityTrace {
        std::uint32_t neuron = 0;
        std::uint32_t time_ms_lo = 0;
    };

    void activate(std::uint32_t neuron);
    void apply_due_events();
    void update_active_neurons();
    void emit_spike(std::uint32_t neuron);
    void record_recent_input(std::uint32_t target, std::uint64_t edge_index);
    void potentiate_recent_inputs(std::uint32_t neuron);

    void begin_experience();
    void remember_experience(const std::vector<std::uint32_t>& cue);
    void replay_episode(const Episode& episode,
                        float amplitude,
                        std::uint16_t start_offset_ms = 0);
    void sleep_maintenance();

    void record_coactivity(std::uint32_t neuron);
    void structural_association_pass();
    bool associate_temporal_pair(std::uint32_t source,
                                 std::uint32_t target,
                                 std::uint32_t delay_ms,
                                 float gain);

    void mark_edge_dirty(std::uint64_t edge_index);
    void configure_vision_anatomy();
    [[nodiscard]] bool high_res_vision_enabled() const noexcept;
    void project_visual_afferent(const RetinalSpike& spike);
    void reset_early_vision_telemetry();
    void record_early_visual_spike(std::uint32_t neuron);
    void propagate_v1_to_simple(std::uint32_t neuron);
    void propagate_simple_to_complex(std::uint32_t neuron);

    void configure_visual_detail_cortex();
    void reset_visual_detail_frame();
    void project_visual_detail_afferent(const RetinalSpike& spike);
    void propagate_visual_detail_spike(std::uint32_t neuron);
    [[nodiscard]] bool is_visual_detail_neuron(std::uint32_t neuron) const noexcept;
    bool finalize_visual_detail_frame();

    [[nodiscard]] std::uint32_t motor_begin() const noexcept;
    [[nodiscard]] std::pair<std::uint32_t, std::uint32_t>
    motor_channel(unsigned char byte) const noexcept;
    [[nodiscard]] std::uint32_t oculomotor_begin() const noexcept;
    [[nodiscard]] std::uint32_t oculomotor_count() const noexcept;
    [[nodiscard]] std::pair<std::uint32_t, std::uint32_t>
    oculomotor_channel(std::uint8_t direction) const noexcept;
    void observe_motor_spike(std::uint32_t neuron);
    void observe_oculomotor_spike(std::uint32_t neuron);
    void decode_motor_window();
    void decode_oculomotor_window();
    void maybe_motor_explore();
    void maybe_oculomotor_explore();
    void bind_reafferent_inverse(std::span<const std::uint32_t> sensory,
                                 std::uint32_t motor_first,
                                 std::uint32_t motor_last);

    BrainConfig cfg_;
    Network network_;

    // Stable developmental anatomy. motor_begin_anchor_ prevents appended
    // cortex from moving an already learned actuator population.
    std::uint32_t motor_begin_anchor_ = std::numeric_limits<std::uint32_t>::max();
    std::uint32_t growth_base_neurons_ = 0;
    std::vector<GrowthStage> growth_stages_;
    SubjectiveClock clock_;
    EventQueue queue_;
    TextCodec text_;
    VisionSystem vision_;
    VisionSystem legacy_vision_;
    std::vector<std::uint32_t> visual_last_afferent_ms_;
    std::vector<float> visual_last_afferent_response_;

    // Transient cortical working state. These vectors are intentionally not
    // checkpointed: learned synapses and autobiographical memory persist, while
    // the currently visible scene/prediction workspace is rebuilt after reload.
    std::vector<std::uint16_t> visual_detail_eye_frame_counts_;
    std::vector<std::uint16_t> visual_detail_binocular_frame_counts_;
    std::vector<float> visual_detail_eye_frame_response_;
    std::vector<float> visual_world_current_;
    std::vector<float> visual_world_prediction_mean_;
    std::vector<float> visual_world_prediction_variance_;
    std::vector<float> visual_world_prediction_trend_;
    std::vector<float> visual_world_error_baseline_;
    std::vector<std::uint16_t> visual_world_prediction_observations_;
    bool visual_world_prediction_valid_ = false;


    // Short-lived visual working memory across saccades. This state is
    // intentionally transient: autobiographical persistence lives in the
    // ordinary episodic memory/synapses, while a current scan is rebuilt from
    // fresh retinal input after reload.
    std::vector<float> visual_scan_trace_;
    std::vector<float> visual_scan_mean_;
    std::vector<float> visual_scan_m2_;
    std::vector<std::uint16_t> visual_scan_observations_;

    // Complementary static retinal pathways are accumulated jointly across
    // saccades. These are transient working-state moments, never checkpointed.
    std::vector<float> visual_scan_pair_peak_;
    std::vector<float> visual_scan_pair_mean_;
    std::vector<float> visual_scan_pair_m2_;
    std::vector<float> visual_scan_pair_polarity_mean_;
    std::vector<float> visual_scan_pair_polarity_m2_;
    std::vector<std::uint16_t> visual_scan_pair_observations_;

    // Best-foveal sample per world point across the current scan. The winning
    // fixation is selected by minimum gaze eccentricity, independent of order.
    std::vector<float> visual_scan_best_eccentricity_;
    std::vector<std::uint32_t> visual_scan_best_gaze_key_;
    std::vector<float> visual_scan_foveal_luma_polarity_;
    std::vector<float> visual_scan_foveal_luma_magnitude_;
    std::uint64_t visual_scan_last_fixation_ms_ = 0;
    float visual_scan_last_gaze_x_ = 0.5F;
    float visual_scan_last_gaze_y_ = 0.5F;
    std::uint32_t visual_scan_fixations_ = 0;
    bool visual_scan_valid_ = false;

    EarlyVisionTelemetry early_vision_telemetry_{};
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
    std::vector<std::uint16_t> experience_offsets_ms_;
    std::vector<std::uint32_t> experience_stamp_;
    std::uint64_t experience_started_ms_ = 0;
    std::uint32_t experience_epoch_ = 1;
    bool recording_experience_ = false;
    bool sleeping_ = false;

    std::vector<CoactivityTrace> coactivity_;
    std::uint32_t coactivity_head_ = 0;
    std::uint32_t coactivity_count_ = 0;
    std::uint64_t next_association_ms_ = 0;

    std::vector<std::uint8_t> dirty_edge_bits_;
    std::vector<std::uint64_t> dirty_edges_;

    std::array<std::uint16_t, 256> motor_votes_{};
    std::array<std::uint64_t, 256> motor_channel_suppress_until_ms_{};
    std::array<std::uint64_t, 256> motor_channel_command_until_ms_{};
    MotorWindowTelemetry motor_telemetry_{};
    std::string motor_output_;
    std::uint64_t next_motor_decode_ms_ = 0;
    std::uint64_t motor_suppress_until_ms_ = 0;
    std::uint64_t next_motor_exploration_ms_ = 0;
    std::uint64_t last_motor_emit_ms_ = 0;
    std::uint8_t last_motor_byte_ = 0;
    bool have_last_motor_byte_ = false;

    std::array<std::uint16_t, 4> eye_motor_votes_{};
    std::array<std::uint64_t, 4> eye_motor_suppress_until_ms_{};
    std::array<std::uint64_t, 4> eye_motor_command_until_ms_{};
    EyeMotorTelemetry eye_motor_telemetry_{};
    std::uint64_t next_eye_motor_decode_ms_ = 0;

    float modulator_ = 0.0F;
    BrainStats stats_{};
};

} // namespace shisei
