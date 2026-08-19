#include "hip_hot_tier.hpp"

#include <hip/hip_runtime.h>
#include <stdexcept>
#include <string>

namespace shisei::gpu {
namespace {
void check(hipError_t e, const char* what) {
    if (e != hipSuccess) throw std::runtime_error(std::string(what) + ": " + hipGetErrorString(e));
}
}

struct HipHotTier::Impl {
    PackedSynapse* device_edges = nullptr;
    std::size_t capacity_edges = 0;
    hipStream_t stream = nullptr;
};

HipHotTier::HipHotTier(std::size_t capacity_edges) : impl_(new Impl{}) {
    impl_->capacity_edges = capacity_edges;
    check(hipStreamCreateWithFlags(&impl_->stream, hipStreamNonBlocking), "hipStreamCreate");
    check(hipMalloc(reinterpret_cast<void**>(&impl_->device_edges), capacity_edges * sizeof(PackedSynapse)), "hipMalloc hot tier");
}

HipHotTier::~HipHotTier() {
    if (!impl_) return;
    if (impl_->device_edges) hipFree(impl_->device_edges);
    if (impl_->stream) hipStreamDestroy(impl_->stream);
    delete impl_;
}

void HipHotTier::upload(const PackedSynapse* edges, std::size_t count) {
    if (count > impl_->capacity_edges) throw std::runtime_error("HIP hot tier overflow");
    check(hipMemcpyAsync(impl_->device_edges, edges, count * sizeof(PackedSynapse), hipMemcpyHostToDevice, impl_->stream), "hipMemcpyAsync");
}

std::size_t HipHotTier::capacity() const noexcept { return impl_->capacity_edges; }

} // namespace shisei::gpu
