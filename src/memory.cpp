#include "shisei/memory.hpp"

#include <cmath>
#include <limits>

namespace shisei {

std::vector<std::uint32_t> MemorySystem::canonicalize(std::span<const std::uint32_t> values,
                                                       std::size_t limit) {
    std::vector<std::uint32_t> out(values.begin(), values.end());
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    if (out.size() <= limit) return out;

    std::vector<std::uint32_t> sampled;
    sampled.reserve(limit);
    const double stride = static_cast<double>(out.size()) / static_cast<double>(limit);
    for (std::size_t i = 0; i < limit; ++i) {
        const auto idx = std::min(out.size() - 1, static_cast<std::size_t>(i * stride));
        sampled.push_back(out[idx]);
    }
    return sampled;
}

std::vector<TimedEngramNode> MemorySystem::compress_trace(std::vector<TimedEngramNode> trace,
                                                           std::size_t limit) {
    if (trace.size() <= limit) return trace;
    std::vector<TimedEngramNode> sampled;
    sampled.reserve(limit);
    const double stride = static_cast<double>(trace.size()) / static_cast<double>(limit);
    for (std::size_t i = 0; i < limit; ++i) {
        const auto idx = std::min(trace.size() - 1, static_cast<std::size_t>(i * stride));
        sampled.push_back(trace[idx]);
    }
    return sampled;
}

std::vector<TimedEngramNode> MemorySystem::build_trace(
    std::span<const std::uint32_t> neurons,
    std::span<const std::uint16_t> offsets,
    std::uint16_t base_offset,
    std::size_t limit) {
    std::vector<TimedEngramNode> trace;
    trace.reserve(neurons.size());
    const bool timed = offsets.size() == neurons.size();
    for (std::size_t i = 0; i < neurons.size(); ++i) {
        const auto local = timed ? offsets[i] : 0U;
        const auto absolute = std::min<std::uint32_t>(
            std::numeric_limits<std::uint16_t>::max(),
            static_cast<std::uint32_t>(base_offset) + local);
        trace.push_back(TimedEngramNode{neurons[i], static_cast<std::uint16_t>(absolute)});
    }
    return compress_trace(std::move(trace), limit);
}

float MemorySystem::overlap(std::span<const std::uint32_t> a,
                            std::span<const std::uint32_t> b) noexcept {
    if (a.empty() || b.empty()) return 0.0F;
    std::size_t i = 0, j = 0, common = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i] == b[j]) { ++common; ++i; ++j; }
        else if (a[i] < b[j]) ++i;
        else ++j;
    }
    return static_cast<float>(2.0 * static_cast<double>(common) /
                              static_cast<double>(a.size() + b.size()));
}

float MemorySystem::retention_score(const Episode& e, std::uint64_t now_ms) noexcept {
    const auto anchor = std::max(e.born_ms, e.last_recalled_ms);
    const double age_days = static_cast<double>(now_ms - anchor) / 86'400'000.0;
    const double repetition = 1.0 + std::log1p(static_cast<double>(e.recalls));
    const double salience = 0.20 + static_cast<double>(std::clamp(e.salience, 0.0F, 1.0F));
    const double half_life_days = 1.5 + 18.0 * repetition * salience *
                                  std::max(0.25, static_cast<double>(e.strength));
    return static_cast<float>(e.strength * std::exp2(-age_days / half_life_days));
}

void MemorySystem::record(std::uint64_t now_ms,
                          std::span<const std::uint32_t> cue,
                          std::span<const std::uint32_t> engram,
                          float salience) {
    record(now_ms, now_ms, cue, engram, {}, salience);
}

