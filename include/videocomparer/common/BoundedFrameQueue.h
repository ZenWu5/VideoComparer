#pragma once

#include <cstddef>
#include <deque>
#include <mutex>
#include <optional>

namespace videocomparer
{
template <typename T>
class BoundedFrameQueue
{
public:
    explicit BoundedFrameQueue(std::size_t capacity)
        : capacity_(capacity == 0 ? 1 : capacity)
    {
    }

    void setCapacity(std::size_t capacity)
    {
        std::scoped_lock lock(mutex_);
        capacity_ = capacity == 0 ? 1 : capacity;
        trimUnlocked();
    }

    [[nodiscard]] std::size_t capacity() const
    {
        std::scoped_lock lock(mutex_);
        return capacity_;
    }

    void push(const T& value)
    {
        std::scoped_lock lock(mutex_);
        queue_.push_back(value);
        trimUnlocked();
    }

    void push(T&& value)
    {
        std::scoped_lock lock(mutex_);
        queue_.push_back(std::move(value));
        trimUnlocked();
    }

    [[nodiscard]] std::optional<T> tryPop()
    {
        std::scoped_lock lock(mutex_);
        if (queue_.empty())
        {
            return std::nullopt;
        }

        T value = std::move(queue_.front());
        queue_.pop_front();
        return value;
    }

    void clear()
    {
        std::scoped_lock lock(mutex_);
        queue_.clear();
    }

    [[nodiscard]] std::size_t size() const
    {
        std::scoped_lock lock(mutex_);
        return queue_.size();
    }

private:
    void trimUnlocked()
    {
        while (queue_.size() > capacity_)
        {
            queue_.pop_front();
        }
    }

    mutable std::mutex mutex_;
    std::deque<T> queue_;
    std::size_t capacity_;
};
}
