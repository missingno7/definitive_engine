#pragma once

#include <cstddef>
#include <functional>
#include <memory>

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

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace def
