#pragma once

#include <cstddef>
#include <functional>
#include <future>
#include <memory>
#include <type_traits>
#include <utility>

namespace def {

// Serial execution of owned audio batches. Submit and drain from the producer.
// A batch must own its event data and keep its source and sink alive. Destroy
// the worker first, or drain before touching the source or sink on the producer.
class SoundWorker {
public:
    explicit SoundWorker(bool threaded, std::size_t pending = 3);
    ~SoundWorker();

    // Blocks when the pending queue is full. The first job failure is
    // rethrown by drain or the next submit, and later jobs are discarded.
    void submit(std::function<void()> batch);
    void drain();

    template <class Batch>
    auto submit_result(Batch batch) {
        using Result = std::invoke_result_t<Batch&>;
        auto promise = std::make_shared<std::promise<Result>>();
        auto result = promise->get_future();
        submit([promise, batch = std::move(batch)]() mutable {
            try {
                if constexpr (std::is_void_v<Result>) {
                    batch();
                    promise->set_value();
                } else {
                    promise->set_value(batch());
                }
            } catch (...) {
                promise->set_exception(std::current_exception());
                throw;
            }
        });
        return result;
    }

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace def