void MemorySystem::record(std::uint64_t now_ms,
                          std::uint64_t event_start_ms,
                          std::span<const std::uint32_t> cue_values,
                          std::span<const std::uint32_t> engram_values,
                          std::span<const std::uint16_t> offsets_ms,
                          float salience) {
    auto cue = canonicalize(cue_values, max_engram_);
    auto engram = canonicalize(engram_values, max_engram_);
    if (cue.empty() && engram.empty()) return;
    if (event_start_ms > now_ms) event_start_ms = now_ms;

    constexpr std::uint64_t kSceneGapMs = 300;
    constexpr std::uint64_t kSceneSpanMs = 900;
    const auto trace_limit = static_cast<std::size_t>(max_engram_) * 2U;
    const auto cue_trace_limit = static_cast<std::size_t>(max_engram_) * 4U;

    if (!episodes_.empty()) {
        auto& recent = episodes_.back();
        const bool ordered = event_start_ms >= recent.ended_ms && event_start_ms >= recent.born_ms;
        const auto gap = ordered ? event_start_ms - recent.ended_ms : kSceneGapMs + 1U;
        const auto span = ordered ? event_start_ms - recent.born_ms : kSceneSpanMs + 1U;
        if (gap <= kSceneGapMs && span <= kSceneSpanMs) {
            if (recent.cue.empty()) recent.cue = cue;
            if (recent.cue_trace.empty() && !recent.cue.empty()) {
                recent.cue_trace = build_trace(recent.cue, {}, 0U, cue_trace_limit);
            }

            std::vector<std::uint32_t> merged;
            merged.reserve(recent.engram.size() + engram.size());
            merged.insert(merged.end(), recent.engram.begin(), recent.engram.end());
            merged.insert(merged.end(), engram.begin(), engram.end());
            recent.engram = canonicalize(merged, max_engram_);

            const auto base = static_cast<std::uint16_t>(std::min<std::uint64_t>(
                std::numeric_limits<std::uint16_t>::max(), event_start_ms - recent.born_ms));

            auto later_cue = build_trace(cue, {}, base, cue_trace_limit);
            recent.cue_trace.insert(recent.cue_trace.end(), later_cue.begin(), later_cue.end());
            recent.cue_trace = compress_trace(std::move(recent.cue_trace), cue_trace_limit);

            auto later = build_trace(engram_values, offsets_ms, base, trace_limit);
            recent.trace.insert(recent.trace.end(), later.begin(), later.end());
            recent.trace = compress_trace(std::move(recent.trace), trace_limit);

            recent.ended_ms = std::max(recent.ended_ms, now_ms);
            recent.strength = std::min(8.0F, recent.strength + 0.06F);
            recent.salience = std::max(recent.salience, std::clamp(salience, 0.0F, 1.0F));
            return;
        }
    }

    Episode* best = nullptr;
    float best_similarity = 0.0F;
    const std::size_t scan = std::min<std::size_t>(episodes_.size(), 2048);
    for (std::size_t k = 0; k < scan; ++k) {
        auto& e = episodes_[episodes_.size() - 1 - k];
        const float sim = overlap(cue, e.cue);
        if (sim > best_similarity) { best_similarity = sim; best = &e; }
    }
    if (best && best_similarity >= 0.72F) {
        best->strength = std::min(8.0F, best->strength + 0.05F + 0.10F * best_similarity);
        best->salience = std::max(best->salience, std::clamp(salience, 0.0F, 1.0F));
    }

    Episode fresh;
    fresh.born_ms = event_start_ms;
    fresh.ended_ms = now_ms;
    fresh.last_recalled_ms = now_ms;
    fresh.strength = 1.0F;
    fresh.salience = std::clamp(salience, 0.0F, 1.0F);
    fresh.recalls = 0;
    fresh.cue = std::move(cue);
    fresh.cue_trace = build_trace(fresh.cue, {}, 0U, cue_trace_limit);
    fresh.engram = std::move(engram);
    fresh.trace = build_trace(engram_values, offsets_ms, 0U, trace_limit);

    if (episodes_.size() >= max_episodes_) {
        auto weakest = episodes_.begin();
        float weakest_score = std::numeric_limits<float>::max();
        for (auto it = episodes_.begin(); it != episodes_.end(); ++it) {
            const float score = retention_score(*it, now_ms);
            if (score < weakest_score) { weakest_score = score; weakest = it; }
        }
        *weakest = std::move(fresh);
        return;
    }

    episodes_.push_back(std::move(fresh));
}

