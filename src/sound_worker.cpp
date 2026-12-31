#include <definitive/sound_worker.hpp>

#include <condition_variable>
#include <deque>
#include <exception>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace def {

struct SoundWorker::Impl {
    explicit Impl(bool threaded, std::size_t pending) : limit(pending) {
        if (!limit)
            throw std::invalid_argument("sound worker needs space for a batch");
        if (threaded)
            thread = std::thread([this] { run(); });
    }

    ~Impl() {
        if (thread.joinable()) {
            {
                std::lock_guard lock(mutex);
                stopping = true;
            }
            ready.notify_all();
            thread.join();
        }
    }

    void run() {
        std::unique_lock lock(mutex);
        for (;;) {
            ready.wait(lock, [&] { return stopping || !jobs.empty(); });
            if (jobs.empty())
                return;
            auto job = std::move(jobs.front());
            jobs.pop_front();
            running = true;
            ready.notify_all();
            lock.unlock();
            std::exception_ptr error;
            try {
                job();
            } catch (...) {
                error = std::current_exception();
            }
            job = {};
            lock.lock();
            running = false;
            if (error) {
                failure = error;
                std::deque<std::function<void()>> abandoned;
                abandoned.swap(jobs);
                ready.notify_all();
                lock.unlock();
                return;
            }
            ready.notify_all();
        }
    }

    void rethrow() const {
        if (failure)
            std::rethrow_exception(failure);
    }

    const std::size_t limit;
    std::deque<std::function<void()>> jobs;
    std::exception_ptr failure;
    std::mutex mutex;
    std::condition_variable ready;
    bool running = false, stopping = false;
    std::thread thread;
};

SoundWorker::SoundWorker(bool threaded, std::size_t pending)
    : impl_(std::make_unique<Impl>(threaded, pending)) {}
SoundWorker::~SoundWorker() = default;

void SoundWorker::submit(std::function<void()> batch) {
    if (!impl_->thread.joinable()) {
        impl_->rethrow();
        try {
            batch();
        } catch (...) {
            impl_->failure = std::current_exception();
        }
        return;
    }
    std::unique_lock lock(impl_->mutex);
    impl_->ready.wait(lock, [&] { return impl_->failure || impl_->jobs.size() < impl_->limit; });
    impl_->rethrow();
    impl_->jobs.push_back(std::move(batch));
    impl_->ready.notify_all();
}

void SoundWorker::drain() {
    std::unique_lock lock(impl_->mutex);
    impl_->ready.wait(lock, [&] { return impl_->failure || (!impl_->running && impl_->jobs.empty()); });
    impl_->rethrow();
}

} // namespace def