Recall MemorySystem::recall(std::uint64_t now_ms, std::span<const std::uint32_t> cue_values) {
    const auto cue = canonicalize(cue_values, max_engram_);
    if (cue.empty()) return {};

    // Partial pattern completion must distinguish a repeatedly useful cue from
    // incidental overlap. Each current cue neuron accumulates evidence from
    // previous episodes that contained it at any lived point in the scene.
    // No semantic labels are visible here.
    struct CueEvidence {
        std::uint32_t support = 0;
        std::vector<const Episode*> samples;
        const Episode* prototype = nullptr;
        float coherence = 0.0F;
    };

    constexpr std::size_t kPrototypeSamples = 12;
    std::vector<CueEvidence> evidence(cue.size());
    const std::size_t evidence_scan = std::min<std::size_t>(episodes_.size(), 2048);
    for (std::size_t k = 0; k < evidence_scan; ++k) {
        const auto& e = episodes_[episodes_.size() - 1 - k];
        std::vector<bool> seen(cue.size(), false);

        if (e.cue_trace.empty()) {
            for (std::size_t i = 0; i < cue.size(); ++i) {
                seen[i] = std::binary_search(e.cue.begin(), e.cue.end(), cue[i]);
            }
        } else {
            for (const auto& point : e.cue_trace) {
                const auto it = std::lower_bound(cue.begin(), cue.end(), point.neuron);
                if (it != cue.end() && *it == point.neuron) {
                    seen[static_cast<std::size_t>(it - cue.begin())] = true;
                }
            }
        }

        for (std::size_t i = 0; i < cue.size(); ++i) {
            if (!seen[i]) continue;
            auto& stat = evidence[i];
            ++stat.support;
            if (stat.samples.size() < kPrototypeSamples) stat.samples.push_back(&e);
        }
    }

    // A cue feature's expected continuation is represented by a medoid of its
    // recent occurrences: the lived episode most mutually consistent with the
    // others. Repeated coherent experience can outweigh a newer outlier without
    // deleting that outlier from autobiographical memory.
    for (auto& stat : evidence) {
        if (stat.samples.empty()) continue;
        stat.prototype = stat.samples.front();
        if (stat.samples.size() == 1) continue;

        float best_sum = -1.0F;
        for (const auto* candidate : stat.samples) {
            float sum = 0.0F;
            for (const auto* other : stat.samples) {
                if (candidate == other) continue;
                sum += overlap(candidate->engram, other->engram);
            }
            if (sum > best_sum) {
                best_sum = sum;
                stat.prototype = candidate;
            }
        }
        stat.coherence = std::clamp(
            best_sum / static_cast<float>(stat.samples.size() - 1U), 0.0F, 1.0F);
    }

    std::vector<float> reliability(cue.size(), 0.0F);
    for (std::size_t i = 0; i < cue.size(); ++i) {
        const auto support = evidence[i].support;
        if (support == 0) continue;
        if (support == 1) {
            reliability[i] = 0.02F;
            continue;
        }
        if (support == 2) {
            reliability[i] = 0.08F + 0.12F * evidence[i].coherence;
            continue;
        }
        reliability[i] = std::min(
            1.0F,
            0.55F + 0.30F * evidence[i].coherence +
                0.05F * static_cast<float>(support - 3U));
    }

    Episode* best = nullptr;
    float best_score = 0.0F;
    std::uint16_t best_offset = 0;

    auto score_phase = [&](Episode& e,
                           std::span<const std::uint32_t> phase,
                           std::uint16_t phase_offset) {
        if (phase.empty()) return;
        const float raw_similarity = overlap(cue, phase);
        float recall_evidence = 0.0F;

        // Exact or near-exact one-shot recollection remains possible. Learned
        // reliability and continuation coherence are required only when the
        // brain generalizes from a partial cue into a changed situation.
        if (raw_similarity >= 0.92F) {
            recall_evidence = raw_similarity;
        } else {
            float weighted_common = 0.0F;
            for (std::size_t i = 0; i < cue.size(); ++i) {
                if (!std::binary_search(phase.begin(), phase.end(), cue[i])) continue;
                float continuation_match = 0.0F;
                if (evidence[i].prototype) {
                    continuation_match = overlap(e.engram, evidence[i].prototype->engram);
                }
                weighted_common += reliability[i] * (0.25F + 0.75F * continuation_match);
            }
            recall_evidence = weighted_common / static_cast<float>(cue.size());
        }

        if (recall_evidence <= 0.0F) return;
        const auto age_ms = now_ms >= e.born_ms ? now_ms - e.born_ms : 0ULL;
        const float recent = 1.0F + 0.90F * std::exp(-static_cast<float>(age_ms) / 5000.0F);
        const float retained = std::clamp(retention_score(e, now_ms), 0.0F, 1.50F);
        const float score = recall_evidence * retained * recent;
        if (score > best_score ||
            (std::abs(score - best_score) < 1.0e-6F && best && e.born_ms > best->born_ms)) {
            best_score = score;
            best = &e;
            best_offset = phase_offset;
        }
    };

    for (auto& e : episodes_) {
        if (e.cue_trace.empty()) {
            score_phase(e, e.cue, 0U);
            continue;
        }

        std::size_t begin = 0;
        while (begin < e.cue_trace.size()) {
            const auto offset = e.cue_trace[begin].offset_ms;
            std::size_t end = begin + 1;
            while (end < e.cue_trace.size() && e.cue_trace[end].offset_ms == offset) ++end;

            std::vector<std::uint32_t> phase;
            phase.reserve(end - begin);
            for (std::size_t i = begin; i < end; ++i) phase.push_back(e.cue_trace[i].neuron);
            phase = canonicalize(phase, max_engram_);
            score_phase(e, phase, offset);
            begin = end;
        }
    }

    if (!best || best_score < 0.18F) return {};
    best->last_recalled_ms = now_ms;
    best->strength = std::min(8.0F, best->strength + 0.06F);
    ++best->recalls;
    return {best, best_score, best_offset};
}

std::vector<const Episode*> MemorySystem::replay_batch(std::uint64_t now_ms,
                                                        std::size_t count) const {
    std::vector<const Episode*> out;
    if (episodes_.empty() || count == 0) return out;
    std::vector<std::size_t> order(episodes_.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
    const auto take = std::min(count, order.size());
    std::partial_sort(order.begin(), order.begin() + take, order.end(), [&](std::size_t a, std::size_t b) {
        const auto& ea = episodes_[a];
        const auto& eb = episodes_[b];
        const float sa = retention_score(ea, now_ms) * (0.35F + ea.salience);
        const float sb = retention_score(eb, now_ms) * (0.35F + eb.salience);
        return sa > sb;
    });
    out.reserve(take);
    for (std::size_t i = 0; i < take; ++i) out.push_back(&episodes_[order[i]]);
    return out;
}

void MemorySystem::decay_and_forget(std::uint64_t now_ms) {
    episodes_.erase(std::remove_if(episodes_.begin(), episodes_.end(), [&](const Episode& e) {
        const auto age = now_ms - e.born_ms;
        if (age < 86'400'000ULL) return false;
        return retention_score(e, now_ms) < 0.035F && e.salience < 0.70F;
    }), episodes_.end());
}

} // namespace shisei
